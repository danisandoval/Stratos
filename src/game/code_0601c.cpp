// Ported functions at 0x0601C000-0x0601CFFF: the handlers of the course's scenery objects (src/game/code_0601b.cpp,
// 0x0601bf18 builds them: +0 the handler, +12 the CPU parity word, +16 the type's word, +20 the position, +44 the
// model). A handler runs with the view matrix in r4 and the object in r14 and GBR (here the r5 slot).
//
// At tick 60 (D0007, game/rate.h) every handler runs and draws every step. Their animation frames, counts, random
// draws and state changes stay on the even sub-step (the art has 30 frames a second, and the draw count is as at 30);
// on the odd one an animated object is drawn at the frame it holds (0x0601ce8c does not step). Their motion takes half
// a step each step (0x0601cd40, the bobbing phase).
#include <cstdlib>

#include "game/fixed.h"
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace stratos::game {

// The start/finish banners (0x0601c06c): flags at 0x060D0100: +0 the start banner seen this frame, +1 the leading car
// on its last lap, +2 a banner drawn (0x0601c326 waits on it).
namespace {
constexpr std::uint32_t kBannerFlags = 0x060d0100;
}

// 0x0601c06c: first frame of a banner: the flags +0 / +1 cleared, then it is a 0x0601c078 and runs at once.
void f_0601c06c(Ptr<int> m, uint object) {
    G<byte>(kBannerFlags) = 0;
    G<byte>(kBannerFlags + 1) = 0;
    G<uint>(object) = 0x0601c078u;
    f_0601c078(m, object);
}

// 0x0601c078: a banner at its position (+20) turned to its heading (+36), placed by its entry (+18) of the table at
// 0x0601C190 (16 bytes: X scale, X and Y offsets, kind), drawn by its kind (table at 0x0601C0C4).
void f_0601c078(Ptr<int> m, uint object) {
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    f_06017fc2(local, G<int>(object + 36));
    const std::uint32_t entry = 0x0601c190 + std::uint32_t(std::int32_t(G<short>(object + 18).get())) * 16;
    f_06017dbc(local, G<int>(entry + 4), G<int>(entry + 8), 0);
    f_06017ebc(local, G<int>(entry), 0x10000, 0x10000);
    const std::uint32_t kind = G<uint>(0x0601c0c4 + G<uint>(entry + 12) * 4);
    switch (kind) {
    case 0x0601c0d0: f_0601c0d0(local, object); break;
    case 0x0601c0f0: f_0601c0f0(local, object); break;
    case 0x0601c116: f_0601c116(local, object); break;
    default: sat::fatal("0x0601c078: banner kind outside its table");
    }
}

// 0x0601c0d0: the start banner: seen (+0); the leading car (0x0601c7d8) on its last lap (its word +0xC8 is the lap
// count 0x060AA006 less one) sets +1; drawn as 0x0601c0f0.
void f_0601c0d0(Ptr<int> m, uint object) {
    G<byte>(kBannerFlags) = 1;
    if (G<short>(f_0601c7d8() + 0xc8) == short(G<short>(0x060aa006) - 1)) G<byte>(kBannerFlags + 1) = 1;
    f_0601c0f0(m, object);
}

// 0x0601c0f0: a banner drawn with near-plane clipping (0x06018a10; model by its type word +16 from the table at
// 0x0601C290) when a sphere of radius 4.0 can be on screen; +2 set either way.
void f_0601c0f0(Ptr<int> m, uint object) {
    if (f_0601d8d4(m, 0x40000))
        f_06018a10(m, G<uint>(0x0601c290 + 4 * std::uint32_t(std::int32_t(G<short>(object + 16).get()))));
    else wide::culled(m.addr, object, 0x0601c0f0, 0x40000);
    G<byte>(kBannerFlags + 2) = 1;
}

// 0x0601c116: the banner seen with the start banner: on the last lap the final-lap model (table at 0x0601C298),
// else the start banner's when it was seen this frame.
void f_0601c116(Ptr<int> m, uint object) {
    if (!f_0601d8d4(m, 0x40000)) return wide::culled(m.addr, object, 0x0601c116, 0x40000);
    const std::uint32_t type = 4 * std::uint32_t(std::int32_t(G<short>(object + 16).get()));
    if (G<byte>(kBannerFlags + 1) != 0) f_06018a10(m, G<uint>(0x0601c298 + type));
    else if (G<byte>(kBannerFlags) != 0) f_06018a10(m, G<uint>(0x0601c290 + type));
}

// 0x0601c2a0: first frame of a model object: its model (+44) from its type's word (+16) in the table at 0x0601C2DC,
// then it is a 0x0601c2ae from now on and draws at once.
void f_0601c2a0(Ptr<int> m, uint object) {
    G<uint>(object + 44) = G<uint>(0x0601c2dc + 4 * std::uint32_t(std::int32_t(G<short>(object + 16).get()))).get();
    G<uint>(object) = 0x0601c2aeu;
    f_0601c2ae(m, object);
}

// 0x0601c2ae: draw a model object at its position (+20) turned to its heading (+36) with near-plane clipping
// (0x06018a10) when a sphere of radius 4.0 there can be on screen.
void f_0601c2ae(Ptr<int> m, uint object) {
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    f_06017fc2(local, G<int>(object + 36));
    if (f_0601d8d4(local, 0x40000)) f_06018a10(local, G<uint>(object + 44));
    else wide::culled(local.addr, object, 0x0601c2ae, 0x40000);
}

// 0x0601c2f4: first frame of an animated flag-like object (attract and race only, mode 0 of 0x060AA860; else
// removed): a random start among its 32 frames (+48, a byte offset), raised by 1.0 (the high word of +24), its
// frame list (+44: 0x060F5EE0 for type word 0, else 0x060F5F60), then it is a 0x0601c326 and runs at once.
void f_0601c2f4(Ptr<int> m, uint object) {
    if (G<short>(0x060aa860) != 0) {
        G<uint>(object) = 0u;
        return;
    }
    G<short>(object + 48) = short(f_0601d6cc() & 0x7c);
    G<short>(object + 24) = short(G<short>(object + 24) + 1);
    G<uint>(object + 44) = G<short>(object + 16) == 0 ? 0x060f5ee0u : 0x060f5f60u;
    G<uint>(object) = 0x0601c326u;
    f_0601c326(m, object);
}

// 0x0601c326: one frame of the animated object: nothing while +18 is 0 and the byte at 0x060D0102 is set; else
// drawn (0x06018908) at its position turned to its heading when a sphere of radius 2.0 there can be on screen, its
// model the entry +48 of its frame list, then the next frame (+48 by 4, wrapping at 32).
void f_0601c326(Ptr<int> m, uint object) {
    if (G<short>(object + 18) == 0 && G<byte>(0x060d0102) != 0) return;
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    f_06017fc2(local, G<int>(object + 36));
    if (f_0601d8d4(local, 0x20000)) {
        wide::anim_begin(local.addr, object, 0x0601c326);
        f_06018908(local, G<uint>(G<uint>(object + 44) + std::uint32_t(std::int32_t(G<short>(object + 48).get()))));
        wide::anim_end();
    } else {
        wide::culled(local.addr, object, 0x0601c326, 0x20000);  // (the frame +48 as it would be drawn)
    }
    if (rate::full()) G<short>(object + 48) = short((G<short>(object + 48) + 4) & 0x7c);
}

// 0x0601c370: first frame of the start gantry (race only, mode 0 of 0x060AA860; else removed): +48 cleared (word,
// then longword), the byte 0x060D0102 cleared, raised by 8.0 (+28), then it is a 0x0601c39a and runs at once.
void f_0601c370(Ptr<int> m, uint object) {
    if (G<short>(0x060aa860) != 0) {
        G<uint>(object) = 0u;
        return;
    }
    G<short>(object + 48) = 0;
    G<byte>(0x060d0102) = 0;
    G<int>(object + 48) = 0;
    G<int>(object + 28) = G<int>(object + 28) + 0x80000;
    G<uint>(object) = 0x0601c39au;
    f_0601c39a(m, object);
}

// 0x0601c39a: one frame of the start gantry (nothing once the byte 0x060D0102 is set): drawn with clipping
// (0x06018a10, model 0x060F5FE0) at its position turned to its heading, scaled 0.9 x 0.9 x 1; its frame count +48
// goes up. When the player car is more than 3.0 off the X position -0x171 and within 0x20.8 of Z -0x128 (the
// gantry's legs), it is pushed out (+100 / +108) along the axis of least overlap; then every 15 frames the sound
// request 2 (0x06016fbc) while the car's +10 is set and the byte at 0x06008C9C (by 0x060AA810 / 2) is set.
void f_0601c39a(Ptr<int> m, uint object) {
    if (G<byte>(0x060d0102) != 0) return;
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    f_06017fc2(local, G<int>(object + 36));
    f_06017ebc(local, 0xe666, 0xe666, 0x10000);
    f_06018a10(local, 0x060f5fe0);
    // At tick 60 (D0007) the count and the push run on the even sub-step: the push (+100 / +108) is an impulse per tick
    // that 0x06007954 takes into the velocity and position at the car's next step.
    if (!rate::full()) return;
    G<int>(object + 48) = G<int>(object + 48) + 1;
    constexpr std::uint32_t car = 0x060b0000;
    auto magnitude = [](std::int32_t v) { return v > 0 ? v : -v; };
    std::int32_t dx = G<int>(car + 24) + 0x01710000;
    std::int32_t dz = G<int>(car + 32) + 0x01280000;
    if (!(magnitude(dx) > 0x30000)) return;
    if (!(0x208000 > magnitude(dz))) return;
    dx = (dx > 0 ? 0x30000 : -0x30000) - dx;
    dz = (dz > 0 ? 0x210000 : -0x210000) - dz;
    if (magnitude(dx) > magnitude(dz)) dx = 0;
    else dz = 0;
    G<int>(car + 100) = G<int>(car + 100) + dx;
    G<int>(car + 108) = G<int>(car + 108) + dz;
    if (15 > G<int>(object + 48)) return;
    G<int>(object + 48) = 0;
    if (G<short>(car + 10) == 0) return;
    if (G<std::int8_t>(0x06008c9c + (std::uint32_t(std::int32_t(G<std::int8_t>(0x060aa810))) >> 1)) == 0) return;
    f_06016fbc(2);
}

// 0x0601c470: first frame of a scaled model object: its model (+44) by the low two bits of its type word (+16) from
// the table at 0x0601C4D4 (removed when there is none), then it is a 0x0601c488 and draws at once.
void f_0601c470(Ptr<int> m, uint object) {
    const std::uint32_t model = G<uint>(0x0601c4d4 + 4 * (std::uint32_t(G<short>(object + 16).get()) & 3));
    G<uint>(object + 44) = model;
    if (model == 0) {
        G<uint>(object) = 0u;
        return;
    }
    G<uint>(object) = 0x0601c488u;
    f_0601c488(m, object);
}

// 0x0601c488: draw a scaled model object at its position (+20) turned to its heading (+36), scaled in all three
// axes by 1.0 + 0.1 x its word +18, when a sphere of radius 3.0 there can be on screen (0x06018908).
void f_0601c488(Ptr<int> m, uint object) {
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    f_06017fc2(local, G<int>(object + 36));
    const int scale = sh2::fixmul(int(std::uint32_t(std::int32_t(G<short>(object + 18).get())) << 16), 0x199a) + 0x10000;
    f_06017ebc(local, scale, scale, scale);
    if (f_0601d8d4(local, 0x30000)) f_06018908(local, G<uint>(object + 44));
    else wide::culled(local.addr, object, 0x0601c488, 0x30000);
}

// 0x0601c4e4: first frame of a sprite object: its model (0x0601c5fc), then it is a 0x0601c4f8 from now on and draws
// at once.
void f_0601c4e4(Ptr<int> m, uint object) {
    if (!f_0601c5fc(object)) {
        G<uint>(object) = 0u;
        return;
    }
    G<uint>(object) = 0x0601c4f8u;
    f_0601c4f8(m, object);
}

// 0x0601c4f8: draw a sprite object: at its position (+20) when a sphere of radius 1.0 there is on screen, its model
// (+44) at size 1, mirrored (-1) when bit 0 of +18 differs from 0x060D0114 (0x06019870).
void f_0601c4f8(Ptr<int> m, uint object) {
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    if (!f_0601d8d4(local, 0x10000)) return wide::culled(local.addr, object, 0x0601c4f8, 0x10000);
    const int size = ((G<ushort>(object + 18) ^ G<byte>(0x060d0114)) & 1) ? -1 : 1;
    f_06019870(local, G<uint>(object + 44), size);
}

// 0x0601c530: first frame of a sprite shown until a banner is drawn (mode 0 of 0x060AA860 only, else removed): its
// model (+44) from its type's word (+16) in the table at 0x0601C614 (removed when there is none), then it is a
// 0x0601c554 and runs at once.
void f_0601c530(Ptr<int> m, uint object) {
    if (G<short>(0x060aa860) != 0) {
        G<uint>(object) = 0u;
        return;
    }
    const std::uint32_t model =
        G<uint>(0x0601c614 + 4 * std::uint32_t(std::int32_t(G<short>(object + 16).get())));
    G<uint>(object + 44) = model;
    if (model == 0) {
        G<uint>(object) = 0u;
        return;
    }
    G<uint>(object) = 0x0601c554u;
    f_0601c554(m, object);
}

// 0x0601c554: the type word (+16) cleared; drawn as a sprite (0x0601c4f8) while no banner has been drawn
// (0x060D0102).
void f_0601c554(Ptr<int> m, uint object) {
    G<short>(object + 16) = 0;
    if (G<byte>(0x060d0102) == 0) f_0601c4f8(m, object);
}

// 0x0601c564: an object type that does nothing.
void f_0601c564(Ptr<int>, uint) {}

// 0x0601c5fc: an object's model (+44) from its type's word (+16) in the table at 0x0601C614. Always true (T set).
bool f_0601c5fc(uint object) {
    G<uint>(object + 44) = G<uint>(0x0601c614 + 4 * std::uint32_t(std::int32_t(G<short>(object + 16).get()))).get();
    return true;
}

// 0x0601c684: an object type that removes itself (handler 0).
void f_0601c684(Ptr<int>, uint object) { G<uint>(object) = 0u; }

// 0x0601c7d8: the leading car: in mode 10 (0x060AA860) the one with the higher byte +0xB6 (car 0 on a tie), else
// car 0.
uint f_0601c7d8() {
    if (G<short>(0x060aa860) != 10) return 0x060b0000u;
    return G<std::int8_t>(0x060b06b6) >= G<std::int8_t>(0x060b00b6) ? 0x060b0000u : 0x060b0600u;
}

// 0x0601c814: first frame of an object with two animations (animations 0x0601CE64 and 0x0601CE78, played back and
// forth): their frame/step words at +14 and +16, each with a random pause count (+18 and +48, 0-255); then it is a
// 0x0601c83c and runs at once.
void f_0601c814(Ptr<int> m, uint object) {
    G<short>(object + 16) = 0;
    G<short>(object + 18) = short(f_0601d6cc() & 0xff);
    G<short>(object + 48) = short(f_0601d6cc() & 0xff);
    G<std::int8_t>(object + 14) = 0;
    G<std::int8_t>(object + 15) = 1;
    G<uint>(object) = 0x0601c83cu;
    f_0601c83c(m, object);
}

namespace {

// One of 0x0601c83c's animations: paused (frame held) while its count `pause` runs down, else stepped; when it
// comes back to frame 0 (or reaches `turn`, when not 0) a new random pause, `pause_mask` and `pause_add`.
void two_part_step(Ptr<int> m, uint object, uint anim, std::uint32_t pause, int turn, int pause_mask, int pause_add) {
    if (!rate::full()) {  // (tick 60's odd sub-step: drawn at the frame held)
        f_0601ce8c(m, object, anim, 1);
        return;
    }
    if (G<short>(object + pause) != 0) {
        G<short>(object + pause) = short(G<short>(object + pause) - 1);
        G<std::int8_t>(object + 15) = 0;
        f_0601ce8c(m, object, anim, 1);
        return;
    }
    G<std::int8_t>(object + 15) = 1;
    const int reached = f_0601ce8c(m, object, anim, 1);
    if ((turn != 0 && reached == turn) || reached == 0)
        G<short>(object + pause) = short((f_0601d6cc() & pause_mask) + pause_add);
}

}  // namespace

// 0x0601c83c: one frame of the two-animation object: when a sphere of radius 2.0 at its position (+20) can be on
// screen, turned to its heading (+36), the first animation (frame word +14, pause +18: a new pause of 64-191 at
// frame 29 or 0), then the second (its frame word swapped into +14, pause +48: 0-127 at frame 0).
void f_0601c83c(Ptr<int> m, uint object) {
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    if (!f_0601d8d4(local, 0x20000)) return wide::culled(local.addr, object, 0x0601c83c, 0x20000);
    wide::anim_begin(local.addr, object, 0x0601c83c);
    f_06017fc2(local, G<int>(object + 36));
    two_part_step(local, object, 0x0601ce64, 18, 29, 0x7f, 64);
    const ushort first = G<ushort>(object + 14);
    G<ushort>(object + 14) = G<ushort>(object + 16).get();
    two_part_step(local, object, 0x0601ce78, 48, 0, 0x7f, 0);
    G<ushort>(object + 16) = G<ushort>(object + 14).get();
    G<ushort>(object + 14) = first;
    wide::anim_end();
}

// An animal (0x0601c96c): +14 its animation frame and +15 the frame step (signed bytes, 0x0601ce8c), +18 its state
// (0, 4, 8: table at 0x0601CB08), +36 its heading (16-bit angle), +48 a frame count, +56 / +60 its speed sideways
// and forwards (0x0601cd40).

// 0x0601c96c: first frame of an animal: none in mode 6; else standing (state 0, frame 0 stepping 1, still) with a
// random heading, then it is a 0x0601c9a2 from now on and runs at once.
void f_0601c96c(Ptr<int> m, uint object) {
    if (G<short>(0x060aa860) == 6) {
        G<uint>(object) = 0u;
        return;
    }
    G<short>(object + 18) = 0;
    G<short>(object + 48) = 0;
    G<int>(object + 52) = 0;
    G<int>(object + 56) = 0;
    G<int>(object + 60) = 0;
    G<std::int8_t>(object + 14) = 0;
    G<std::int8_t>(object + 15) = 1;
    G<int>(object + 36) = int(std::uint32_t(f_0601d6cc()) & 0xffff);
    G<uint>(object) = 0x0601c9a2u;
    f_0601c9a2(m, object);
}

// 0x0601c9a2: one frame of an animal, unless 0x060B00CA is set: when a sphere of radius 1.0 at its position (+20)
// can be on screen, turned to its heading (half a turn added), its state (table at 0x0601CB08, which draws it);
// then it moves (0x0601cd40).
void f_0601c9a2(Ptr<int> m, uint object) {
    if (G<short>(0x060b00ca) != 0) return;
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 20));
    if (f_0601d8d4(local, 0x10000)) {
        wide::anim_begin(local.addr, object, 0x0601c9a2);
        f_06017fc2(local, G<int>(object + 36) + 0x8000);
        const std::uint32_t state = G<uint>(0x0601cb08 + std::uint32_t(std::int32_t(G<short>(object + 18).get())));
        switch (state) {
        case 0x0601c9e4: f_0601c9e4(local, object); break;
        case 0x0601ca58: f_0601ca58(local, object); break;
        case 0x0601ca84: f_0601ca84(local, object); break;
        default: sat::fatal("0x0601c9a2: animal state outside its table");
        }
        wide::anim_end();
    } else {
        wide::culled(local.addr, object, 0x0601c9a2, 0x10000);
    }
    f_0601cd40(local, object);
}

