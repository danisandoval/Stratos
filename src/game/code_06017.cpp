// Ported functions at 0x06017000-0x06017FFF: the per-frame sound stream (PCM copied into sound RAM in two halves),
// sound start/stop, and the SMPC commands.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// The stream state at 0x060AAA44 (r8 in its frame handlers): +0 request (low byte: stream number; high byte: stop),
// +2 offset into the segment list, +3 half being filled, +4 frame handler, +8 source, +12 longwords left in the
// segment, +16 destination in sound RAM, +20 segment list (pointers to {source, longwords}, ended by 0).
constexpr std::uint32_t kStream = 0x060aaa44;
constexpr std::uint32_t kMailboxFlag = 0x25a004e0;
constexpr std::uint32_t kMailbox = 0x25a00700;  // the driver's command mailbox (16-byte entries)
constexpr std::uint32_t kPlayingHalf = 0x25a007a0;  // the half the sound driver is playing
constexpr std::uint32_t kHalfEnd[2] = {0x25a7e000, 0x25a7f000};

void set_handler(std::uint32_t address) { G<std::uint32_t>(kStream + 4) = address; }

bool driver_busy() { return (G<std::int8_t>(kMailboxFlag) & 0x80) != 0; }

// Copy `n` longwords from the stream source to `dst`; returns the destination after them.
std::uint32_t copy_longs(std::uint32_t& src, std::uint32_t dst, std::uint32_t n) {
    for (; n != 0; --n, src += 4, dst += 4) G<std::uint32_t>(dst) = G<std::uint32_t>(src);
    return dst;
}

std::uint32_t zero_longs(std::uint32_t dst, std::uint32_t n) {
    for (; n != 0; --n, dst += 4) G<std::uint32_t>(dst) = 0;
    return dst;
}

// Copy `chunk` longwords of the stream to `dst`, moving to the next segment when one ends; at the end of the list,
// zero the rest and switch to `end_handler`. Stores the new destination.
void feed(std::uint32_t chunk, std::uint32_t dst, std::uint32_t end_handler) {
    std::uint32_t src = G<std::uint32_t>(kStream + 8);
    const std::int32_t left = G<std::int32_t>(kStream + 12);
    if (left > std::int32_t(chunk)) {
        G<std::int32_t>(kStream + 12) = left - std::int32_t(chunk);
        dst = copy_longs(src, dst, chunk);
        G<std::uint32_t>(kStream + 8) = src;
    } else {
        dst = copy_longs(src, dst, std::uint32_t(left));
        const std::uint32_t rest = chunk - std::uint32_t(left);
        const std::int32_t offset = std::int32_t(G<std::int8_t>(kStream + 2)) + 4;
        G<std::int8_t>(kStream + 2) = std::int8_t(offset);
        const std::uint32_t segment = G<std::uint32_t>(G<std::uint32_t>(kStream + 20) + std::uint32_t(offset));
        if (segment != 0) {
            src = G<std::uint32_t>(segment);
            G<std::int32_t>(kStream + 12) = G<std::int32_t>(segment + 4) - std::int32_t(rest);
            dst = copy_longs(src, dst, rest);
            G<std::uint32_t>(kStream + 8) = src;
        } else {
            set_handler(end_handler);
            dst = zero_longs(dst, rest);
        }
    }
    G<std::uint32_t>(kStream + 16) = dst;
}

// When the destination reached the end of the half being filled: if the driver now plays that half, switch halves
// and return the start of the other one (*dst); returns false while the driver still plays the other half.
bool next_half(std::uint32_t& dst) {
    const std::int8_t half = G<std::int8_t>(kStream + 3);
    const std::uint32_t end = kHalfEnd[half != 0];
    if (dst != end) return true;
    dst = half != 0 ? 0x25a7d000 : end;
    if (G<std::int8_t>(kPlayingHalf) != half) return false;
    G<std::int8_t>(kStream + 3) = std::int8_t(half ^ 1);
    return true;
}

// Send the stream start (12 bytes at 0x060172DC) to the sound driver, then continue with `handler`.
void start_stream(std::uint32_t handler) {
    if (driver_busy()) return;
    G<undefined1>(kStream) = 1;
    set_handler(handler);
    for (std::uint32_t i = 0; i < 12; i += 4) G<std::uint32_t>(0x25a00700 + i) = G<std::uint32_t>(0x060172dc + i);
    G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
}

