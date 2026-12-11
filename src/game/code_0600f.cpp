// Ported functions at 0x0600F000-0x0600FFFF: the file loader (packed files, compressed streams, file lists) and the
// byte-pair decompressor; the race camera (hook slot 0x060AA9B0).
//
// Camera slot (r14 and GBR, 15 longwords): +0 the hook, +8..+16 the camera position, +20/+22/+24 the 16-bit angles
// about X, Y, Z, +26/+28/+30 angle offsets, +32..+40 an offset in the camera's axes, +44..+52 an offset from the
// car, +56 the intro's spline parameter or a countdown. Mode byte 0x060AA01A (0 follow, 2, 4 intro fly-in,
// 6 countdown), view byte 0x060AA01B (0 behind, 2 bumper).
//
// At tick 60 (D0007, game/rate.h) the camera runs every step: the heading's easing takes its per-step share, the intro
// and finish cameras turn by half their per-tick step, and the countdown after the intro counts steps (twice as many).
#include "game/fixed.h"
#include "game/functions.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// The loader's status line (see code_0600e.cpp).
constexpr std::uint32_t kLoaderStatus = 0x0603d9ac;
void loader_mark(std::uint32_t pair) {
    G<char>(kLoaderStatus + 1) = G<char>(0x0603d9db + pair);
    G<char>(kLoaderStatus + 2) = G<char>(0x0603d9db + pair + 1);
}

constexpr std::uint32_t kSector = 0x800;
constexpr std::uint32_t kSectorBuffers[2] = {0x060a6000, 0x060a6800};  // streamed reads alternate between these
constexpr std::uint32_t kBytesLeft = 0x060a8060;  // bytes left in the current sector buffer, minus one

// The byte-pair decompressor 0x0600f884 with its byte reader 0x0600f9b8 and resume entry 0x0600fa14.
// On the Saturn it is a coroutine: when a sector buffer runs out, 0x0600f9b8 saves all registers at 0x060A8020 and
// returns to 0x0600f018, which reads the next sector and resumes it through 0x0600fa14. Here the decompressor pulls
// the next sector itself (next_sector), in the same order of reads; the register save area is not written.
// Stream: a longword (input byte count), then blocks: a header byte, the pair table (runs of entries: a code
// equal to its index is a literal, otherwise a pair left/right), a 16-bit count of packed bytes, the packed bytes.
// Output is 16-bit words (each plus `add`), built from pairs of literal bytes.
struct StreamEnd {};  // the decompressor needs a sector after the last one: it stays suspended, as on the Saturn

class PairDecoder {
public:
    PairDecoder(std::uint32_t src, std::uint32_t dst, std::int32_t add, std::uint32_t pending)
        : p_(src), dst_(dst), add_(std::uint32_t(add)), pending_(pending) {}

    template <class NextSector>
    void run(NextSector&& next_sector) {
        constexpr std::uint32_t left = 0x060a7e00, right = 0x060a7f00, stack = 0x060a8000;
        std::uint32_t count = G<std::uint32_t>(p_) + 1;
        p_ += 4;
        G<std::int32_t>(kBytesLeft) = std::int32_t(kSector - 4);
        auto get = [&]() -> std::int32_t {
            const std::int32_t n = G<std::int32_t>(kBytesLeft);
            G<std::int32_t>(kBytesLeft) = n - 1;
            if (n == 0) {
                p_ = next_sector();
                G<std::int32_t>(kBytesLeft) = std::int32_t(kSector - 1);
            }
            return G<std::int8_t>(p_++);
        };
        for (;;) {
            std::uint32_t run = std::uint8_t(get());
            if (--count == 0) {
                if (dst_ & 1) {  // flush a pending high byte
                    pending_ += add_;
                    G<std::uint16_t>(dst_ - 1) = std::uint16_t(pending_);
                    dst_ += 1;
                }
                return;
            }
            for (std::uint32_t k = 0x100; k-- != 0;) G<std::uint8_t>(left + k) = std::uint8_t(k);
            std::uint32_t code = 0;
            for (;;) {
                if (std::int32_t(run) > 127) {  // skip codes that stay literals
                    code += run - 127;
                    run = 0;
                }
                if (code == 0x100) break;
                for (std::int32_t k = 0; k <= std::int32_t(run); ++k, ++code) {
                    const std::uint32_t l = std::uint8_t(get());
                    --count;
                    G<std::uint8_t>(left + code) = std::uint8_t(l);
                    if (l != code) {
                        G<std::uint8_t>(right + code) = std::uint8_t(get());
                        --count;
                    }
                }
                if (code == 0x100) break;
                run = std::uint8_t(get());
                --count;
            }
            const std::uint32_t hi = std::uint32_t(get());
            const std::uint32_t lo = std::uint8_t(get());
            std::uint32_t packed = ((hi << 8) | lo) & 0xffff;
            count -= 2;
            std::uint32_t sp = 0;
            for (;;) {
                std::uint32_t v;
                if (sp != 0) {
                    --sp;
                    v = std::uint8_t(G<std::int8_t>(stack + sp));
                } else {
                    if (packed == 0) break;
                    --packed;
                    v = std::uint8_t(get());
                    --count;
                }
                const std::uint32_t l = G<std::uint8_t>(left + v);
                if (l == v) {  // literal byte: high byte first, the word is written with the low byte
                    if ((dst_ & 1) == 0) {
                        pending_ = l << 8;
                        dst_ += 1;
                    } else {
                        pending_ = (pending_ | l) + add_;
                        G<std::uint16_t>(dst_ - 1) = std::uint16_t(pending_);
                        dst_ += 1;
                    }
                } else {  // pair: push right, then left (left comes out first)
                    G<std::uint8_t>(stack + sp) = G<std::uint8_t>(right + v);
                    G<std::uint8_t>(stack + sp + 1) = std::uint8_t(l);
                    sp += 2;
                }
            }
        }
    }

private:
    std::uint32_t p_, dst_, add_, pending_;
};
}  // namespace