// 0x0601c9e4: animal state 0, grazing (animation 0x0601CDA8, looping): still on the frame its loop wraps to 0; on
// every other frame it steps forward at 0x3851 and starts walking one time in four (state 4) or else turns by
// 0x1C71. Then the car check (0x0601cabe).
void f_0601c9e4(Ptr<int> m, uint object) {
    if (!rate::full()) {  // (tick 60's odd sub-step: drawn at the frame held, the speed kept)
        f_0601ce8c(m, object, 0x0601cda8, 0);
        return;
    }
    G<int>(object + 60) = 0;
    if (f_0601ce8c(m, object, 0x0601cda8, 0) != 0) {  // tst r0,r0; bt skips on 0
        G<int>(object + 60) = 0x3851;
        if ((f_0601d6cc() & 3) == 0) G<short>(object + 18) = short(G<short>(object + 18) + 4);
        else G<int>(object + 36) = G<int>(object + 36) + 0x1c71;
    }
    f_0601cabe(object);
}

// 0x0601ca58: animal state 4, walking in place (animation 0x0601CDB4, looping): at frame 20, one time in four back
// to state 0. Then the car check (0x0601cabe).
void f_0601ca58(Ptr<int> m, uint object) {
    if (!rate::full()) {  // (tick 60's odd sub-step)
        f_0601ce8c(m, object, 0x0601cdb4, 0);
        return;
    }
    G<int>(object + 60) = 0;
    if (f_0601ce8c(m, object, 0x0601cdb4, 0) == 20 && (f_0601d6cc() & 3) == 0)
        G<short>(object + 18) = short(G<short>(object + 18) - 4);
    f_0601cabe(object);
}

