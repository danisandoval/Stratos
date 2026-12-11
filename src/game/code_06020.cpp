// Ported functions at 0x06020000-0x06020FFF: the car select screen.
//
// The car (0x06040012): -1, 0 to 3, and 4 once unlocked (bit 2 of 0x06040062). The four preview slots at
// 0x060E4000 / 4400 / 4800 / 4C00 are car objects as in code_06010.cpp (+92 model set, +94 lit).
#include "game/course_select.h"
#include "game/functions.h"
#include "game/select_rate.h"

namespace stratos::game {

namespace {
// As in code_0601f.cpp: booted from the disc (bit 4 of 0x060AA803) each list source is biased by 0xFDE40200.
std::uint32_t select_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfde40200u : 0u; }
}  // namespace

// 0x06020010: set up the car select (scene; the next one is 0x0602015c): display off, sound 0x060173ac(0, 40),
// VDP2 set-up, the object and projection blocks, the VDP1 staging area cleared, priorities; the car of the game
// (0x06020cb6), the screen (0x06021964), the four previews (0x06022198), whether the extra car is unlocked
// (0x060A88FC), an 11-second countdown; fade in from 255 to 0 by -34; the analog pad's centre (0x060A88EF) from the
// car; display on.
void f_06020010() {
    f_06005560();
    f_060173ac(0, 40);
    f_06017580();
    f_06005310();
    f_0600460c();
    f_06015e40();
    f_060059b0();
    G<uint>(0x060a001c) = 0x0602015cu;  // next scene
    f_0601d6c8();
    f_0601aba2();
    f_060183d4();
    f_060181b8();
    G<undefined2>(0x25f800f8) = 0x306;
    G<undefined2>(0x25f800fa) = 0x404;
    G<undefined2>(0x25f800fc) = 2;
    f_06020cb6();
    f_06021964();
    f_06022198();
    G<byte>(0x060a88fc) = byte(f_06024b7c() ? 1 : 0);
    f_0601f6e0(11, 60);
    G<undefined2>(0x060a88bc) = 12;
    G<uint>(0x060a8810) = 0u;
    f_0602253c(0xff, 0, -34);
    G<undefined2>(0x060a8878) = 1;
    G<undefined2>(0x060a88ea) = 1;
    G<undefined2>(0x060a88c0) = 1;
    G<byte>(0x060a88ef) = byte(G<ushort>(0x06040012) & 0xff);
    f_0600553c();
}