// 0x0600f018: stream `sectors` sectors of the open file `h` through the two sector buffers into the byte-pair
// decompressor, output to `dst` (each word plus `add`). Reads run one sector ahead of the decompression.
undefined4 f_0600f018(int h, Ptr<undefined1> dst, short add, int sectors) {
    if (sectors <= 0) return 0;  // (the SH-2 code would resume a decompressor that was never started)
    auto read = [&](int n) {
        const std::uint32_t buf = kSectorBuffers[n & 1];
        loader_mark(18);
        G<undefined4>(kLoaderStatus + 0x20) = buf;
        G<undefined4>(kLoaderStatus + 0x24) = kSector;
        f_060377b0(h, 1, P<undefined1>(buf), int(kSector));
    };
    read(0);
    if (sectors > 1) read(1);
    loader_mark(24);
    int current = 0;
    // 0x0603D9AC is what r14 holds when 0x0600f884 starts: the word under construction before the first literal.
    PairDecoder decoder(kSectorBuffers[0], dst.addr, add, kLoaderStatus);
    try {
        decoder.run([&]() -> std::uint32_t {
            if (current + 1 >= sectors) throw StreamEnd{};
            if (current + 2 < sectors) read(current + 2);
            loader_mark(26);
            ++current;
            return kSectorBuffers[current & 1];
        });
    } catch (const StreamEnd&) {
    }
    // A stream that ends before its last sector: the SH-2 code reads the remaining sectors and resumes a finished
    // decompressor (undefined); the port stops here.
    return 0;
}

// 0x0600f154: load a compressed file: open `name`, prefetch it when longer than a sector, then stream it through
// the decompressor into `dst`. Returns the file size, the negative file id when not found, or -1.
int f_0600f154(Ptr<char> name, Ptr<undefined1> dst, short add) {
    SatStack frame;
    const Ptr<int> size = frame.alloc<int>();
    loader_mark(8);
    const int fid = f_06037274(name);
    if (fid < 0) return fid;
    loader_mark(4);
    const int h = f_060373ee(fid);
    if (h == 0) return -1;
    loader_mark(10);
    f_06037c74(h, 3);
    loader_mark(16);
    f_06037680(h, Ptr<int>(), Ptr<int>(), size, Ptr<uint>());
    const int sectors = (*size + int(kSector) - 1) / int(kSector);
    if (sectors > 1) {
        loader_mark(12);
        G<undefined4>(kLoaderStatus + 0x1c) = kSector;
        f_0603797e(h, sectors);
        loader_mark(14);
        f_06037d28(h, 1);
    }
    f_0600f018(h, dst, add, sectors);
    loader_mark(6);
    f_06037488(h);
    loader_mark(0);
    return *size;
}

// 0x0600f274: read `sectors` sectors of `h` through the sector buffers and copy them to `dst` (not longword
// aligned), `size` bytes in all.
void f_0600f274(int h, int sectors, Ptr<undefined1> dst, int size) {
    std::uint32_t out = dst.addr;
    int i = 0;
    for (; i < sectors; ++i) {
        const std::uint32_t buf = kSectorBuffers[i & 1];
        loader_mark(18);
        G<undefined4>(kLoaderStatus + 0x20) = buf;
        G<undefined4>(kLoaderStatus + 0x24) = kSector;
        f_060377b0(h, 1, P<undefined1>(buf), int(kSector));
        if (i > 0) {
            f_06035ba8(P<undefined1>(out), P<undefined1>(kSectorBuffers[(i + 1) & 1]), kSector);
            out += kSector;
        }
    }
    int last = size % int(kSector);
    if (last == 0) last = int(kSector);
    f_06035ba8(P<undefined1>(out), P<undefined1>(kSectorBuffers[(i - 1) & 1]), uint(last));
}