// 0x0601ca84: animal state 8, running from the car (animation 0x0601CDC0, looping) for 90 frames (+48), speeding
// up sideways (+56, by 0x222 up to 0x4444) and forwards (+60, by 0xBF2 up to 0x11111).
void f_0601ca84(Ptr<int> m, uint object) {
    if (G<short>(object + 48) > 0x5a) return;
    f_0601ce8c(m, object, 0x0601cdc0, 0);
    if (!rate::full()) return;  // (tick 60's odd sub-step: the speeds and the count step on the even one)
    if (0x4444 > G<int>(object + 56)) G<int>(object + 56) = G<int>(object + 56) + 0x222;
    if (0x11111 > G<int>(object + 60)) G<int>(object + 60) = G<int>(object + 60) + 0xbf2;
    G<short>(object + 48) = short(G<short>(object + 48) + 1);
}

// 0x0601cabe: an animal within 64.0 (|dX| + |dZ|) of car 0 (0x060B0000: X +24, Z +32, heading +16 in radians) runs
// (state 8), headed along the car's heading give or take a random eighth of a turn.
void f_0601cabe(uint object) {
    constexpr std::uint32_t kCar = 0x060b0000;
    const std::int32_t dx = std::abs(G<int>(object + 20) - G<int>(kCar + 24));
    const std::int32_t dz = std::abs(G<int>(object + 28) - G<int>(kCar + 32));
    if (dx + dz > 0x400000) return;
    G<short>(object + 18) = 8;
    const std::int32_t spread = 0x2000 - std::int32_t(std::uint32_t(f_0601d6cc()) & 0x3fff);
    G<int>(object + 36) = spread + sh2::mul_high(G<int>(kCar + 16), 0x28be60dc);
}