// 0x060172ec: send the stream stop (0x06017310) when the driver is free, then idle.
void stop_stream() {
    if (driver_busy()) return;
    G<undefined1>(kStream) = 0;
    set_handler(0x060170cc);
    G<std::uint32_t>(0x25a00700) = G<std::uint32_t>(0x06017310);
    G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
}

// 0x0601726c: wait for the driver to reach the last half, then stop.
void wait_last_half() {
    if (G<std::int8_t>(kPlayingHalf) == G<std::int8_t>(kStream + 3)) f_060172e8();
}

// 0x06017238: after the stream: silence the half being filled; when it is full, wait for the end (0x0601726c).
void drain_stream() {
    const std::int8_t half = G<std::int8_t>(kStream + 3);
    if (G<std::int8_t>(kPlayingHalf) == half) {
        f_060172e8();
        return;
    }
    const std::uint32_t dst = G<std::uint32_t>(kStream + 16);
    if (dst != kHalfEnd[half != 0]) {
        G<std::uint32_t>(kStream + 16) = zero_longs(dst, 64);
        return;
    }
    set_handler(0x0601726c);
    wait_last_half();
}
}  // namespace

// 0x0601704c: queue the word `value` (r4) for the driver at 0x060AAA36 (count word 0x060AAA34, at most 4).
void f_0601704c(undefined2 value) {
    const std::int32_t n = G<short>(0x060aaa34);
    if (n == 4) return;
    G<undefined2>(0x060aaa34) = undefined2(n + 1);
    G<undefined2>(0x060aaa34 + std::uint32_t(n + 1) * 2) = value;
}

// 0x06017080: stop the stream: no request, frame handler 0x060170CC (nothing).
void f_06017080() {
    G<undefined4>(kStream) = 0;
    set_handler(0x060170cc);
}

// 0x0601708c: take a stream request: a stop (high byte) goes to 0x060172e8; stream n (low byte) starts at the
// segment list n of the table at 0x00299BE8, filling sound RAM from 0x25A7D000.
uint f_0601708c() {
    const std::uint32_t request = std::uint32_t(std::int32_t(G<short>(kStream)));
    const std::uint32_t stream = request & 0xff;
    if (stream == 0) return request;
    if ((request >> 8) != 0) return f_060172e8();
    const std::uint32_t list = G<std::uint32_t>(0x00299be8 + stream * 4);
    G<std::uint32_t>(kStream + 20) = list;
    const std::uint32_t segment = G<std::uint32_t>(list);
    G<std::uint32_t>(kStream + 8) = G<std::uint32_t>(segment);
    G<std::uint32_t>(kStream + 12) = G<std::uint32_t>(segment + 4);
    set_handler(0x060170d0);
    G<std::uint32_t>(kStream + 16) = 0x25a7d000;
    G<undefined4>(kStream) = 0;
    return 0;
}

// 0x060170c4: run the stream's frame handler (called by the vblank-out interrupt). Handlers that are not functions
// of their own in the image run here; the others go through the registry.
void f_060170c4() {
    switch (const std::uint32_t handler = G<std::uint32_t>(kStream + 4)) {
    case 0x060170cc: break;
    case 0x06017238: drain_stream(); break;
    case 0x0601726c: wait_last_half(); break;
    case 0x060172ac: start_stream(0x06017164); break;
    case 0x060172ec: stop_stream(); break;
    default: call(handler); break;
    }
}

// 0x060170d0: first fill: 0x400 longwords (the first half and a quarter) from the stream, then start it (0x060172ac).
undefined4 f_060170d0() {
    set_handler(0x060172ac);
    feed(0x400, G<std::uint32_t>(kStream + 16), 0x0601727c);
    G<undefined1>(kStream + 3) = 1;
    return 1;
}

// 0x06017164: per frame while streaming: 64 longwords more into the half being filled (switching halves when the
// driver has moved on); at the end of the list continue with 0x060171f4.
int f_06017164() {
    std::uint32_t dst = G<std::uint32_t>(kStream + 16);
    if (!next_half(dst)) return 0;
    feed(64, dst, 0x060171f4);
    return 0;
}