// 0x0600f354: load a packed file: a first sector of entries (destination, size, type, add; up to 0x80, ended by a
// zero destination) at 0x060A7000, then each part: type 0 / 1 read straight to the destination (through the sector
// buffers when it is not longword aligned), type 2 decompressed. Returns the file size, the negative file id when
// not found, or -1.
int f_0600f354(Ptr<char> param_1) {
    SatStack frame;  // the SH-2 frame: name, saved read mode, entry count, file size
    const Ptr<undefined4> locals = frame.alloc<undefined4>(4);
    locals[0] = param_1.addr;
    f_06035c04(P<char>(kLoaderStatus + 4), param_1, 0xc);
    loader_mark(8);
    const int fid = f_06037274(param_1);
    if (fid < 0) return fid;
    loader_mark(4);
    const int h = f_060373ee(fid);
    if (h == 0) return -1;
    loader_mark(10);
    f_06037c74(h, 3);
    loader_mark(16);
    const Ptr<int> size = Ptr<int>(locals + 3);
    f_06037680(h, Ptr<int>(), Ptr<int>(), size, Ptr<uint>());
    const int sectors = (*size + int(kSector) - 1) / int(kSector);
    loader_mark(12);
    G<undefined4>(kLoaderStatus + 0x1c) = kSector;
    f_0603797e(h, sectors);
    loader_mark(18);
    G<undefined4>(kLoaderStatus + 0x20) = locals.addr;  // (the SH-2 code stores its stack pointer here)
    G<undefined4>(kLoaderStatus + 0x24) = kSector;
    constexpr std::uint32_t kHeader = 0x060a7000;
    f_060377b0(h, 1, P<undefined1>(kHeader), int(kSector));
    std::uint32_t e = kHeader;
    for (int n = 0; n < 0x80 && G<std::uint32_t>(e) != 0; ++n, e += 16) {
        const std::uint32_t dest = G<std::uint32_t>(e), bytes = G<std::uint32_t>(e + 4);
        const int part_sectors = int((bytes + kSector - 1) >> 11);
        const std::uint16_t type = G<std::uint16_t>(e + 8);
        if (type == 0 || type == 1) {
            loader_mark(type == 0 ? 18 : 28);
            G<undefined4>(kLoaderStatus + 0x20) = dest;
            G<undefined4>(kLoaderStatus + 0x24) = bytes;
            if ((dest & 3) == 0) {
                const int mode = f_06037c74(h, 3);
                f_060377b0(h, part_sectors, P<undefined1>(dest), int(bytes));
                f_06037c74(h, mode);
            } else {
                f_0600f274(h, part_sectors, P<undefined1>(dest), int(bytes));
            }
        } else if (type == 2) {
            f_0600f018(h, P<undefined1>(dest), G<short>(e + 10), part_sectors);
        }
    }
    loader_mark(6);
    f_06037488(h);
    loader_mark(0);
    return *size;
}

// 0x0600f550: load a list of files (entries of 0x18 bytes, index in 0x0603DA08, ended by type -1). Type 0: a file
// (name at +10, destination +4, mode +2; mode 4: compressed, add at +8); type 1: change to the directory named at
// +4; type 2: a packed file named at +2. Returns 0, or minus the index of the entry that failed.
int f_0600f550(int param_1) {
    const std::uint32_t list = std::uint32_t(param_1);
    for (G<int>(0x0603da08) = 0;; G<int>(0x0603da08) = G<int>(0x0603da08) + 1) {
        const std::uint32_t e = list + std::uint32_t(G<int>(0x0603da08)) * 0x18;
        const short type = G<short>(e);
        if (type == -1) return 0;
        G<char>(kLoaderStatus + 0x10) = G<char>(0x0603d9d9 + std::uint32_t(std::int32_t(type)));
        if (type == 0) {
            const short mode = G<short>(e + 2);
            G<char>(kLoaderStatus + 0x11) = G<char>(0x0603d9d4 + std::uint32_t(std::int32_t(mode)));
            G<undefined4>(kLoaderStatus + 0x18) = G<undefined4>(e + 4);
            f_06035c04(P<char>(kLoaderStatus + 4), P<char>(e + 10), 0xc);
            if (G<short>(e + 2) == 4) {
                f_0600f154(P<char>(e + 10), G<Ptr<undefined1>>(e + 4), G<short>(e + 8));
            } else if (f_0600ef00(P<char>(e + 10), G<Ptr<undefined1>>(e + 4), G<short>(e + 2)) < 0) {
                return -G<int>(0x0603da08);
            }
        } else if (type == 1) {
            loader_mark(8);
            const int fid = f_06037274(P<char>(e + 4));
            loader_mark(20);
            f_0603717c(fid, P<int>(0x0603d9fc));
            loader_mark(22);
            f_06037218(P<int>(0x0603d9fc));
        } else if (type == 2) {
            f_06035c04(P<char>(kLoaderStatus + 4), P<char>(e + 2), 0xc);
            if (f_0600f354(P<char>(e + 2)) < 0) return -G<int>(0x0603da08);
        }
    }
}

