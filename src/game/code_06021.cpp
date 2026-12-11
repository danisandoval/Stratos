// Ported functions at 0x06021000-0x06021FFF: the selection screens' VDP2 set-up, Practice's course select.
#include "game/course_select.h"
#include "game/functions.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// As in code_0601f.cpp: booted from the disc (bit 4 of 0x060AA803) each list source is biased by 0xFDE40200.
std::uint32_t select_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfde40200u : 0u; }

// The course map's scroll: 0x06021440 leaves its target in r10 and its step in r11 for the handler 0x06021570,
// which runs on later frames (nothing in between uses those registers).
int scroll_target = 0;  // r10
int scroll_step = 0;    // r11
bool scroll_ended = false;  // 0x06021570 left r3 = -1

// 0x06021440's tail: save the running handler at 0x060A8808 and run the map scroll 0x06021570 instead.
void start_scroll(int step, int target) {
    scroll_step = step;
    scroll_target = target;
    G<uint>(0x060a8808) = G<uint>(0x060a8800).get();
    G<uint>(0x060a8800) = 0x06021570u;
}

// A course screen (0x060211bc and the next three): the saved course 0x06040018 = `course`, two cell runs of the
// course panel cleared (12 x 17 cells; the first with 0x06022740, which clears only the frame, for course 0), then
// the one name block and the longword copies of the list at `list`.
void course_screen(short course, std::uint32_t first, std::uint32_t second, std::uint32_t list) {
    G<short>(0x06040018) = course;
    if (course == 0)
        f_06022740(0, P<undefined2>(first), 0x000c0011);
    else
        f_0601d986(0, P<undefined2>(first), 0x000c0011);
    f_0601d986(0, P<undefined2>(second), 0x000c0011);
    const std::uint32_t bias = select_bias();
    f_06022832(f_0602284e(list, bias), bias);
}
}  // namespace

bool course_scroll_ended() {
    const bool ended = scroll_ended;
    scroll_ended = false;
    return ended;
}

// 0x060210b4: confirm the course: the blink of its panel (target from the table at 0x06021138 by 0x06040018, size
// 0x3000, the two sources 0x024133C8 / 0x000C0011, bias from the disc), then the fade out (0x060A8874 =
// 0x060225dc) after the blink (0x0601fea4).
Ptr<code> f_060210b4() {
    const std::uint32_t bias = select_bias();
    G<uint>(0x060a8860) = G<uint>(0x06021138 + std::uint32_t(std::int32_t(G<short>(0x06040018))) * 4).get();
    G<uint>(0x060a8864) = 0x3000u;
    G<uint>(0x060a8868) = 0x024133c8u;
    G<uint>(0x060a886c) = 0x000c0011u;
    G<uint>(0x060a8870) = bias;
    G<uint>(0x060a8874) = 0x060225dcu;
    G<uint>(0x060a8800) = 0x0601fea4u;
    return Ptr<code>(0x0601fea4);
}

// 0x06021148: move the course 0x060A88A4 by `step` (0x06021440; -1 becomes 0) and show it (table 0x060211AC).
void f_06021148(int step) {
    int course = f_06021440(G<short>(0x060a88a4), step);
    if (course == -1) course = 0;
    G<short>(0x060a88a4) = short(course);
    call(G<uint>(0x060211ac + std::uint32_t(course) * 4));
}

// 0x0602117c: the analog pad's course: `start` moved by `step` (0x06021440; below 1 becomes 0), shown as above.
void f_0602117c(int start, int step) {
    int course = f_06021440(start, step);
    if (course <= 0) course = 0;
    G<short>(0x060a88a4) = short(course);
    call(G<uint>(0x060211ac + std::uint32_t(course) * 4));
}

// 0x060211bc .. 0x060213a0: the course screens 0 to 3 (lists 0x0602122C, 0x060212CC, 0x0602136C, 0x0602140C).
undefined4 f_060211bc() {
    course_screen(0, 0x25e383a0, 0x25e383b8, 0x0602122c);
    return 0;
}
undefined4 f_06021260() {
    course_screen(1, 0x25e38388, 0x25e383b8, 0x060212cc);
    return 0;
}
undefined4 f_06021300() {
    course_screen(2, 0x25e38388, 0x25e383a0, 0x0602136c);
    return 0;
}
undefined4 f_060213a0() {
    course_screen(3, 0x25e38388, 0x25e383a0, 0x0602140c);
    return 0;
}