// 0x060171f4: per frame after the last segment: silence; at the end of a half wait for the driver, then drain.
uint f_060171f4() {
    std::uint32_t dst = G<std::uint32_t>(kStream + 16);
    const std::int8_t half = G<std::int8_t>(kStream + 3);
    if (dst == kHalfEnd[half != 0]) {
        if (!next_half(dst)) return 0;
        set_handler(0x06017238);
    } else {
        dst = zero_longs(dst, 64);
    }
    G<std::uint32_t>(kStream + 16) = dst;
    return 0;
}

// 0x0601727c: a stream shorter than its first fill: start it and go straight to draining (0x06017238).
uint f_0601727c() {
    start_stream(0x06017238);
    return 0;
}

// 0x060172e8: stop the stream when the driver is free (retried each frame through 0x060172ec).
uint f_060172e8() {
    set_handler(0x060172ec);
    stop_stream();
    return 0;
}

// 0x0601734c: start the sound fade (0x06017374) from step 6, `frames` (r4) frames a step.
void f_0601734c(short frames) {
    constexpr std::uint32_t kFade = 0x060aaad8;
    G<byte>(kFade) = byte(1);
    G<byte>(kFade + 1) = byte(6);
    G<short>(kFade + 2) = frames;
    G<short>(kFade + 4) = 1;
}

// 0x06017360: start the sound fade (0x06017374) from step 7, `frames` (r4) frames a step.
void f_06017360(short frames) {
    constexpr std::uint32_t kFade = 0x060aaad8;
    G<byte>(kFade) = byte(1);
    G<byte>(kFade + 1) = byte(7);
    G<short>(kFade + 2) = frames;
    G<short>(kFade + 4) = 1;
}

// 0x06017374: the sound fade (0x060AAAD8: +0 on, +1 step, +2 frames per step, +4 frames left): each time the
// frames run out, the next step's volume from the bytes at 0x060173A4 (step counting down) to 0x06016fa4; volume 0
// ends the fade.
void f_06017374() {
    constexpr std::uint32_t kFade = 0x060aaad8;
    if (G<byte>(kFade) == 0) return;
    const short left = short(G<short>(kFade + 4) - 1);
    G<short>(kFade + 4) = left;
    if (left != 0) return;
    const std::int8_t step = std::int8_t(G<std::int8_t>(kFade + 1) - 1);
    G<std::int8_t>(kFade + 1) = step;
    const std::int8_t volume = G<std::int8_t>(0x060173a4 + std::uint32_t(std::int32_t(step)));
    if (volume == 0) {
        G<byte>(kFade) = 0;
    } else {
        G<short>(kFade + 4) = G<short>(kFade + 2);
    }
    f_06016fa4(undefined1(volume));
}

// 0x060173ac: stop all sound for scene `param_1`: if sound is on, load the scene's sound set (driver command byte
// from 0x06017410, file list from 0x060173F8) unless loading is off, queue request `param_2`, silence and flush.
void f_060173ac(int param_1, int param_2) {
    const std::int8_t value = G<std::int8_t>(0x06017410 + std::uint32_t(param_1));
    const std::uint32_t files = G<std::uint32_t>(0x060173f8 + std::uint32_t(param_1) * 4);
    if (G<byte>(0x060aa80d) & 3) {
        if ((G<byte>(0x060aa80d) & 2) == 0) f_06016cf4(undefined1(value), 3, 9, P<undefined1>(0x060a1268), files);
        if (param_2 != 0) f_06016fbc(undefined1(param_2));
        G<byte>(0x060aa80d) = 0;
        f_06016f3c(0, 0x7f, 0);
        f_060175a4();
    }
    G<undefined1>(0x060aaad8) = 0;
}

// 0x06017418: the race's sound: queues cleared (0x06017454); with 0x060AA810 == 2 the set of 0x06017628 (not
// ported); else the race sound set (0x06016da4: command 4's data from the bytes at 0x06017450 by course 0x060AA87E,
// commands 3 and 9, the file list of the course from 0x00298F78, 0x00298F88 in stereo) and the stream stopped.
void f_06017418() {
    f_06017454();
    if (G<std::int8_t>(0x060aa810) == 2) {
        f_06017628();
        return;
    }
    const std::uint32_t course = std::uint32_t(std::int32_t(G<short>(0x060aa87e)));
    const std::uint32_t lists = (G<byte>(0x06040062) & 0x20) != 0 ? 0x00298f88u : 0x00298f78u;
    f_06016da4(undefined1(G<std::int8_t>(0x06017450 + course)), 3, 9, P<undefined1>(0x060a1268),
               G<uint>(lists + course * 4));
    f_06017080();
}