// CD audio through the CD library. A position (CdcPos, 8 bytes) is a type longword (2: track and index, 3: no
// change) and the track (+4) and index (+5) bytes; a play request (CdcPly) is the start and end positions and the
// play mode byte (+16: repeat count, 0xFF keeps it).
namespace {
void cd_track_position(Ptr<undefined1> pos, std::uint8_t track) {
    G<undefined4>(pos.addr) = 2;
    G<std::uint8_t>(pos.addr + 4) = track;
    G<std::uint8_t>(pos.addr + 5) = 1;
}
}  // namespace

// 0x0600f756: play CD track `track` (translated by 0x06037e9e for the start; the end is the raw number) to its end,
// with play mode `mode`.
void f_0600f756(int track, int mode) {
    SatStack frame;
    const Ptr<undefined1> request = frame.alloc<undefined1>(20);
    cd_track_position(request, std::uint8_t(f_06037e9e(int(std::uint8_t(track)))));
    cd_track_position(request + 8, std::uint8_t(track));
    G<std::uint8_t>(request.addr + 16) = std::uint8_t(mode);
    f_06038dd8(int(request.addr));
}

// 0x0600f7be: stop the CD audio: seek with position type 3 (pause where it is).
void f_0600f7be() {
    SatStack frame;
    const Ptr<undefined1> position = frame.alloc<undefined1>(8);
    G<undefined4>(position.addr) = 3;
    f_06038e96(position.addr);
}

// 0x0600f7e4: resume the CD audio: play with no change to start, end or play mode.
void f_0600f7e4() {
    SatStack frame;
    const Ptr<undefined1> request = frame.alloc<undefined1>(20);
    G<undefined4>(request.addr) = 3;
    G<undefined4>(request.addr + 8) = 3;
    G<std::uint8_t>(request.addr + 16) = 0xff;
    f_06038dd8(int(request.addr));
}

// 0x0600f804: seek the CD to the start of track `track` and pause there.
void f_0600f804(int track) {
    SatStack frame;
    const Ptr<undefined1> position = frame.alloc<undefined1>(8);
    cd_track_position(position, std::uint8_t(track));
    f_06038e96(position.addr);
}

// 0x0600f866: the CD drive's current status code (first byte of the CDC status, 0x06038a20).
int f_0600f866() {
    SatStack frame;
    const Ptr<undefined1> status = frame.alloc<undefined1>(12);
    f_06038a20(status.addr);
    return G<char>(status.addr);
}

namespace {
constexpr std::uint32_t kPlayerCar = 0x060b0000;
constexpr std::uint32_t kMasterMatrix = 0x060d1000, kSlaveMatrix = 0x060d1800;
constexpr std::uint32_t kCameraMode = 0x060aa01a, kCameraView = 0x060aa01b;
constexpr std::uint32_t kIntroPoints = 0x002994c0;  // the intro's spline control points (work RAM-L, 0x0600ff10)
constexpr std::int32_t kRadiansToAngle = 0x28be60db;  // 2^32 / (2 pi), slightly low: the high half gives the angle

// Install `hook` in the slot, keeping the slot's bit 0 (run on the slave).
void set_hook(std::uint32_t slot, std::uint32_t hook) { G<uint>(slot) = (G<uint>(slot) & 1) | hook; }

// The 16-bit angle of `radians` (the high half of the product), as the word the slot keeps.
std::int32_t to_angle(std::int32_t radians) { return sh2::mul_high(radians, kRadiansToAngle); }

// The car's angles, negated, into the slot's angle words +20 / +22 / +24 (X, Y, Z).
void car_angles(std::uint32_t slot, std::uint32_t car) {
    G<short>(slot + 20) = short(-to_angle(G<int>(car + 12)));
    G<short>(slot + 22) = short(-to_angle(G<int>(car + 16)));
    G<short>(slot + 24) = short(-to_angle(G<int>(car + 20)));
}

void copy3(std::uint32_t dst, std::uint32_t src) {
    for (std::uint32_t i = 0; i < 12; i += 4) G<int>(dst + i) = G<int>(src + i);
}
}  // namespace