// 0x06021440: the course `course` moved by `step`. Course 3 (bit 1 of 0x06040062: unlocked) sits on the far side of
// the map: moving onto it scrolls the map right (step 32 to 0x260), off it left (-32 to 0x200), by the handler
// 0x06021570. Without it, 3 and above become 2. Returns the new course (r4; may be -1).
int f_06021440(int course, int step) {
    int r4 = course + step;
    if (course == 3) {
        if (step <= -1) {
            start_scroll(-32, 0x200);
            return r4;
        }
        if (r4 > 3) r4 = 3;
        const int current = G<short>(0x060a88a4);
        r4 += step;
        if (current >= 3) {
            start_scroll(32, 0x260);
            return 3;
        }
        return r4;
    }
    if (r4 >= 3) {
        if ((G<byte>(0x06040062) & 2) == 0) return 2;
        start_scroll(32, 0x260);
        return 3;
    }
    const int current = G<short>(0x060a88a4);
    if (current == 3 && current > r4) start_scroll(-32, 0x200);
    return r4;
}

// 0x06021570: course select handler, the map scroll: the countdown running out sets the scroll 0x060A8880 /
// 0x060AA864 to its target and confirms (0x060210b4, sound 0x2A); else the scroll moves by the step, and on
// reaching the target the loop gets the saved handler back (r3 = -1).
void f_06021570() {
    if (f_0601f714() == -1) {
        G<short>(0x060a8880) = short(scroll_target);
        G<short>(0x060aa864) = short(scroll_target);
        f_060210b4();
        f_06016fbc(0x2a);
        return;
    }
    int scroll = G<short>(0x060a8880) + rate::half(scroll_step);  // (D0007: half a step at tick 60)
    if (scroll_step > 0 ? scroll >= scroll_target : scroll_target >= scroll) {
        scroll = scroll_target;
        scroll_ended = true;
    }
    G<short>(0x060a8880) = short(scroll);
    G<short>(0x060aa864) = short(scroll);
}

// 0x060215dc: the countdown's frame: the packed block list at 0x06021610 (0x060227c8), then its longword copies
// (0x06022832).
void f_060215dc() {
    const std::uint32_t bias = select_bias();
    std::uint32_t list = f_060227c8(0x06021610, bias);
    f_06022832(list, bias);
}

// 0x0602169c: the game select screen: from the disc its files (list 0x06021948, 0x0600f550); then the lists from
// 0x06021794. Entries are skipped by the saved option byte 0x0604000D (32 and 56 bytes), the analog pad (bit 2 of
// 0x060AA803, 16 bytes) and the saved game 0x06040010 (40 bytes): each choice shows one of two variants.
void f_0602169c() {
    std::uint32_t bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(0x06021948);
        bias = 0xfde40200u;
    }
    std::uint32_t list = 0x06021794;
    list = f_060227c8(list, bias);
    list = f_060227e4(list, bias);
    list = f_06022832(list, bias);
    list = f_060227c8(list, bias);
    list = f_060227e4(list, bias);
    list = f_060227c8(list, bias);
    const bool option = G<char>(0x0604000d) != 0;
    const bool analog = (G<byte>(0x060aa803) & 4) != 0;
    const std::uint32_t skip_a = (option ? 32u : 0u) + (analog ? 0u : 16u);
    const std::uint32_t skip_b = (option ? 0u : 32u) + (analog ? 16u : 0u);
    list = f_060227e4(list + skip_a, bias);
    list = f_06022832(list + skip_b, bias);
    list = f_060227c8(list, bias);
    list = f_060227c8(list + (option ? 56u : 0u), bias);
    list = f_06022816(list, bias);
    list = f_06022832(list + (option ? 0u : 56u), bias);
    if (G<short>(0x06040010) != 0) list += 40;
    list = f_06022864(list, bias);
    f_06022832(list, bias);
}