// 0x06017454: clear the sound queues (0x060AAA14 / 0x060AAA24 / 0x060AAA34, longwords) and 0x060AAAD8.
void f_06017454() {
    G<undefined1>(0x060aaad8) = 0;
    G<uint>(0x060aaa14) = 0u;
    G<uint>(0x060aaa24) = 0u;
    G<uint>(0x060aaa34) = 0u;
}

// 0x06017474: pause the sound: stop every channel (0x060174a8 with command 0x03), pause the CD audio, clear two
// driver words; in mode 2 of 0x060AA810 also queue command 23 and send it.
void f_06017474() {
    f_060174a8(0x03000000);
    f_0600f7be();
    G<undefined4>(0x25a007c0) = 0;
    G<undefined4>(0x25a007e0) = 0;
    if (G<char>(0x060aa810) != 2) return;
    f_06016f10(0x17);
    f_060175a4();
}

// 0x060174a8: when the driver is free, write `command` (r2: the command in the high byte) for each channel into
// the mailbox: 8 entries 16 bytes apart, channel n in bits 8-15. Outside mode 2 of 0x060AA810 the first entry is a
// type-1 request with the longword at 0x060A13AC instead, and 7 channels follow.
void f_060174a8(uint command) {
    while (driver_busy()) hw::sound_driver_step();
    std::uint32_t entry = kMailbox;
    int channels = 8;
    if (G<char>(0x060aa810) != 2) {
        const std::uint32_t request = G<std::uint32_t>(0x060a13ac);
        G<undefined1>(entry) = 1;
        G<undefined2>(entry + 2) = undefined2(request >> 16);
        G<undefined2>(entry + 4) = undefined2(request);
        entry += 16;
        channels = 7;
    }
    for (; channels != 0; --channels, entry += 16) {
        command += 0x100;
        G<std::uint32_t>(entry) = command;
    }
    G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
}

// 0x060174ec: resume the sound after a pause: restart the channels (command 0x04), resume the CD audio; then the
// pause sounds (0x06016928), or in mode 2 of 0x060AA810 command 24, sent.
void f_060174ec() {
    f_060174a8(0x04000000);
    f_0600f7e4();
    if (G<char>(0x060aa810) != 2) {
        f_06016928();
        return;
    }
    f_06016f10(0x18);
    f_060175a4();
}

// 0x06017514: on a soft reset: when the driver is free (bounded wait), volume 0xC0, command 0x16, flush; then stop
// the stream.
void f_06017514() {
    for (std::uint32_t n = 0x10000; --n != 0;) {
        if (!driver_busy()) {
            f_06016fa4(0xc0);
            f_06016f10(0x16);
            f_06016f70();
            G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
            break;
        }
        hw::sound_driver_step();
    }
    f_06017080();
}

// 0x0601753c: the engine sound words of the driver off: 0 at 0x25A007C0 and 0x25A007E0.
void f_0601753c() {
    G<uint>(0x25a007c0) = 0u;
    G<uint>(0x25a007e0) = 0u;
}

// 0x06017548: the engine sound words of the driver back to rest: 0x45 at 0x25A007C0 and 0x25A007E0, 0 at
// 0x25A007C4.
void f_06017548() {
    G<uint>(0x25a007c0) = 0x45u;
    G<uint>(0x25a007c4) = 0u;
    G<uint>(0x25a007e0) = 0x45u;
}

// 0x06017580: per frame: when the driver is free, take a stream request and send the queued commands.
// At tick 60 (D0007) the scene loops that call it once a step (the race, 2P, the selects, the course intro, the photo
// run, the ending, the staff roll) send on the even sub-step only, as at 30 (once every two fields). It sets the
// driver's mailbox flag even with nothing queued, and the native driver takes the mailbox at vblank-in only (the
// 68000 polls it at once): sent every field, the flag was always set at vblank-out, where the stream's start and stop
// (0x060172ac / 0x060172ec) wait for it to clear, so no voice ever started. The odd field leaves it free, as at 30.
uint f_06017580() {
    if (!rate::full()) return 0;
    if (driver_busy()) return uint(std::int32_t(G<std::int8_t>(kMailboxFlag)));
    f_0601708c();
    f_06016f70();
    f_06016fd0();
    G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
    return 0xffffff80;
}