// 0x0600fa5c: the camera hook's first run (slot r14): install 0x0600faf0 (two players, 0x060AA810 == 2:
// 0x0601f4ae and 0x0601d0dc(0x01010101)), the intro's spline points from the player's car (0x0600ff10), and the
// offset +32..+40 from 0x0600FAE4.
void f_0600fa5c(undefined4 unused, uint slot) {
    if (G<char>(0x060aa810) == 2) {
        set_hook(slot, 0x0601f4ae);
        f_0601d0dc(0x01010101);
    } else {
        set_hook(slot, 0x0600faf0);
    }
    f_0600ff10(kPlayerCar, kIntroPoints);
    copy3(slot + 32, 0x0600fae4);
}

// 0x0600faa8: a two-player camera hook's first run (slot r14, car r13 riding in r6): install 0x0600fbc8 for slot
// 0x060AA9B0, else 0x0600fbf8; the intro's spline points from the car (0x0600ff10: 0x002994C0, else 0x002994F0) and
// the offset +32..+40 from 0x0600FAE4.
void f_0600faa8(uint, uint slot, uint car) {
    const bool first = slot == 0x060aa9b0;
    set_hook(slot, first ? 0x0600fbc8u : 0x0600fbf8u);
    f_0600ff10(car, first ? kIntroPoints : 0x002994f0u);
    copy3(slot + 32, 0x0600fae4);
}

// 0x0600faf0: the camera hook (slot r14) each frame: the player's smoothed heading (0x0600ffe0), the master's view
// matrix 0x060D1000 from the identity (mirrored when 0x060AA82E is set) by the camera mode (16-bit offsets at
// 0x0600FB24), then copied to the slave's 0x060D1800.
void f_0600faf0(undefined4 unused, uint slot) {
    const Ptr<int> m = P<int>(kMasterMatrix);
    f_0600ffe0(kPlayerCar);
    f_06017d24(m);
    if (G<char>(0x060aa82e) != 0) f_06017f34(m);
    const std::int32_t mode = G<std::int8_t>(kCameraMode);
    const std::uint32_t target = 0x0600fb1a + std::uint32_t(std::int32_t(G<short>(0x0600fb24 + std::uint32_t(mode))));
    switch (target) {
    case 0x0600fb98: f_0600fb98(m, slot, kPlayerCar, kCameraView); break;
    case 0x0600fb2c: f_0600fb2c(m, slot, kPlayerCar); break;
    case 0x0600fb38: f_0600fb38(m, slot, kPlayerCar); break;
    case 0x0600fb70: f_0600fb70(m, slot, kPlayerCar); break;
    default: unported(target);
    }
    f_06017d88(m, P<int>(kSlaveMatrix));
}

// 0x0600fb2c: camera mode 2, the finish: the camera circling the car (0x0600fe84), then the matrix (0x06010148).
void f_0600fb2c(Ptr<int> m, uint slot, uint car) {
    f_0600fe84(slot, car);
    f_06010148(m, slot);
}

// 0x0600fb38: camera mode 4, the intro fly-in along the spline (points r9 = 0x002994C0): at parameter 0xE646 the
// sound 0x0600585c(3); from 0x10000 on, mode 6 with a countdown of 3. Then the matrix (0x0601016c).
void f_0600fb38(Ptr<int> m, uint slot, uint car) {
    const int t = f_0600ff88(slot, car, kIntroPoints);
    if (t == 0xe646) {
        f_0600585c(3);
    } else if (t >= 0x10000) {
        G<int>(slot + 56) = rate::halves() ? 6 : 3;  // 3 ticks (D0007)
        G<char>(kCameraMode) = 6;
    }
    f_0601016c(m, slot);
}

// 0x0600fb70: camera mode 6, the countdown (+56) after the intro: at 0, 0x0600585c(0) and mode 0 (the view then
// chosen by the mode byte, now 0); then the view (0x0600fb98).
void f_0600fb70(Ptr<int> m, uint slot, uint car) {
    const int n = G<int>(slot + 56) - 1;
    G<int>(slot + 56) = n;
    std::uint32_t view = kCameraView;
    if (n == 0) {
        f_0600585c(0);
        G<char>(kCameraMode) = 0;
        view = kCameraMode;  // (r1 now points at the mode byte)
    }
    f_0600fb98(m, slot, car, view);
}

