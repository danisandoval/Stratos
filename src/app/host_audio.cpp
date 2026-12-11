#include "app/host_audio.h"

#include <windows.h>
#include <wrl/client.h>
#include <xaudio2.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace stratos::app {

namespace {

constexpr std::uint32_t kAhead = 6;     // sectors queued ahead of the drive (6/75 s)
constexpr std::size_t kRing = 16;       // sector buffers XAudio2 may hold at once
constexpr std::uint32_t kResync = 30;   // drive further than this from the queue: it seeked

class XAudio2Audio final : public HostAudio {
public:
    explicit XAudio2Audio(cd::ChdDisc& disc) : disc_(disc) {}

    ~XAudio2Audio() override {
        if (driver_voice_) driver_voice_->DestroyVoice();
        if (voice_) voice_->DestroyVoice();
        if (master_) master_->DestroyVoice();
        xaudio_.Reset();
        if (com_) CoUninitialize();
    }

    bool init(std::string& error) {
        com_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        HRESULT hr = XAudio2Create(&xaudio_, 0, XAUDIO2_DEFAULT_PROCESSOR);
        if (FAILED(hr)) return error = "XAudio2Create failed", false;
        hr = xaudio_->CreateMasteringVoice(&master_);
        if (FAILED(hr)) return error = "no audio output device", false;
        WAVEFORMATEX wf{};
        wf.wFormatTag = WAVE_FORMAT_PCM;
        wf.nChannels = 2;
        wf.nSamplesPerSec = 44100;
        wf.wBitsPerSample = 16;
        wf.nBlockAlign = 4;
        wf.nAvgBytesPerSec = 44100 * 4;
        hr = xaudio_->CreateSourceVoice(&voice_, &wf);
        if (FAILED(hr)) return error = "CreateSourceVoice failed", false;
        hr = xaudio_->CreateSourceVoice(&driver_voice_, &wf);
        if (FAILED(hr)) return error = "CreateSourceVoice failed", false;
        XAUDIO2_VOICE_DETAILS md{};
        master_->GetVoiceDetails(&md);
        master_channels_ = md.InputChannels;
        voice_->Start(0);
        driver_voice_->Start(0);
        return true;
    }

    void field(sat::Machine& m) override {
        cd_mix(m.sound);
        driver_output(m.sound);
        cd_field(m.cd);
    }

    void hold(bool on) override {
        for (IXAudio2SourceVoice* v : {voice_, driver_voice_}) {
            if (!v) continue;
            if (on) v->Stop(0);
            else v->Start(0);
        }
    }

    void set_rate(double ratio) override {
        for (IXAudio2SourceVoice* v : {voice_, driver_voice_})
            if (v) v->SetFrequencyRatio(float(ratio));
    }

    Stats stats() const override { return stats_; }

private:
    // Linear gain of a sound-chip send level (0 off, 7 full, 6 dB a step) and of a pan (bits 3-0: 3 dB a step on
    // one side, 15 = off; bit 4 clear attenuates the left side, set the right).
    static float level_gain(int level) { return level == 0 ? 0.0f : std::pow(10.0f, -float(7 - level) * 6.0f / 20.0f); }
    static void pan_gains(int pan, float& l, float& r) {
        const int a = pan & 0x0f;
        const float side = a == 0x0f ? 0.0f : std::pow(10.0f, -float(a) * 3.0f / 20.0f);
        l = (pan & 0x10) ? 1.0f : side;
        r = (pan & 0x10) ? side : 1.0f;
    }

    // The CD-DA inputs (left, right) go to the output at the driver's level and pan, then its master volume.
    void cd_mix(const snd::Driver& d) {
        const float master = std::pow(10.0f, -float(0x0f - d.master_volume()) * 3.0f / 20.0f);
        float matrix[2 * 8] = {};  // [destination * 2 + source], up to 8 destination channels
        for (int src = 0; src < 2; ++src) {
            float l = 0, r = 0;
            pan_gains(d.cd_pan(src), l, r);
            const float g = master * level_gain(d.cd_level(src));
            matrix[0 * 2 + src] = g * l;
            matrix[1 * 2 + src] = g * r;
        }
        // Front left and right only; a mono or a more-than-8-channel device keeps XAudio2's default mix.
        if (master_channels_ < 2 || master_channels_ > 8) return;
        voice_->SetOutputMatrix(master_, 2, master_channels_, matrix);
    }