// 0x0602015c: the car select's loop (scene): state 0x0E04; the projection blocks reset (the slave's and its cache
// purge as jobs), the handler, 0x06017580; the loop ends once no fade is pending; the secret check (0x06020308); the
// previews (slots 2 and 3 on the slave, 0 and 1 here), the VDP1 list, the car saved for the game (0x06020d04), its
// name panel (0x06020c88), 0x06005934 and the frame wait with state 4. Then: cancelled (0x060A88EA <= 0) back to the
// game select (0x0601f978, 0x060AA80D = 0); Championship (0x06040010 == 0) to 0x06015408 with 0x06040018,
// 0x060AA87E and 0x060AA810 cleared; Practice to the course select 0x06020d34.
// At tick 60 (D0007) the loop takes one field a step: everything every step (a new VDP1 list each field; the previews
// turn by half a turn, the fades move by half), the countdown and the blink on the even sub-step; one wait, in which
// vblank-in state 0x0E also does state 4's work (code_06004.cpp).
void f_0602015c() {
    G<uint>(0x060a8800) = 0x060202c8u;
    const bool one_field = enter_select_scene();
    do {
        G<undefined2>(0x060aa800) = 0xe04;
        f_06018634();
        f_06017b90(0x0601d5c0);
        f_06017b90(0x0601864a);
        call(G<uint>(0x060a8800));
        f_06017580();
        if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        f_06020308();
        G<undefined2>(0x060aa994) = 0;
        f_06017b90(0x06022310);
        f_06022250();
        f_06017b90(0x06022370);
        f_060222b0();
        f_06017bac();
        f_0601b284();
        f_06020d04();
        f_06020c88();
        f_06005934();
        if (one_field)
            select_step_end();
        else
            f_0600521c(4);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    rate::leave_scene();
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    if (G<short>(0x060a88ea) <= 0) {
        G<uint>(0x060a001c) = 0x0601f978u;
        G<byte>(0x060aa80d) = byte(0);
    } else if (G<short>(0x06040010) == 0) {
        G<undefined2>(0x06040018) = 0;
        G<undefined2>(0x060aa87e) = 0;
        G<byte>(0x060aa810) = byte(0);
        G<uint>(0x060a001c) = 0x06015408u;
    } else {
        G<uint>(0x060a001c) = 0x06020d34u;
    }
}

// 0x060202c8: car select handler, the fade-in: once it ends, go to the choice (0x06020336) and prepare the fade out.
void f_060202c8() {
    f_060225dc();
    if ((G<byte>(0x060aa803) & 0x20) == 0) {
        G<uint>(0x060a8800) = 0x06020336u;
        f_0602253c(0, 0xff, 34);
    }
}

// 0x06020308: in Championship, unless the extra car is chosen (0x060AA80A == 2), buttons 0x240 held together set
// bit 4 of 0x06040062 and 0x060AA811 = 2.
void f_06020308() {
    if (G<short>(0x06040010) != 0) return;
    if (G<char>(0x060aa80a) == 2) return;
    if (G<short>(0x060aa990) != 0x240) return;
    G<byte>(0x06040062) = byte(G<byte>(0x06040062) | 0x10);
    G<byte>(0x060aa811) = byte(2);
}

// 0x06020336: car select handler, the choice: the countdown running out confirms (0x0602051c, sound 0x2A). With the
// analog pad its axis (0x060AA99C, by 16 through the table at 0x0602050C, plus the centre 0x060A88EF) picks the car
// (0x060206bc). Else buttons 0x8000 / 0x4000 step the car by +1 / -1, and up / down (0x1000 / 0x2000) move between
// the rows of the car grid (0x0602064c). Button 0x100 cancels (0x060A88EA = 0, the fade out runs), A, B or C
// (0xE00) confirms.
void f_06020336() {
    if (f_0601f714() == -1) {
        f_0602051c();
        f_06016fbc(0x2a);
        return;
    }
    if ((G<byte>(0x060aa803) & 4) != 0) {
        const std::uint32_t axis = G<byte>(0x060aa99c) >> 4;
        f_060206bc(G<char>(0x0602050c + axis) + G<char>(0x060a88ef));
        G<int>(0x060a8810) = G<short>(0x060aa994);
    } else {
        const int pressed = G<short>(0x060aa994);
        G<int>(0x060a8810) = pressed;
        if (pressed & 0x8000) return f_0602064c(1);
        if (pressed & 0x4000) return f_0602064c(-1);
        const short car = G<short>(0x06040012);
        const bool up = (pressed & 0x1000) != 0, down = (pressed & 0x2000) != 0;
        if (car == 0) {
            if (up) return f_0602064c(1);
            if (down) return f_0602064c(-1);
        }
        if (car == 3) {
            if (up) return f_0602064c(-1);
            if (down) return f_0602064c(1);
        }
        if (car == 1 && down) return f_0602064c(-1);
        if (car == 2 && down) return f_0602064c(1);
        if (car == -1 && up) return f_0602064c(1);
        if (car == 4 && up) return f_0602064c(-1);
    }
    const int pressed = G<int>(0x060a8810);
    if (pressed & 0x100) {
        G<undefined2>(0x060a88ea) = 0;
        G<uint>(0x060a8800) = 0x060225dcu;
    } else if (pressed & 0xe00) {
        f_0602051c();
        f_06016fbc(0x2a);
    }
}

// 0x0602051c: confirm the car: its panel's blink (target, the two sources by the jump table at 0x06020634 indexed
// by the car + 1; 0x18 longwords) through 0x0601fea4, then the fade out.
void f_0602051c() {
    const std::uint32_t bias = select_bias();
    const std::uint32_t at = G<uint>(0x06020634 + std::uint32_t(G<short>(0x06040012) + 1) * 4);
    std::uint32_t dst = 0, first = 0, second = 0;
    switch (at) {
    case 0x06020584: dst = 0x060b8600; first = 0x02411684; second = 0x0241221c; break;
    case 0x0602059a: dst = 0x060b8800; first = 0x02412a88; second = 0x024122dc; break;
    case 0x060205b0: dst = 0x060b8a00; first = 0x02411684; second = 0x0241221c; break;
    case 0x060205c6: dst = 0x060b8c00; first = 0x02411db0; second = 0x0241227c; break;
    case 0x060205dc: dst = 0x060b8e00; first = 0x024131d4; second = 0x0241233c; break;
    default: unported(at);
    }
    G<uint>(0x060a8860) = dst;
    G<uint>(0x060a8868) = first;
    G<uint>(0x060a886c) = second;
    G<uint>(0x060a8864) = 0x18u;
    G<uint>(0x060a8870) = bias;
    G<uint>(0x060a8874) = 0x060225dcu;
    G<uint>(0x060a8800) = 0x0601fea4u;
}

// 0x0602064c: step the car by `step` (r5): the previous one to 0x060A88C0; within 0..3, or -1..4 with the extra car
// unlocked (-2 becomes -1); the result to 0x060A88FC and the pick routine from the table at 0x06020708.
void f_0602064c(int step) {
    const bool unlocked = f_06024b7c();
    G<byte>(0x060a88fc) = byte(unlocked ? 1 : 0);
    const short car = G<short>(0x06040012);
    G<short>(0x060a88c0) = car;
    int next = car + step;
    if (!unlocked) {
        if (next < 0) next = 0;
        if (next > 3) next = 3;
    } else {
        if (next == -2) next = -1;
        if (next > 4) next = 4;
    }
    G<short>(0x060a88fc) = short(next);
    call(G<uint>(0x06020708 + std::uint32_t(next + 1) * 4));
}

// 0x060206bc: pick the car `car` (r5; from the analog pad): within 0..3, or -1..4 with the extra car unlocked; the
// pick routine from the table at 0x06020708.
void f_060206bc(int car) {
    if (!f_06024b7c()) {
        if (car < 0) car = 0;
        if (car > 3) car = 3;
    } else {
        if (car < -1) car = -1;
        if (car > 4) car = 4;
    }
    call(G<uint>(0x06020708 + std::uint32_t(car + 1) * 4));
}

namespace {
// The body shared by the six pick routines (0x06020720 to 0x06020ba0): the car 0x06040012, 0x060AA80A and
// 0x060AA809, the model sets (+92) of the first and the last preview slot (0x060E4000, 0x060E4C00), the three other
// cursor frames cleared (0x06022784, 0x000E000A), then the chosen one drawn and the panels' blink sources copied (the
// list after the routine: one 0x06022864 block, then 0x06022832 blocks; sources biased from the disc).
void pick_car(short car, byte grid_column, byte grid_row, byte first_model, byte last_model,
              const std::uint32_t (&clear)[3], std::uint32_t list) {
    G<short>(0x06040012) = car;
    G<byte>(0x060aa80a) = grid_column;
    G<byte>(0x060aa809) = grid_row;
    G<byte>(0x060e405c) = first_model;
    G<byte>(0x060e4c5c) = last_model;
    for (const std::uint32_t at : clear) f_06022784(0, at, 0x000e000a);
    const std::uint32_t bias = select_bias();
    f_06022832(f_06022864(list, bias), bias);
}
}  // namespace

// 0x06020720: pick the extra car -1 (0x060AA80A = 2, 0x060AA809 = 0; the first slot's model set 10); its frame at
// 0x25E28E0C (the list at 0x060207C4).
void f_06020720() { pick_car(-1, 2, 0, 10, 1, {0x25e28520, 0x25e28558, 0x25e28e68}, 0x060207c4); }

// 0x06020804: pick car 0 (0x060AA80A = 0, 0x060AA809 = 1); its frame at 0x25E28E0C (the list at 0x060208A8).
void f_06020804() { pick_car(0, 0, 1, 0, 1, {0x25e28520, 0x25e28558, 0x25e28e68}, 0x060208a8); }

// 0x060208e8: pick car 1 (0x060AA80A = 0, 0x060AA809 = 0); its frame at 0x25E28520 (the list at 0x06020990).
void f_060208e8() { pick_car(1, 0, 0, 0, 1, {0x25e28e0c, 0x25e28558, 0x25e28e68}, 0x06020990); }

// 0x060209d0: pick car 2 (0x060AA80A = 1, 0x060AA809 = 0); its frame at 0x25E28558 (the list at 0x06020A78).
void f_060209d0() { pick_car(2, 1, 0, 0, 1, {0x25e28e0c, 0x25e28520, 0x25e28e68}, 0x06020a78); }

// 0x06020ab8: pick car 3 (0x060AA80A = 1, 0x060AA809 = 1); its frame at 0x25E28E68 (the list at 0x06020B60).
void f_06020ab8() { pick_car(3, 1, 1, 0, 1, {0x25e28e0c, 0x25e28520, 0x25e28558}, 0x06020b60); }

// 0x06020ba0: pick the extra car 4 (0x060AA80A = 2, 0x060AA809 = 1; the last slot's model set 10); its frame at
// 0x25E28E68 (the list at 0x06020C48).
void f_06020ba0() { pick_car(4, 2, 1, 0, 10, {0x25e28e0c, 0x25e28520, 0x25e28558}, 0x06020c48); }

// 0x06020c88: the car's name panel at 0x25E28F10 (0x0601d964): the block at 0x02412904 with names plus 0x00400048,
// or for the car -1 the one at 0x02411500 plus 0x003000A0; the sources biased from the disc.
void f_06020c88() {
    const std::uint32_t bias = select_bias();
    std::uint32_t src = 0x02412904, size = 0x00400048;
    if (G<short>(0x06040012) == -1) {
        src = 0x02411500;
        size = 0x003000a0;
    }
    f_0601d964(src + bias, 0x25e28f10, size);
}

// 0x06020cb6: the car 0x06040012 from the one saved for the game: 0x06040014 (Championship) or 0x06040016.
void f_06020cb6() {
    G<undefined2>(0x06040012) = G<undefined2>(G<short>(0x06040010) == 0 ? 0x06040014u : 0x06040016u).get();
}

// 0x06020d04: save the car 0x06040012 for the game: 0x06040014 (Championship) or 0x06040016.
void f_06020d04() {
    G<undefined2>(G<short>(0x06040010) == 0 ? 0x06040014u : 0x06040016u) = G<undefined2>(0x06040012).get();
}

// 0x06020d34: set up the course select of Practice (scene; the next one is 0x06020ea4): display off, pads, VDP2
// set-up, the screen (0x06021da0), an 11-second countdown at 60 frames a tick; the course 0x060A88A4 and the
// start course 0x060A88F0 from the saved one (0x06040018), the map's scroll 0x060A8880 / 0x060AA864 (0x260 for
// course 3, else 0x200); fade in from 255 to 0 by -34; display on. (Interrupts masked on the SH-2 until the end.)
undefined4 f_06020d34() {
    f_06005560();
    f_06005310();
    f_0600460c();
    f_06015e40();
    f_060059b0();
    G<uint>(0x060a001c) = 0x06020ea4u;  // next scene
    f_0601d6c8();
    f_060181b8();
    G<undefined2>(0x25f800f8) = 0x604;
    G<undefined2>(0x25f800fa) = 0x404;
    G<undefined2>(0x25f800fc) = 2;
    f_06021da0();
    f_0601f6e0(11, 60);
    G<undefined2>(0x060a88bc) = 12;
    G<undefined2>(0x060a8810) = 0;
    G<byte>(0x060a88f1) = 0;
    f_0602253c(0xff, 0, -34);
    G<undefined2>(0x060a8878) = 2;
    G<undefined2>(0x060a88ea) = 1;
    G<undefined2>(0x25f800c0) = 0x30;
    G<undefined2>(0x25f800c2) = 0x28;
    G<undefined2>(0x25f800c4) = 0x280;
    G<undefined2>(0x25f800c6) = 0xc0;
    G<undefined2>(0x25f800d0) = 3;
    const short course = G<short>(0x06040018);
    G<short>(0x060a88a4) = course;
    G<byte>(0x060a88f0) = byte(course & 0xff);
    const short scroll = course == 3 ? short(0x260) : short(0x200);
    G<short>(0x060a8880) = scroll;
    G<short>(0x060aa864) = scroll;
    f_0600553c();
    return 0;
}

// 0x06020ea4: the course select's loop (scene): state 0x0E04, the handler (0x060A8800; when the map scroll
// 0x06021570 reaches its end it leaves r3 negative and the handler saved at 0x060A8808 comes back), 0x06017580; the
// loop ends once no fade is pending (bit 5 of 0x060AA803), frame wait with state 4. Then the course 0x060AA87E from
// 0x06040018; cancelled (0x060A88EA below 1): back to the car select 0x06020010, else 0x060AA810 = 0 and the course
// intro 0x06015408.
// At tick 60 (D0007) the loop takes one field a step: the handler every step (the map scroll and the fades in half
// moves; the countdown and the blink on the even sub-step); one wait, in which vblank-in state 0x0E also does state
// 4's work (code_06004.cpp).
Ptr<code> f_06020ea4() {
    G<uint>(0x060a8800) = 0x06020f68u;
    const bool one_field = enter_select_scene();
    do {
        G<undefined2>(0x060aa800) = 0xe04;
        call(G<uint>(0x060a8800));
        if (course_scroll_ended()) G<uint>(0x060a8800) = G<uint>(0x060a8808).get();
        f_06017580();
        if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        G<undefined2>(0x060aa994) = 0;
        if (one_field)
            select_step_end();
        else
            f_0600521c(4);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    rate::leave_scene();
    G<undefined2>(0x060aa87e) = G<undefined2>(0x06040018).get();
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    if (G<short>(0x060a88ea) < 1) {
        G<uint>(0x060a001c) = 0x06020010u;
        return Ptr<code>(0x06020010);
    }
    G<byte>(0x060aa810) = 0;
    G<uint>(0x060a001c) = 0x06015408u;
    return Ptr<code>(0x06015408);
}

// 0x06020f68: course select handler, the fade-in: once it ends, go to the choice (0x06020fa8) and prepare the fade
// out (0 to 255 by 34).
uint f_06020f68() {
    f_060225dc();
    if ((G<byte>(0x060aa803) & 0x20) == 0) {
        G<uint>(0x060a8800) = 0x06020fa8u;
        f_0602253c(0, 0xff, 34);
    }
    return 0;
}

// 0x06020fa8: course select handler, the choice: the countdown running out confirms (0x060210b4, sound 0x2A). With
// the analog pad (bit 2 of 0x060AA803) the axis 0x060AA99C picks (0x0602117c: the start course plus the step from
// the byte table 0x060210AC by axis / 32); else Right (0x8000) and Left (0x4000) move one course (0x06021148).
// B (0x100) cancels (0x060A88EA = 0, the fade out runs); A, C or Start (0xE00) confirm: the course 0x060AA87E from
// 0x06040018, 0x060210b4 and sound 0x2A.
Ptr<code> f_06020fa8() {
    if (f_0601f714() == -1) {
        f_060210b4();
        f_06016fbc(0x2a);
        return Ptr<code>(0);
    }
    if ((G<byte>(0x060aa803) & 4) != 0) {
        const int step = G<std::int8_t>(0x060210ac + (std::uint32_t(G<byte>(0x060aa99c)) >> 5));
        f_0602117c(G<std::int8_t>(0x060a88f0), step);
        G<int>(0x060a8810) = G<short>(0x060aa994);
    } else {
        const int pressed = G<short>(0x060aa994);
        G<int>(0x060a8810) = pressed;
        if (pressed & 0x8000) {
            f_06021148(1);
            return Ptr<code>(0);
        }
        if (pressed & 0x4000) {
            f_06021148(-1);
            return Ptr<code>(0);
        }
    }
    const int pressed = G<int>(0x060a8810);
    if (pressed & 0x100) {
        G<short>(0x060a88ea) = 0;
        G<uint>(0x060a8800) = 0x060225dcu;
    } else if (pressed & 0xe00) {
        G<undefined2>(0x060aa87e) = G<undefined2>(0x06040018).get();
        f_060210b4();
        f_06016fbc(0x2a);
    }
    return Ptr<code>(0);
}

}  // namespace stratos::game