// 0x0601cb14: start a gliding animal (scenery handler; `object` in r14 / GBR): none in mode 6 (0x060AA860, the
// handler cleared); else handler 0x0601cb52, +52 and sideways speed +56 cleared, forward speed +60 0x8000 plus a
// random 0..0x1FF, frame +14 a random 0..31 stepping 1 (+15), age +16 0; then its first frame.
void f_0601cb14(Ptr<int> m, uint object) {
    if (G<short>(0x060aa860) == 6) {
        G<uint>(object) = 0u;
        return;
    }
    G<uint>(object) = 0x0601cb52u;
    G<int>(object + 52) = 0;
    G<int>(object + 56) = 0;
    G<int>(object + 60) = int((std::uint32_t(f_0601d6cc()) & 0x1ff) + 0x8000);
    G<std::int8_t>(object + 14) = std::int8_t(f_0601d6cc() & 0x1f);
    G<std::int8_t>(object + 15) = 1;
    G<short>(object + 16) = 0;
    f_0601cb52(m, object);
}

// 0x0601cb52: a gliding animal's frame: ends (handler cleared) when the byte at 0x0601CC1C for its kind (+18) is 0
// or its age +16 passes 600 frames; unless 0x060B00CA is set, when a sphere of radius 1.0 at its position (+20) can
// be on screen it is turned to its heading (+36), scaled by 0.3 and drawn by the animation 0x0601CDDC (looping), and
// it moves (0x0601cd40).
void f_0601cb52(Ptr<int> m, uint object) {
    const std::int32_t kind = G<short>(object + 18);
    const std::int32_t age = std::int32_t(G<short>(object + 16)) + (rate::full() ? 1 : 0);  // (30 Hz frames)
    if (G<std::int8_t>(0x0601cc1c + std::uint32_t(kind)) == 0 || age > 600) {
        G<uint>(object) = 0u;
        return;
    }
    G<short>(object + 16) = short(age);
    if (G<short>(0x060b00ca) != 0) return;
    const Ptr<int> local = m + 12;
    f_06017d4c(m);
    f_06017dd0(local, P<int>(object + 20));
    if (f_0601d8d4(local, 0x10000)) {
        wide::anim_begin(local.addr, object, 0x0601cb52);
        f_06017fc2(local, G<int>(object + 36));
        f_06017ebc(local, 0x4ccc, 0x4ccc, 0x4ccc);
        f_0601ce8c(local, object, 0x0601cddc, 0);
        wide::anim_end();
    } else {
        wide::culled(local.addr, object, 0x0601cb52, 0x10000);
    }
    f_0601cd40(local, object);
}