// 0x0600fb98: camera mode 0, by the view byte at `view` (r1; 16-bit offsets at 0x0600FBA4): behind the car
// (0x0600fd68) or the bumper (0x0600fdac); then the camera position (0x06010070) and the matrix (0x060100d8).
void f_0600fb98(Ptr<int> m, uint slot, uint car, uint view) {
    const std::int32_t v = G<std::int8_t>(view);
    const std::uint32_t target = 0x0600fba2 + std::uint32_t(std::int32_t(G<short>(0x0600fba4 + std::uint32_t(v))));
    switch (target) {
    case 0x0600fba8: f_0600fd68(slot, car); break;
    case 0x0600fbb8: f_0600fdac(slot, car); break;
    default: unported(target);
    }
    f_06010070(m, slot, car);
    f_060100d8(m, slot, car);
}

// 0x0600fbc8: player 1's two-player camera each frame (matrix `m` r4 = 0x060D1000, slot r14, car r13 riding in r6):
// the car's smoothed heading, the matrix from the identity (mirrored with 0x060AA82E), then by the mode byte
// 0x060AA01A (16-bit offsets at 0x0600FBF0) the camera modes of the one-player hook.
void f_0600fbc8(uint m, uint slot, uint car) {
    f_0600ffe0(car);
    f_06017d24(P<int>(m));
    if (G<char>(0x060aa82e) != 0) f_06017f34(P<int>(m));
    const std::int32_t mode = G<std::int8_t>(kCameraMode);
    const std::uint32_t target = 0x0600fbee + std::uint32_t(std::int32_t(G<short>(0x0600fbf0 + std::uint32_t(mode))));
    switch (target) {
    case 0x0600fb98: f_0600fb98(P<int>(m), slot, car, kCameraView); break;
    case 0x0600fb2c: f_0600fb2c(P<int>(m), slot, car); break;
    case 0x0600fb38: f_0600fb38(P<int>(m), slot, car); break;
    case 0x0600fb70: f_0600fb70(P<int>(m), slot, car); break;
    default: unported(target);
    }
}

// 0x0600fbf8: player 2's camera (matrix 0x060D1800): as 0x0600fbc8 with the mode byte 0x060AA01E and view byte
// 0x060AA01F (offsets at 0x0600FC20); its intro and countdown are 0x0600fc28 / 0x0600fc4c.
void f_0600fbf8(uint m, uint slot, uint car) {
    f_0600ffe0(car);
    f_06017d24(P<int>(m));
    if (G<char>(0x060aa82e) != 0) f_06017f34(P<int>(m));
    const std::int32_t mode = G<std::int8_t>(0x060aa01e);
    const std::uint32_t target = 0x0600fc1e + std::uint32_t(std::int32_t(G<short>(0x0600fc20 + std::uint32_t(mode))));
    switch (target) {
    case 0x0600fb98: f_0600fb98(P<int>(m), slot, car, 0x060aa01f); break;
    case 0x0600fb2c: f_0600fb2c(P<int>(m), slot, car); break;
    case 0x0600fc28: f_0600fc28(P<int>(m), slot, car); break;
    case 0x0600fc4c: f_0600fc4c(P<int>(m), slot, car); break;
    default: unported(target);
    }
}

// 0x0600fc28: player 2's intro (points 0x002994F0): as 0x0600fb38 without the sound; from 0x10000 on (and not at
// 0xE646) mode byte 0x060AA01E = 6 with a countdown of 3. Then the matrix (0x0601016c).
void f_0600fc28(Ptr<int> m, uint slot, uint car) {
    const int t = f_0600ff88(slot, car, 0x002994f0);
    if (t != 0xe646 && t >= 0x10000) {
        G<int>(slot + 56) = rate::halves() ? 6 : 3;  // 3 ticks (D0007)
        G<char>(0x060aa01e) = 6;
    }
    f_0601016c(m, slot);
}

// 0x0600fc4c: player 2's countdown (+56): at 0 the mode byte 0x060AA01E = 0 (no sound) and the view by it; then the
// view (0x0600fb98, view byte 0x060AA01F).
void f_0600fc4c(Ptr<int> m, uint slot, uint car) {
    const int n = G<int>(slot + 56) - 1;
    G<int>(slot + 56) = n;
    std::uint32_t view = 0x060aa01f;
    if (n == 0) {
        G<char>(0x060aa01e) = 0;
        view = 0x060aa01e;
    }
    f_0600fb98(m, slot, car, view);
}