// 0x060175a4: send the queued commands when the driver is free (bounded wait).
void f_060175a4() {
    for (std::uint32_t n = 0x10000; --n != 0;) {
        if (!driver_busy()) {
            f_06016f70();
            f_06016fd0();
            G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
            return;
        }
        hw::sound_driver_step();
    }
}

// 0x06017628: the replay's sound set (0x06017418 with 0x060AA810 == 2): 0x060AA82C = 1. Outside the arcade mode
// (0x060AA860 != 0): driver variant 0, commands 23, 1, 4 (data 8), the replay's files (0x06017764), the driver's
// tables reset, commands 3, 9 and 24, empty queues, request 0x54 on courses past the first, command 6 (0, 0x7F, 0)
// and a flush. In the arcade mode the same with the files of 0x0601770c on the first course; on the others only
// those files (no driver commands).
void f_06017628() {
    G<undefined1>(0x060aa82c) = 1;
    const bool arcade = G<short>(0x060aa860) == 0;
    if (arcade && G<short>(0x060aa87e) != 0) {
        f_0601770c();
        return;
    }
    f_06016c3c(0);
    f_060176e8(23);
    f_060176e8(1);
    G<undefined1>(0x060a1268 + 34) = 8;
    f_060176e8(4);
    if (arcade)
        f_0601770c();
    else
        f_06017764();
    f_06016d90();
    f_060176e8(3);
    f_060176e8(9);
    f_060176e8(24);
    G<undefined1>(0x060aaa14) = 0;
    G<undefined1>(0x060aaa24) = 0;
    if (!arcade && G<short>(0x060aa87e) != 0) f_06016fbc(0x54);
    G<undefined1>(0x060aa80d) = 0;
    f_06016f3c(0, 0x7f, 0);
    f_060175a4();
}

// 0x060176e8: send driver command `index` (r0; 8 bytes at 0x060A1268 + 8 * index) and wait until it is taken.
void f_060176e8(int index) {
    const std::uint32_t entry = 0x060a1268 + std::uint32_t(index) * 8;
    G<std::uint32_t>(kMailbox) = G<std::uint32_t>(entry);
    G<std::uint32_t>(kMailbox + 4) = G<std::uint32_t>(entry + 4);
    G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
    while (driver_busy()) hw::sound_driver_step();
}

// 0x0601770c: the arcade replay's sound files: on the first course the file at 0x00299080 and the commentary
// picks (0x0601779c); then by 0x060AA882 (0, 8 or 12) the picked file at 0x060AFE6C (0 only) and the one at
// 0x060AFE70 / 0x060AFE74 / 0x060AFE78 (when set); last the file of the table at 0x0029909C by 0x060AA882.
void f_0601770c() {
    if (G<short>(0x060aa87e) == 0) {
        f_0600f354(P<char>(0x00299080));
        f_0601779c();
    }
    const short kind = G<short>(0x060aa882);
    std::uint32_t slot = 0;
    if (kind == 0) {
        f_0600f354(G<Ptr<char>>(G<std::uint32_t>(0x060afe6c)));
        slot = 0x70;
    } else if (kind == 8) {
        slot = 0x74;
    } else if (kind == 12) {
        slot = 0x78;
    }
    if (slot != 0) {
        const std::uint32_t pick = G<std::uint32_t>(0x060afe00 + slot);
        if (pick != 0) f_0600f354(G<Ptr<char>>(pick));
    }
    f_0600f354(G<Ptr<char>>(0x0029909c + std::uint32_t(std::int32_t(kind))));
}

// 0x06017764: the replay's sound files outside the arcade mode: the file at 0x0029908C, then the file of the table
// at 0x0029909C by 0x060AA882.
void f_06017764() {
    f_0600f354(P<char>(0x0029908c));
    f_0600f354(G<Ptr<char>>(0x0029909c + std::uint32_t(std::int32_t(G<short>(0x060aa882)))));
}