// 0x0601cc2c: start a flying animal (scenery handler; `object` in r14 / GBR): frame +14 = 0, frame step +15 = 1,
// handler 0x0601cc46, sideways speed +56 0, forward speed +60 0x5A0, life +16 1800 frames (+52 cleared); then its
// first frame.
void f_0601cc2c(Ptr<int> m, uint object) {
    G<std::int8_t>(object + 14) = 0;
    G<std::int8_t>(object + 15) = 1;
    G<uint>(object) = 0x0601cc46u;
    G<int>(object + 52) = 0;
    G<int>(object + 56) = 0;
    G<int>(object + 60) = 0x5a0;
    G<short>(object + 16) = 0x708;
    f_0601cc46(m, object);
}

// 0x0601cc46: a flying animal's frame: when a sphere of radius 2.0 at its position (+20) can be on screen, turned
// to its heading (+36) and drawn by the animation 0x0601CDF8 (looping); it moves (0x0601cd40) and its life +16
// counts down, ending its handler at 0.
void f_0601cc46(Ptr<int> m, uint object) {
    const Ptr<int> local = m + 12;
    f_06017d4c(m);
    f_06017dd0(local, P<int>(object + 20));
    if (f_0601d8d4(local, 0x20000)) {
        wide::anim_begin(local.addr, object, 0x0601cc46);
        f_06017fc2(local, G<int>(object + 36));
        f_0601ce8c(local, object, 0x0601cdf8, 0);
        wide::anim_end();
    } else {
        wide::culled(local.addr, object, 0x0601cc46, 0x20000);
    }
    f_0601cd40(local, object);
    const std::int32_t life = std::int32_t(G<short>(object + 16)) - (rate::full() ? 1 : 0);  // (30 Hz frames)
    G<short>(object + 16) = short(life);
    if (!(life > 0)) G<uint>(object) = 0u;
}