// 0x06021964: the car select screen: the lists from 0x06021AE0, with the same option / analog pad variants as
// 0x0602169c; then by the car (jump table at 0x06021D88, car + 1) the transmission and grip bytes 0x060AA80A /
// 0x060AA809 and the cursor's list entry (car -1 also draws one more name block); the cursor (0x06022864, 0x06022832).
void f_06021964() {
    const std::uint32_t bias = select_bias();
    std::uint32_t list = 0x06021ae0;
    list = f_060227c8(list, bias);
    list = f_060227e4(list, bias);
    list = f_06022832(list, bias);
    list = f_060227c8(list, bias);
    list = f_060227e4(list, bias);
    list = f_060227c8(list, bias);
    const bool option = G<char>(0x0604000d) != 0;
    const bool analog = (G<byte>(0x060aa803) & 4) != 0;
    const std::uint32_t skip_a = (option ? 32u : 0u) + (analog ? 0u : 16u);
    const std::uint32_t skip_b = (option ? 0u : 32u) + (analog ? 16u : 0u);
    list = f_060227e4(list + skip_a, bias);
    list = f_06022832(list + skip_b, bias);
    list = f_060227c8(list, bias);
    list = f_06022816(list, bias);
    list = f_06022832(list, bias);
    const auto set = [](int a, int b) {
        G<byte>(0x060aa80a) = byte(a);
        G<byte>(0x060aa809) = byte(b);
    };
    switch (const std::uint32_t at = G<uint>(0x06021d88 + std::uint32_t(G<short>(0x06040012) + 1) * 4)) {
    case 0x06021a18: set(2, 0); list = f_06022816(list, bias); break;
    case 0x06021a3c: set(0, 1); list += 0x50; break;
    case 0x06021a58: set(0, 0); list += 0x90; break;
    case 0x06021a74: set(1, 0); list += 0xd0; break;
    case 0x06021a90: set(1, 1); list += 0x110; break;
    case 0x06021aac: set(2, 1); list += 0x110; break;
    default: unported(at);
    }
    list = f_06022864(list, bias);
    f_06022832(list, bias);
}

// 0x06021da0: the course select's screen from the lists at 0x06021ECC: packed blocks, name blocks and copies; the
// button-help panels picked by the setting 0x0604000D (+32 bytes into one list or the other) and the analog pad
// (bit 2 of 0x060AA803: +16); then the course's panel (by 0x06040018 through the table at 0x06022188: 0x40 bytes a
// course).
undefined4 f_06021da0() {
    const std::uint32_t bias = select_bias();
    std::uint32_t list = 0x06021ecc;
    list = f_060227c8(list, bias);
    list = f_060227e4(list, bias);
    list = f_06022832(list, bias);
    list = f_060227c8(list, bias);
    list = f_060227e4(list, bias);
    list = f_060227c8(list, bias);
    const bool setting = G<byte>(0x0604000d) != 0;
    const bool analog = (G<byte>(0x060aa803) & 4) != 0;
    const std::uint32_t skip1 = (analog ? 0u : 16u) + (setting ? 32u : 0u);  // r11
    const std::uint32_t skip2 = (analog ? 16u : 0u) + (setting ? 0u : 32u);  // r12
    list = f_060227e4(list + skip1, bias);
    list = f_06022832(list + skip2, bias);
    list = f_060227c8(list, bias);
    list = f_06022816(list, bias);
    list = f_060227c8(list, bias);
    list = f_06022832(list, bias);
    switch (const std::uint32_t at = G<uint>(0x06022188 + std::uint32_t(std::int32_t(G<short>(0x06040018))) * 4)) {
    case 0x06021e54: break;
    case 0x06021e6c: list += 0x40; break;
    case 0x06021e88: list += 0x80; break;
    case 0x06021ea8: list += 0xc0; break;
    default: unported(at);
    }
    f_06022832(f_0602284e(list, bias), bias);
    return 0;
}

}  // namespace stratos::game