// 0x0601779c: pick the four commentary files of the arcade replay (one per course): course i's level (0x0601783c)
// plus its time's grade (0x0601785a) indexes the bytes at 0x06017974; a pick equal to the one before moves on by
// 2; each at most 7. Courses 0 and 2 from the table at 0x002990D8, 1 and 3 from 0x00299164, stored at 0x060AFE6C +
// 4 * i; the last is 0 when bit 0 of 0x060AA82A is set.
void f_0601779c() {
    int pick[4];
    for (int i = 0; i < 4; ++i) {
        const int sum = f_0601785a(i, f_0601783c(0x68 + i));
        pick[i] = G<std::int8_t>(0x06017974 + std::uint32_t(sum));
    }
    for (int i = 1; i < 4; ++i)
        if (pick[i] == pick[i - 1]) pick[i] += 2;
    for (int& p : pick)
        if (p > 7) p = 7;
    G<std::uint32_t>(0x060afe6c) = 0x002990d8 + std::uint32_t(pick[0]) * 4;
    G<std::uint32_t>(0x060afe70) = 0x00299164 + std::uint32_t(pick[1]) * 4;
    G<std::uint32_t>(0x060afe74) = 0x002990d8 + std::uint32_t(pick[2]) * 4;
    G<std::uint32_t>(0x060afe78) = (G<byte>(0x060aa82a) & 1) != 0 ? 0u : 0x00299164 + std::uint32_t(pick[3]) * 4;
}

// 0x0601783c: a course's level (result r8) from the count byte at 0x060AFE00 + `offset` (r0): 0 -> 7, up to 3 -> 5,
// up to 7 -> 3, more -> 1.
int f_0601783c(int offset) {
    const std::int32_t count = G<std::int8_t>(0x060afe00 + std::uint32_t(offset));
    if (count == 0) return 7;
    if (count <= 3) return 5;
    if (count <= 7) return 3;
    return 1;
}

// 0x0601785a: `level` (r8) plus course `index`'s time grade: the time at 0x060B05B8 + 4 * index against the three
// limits at 0x060178F4 + 16 * index (0x06017934 unless 0x060AA006 == 1): within the first +10, the second +6, the
// third +2. Result r8.
int f_0601785a(int index, int level) {
    const std::int32_t time = G<std::int32_t>(0x060b05b8 + std::uint32_t(index) * 4);
    std::uint32_t limits = 0x060178f4 + std::uint32_t(index) * 16;
    if (G<short>(0x060aa006) != 1) limits += 64;
    static constexpr int kGrade[3] = {10, 6, 2};
    for (int k = 0; k < 3; ++k)
        if (G<std::int32_t>(limits + std::uint32_t(k) * 4) >= time) return level + kGrade[k];
    return level;
}

// 0x0601798c: SMPC RESENAB (reset button enabled).
void f_0601798c() { hw::smpc_command(0x19); }

// 0x060179e0: the peripheral library's status block 0x0603DAA0 when it is valid (0x0603DAAC set), else null.
Ptr<undefined1> f_060179e0() {
    return G<std::uint8_t>(0x0603daac) == 0 ? Ptr<undefined1>() : P<undefined1>(0x0603daa0);
}

// 0x06017a08: SMPC SSHON (slave SH-2 on).
void f_06017a08() { hw::smpc_command(0x02); }

// 0x06017a2e: SMPC SSHOFF (slave SH-2 off).
void f_06017a2e() { hw::smpc_command(0x03); }

// 0x06017a5c: SMPC SNDON (sound CPU on).
void f_06017a5c() { hw::smpc_command(0x06); }

// 0x06017a82: SMPC SNDOFF (sound CPU off).
void f_06017a82() { hw::smpc_command(0x07); }

// Matrices (see hw.h): three rows of four 16.16 longwords: the X, Y and Z coefficients and the translation.
using matrix::rotate_matrix;
using matrix::sin_cos;
using matrix::SinCos;

// 0x06017d18: this CPU's matrix (0x060D1000 master, 0x060D1800 slave) set to the identity (0x06017d24); returned.
uint f_06017d18() {
    const std::uint32_t m = hw::on_slave() ? 0x060d1800u : 0x060d1000u;
    f_06017d24(P<int>(m));
    return m;
}