// 0x0601ccac: start a bobbing object (scenery handler; `object` in r14 / GBR): handler 0x0601cccc, +52 and sideways
// speed +56 cleared, forward speed +60 0x99, phase +44 a random 0..0x7FFF; then its first frame.
void f_0601ccac(Ptr<int> m, uint object) {
    G<uint>(object) = 0x0601ccccu;
    G<int>(object + 52) = 0;
    G<int>(object + 56) = 0;
    G<int>(object + 60) = 0x99;
    G<int>(object + 44) = int(std::uint32_t(f_0601d6cc()) & 0x7fff);
    f_0601cccc(m, object);
}

// 0x0601cccc: a bobbing object's frame: placed at its position (+20) raised by 0.1 x the sine of its phase (+44);
// when a sphere of radius 1.0 there can be on screen, drawn as the model 0x060FCC24 (size -1); it moves (0x0601cd40)
// and its phase steps by 91.
void f_0601cccc(Ptr<int> m, uint object) {
    const Ptr<int> local = m + 12;
    f_06017d4c(m);
    const std::int32_t lift = sh2::mul_high(f_0601b76c(G<uint>(object + 44)), 0x19999999);
    f_06017dbc(local, G<int>(object + 20), G<int>(object + 24) + lift, G<int>(object + 28));
    if (f_0601d8d4(local, 0x10000)) {
        wide::anim_begin(local.addr, object, 0x0601cccc);
        f_06019870(local, 0x060fcc24, -1);
        wide::anim_end();
    } else {
        wide::culled(local.addr, object, 0x0601cccc, 0x10000);
    }
    f_0601cd40(local, object);
    G<int>(object + 44) = G<int>(object + 44) + rate::half(91);  // (45 then 46 at tick 60)
}