    // The driver's samples rendered since the last field, as one buffer; dropped while XAudio2 is behind.
    void driver_output(snd::Driver& d) {
        auto& buf = driver_ring_[driver_next_];
        const std::size_t n = d.take(buf.data(), buf.size() / 2);
        if (n == 0) return;
        XAUDIO2_VOICE_STATE vs{};
        driver_voice_->GetState(&vs, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        stats_.driver_queued = vs.BuffersQueued;
        if (vs.BuffersQueued >= kDriverRing - 1) {
            ++stats_.driver_dropped;
            return;
        }
        if (vs.BuffersQueued == 0 && submitted_) ++stats_.driver_empty;
        XAUDIO2_BUFFER xb{};
        xb.AudioBytes = UINT32(n * 4);
        xb.pAudioData = reinterpret_cast<const BYTE*>(buf.data());
        driver_voice_->SubmitSourceBuffer(&xb);
        driver_next_ = (driver_next_ + 1) % kDriverRing;
        submitted_ = true;
        stats_.driver_queued = vs.BuffersQueued + 1;
    }

    void cd_field(const sat::Machine::CdDrive& cd) {
        const bool playing = cd.state == 3;
        if (!playing || cd.fad + kResync < cursor_ || cd.fad > cursor_ + kResync) {
            if (queued_) {
                voice_->FlushSourceBuffers();
                queued_ = false;
                if (playing) ++stats_.cd_resyncs;
            }
            cursor_ = cd.fad;
            if (!playing) {
                stats_.cd_queued = 0;
                return;
            }
        }
        while (true) {
            XAUDIO2_VOICE_STATE vs{};
            voice_->GetState(&vs, XAUDIO2_VOICE_NOSAMPLESPLAYED);
            stats_.cd_queued = vs.BuffersQueued;
            if (!(cursor_ < cd.fad + kAhead && cursor_ < cd.play_end)) break;
            if (vs.BuffersQueued >= kRing - 1) break;
            auto& buf = ring_[next_];
            if (!read_sector(cd, cursor_, buf)) buf.fill(0);
            XAUDIO2_BUFFER xb{};
            xb.AudioBytes = UINT32(buf.size());
            xb.pAudioData = buf.data();
            voice_->SubmitSourceBuffer(&xb);
            queued_ = true;
            next_ = (next_ + 1) % kRing;
            ++cursor_;
        }
    }

    // The 2352 bytes of CD-DA at disc frame address `fad`.
    bool read_sector(const sat::Machine::CdDrive& cd, std::uint32_t fad, std::array<std::uint8_t, 2352>& out) {
        const std::uint8_t n = cd.track_at(fad);
        for (const cd::Track& t : disc_.tracks()) {
            if (t.number != n || !t.is_audio()) continue;
            const std::uint32_t first = cd.toc[n].start - t.stored_pregap();  // FAD of the track's first stored frame
            if (fad < first || fad - first >= t.frames) return false;
            return disc_.read_track_raw(t, fad - first, out);
        }
        return false;
    }

    cd::ChdDisc& disc_;
    bool com_ = false;
    Microsoft::WRL::ComPtr<IXAudio2> xaudio_;
    IXAudio2MasteringVoice* master_ = nullptr;
    IXAudio2SourceVoice* voice_ = nullptr;
    std::array<std::array<std::uint8_t, 2352>, kRing> ring_{};
    std::size_t next_ = 0;
    std::uint32_t cursor_ = 0;
    bool queued_ = false;
    static constexpr std::size_t kDriverRing = 8;  // driver buffers XAudio2 may hold (a field each)
    IXAudio2SourceVoice* driver_voice_ = nullptr;
    std::array<std::array<std::int16_t, 2 * 2048>, kDriverRing> driver_ring_{};
    std::size_t driver_next_ = 0;
    bool submitted_ = false;
    UINT32 master_channels_ = 2;
    Stats stats_;
};

}  // namespace

std::unique_ptr<HostAudio> HostAudio::create(cd::ChdDisc& disc, std::string& error) {
    auto a = std::make_unique<XAudio2Audio>(disc);
    if (!a->init(error)) return nullptr;
    return a;
}

}  // namespace stratos::app