// 0x0600fc5c: the staff roll's chase view (from 0x0601f4c8 for a sector whose camera point is of kind 0; slot r14):
// the player car's smoothed heading, the master's view matrix 0x060D1000 from the identity (mirrored when 0x060AA82E
// is set), the bumper view (0x0600fdac), the camera position (0x06010070), the camera object's sector and ground
// (0x0600fd34), the matrix (0x060100d8), then copied to the slave's 0x060D1800.
void f_0600fc5c(uint slot) {
    const Ptr<int> m = P<int>(kMasterMatrix);
    f_0600ffe0(kPlayerCar);
    f_06017d24(m);
    if (G<char>(0x060aa82e) != 0) f_06017f34(m);
    f_0600fdac(slot, kPlayerCar);
    f_06010070(m, slot, kPlayerCar);
    f_0600fd34(slot);
    f_060100d8(m, slot, kPlayerCar);
    f_06017d88(m, P<int>(kSlaveMatrix));
}

// 0x0600fc94: with 0x060AA810 == 2 (a replay drive: the staff roll), the camera by the state byte 0x060AA01A
// (16-bit offsets at 0x0600FCC0 from 0x0600FCAA): 0 the view toggled by the presses (0x0600fce0), 1 the chase view
// (0x0600fccc), else nothing; then the draw hook in slot 0x060AA9F0 by the view 0x060AFE7C (0: 0x06006BD4, else
// 0x06006BC4). Nothing otherwise.
void f_0600fc94() {
    if (G<char>(0x060aa810) != 2) return;
    const std::int32_t state = G<std::int8_t>(0x060aa01a);
    const std::uint32_t target = 0x0600fcaa + std::uint32_t(std::int32_t(G<short>(0x0600fcc0 + std::uint32_t(state))));
    switch (target) {
    case 0x0600fce0: f_0600fce0(); break;
    case 0x0600fccc: f_0600fccc(); break;
    case 0x0600fcc8: break;  // rts
    default: unported(target);
    }
    G<uint>(0x060aa9f0) = G<byte>(0x060afe7c) == 0 ? 0x06006bd4u : 0x06006bc4u;
}

// 0x0600fccc: the chase view: camera hook 0x0600FAF0 in slot 0x060AA9B0, focal value 0xE0 (0x0601f6d0), the sprite
// pools' wheels 0x101 (0x0601d0dc).
void f_0600fccc() {
    G<uint>(0x060aa9b0) = 0x0600faf0u;
    f_0601f6d0();
    f_0601d0dc(0x101);
}

// 0x0600fce0: on a press of buttons 0x700 (0x060AA00A) the view 0x060AFE7C toggles: 1 the chase view (0x0600fccc's
// set-up), 0 the staff roll camera 0x0601F4AE with all wheels' sprites (0x01010101). Else, in the chase view, a
// press of 0x70 toggles bit 1 of 0x060AA01B.
void f_0600fce0() {
    constexpr std::uint32_t kView = 0x060afe7c;
    const std::uint32_t pressed = G<ushort>(0x060aa00a);
    if (pressed & 0x700) {
        const byte view = byte((G<byte>(kView) + 1) & 1);
        G<byte>(kView) = view;
        if (view != 0) {
            f_0600fccc();
        } else {
            G<uint>(0x060aa9b0) = 0x0601f4aeu;
            f_0601d0dc(0x01010101);
        }
        return;
    }
    if (G<byte>(kView) != 0 && (pressed & 0x70) != 0) G<byte>(0x060aa01b) = byte((G<byte>(0x060aa01b) + 2) & 2);
}

// 0x0600fd34: put the camera object 0x060B2600 at the camera's X and Z (slot `slot` +8, +16; r14) and find its
// sector and ground (0x06007eac, 0x06007d68, 0x060081b8, GBR the object).
void f_0600fd34(uint slot) {
    constexpr std::uint32_t kObject = 0x060b2600;
    G<int>(kObject + 24) = G<int>(slot + 8).get();
    G<int>(kObject + 32) = G<int>(slot + 16).get();
    f_06007eac(kObject);
    f_06007d68(kObject);
    f_060081b8(kObject);
}

// 0x0600fd68: the view behind the car: the car's angles (negated), the offset from the car from 0x0600FDA0, no
// offset in the camera's axes.
void f_0600fd68(uint slot, uint car) {
    car_angles(slot, car);
    copy3(slot + 44, 0x0600fda0);
    for (std::uint32_t i = 32; i <= 40; i += 4) G<int>(slot + i) = 0;
}