// 0x0601cd40: move an animal: its speed (+56 sideways, +60 forwards) turned by its heading (+36; `m`, r4, is used
// as scratch) added to its position (+20, +24, +28). At tick 60 half of it a step (D0007).
void f_0601cd40(Ptr<int> m, uint object) {
    f_06017d24(m);
    f_06017fc2(m, G<int>(object + 36));
    const std::int64_t a = G<int>(object + 56), b = G<int>(object + 60);
    for (std::uint32_t row = 0; row < 3; ++row) {
        const std::int32_t d = sh2::mid(std::int64_t(m[std::int32_t(row * 4 + 1)].get()) * a +
                                        std::int64_t(m[std::int32_t(row * 4 + 2)].get()) * b);
        G<int>(object + 20 + 4 * row) = G<int>(object + 20 + 4 * row) + rate::half(d);
    }
}

// 0x0601ce8c: draw an animated object (GBR `object`) with the matrix `m` (r4) by the animation `anim` (r5: frame
// count, part count, the keyframes (20 bytes a part: offset, then Z, Y and X angles), the part models), at the
// frame |+14|, then step the frame by +15. At the end of the frames `mode` (r6) 0 wraps to 0, 1 plays it back
// (negative frames count down), else holds the last. Returns the frame reached (r0: |frame| when in range, else
// the value written).
int f_0601ce8c(Ptr<int> m, uint object, uint anim, int mode) {
    const int frames = G<short>(anim), parts = G<short>(anim + 2);
    const int frame = std::abs(int(G<std::int8_t>(object + 14)));
    const std::int32_t step = std::int16_t(std::int16_t(frame) * std::int16_t(parts));  // two muls.w
    std::uint32_t key = G<uint>(anim + 4) + std::uint32_t(step * 20);
    std::uint32_t models = anim + 8;
    const Ptr<int> local = m + 12;
    for (int n = parts; n != 0; --n, key += 20, models += 4) {
        f_06017d4e(m, m);
        f_06017dd0(local, P<int>(key));
        f_06018012(local, G<short>(key + 12));
        f_06017fc2(local, G<short>(key + 14));
        f_06017f76(local, G<short>(key + 16));
        f_06018908(local, G<uint>(models));
    }
    if (!rate::full()) return frame;  // (tick 60's odd sub-step: the frame is held; D0007)
    const int next = int(G<std::int8_t>(object + 14)) + int(G<std::int8_t>(object + 15));  // tested before truncation
    G<std::int8_t>(object + 14) = std::int8_t(next);
    const int reached = std::abs(next);
    if (!(reached >= frames)) return reached;
    int value;
    if (mode == 0) value = 0;
    else if (mode == 1) value = 1 - frames;
    else value = frames - 1;
    G<std::int8_t>(object + 14) = std::int8_t(value);
    return value;
}