// 0x06017d24: set the matrix `m` to the identity.
void f_06017d24(Ptr<int> m) {
    for (std::int32_t i = 0; i < 12; ++i) m[i] = (i == 0 || i == 5 || i == 10) ? 0x10000 : 0;
}

// 0x06017d4c: push the matrix `m` (r4): a copy at `m` + 48, the caller's new r4 (0x06017d4e with r5 = r4).
void f_06017d4c(Ptr<int> m) { f_06017d4e(m, m); }

// 0x06017d4e: copy the matrix `src` (r5) to `m` + 48 (r4 advances by 48: the matrix stack's push).
void f_06017d4e(Ptr<int> m, Ptr<int> src) {
    const Ptr<int> dst = m + 12;
    for (std::int32_t i = 0; i < 12; ++i) dst[i] = src[i].get();
}

// 0x06017d88: copy the matrix `src` to `dst`.
void f_06017d88(Ptr<int> src, Ptr<int> dst) {
    for (std::int32_t i = 0; i < 12; ++i) dst[i] = src[i].get();
}

// 0x06017dbc: translate the matrix `m` by (x, y, z) in its own axes (0x06017dd0 with the vector on the stack).
void f_06017dbc(Ptr<int> m, int x, int y, int z) {
    SatStack frame;
    const Ptr<int> v = frame.alloc<int>(3);
    v[0] = x;
    v[1] = y;
    v[2] = z;
    f_06017dd0(m, v);
}

// 0x06017dd0: translate the matrix `m` by the vector `v`: each row's translation plus the row's dot product with it.
void f_06017dd0(Ptr<int> m, Ptr<int> v) {
    for (std::int32_t row = 0; row < 3; ++row) {
        const Ptr<int> r = m + row * 4;
        const std::int64_t sum = std::int64_t(r[0]) * v[0] + std::int64_t(r[1]) * v[1] + std::int64_t(r[2]) * v[2];
        r[3] = sh2::mid(sum) + r[3];
    }
}

// 0x06017ebc: scale the matrix `m`'s X, Y and Z columns by `sx`, `sy` and `sz`.
void f_06017ebc(Ptr<int> m, int sx, int sy, int sz) {
    for (std::int32_t row = 0; row < 3; ++row) {
        const Ptr<int> r = m + row * 4;
        r[0] = sh2::fixmul(r[0], sx);
        r[1] = sh2::fixmul(r[1], sy);
        r[2] = sh2::fixmul(r[2], sz);
    }
}

// 0x06017f34: mirror the matrix `m` (r4): negate its X column (+0, +16, +32).
void f_06017f34(Ptr<int> m) {
    const int a = -m[0], b = -m[4], c = -m[8];
    m[0] = a;
    m[4] = b;
    m[8] = c;
}

// 0x06017f70 / 0x06017fbc / 0x0601800c: an angle in radians (16.16) to the 16-bit angle (0x10000 a turn): the
// high half of its product with 2^32 / (2 pi).
namespace {
std::int32_t radians_to_angle(std::int32_t radians) { return sh2::mul_high(radians, 0x28be60dc); }
}  // namespace

// 0x06017f70: rotate the matrix `m` (r4) about X by `radians` (r0, 16.16).
void f_06017f70(Ptr<int> m, int radians) { f_06017f76(m, radians_to_angle(radians)); }

// 0x06017f76: rotate the matrix `m` (r4) about X by the 16-bit angle `angle` (r0).
void f_06017f76(Ptr<int> m, int angle) {
    const SinCos t = sin_cos(std::uint32_t(angle));
    rotate_matrix(m.addr, 1, 2, t.s, t.c);
}

// 0x06017fbc: rotate the matrix `m` (r4) about Y by `radians` (r0, 16.16).
void f_06017fbc(Ptr<int> m, int radians) { f_06017fc2(m, radians_to_angle(radians)); }

// 0x06017fc2: rotate the matrix `m` (r4) about Y by the 16-bit angle `angle` (r0).
void f_06017fc2(Ptr<int> m, int angle) {
    const SinCos t = sin_cos(std::uint32_t(angle));
    rotate_matrix(m.addr, 2, 0, t.s, t.c);
}

}  // namespace stratos::game