// 0x0600fdac: the bumper view: pitch from the car's X angle (0x11DF minus half of it), yaw from the smoothed
// heading (+0xAC), no roll; no offset from the car; the offset in the camera's axes from 0x0600FDE4.
void f_0600fdac(uint slot, uint car) {
    G<short>(slot + 20) = short(to_angle(0x11df - (G<int>(car + 12) >> 1)));
    G<short>(slot + 24) = 0;
    G<short>(slot + 22) = short(to_angle(G<int>(car + 0xac)));
    for (std::uint32_t i = 44; i <= 52; i += 4) G<int>(slot + i) = 0;
    copy3(slot + 32, 0x0600fde4);
}

// 0x0600fe84: the finish camera (slot r14 / GBR, car r13): the angle word +56 turns on by 0xD0 each frame; yaw +22 =
// it + 0x7FFF, pitch +20 from the sine of twice it (0x0601b76c: 0x2836 plus a 0x199A share, to an angle with
// 0x28BE60DB); the car's matrix +0x130 from the identity rotated Y then X by minus those and moved by the vector at
// 0x0600FF04 gives the position +8..+16 relative to the car (0xB333 lower when the byte +92 is set). (r4 kept.)
void f_0600fe84(uint slot, uint car) {
    const Ptr<int> m = P<int>(car + 0x130);
    f_06017d24(m);
    const std::int32_t turn = G<short>(slot + 56);
    const std::int32_t yaw = turn + 0x7fff;
    G<short>(slot + 22) = short(yaw);
    f_06017fc2(m, -yaw);
    const std::int32_t sine = f_0601b76c(std::uint32_t(turn << 1));
    const std::int32_t pitch = sh2::mul_high(sh2::mid(std::int64_t(sine) * 0x199a) + 0x2836, 0x28be60db);
    G<short>(slot + 20) = short(pitch);
    f_06017f76(m, -pitch);
    f_06017dd0(m, P<int>(0x0600ff04));
    G<int>(slot + 8) = m[3] - G<int>(car + 24);
    std::int32_t y = m[7] - G<int>(car + 28);
    if (G<char>(slot + 92) != 0) y -= 0xb333;
    G<int>(slot + 12) = y;
    G<int>(slot + 16) = m[11] - G<int>(car + 32);
    G<short>(slot + 56) = short(G<short>(slot + 56) + rate::half(0xd0));  // 0x68 a step at tick 60 (D0007)
}

// 0x0600ff10: the intro's four spline points (`points` r11: X at +0, Y at +16, Z at +32, a longword each) from the
// four offsets at 0x0600FF58 in the car's axes (matrix at car + 0x130: rotations Y, X, Z of the car's angles).
void f_0600ff10(uint car, uint points) {
    const Ptr<int> m = P<int>(car + 0x130);
    std::uint32_t offset = 0x0600ff58;
    for (int i = 0; i < 4; ++i, offset += 12, points += 4) {
        f_06017d24(m);
        f_06017fbc(m, G<int>(car + 16));
        f_06017f70(m, G<int>(car + 12));
        f_0601800c(m, G<int>(car + 20));
        f_06017dd0(m, P<int>(offset));
        G<int>(points) = m[3];
        G<int>(points + 16) = m[7];
        G<int>(points + 32) = m[11];
    }
}

// 0x0600ff88: one step of the intro: the point at parameter +56 on the spline `points` (r9) into +8..+16 (0x06007ddc),
// negated with the car's position added in; the car's angles (negated); the parameter advanced by 0x312
// (returned in r0; r1 = 0xE646).
int f_0600ff88(uint slot, uint car, uint points) {
    f_06007ddc(G<int>(slot + 56), P<int>(points), P<int>(slot + 8));
    for (std::uint32_t i = 0; i < 12; i += 4) G<int>(slot + 8 + i) = -(G<int>(slot + 8 + i) + G<int>(car + 24 + i));
    car_angles(slot, car);
    const int t = G<int>(slot + 56) + rate::half(0x312);  // 0x189 a step at tick 60: 0xE646 is still hit (D0007)
    G<int>(slot + 56) = t;
    return t;
}

// 0x0600ffe0: the car's smoothed heading +0xAC: moved a twentieth of the way (high half of the product with
// 0x0CCCCCCD) towards minus the Y angle +16, the difference and the result wrapped to [-pi, pi] (0x06010004).
void f_0600ffe0(uint car) {
    int h = G<int>(car + 0xac);
    const int diff = f_06010004(G<int>(car + 16) + h);
    // At tick 60 (D0007) the per-step share 1 - sqrt(1 - 1/20).
    h -= rate::halves() ? rate::mul_q32(diff, rate::ease_q32(0x0ccd)) : sh2::mul_high(diff, 0x0ccccccd);
    G<int>(car + 0xac) = f_06010004(h);
}

}  // namespace stratos::game