// 0x0601cf44: draw an animated object (GBR `node`) with the matrix `m` (r4) by the animation `anim` (r5: frame
// count, part count, keyframes of 20 bytes a part, the part models) between the keyframes of frame +12 (word) and
// the next, weighted by the fraction +14 (word): each part's offset and its Z, Y and X angles (words +12, +14,
// +16) interpolated; then the time (+12, 16.16) steps by 0.5 and wraps to 0 at the frame count.
void f_0601cf44(Ptr<int> m, uint anim, uint node) {
    const int frames = G<short>(anim), parts = G<short>(anim + 2);
    const std::uint32_t keys = G<uint>(anim + 4);
    const int frame = G<short>(node + 12);
    const std::int32_t frac = std::int32_t(G<ushort>(node + 14).get());
    const auto offset = [parts](int f) {  // two muls.w
        return std::uint32_t(std::int32_t(std::int16_t(std::int16_t(f) * std::int16_t(parts))) * 20);
    };
    std::uint32_t a = keys + offset(frame);
    std::uint32_t b = keys + offset(frame + 1);
    std::uint32_t models = anim + 8;
    const Ptr<int> local = m + 12;
    for (int n = parts; n != 0; --n, a += 20, b += 20, models += 4) {
        SatStack frame_stack;
        const Ptr<int> pos = frame_stack.alloc<int>(3);
        for (std::int32_t i = 0; i < 3; ++i) {
            const std::uint32_t at = 4 * std::uint32_t(i);
            pos[i] = sh2::mid(std::int64_t(0x10000 - frac) * G<int>(a + at) + std::int64_t(frac) * G<int>(b + at));
        }
        f_06017d4e(m, m);
        f_06017dd0(local, pos);
        const auto angle = [&](std::uint32_t at) {
            const std::int32_t from = G<short>(a + at), to = G<short>(b + at);
            return sh2::mul_high(frac, std::int32_t(std::uint32_t(to - from) << 16)) + from;
        };
        const std::int32_t x = angle(16), y = angle(14), z = angle(12);
        f_06018012(local, z);
        f_06017fc2(local, y);
        f_06017f76(local, x);
        f_06018960(local, G<uint>(models));
    }
    std::uint32_t time = G<uint>(node + 12) + std::uint32_t(rate::half(0x8000));  // (half steps at tick 60; D0007)
    if (std::int32_t(time >> 16) >= frames) time = 0;
    G<uint>(node + 12) = time;
}

}  // namespace stratos::game
