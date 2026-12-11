// Ported functions at 0x0602F000-0x0602FFFF: the backup record (best times and options): packing it to the save
// buffer at 0x060EEC00 with its checksum, unpacking it, defaults and the load at boot; the save-check scene after
// the title (0x0602f64e) and its text writer.
#include "game/functions.h"
#include "game/lib.h"
#include "sat/bios.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kRecord = 0x060eec00;   // packed record: 0x180 entries of 5 bytes, then the tables below
constexpr std::uint32_t kEntries = 0x06041220;  // unpacked entries: 0x180 pairs of longwords
constexpr std::uint32_t kChecksum = 0x060effbc; // 9 + the sum of the 0x4EF longwords before it

std::uint32_t record_sum() {
    std::uint32_t sum = 9;
    for (std::uint32_t i = 0; i < 0x4ef; ++i) sum += G<std::uint32_t>(kRecord + 4 * i);
    return sum;
}

// The Records screen's tasks (task blocks, 0x0601bb02): +4 a frame count, +56 the position (X high, Y low), +60
// and +8 the values shown, +68 the state. 0x06040040 holds the screen's choices (+8 the records page, +9 the laps,
// +11 the course, +12 the mode).
constexpr std::uint32_t kChoice = 0x06040040;
short task_state(std::uint32_t t) { return G<short>(t + 68); }
void set_task_state(std::uint32_t t, int s) { G<short>(t + 68) = short(s); }

// A task's slide: +56 moves by `dx` (X, high half) each frame for +4 frames, then state `next`.
void slide(std::uint32_t t, std::int32_t dx, int next) {
    G<uint>(t + 56) = G<uint>(t + 56) + (std::uint32_t(dx) << 16);
    const std::int32_t n = G<int>(t + 4) - 1;
    if (n == 0) set_task_state(t, next);
    G<int>(t + 4) = n;
}

// Position `pos` moved by (`dx`, `dy`), each half wrapping on its own.
std::uint32_t offset(std::uint32_t pos, std::int32_t dx, std::int32_t dy) {
    return (((pos >> 16) + std::uint32_t(dx)) << 16) | ((pos + std::uint32_t(dy)) & 0xffffu);
}
}  // namespace

// 0x0602f02c: Records task 1, the mode sign: 0 place it (+56 = 0x01080042, mode +12 to +60, page +8 to +8, 12
// frames, state 2); 1 wait for the page or mode to change (12 frames, state 3); 2 slide in (X - 20 a frame, then
// 1); 3 slide out (X + 20, then 0). Then drawn (0x0602f0dc).
void f_0602f02c(uint, uint task) {
    switch (task_state(task)) {
    case 0:
        G<uint>(task + 56) = 0x01080042u;
        G<int>(task + 4) = 12;
        G<int>(task + 60) = G<std::int8_t>(kChoice + 12);
        G<int>(task + 8) = G<std::int8_t>(kChoice + 8);
        set_task_state(task, 2);
        break;
    case 1:
        if (G<int>(task + 8) != G<std::int8_t>(kChoice + 8) || G<int>(task + 60) != G<std::int8_t>(kChoice + 12)) {
            G<int>(task + 4) = 12;
            set_task_state(task, 3);
        }
        break;
    case 2: slide(task, -20, 1); break;
    case 3: slide(task, 20, 0); break;
    default: unported(G<uint>(0x0602f04c + std::uint32_t(task_state(task)) * 4));
    }
    f_0602f0dc(task);
}

// 0x0602f0dc: draw Records task 1's sprites (0x06018360) from the list for its values (at 0x0602F140: page 4 the
// list at +36; else mode 5 +0, 6 +12, 7 +24, other +36, or +56 with bit 2 of 0x06040062): a count, then per sprite
// its record and its X / Y offsets (16-bit), drawn at depth (count left) << 16.
void f_0602f0dc(uint task) {
    std::uint32_t list = 0x0602f140;
    if (G<int>(task + 8) == 4) {
        list += 36;
    } else {
        const std::int32_t mode = G<int>(task + 60);
        if (mode == 6) list += 12;
        else if (mode == 7) list += 24;
        else if (mode != 5) {
            list += 36;
            if ((G<byte>(0x06040062) & 4) != 0) list += 20;
        }
    }
    std::uint32_t count = G<uint>(list);
    list += 4;
    do {
        const std::uint32_t pos = offset(G<uint>(task + 56), G<short>(list + 4), G<short>(list + 6));
        f_06018360(pos, G<uint>(list), std::int32_t(count << 16));
        list += 8;
    } while (--count != 0);
}

// 0x0602f194: Records task 2, the laps sign: 0 place it (+56 = 0x010C0053, 12 frames, state 3, or 1 on page 4 with
// laps 4), the course +11 to +60; 1 while not page 4 / laps 4: X + 0xF0, 24 frames, state 3; 2 wait for that or a
// course change (12 frames, state 4); 3 slide in (X - 20, then 2); 4 slide out (X + 20, then 0). Then drawn
// (0x0602f280).
void f_0602f194(uint, uint task) {
    const bool laps4 = G<std::int8_t>(kChoice + 8) == 4 && G<std::int8_t>(kChoice + 9) == 4;
    switch (task_state(task)) {
    case 0:
        G<int>(task + 4) = 12;
        G<uint>(task + 56) = 0x010c0053u;
        set_task_state(task, laps4 ? 1 : 3);
        G<int>(task + 60) = G<std::int8_t>(kChoice + 11);
        break;
    case 1:
        if (!laps4) {
            G<uint>(task + 56) = G<uint>(task + 56) + 0x00f00000u;
            G<int>(task + 4) = 24;
            set_task_state(task, 3);
        }
        break;
    case 2:
        if (laps4 || G<int>(task + 60) != G<std::int8_t>(kChoice + 11)) {
            G<int>(task + 4) = 12;
            set_task_state(task, 4);
        }
        break;
    case 3: slide(task, -20, 2); break;
    case 4: slide(task, 20, 0); break;
    default: unported(G<uint>(0x0602f1c0 + std::uint32_t(task_state(task)) * 4));
    }
    f_0602f280(task);
}

// 0x0602f280: draw Records task 2's sprite: the course's (table at 0x0602F2A4 by +60 - 4) at +56, depth 0x100.
void f_0602f280(uint task) {
    f_06018360(G<uint>(task + 56), G<uint>(0x0602f2a4 + std::uint32_t(G<int>(task + 60) - 4) * 4), 0x100);
}

// 0x0602f2b4: Records task 3, the list scroll (+56, copied to the scroll word 0x060AA870) and its arrows: 0 start
// at 0 (state 1); 1 with the held pad 0x060AA990: above the top the up arrow blinks (0x0602f394) and up (0x48)
// starts 8 frames up (state 3); unless page 5 or at the bottom (48, or 176 with laps 4) the down arrow blinks and
// down (0x90) starts 8 frames down (state 2); 2 scroll down 2 a frame with the arrow lit; 3 up likewise.
void f_0602f2b4(uint, uint task) {
    std::int32_t scroll = G<int>(task + 56);
    std::int32_t frames = G<int>(task + 60);
    const auto step = [&](std::int32_t d) {
        scroll += d;
        if (--frames == 0) set_task_state(task, 1);
    };
    switch (task_state(task)) {
    case 0:
        scroll = 0;
        frames = 0;
        set_task_state(task, 1);
        [[fallthrough]];
    case 1:
    case 4: {
        const std::uint32_t pad = G<ushort>(0x060aa990);
        if (scroll > 0 && (pad & 0x90) == 0) {
            f_0602f394(0xffacfffeu, 0x060485e8, 16);
            if ((pad & 0x48) != 0) {
                frames = 8;
                set_task_state(task, 3);
                f_06018360(0xffacfffeu, 0x060485e8, 0x10000);
                step(-2);
                break;
            }
        }
        if (G<std::int8_t>(0x06040048) == 5) break;
        frames = 8;
        const std::int32_t bottom = G<std::int8_t>(0x06040049) == 4 ? 176 : 48;
        if (scroll == bottom || (pad & 0x48) != 0) break;
        f_0602f394(0xffac005au, 0x06048620, 17);
        if ((pad & 0x90) == 0) break;
        set_task_state(task, 2);
        f_06018360(0xffac005au, 0x06048620, 0x20000);
        step(2);
        break;
    }
    case 2:
        f_06018360(0xffac005au, 0x06048620, 0x20000);
        step(2);
        break;
    case 3:
        f_06018360(0xffacfffeu, 0x060485e8, 0x10000);
        step(-2);
        break;
    default: unported(G<uint>(0x0602f2e4 + std::uint32_t(task_state(task)) * 4));
    }
    G<int>(task + 56) = scroll;
    G<int>(task + 60) = frames;
    G<short>(0x060aa870) = short(scroll);
}

// 0x0602f394: a scroll arrow `sprite` (r5) at `pos` (r4), depth `z` << 16 (r6), shown in the blink's lit half
// (bit 4 of 0x060A8C38).
void f_0602f394(uint pos, uint sprite, int z) {
    if (((G<byte>(0x060a8c38) >> 4) & 1) != 0) f_06018360(pos, sprite, z << 16);
}

// 0x0602f404: pack the entries at `param_1` (pairs of longwords) into 5-byte entries at 0x060EEC00, copy the
// 0x302-longword table at 0x06041E20, the option bytes at 0x06040062 (first one masked with 0x16) and the 14 bytes
// at 0x06042A38 after them, then store the checksum.
undefined4 f_0602f404(Ptr<int> param_1) {
    std::uint32_t src = param_1.addr;
    std::uint32_t out = kRecord;
    for (int n = 0x180; n != 0; --n) {
        std::uint32_t a = G<std::uint32_t>(src);
        const std::uint32_t b = G<std::uint32_t>(src + 4);
        src += 8;
        a += ((b & 0x70000000) >> 8) << 1;  // bits 28-30 of b to bits 21-23 of a
        G<std::uint8_t>(out + 0) = std::uint8_t(a >> 16);
        G<std::uint8_t>(out + 1) = std::uint8_t(a >> 8);
        G<std::uint8_t>(out + 2) = std::uint8_t(a);
        // 5-5-5 colour-like packing: bits 16-20, 8-12, 0-4 of b, and bit 24 as the top bit.
        const std::uint32_t c = ((b & 0x00ff0000) >> 6) + ((b & 0x0000ff00) >> 3) + (b & 0xff) + ((b & 0x01000000) >> 9);
        G<std::uint8_t>(out + 3) = std::uint8_t(c >> 8);
        G<std::uint8_t>(out + 4) = std::uint8_t(c);
        out += 5;
    }
    f_0601d694(P<undefined4>(0x06041e20), P<undefined4>(0x060ef380), 0x302);
    G<std::uint8_t>(0x060eff88) = std::uint8_t(G<std::uint8_t>(0x06040062) & 0x16);
    for (std::uint32_t i = 1; i <= 0x21; ++i) G<std::uint8_t>(0x060eff88 + i) = G<std::uint8_t>(0x06040062 + i);
    const undefined4 r = undefined4(f_0601d674(P<char>(0x06042a38), P<char>(0x060effaa), 0xe));
    G<std::uint32_t>(kChecksum) = record_sum();
    return r;
}

// 0x0602f4e4: unpack the record at 0x060EEC00 (the inverse of 0x0602f404) into 0x06041220, 0x06041E20, the option
// bytes at 0x06040062 and 0x06042A38; then merge bits 0-2 of 0x06042A40 into the first option byte (bits 5-7).
int f_0602f4e4() {
    std::uint32_t in = kRecord;
    std::uint32_t out = kEntries;
    for (int n = 0x180; n != 0; --n) {
        const std::uint32_t b0 = G<std::uint8_t>(in), b1 = G<std::uint8_t>(in + 1), b2 = G<std::uint8_t>(in + 2);
        const std::uint32_t u = (std::uint32_t(G<std::uint8_t>(in + 3)) << 8) + G<std::uint8_t>(in + 4);
        in += 5;
        G<std::uint32_t>(out) = b2 + (b1 << 8) + ((b0 & 0x1f) << 16);
        G<std::uint32_t>(out + 4) = ((u & 0x7c00) << 6) + ((u & 0x3e0) << 3) + (u & 0x1f) + ((u & 0x8000) << 9) +
                                    (((b0 & 0xe0) >> 1) << 24);
        out += 8;
    }
    f_0601d694(P<undefined4>(0x060ef380), P<undefined4>(0x06041e20), 0x302);
    f_0601d674(P<char>(0x060eff88), P<char>(0x06040062), 0x22);
    f_0601d674(P<char>(0x060effaa), P<char>(0x06042a38), 0xe);  // source left by the copy before
    const int bits = int(G<std::int8_t>(0x06042a40)) << 5;
    G<std::uint8_t>(0x06040062) = std::uint8_t(G<std::uint8_t>(0x06040062) | bits);
    return bits;
}

// 0x0602f5bc: check the record's checksum: 0 when it matches, else 99.
undefined4 f_0602f5bc() { return record_sum() == G<std::uint32_t>(kChecksum) ? 0 : 99; }

// 0x0602f5e8: check the ghost data at 0x002C0000: four 0x3D00-byte blocks, each in use when its first longword
// (the checksum: 9 + the sum of the block's other longwords) is not 0. 0 when all in use match, else 99.
undefined4 f_0602f5e8() {
    undefined4 result = 0;
    for (std::uint32_t block = 0x002c0000, n = 0; n < 4; ++n, block += 0x3d00) {
        const std::uint32_t stored = G<std::uint32_t>(block);
        if (stored == 0) continue;
        std::uint32_t sum = 9;
        for (std::uint32_t i = 1; i < 0x3d00 / 4; ++i) sum += G<std::uint32_t>(block + 4 * i);
        if (sum != stored) result = 99;
    }
    return result;
}

namespace {

// The save-check scene's state (0x06042A30, GBR in the SH-2 code): +0 state, +1 the state a message's button
// returns to, +2 / +3 what to do with the records and the ghost data at the end, +4 the Yes/No choice (1 = Yes),
// +5 set once the check has run, +6 (0x06042A36) set while the cartridge is being checked.
constexpr std::uint32_t kCheck = 0x06042a30;
Ref<std::uint8_t> check_byte(std::uint32_t i) { return G<std::uint8_t>(kCheck + i); }

constexpr std::uint32_t kFlags = 0x060aa803;

char backup(char command, std::uint32_t data = 0) { return f_06034614(0, 0, data, command); }

// The Yes/No prompt's two words (VDP2 names at 0x25E3892E / 0x25E3893E): the chosen one in palette 0x3000.
void show_choice(bool yes) {
    f_0602fee0(0x25e3892e, 0x0602f7f0, yes ? 0x3000 : 0);
    f_0602fee0(0x25e3893e, 0x0602f7f4, yes ? 0 : 0x3000);
}

// One block of the scene's state code, at its SH-2 address; returns the block it branches to within the same
// frame, or 0 at the frame's end (0x0602F6A6). `pad` is the presses read at the start of the frame.
std::uint32_t save_check_block(std::uint32_t at, std::uint16_t pad) {
    auto b = [](std::uint32_t i) { return check_byte(i); };
    auto message_wait = [&](std::uint8_t back) {  // show the message, wait for a button, then state `back`
        b(0) = 4;
        b(1) = back;
        return 0x0602f790u;
    };
    auto prompt = [&](std::uint8_t back) {  // the Yes/No prompt with Yes chosen, answered in state `back`
        b(0) = 5;
        f_0602fee0(0x25e3892e, 0x0602f7f0, 0x3000);
        b(1) = back;
        return 0x0602f79eu;
    };
    switch (at) {
    case 0x0602f6d0:  // 0: start
        b(0) = 6;
        return 0x0602f7f8;
    case 0x0602f6d6:  // 1: done
        G<std::uint8_t>(kFlags) |= 2;
        return 0;
    case 0x0602f6e2:  // 2: finish: the records (+2) and the ghost data (+3)
        f_0602fb7c();
        f_0602f4e4();
        if (b(3) != 2) {
            f_0601d6bc(0, 0x002c0000, 0x3d00);
            odd_pad_clear(0x002c0000, 0x3d00 * 4);  // (D0007)
            for (std::uint32_t n = 0; n < 4; ++n) G<std::uint32_t>(0x002c0004 + n * 0x3d00) = 0x00041000;
            if (b(3) == 3) b(3) = 2;
        }
        G<std::uint8_t>(kFlags) |= 2;
        b(0) = 1;
        b(5) = 1;
        return 0;
    case 0x0602f788:  // 3: leave the game (the BIOS's CD player), then as 4
        f_06036084(0);
        [[fallthrough]];
    case 0x0602f790:  // 4: a message: A, B or C goes on
        if (pad & 0x600) b(0) = b(1);
        return 0;
    case 0x0602f79e:  // 5: the Yes/No prompt: left / right choose, A B C answer
        if (pad & 0x4000) {
            show_choice(true);
            b(4) = 1;
        }
        if (pad & 0x8000) {
            show_choice(false);
            b(4) = 0;
        }
        if (pad & 0xe00) b(0) = b(1);
        return 0;
    case 0x0602f7f8:  // 6: the internal memory unformatted? ask to format it
        if (backup(0) == 1) return prompt(7);
        b(0) = 8;
        return 0x0602f87a;
    case 0x0602f848: {  // 7: format the internal memory?
        if (b(4) == 0) {
            f_0602fdec(2);
            return message_wait(3);
        }
        return message_wait(backup(1) == 1 ? 3 : 8);
    }
    case 0x0602f87a:  // 8: the cartridge unformatted? ask to format it
        if (backup(10) == 1) return prompt(9);
        b(0) = 10;
        return 0x0602f8de;
    case 0x0602f8a0:  // 9: format the cartridge?
        if (G<std::uint8_t>(0x06042a34) == 0) {
            f_0602fdec(18);
        } else {
            if (backup(11) != 1) return message_wait(10);
            f_0602fdec(7);
        }
        return message_wait(3);
    case 0x0602f8de: {  // 10: the records from the cartridge
        b(6) = 1;
        const char r = backup(20, 0x060eec00);
        if (r == 0) {
            b(0) = 19;
            b(6) = 0;
            b(3) = 1;
            b(2) = 1;
            return 0x0602fac4;
        }
        if (r == 1) {
            b(0) = 11;
            return 0x0602f922;
        }
        if (r == 2) {
            b(0) = 13;
            return 0x0602f9c2;
        }
        return message_wait(18);
    }
    case 0x0602f922: {  // 11: the records from the internal memory
        const char r = backup(21, 0x060eec00);
        if (r == 0 || r == 1) {
            b(0) = 2;
            b(2) = r == 0 ? 0 : 2;
            b(3) = 1;
            return 0x0602f6e2;
        }
        if (r == 2) return prompt(12);
        b(2) = 2;
        b(3) = 1;
        return message_wait(2);
    }
    case 0x0602f99c:  // 12: go on without saving?
        if (b(4) == 1) {
            b(0) = 2;
            b(2) = 2;
            b(3) = 0;
            return 0x0602f6e2;
        }
        f_0602fdec(10);
        return message_wait(3);
    case 0x0602f9c2: {  // 13: room on the cartridge?
        const char r = backup(30);
        if (r == 0) {
            b(0) = 18;
            return 0x0602fa8e;
        }
        b(1) = std::uint8_t(r);  // (the SH-2 code also loads 14 into r2, unused)
        [[fallthrough]];
    }
    case 0x0602f9d8: {  // 14: the records from the internal memory, with messages
        const char r = backup(31, 0x060eec00);
        if (r == 0) return prompt(17);
        if (r == 1) return prompt(15);
        if (r == 2) return prompt(16);
        b(2) = 2;
        b(3) = 1;
        return message_wait(2);
    }
    case 0x0602fa40:  // 15
        if (b(4) == 0) break;
        b(0) = 2;
        b(2) = 2;
        b(3) = 1;
        return 0x0602f6e2;
    case 0x0602fa66:  // 16
        if (b(4) == 0) break;
        b(0) = 2;
        b(2) = 2;
        b(3) = 0;
        return 0x0602f6e2;
    case 0x0602fa7a:  // 17
        if (b(4) == 0) break;
        b(0) = 2;
        b(2) = 0;
        b(3) = 1;
        return 0x0602f6e2;
    case 0x0602fa8e: {  // 18: the records from the internal memory, no messages
        b(3) = 1;
        const char r = backup(40, 0x060eec00);
        if (r == 0 || r == 1) {
            b(0) = 19;
            b(2) = r == 0 ? 1 : 3;
            return 0x0602fac4;
        }
        b(2) = 3;
        return message_wait(19);
    }
    case 0x0602fac4: {  // 19: the ghost data from the cartridge
        f_0602fb7c();
        if (G<std::uint8_t>(0x06042a36) != 0) {
            f_0602f4e4();
            f_0602fc40(0, 0, 0, 0);
        }
        const char r = backup(41, 0x002c0000);
        if (r == 0 || r == 1) {
            b(0) = 2;
            b(3) = r == 0 ? 2 : 3;
            return 0x0602f6e2;
        }
        if (r == 2) return prompt(20);
        b(3) = 3;
        return message_wait(2);
    }
    case 0x0602fb2a:  // 20
        if (b(4) == 1) {
            b(0) = 2;
            b(3) = 1;
            return 0x0602f6e2;
        }
        f_0602fdec(15);
        return message_wait(3);
    default: sat::fatal("save-check scene: no block at this address");
    }
    // 15-17 with No chosen (0x0602FA54): message 13, then quit.
    f_0602fdec(13);
    return message_wait(3);
}

}  // namespace

// 0x0602f64e: the save-check scene after Start on the title (next scene 0x06022894). Sets up the palette cycle at
// 0x060E4000, then once a frame: the presses, the state's code (table of 16-bit offsets from 0x0602F6D0 at
// 0x0602F624, by the state at 0x06042A30), the palette cycle (0x0602ef68) and the frame wait (state 0x2E), until a
// state sets bit 1 of 0x060AA803. It checks the internal memory and the cartridge (formatting them on request),
// loads the records (cartridge first) and the ghost data, with messages and Yes/No prompts on the way.
void f_0602f64e() {
    G<uint>(0x060a001c) = 0x06022894u;  // next scene
    G<ushort>(0x060aa994) = 0;
    constexpr std::uint32_t c = 0x060e4000;
    G<uint>(c + 4) = 0x060b8000u;
    G<uint>(c + 8) = 0x060b8200u;
    G<uint>(c + 12) = 0x060b8600u;
    G<uint>(c + 16) = 0x40u;
    G<uint>(c + 20) = 0u;
    G<uint>(c + 24) = 0x060b8400u;
    G<uint>(c + 28) = 0u;
    if (check_byte(5) != 1) G<ushort>(kCheck) = 0;
    for (;;) {
        const std::uint16_t pad = G<ushort>(0x060aa994);
        G<ushort>(0x060aa994) = 0;
        const std::uint32_t state = check_byte(0);
        std::uint32_t at = 0x0602f6d0u + std::uint32_t(std::int32_t(G<short>(0x0602f624 + state * 2)));
        while (at != 0) at = save_check_block(at, pad);
        f_0602ef68(0x060e4000);
        f_0600521c(0x2e);
        if (G<std::uint8_t>(kFlags) & 2) {
            f_06005560();
            G<std::uint8_t>(kFlags) &= 0xfd;
            return;
        }
    }
}

// 0x0602fb7c: when the records action (+2 of 0x06042A30) is 2 or more, take 2 off it and build the default record
// (0x0602fb8c).
void f_0602fb7c() {
    if (std::int8_t(check_byte(2).get()) < 2) return;
    check_byte(2) = std::uint8_t(check_byte(2) - 2);
    f_0602fb8c();
}

// 0x0602fb8c: build the default record: pack the default entries at 0x0029EA98, clear the 0x302-longword table,
// the first option byte, and set the default settings (0x060EFFAA-0x060EFFB7); with bit 9 of the long at +4 of the
// structure pointed to by 0x060AA960, byte 0x060EFFB2 is 1.
undefined4 f_0602fb8c() {
    f_0602f404(P<int>(0x0029ea98));
    for (std::uint32_t a = 0x060eff88; a != 0x060ef380;) {
        a -= 4;
        G<std::uint32_t>(a) = 0;
    }
    G<std::uint8_t>(0x06040062) = 0;
    G<std::uint16_t>(0x060effaa) = 0x101;
    G<std::uint32_t>(0x060effac) = 0x00010000;
    G<std::uint32_t>(0x060effb0) = 6;
    G<std::uint32_t>(0x060effb4) = 0x00010203;
    // 0x060AA960 points at the SMPC status copy (its +4: SMEM). At a cold start this runs before the peripheral
    // set-up (0x060052b4) stores the pointer, so it is still 0 and the game reads longword 4 of the BIOS ROM: the
    // reset stack pointer (vector 1), with bit 9 clear. The port does not map the ROM (sat/bios.h).
    const std::uint32_t status = G<std::uint32_t>(0x060aa960);
    const std::uint32_t smem = status != 0 ? G<std::uint32_t>(status + 4) : sat::bios_rom_vector(1);
    if ((smem & 0x200) == 0) return 0x200;
    G<std::uint8_t>(0x060effb2) = 1;
    return 1;
}

// 0x0602fbf8: load the backup record (0x06034c04; defaults when that fails), unpack it, copy the two 0x44-longword
// tables from 0x0029F698 / 0x0029F7A8 to 0x06041000 / 0x06041110 and clear 0x06042A30 / 0x06042A34.
undefined4 f_0602fbf8() {
    if (f_06034c04(0x06042a00, 0x06046a00, kRecord) != 0) f_0602fb8c();
    f_0602f4e4();
    f_0601d694(P<undefined4>(0x0029f698), P<undefined4>(0x06041000), 0x44);
    const undefined4 r = f_0601d694(P<undefined4>(0x0029f7a8), P<undefined4>(0x06041110), 0x44);
    G<undefined4>(0x06042a30) = 0;
    G<undefined4>(0x06042a34) = 0;
    return r;
}

// 0x0602fc40: save the backup record when a save is pending (0x06042A33 above 0): pack it (0x0602f404 from
// 0x06041220), then write it (0x06034d68, 0x060EEC00, the device 0x06042A32). Returns what it last got in r0.
int f_0602fc40(undefined4, undefined4, undefined4, undefined4) {
    f_06017bac();
    const int pending = G<std::int8_t>(0x06042a33);
    if (pending <= 0) return pending;
    f_0602f404(P<int>(0x06041220));
    return f_06034d68(0x060eec00, undefined1(G<std::int8_t>(0x06042a32)));
}

// 0x0602fcb4: in mode 4, keep the ghost of a new best time: when the time 0x060B058C beats the course's ghost block
// (0x002C0000 + 0x3D00 x 0x060AA87E; its time at +4), the block gets the times 0x060B058C..0x060B0598 (+4..+16), the
// transmission, 0x060AA811 and the car (+20..+22), the recording (0xF26 longwords from 0x002CF800 to +104), the
// splits (18 longwords of 0x060AA400 to +32), the five bytes 0x060AA817.. (+24) and its checksum (+0: 9 plus the
// 0xF3F longwords after it); with 0x06042A33 = 2 it is saved (0x06034f40). Returns r0 (the mode when nothing).
int f_0602fcb4() {
    f_06017bac();
    const int mode = G<short>(0x060aa860);
    if (mode != 4) return mode;
    const std::uint32_t ghost = 0x002c0000 + std::uint32_t(G<ushort>(0x060aa87e)) * 0x3d00;
    const std::int32_t time = G<int>(0x060b058c);
    const std::int32_t best = G<int>(ghost + 4);
    if (time >= best) return best;
    G<int>(ghost + 4) = time;
    G<uint>(ghost + 8) = G<uint>(0x060b0590).get();
    G<uint>(ghost + 12) = G<uint>(0x060b0594).get();
    G<uint>(ghost + 16) = G<uint>(0x060b0598).get();
    G<byte>(ghost + 20) = G<byte>(0x060aa80a).get();
    G<byte>(ghost + 21) = G<byte>(0x060aa811).get();
    G<byte>(ghost + 22) = G<byte>(0x060aa809).get();
    f_0601d694(P<undefined4>(0x002cf800), P<undefined4>(ghost + 104), 0xf26);
    odd_pad_copy(0x002cf800, ghost + 104, 0xf26 * 4);  // (the odd steps' pad words go with it; D0007)
    f_0601d694(P<undefined4>(0x060aa400), P<undefined4>(ghost + 32), 18);
    for (std::uint32_t i = 0; i < 5; ++i) G<byte>(ghost + 24 + i) = G<byte>(0x060aa817 + i).get();
    std::uint32_t sum = 9;
    for (std::uint32_t i = 0; i < 0xf3f; ++i) sum += G<uint>(ghost + 4 + i * 4);
    G<uint>(ghost) = sum;
    const int save = G<std::int8_t>(0x06042a33);
    if (save != 2) return save;
    return f_06034f40(0x002c0000);
}

// 0x0602fdec: the backup memory message `message` (1-based; text pointers at 0x0029F8B8): the display off
// (0x06004600, 0x060183d4), colour offset A (0x25F800F8.. = 0x600, 2, 0), the BACKUP set (disc file BACKUP.DAT,
// list 0x0602FE44, bias 0x038A6900; or the cartridge) unpacked from the list 0x0602FDA4, the word 0x25E7FFFC =
// 0xA555, the display on (0x0600553c), the text at 0x25E3830A (0x0602fee0, attribute 0); then 0x06042A34 = 1 and
// 0x060AA994 = 0. Returns 1.
undefined4 f_0602fdec(int message) {
    f_06004600();
    f_060183d4();
    G<undefined2>(0x25f800f8) = 0x600;
    G<undefined2>(0x25f800fa) = 2;
    G<undefined2>(0x25f800fc) = 0;
    std::uint32_t bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(0x0602fe44);
        bias = 0x038a6900;
    }
    f_0602d370(f_0602d330(f_0602d2b8(0x0602fda4, bias), bias));
    G<undefined2>(0x25e7fffc) = 0xa555;
    f_0600553c();
    f_0602fee0(0x25e3830a, G<uint>(0x0029f8b8 + std::uint32_t(message - 1) * 4), 0);
    G<byte>(0x06042a34) = 1;
    G<undefined2>(0x060aa994) = 0;
    return 1;
}

// 0x0602fee0: write the text `text` (r5, ended by 0) as 16-bit VDP2 pattern names from `dst` (r4): each character's
// glyph from the table at 0x0602FF24 (by character - 32) gives the name (glyph + 2) * 2 + `attr` (r6) and, a row
// below (+128 bytes), that + 82; glyph -1 is a space (skip a name), -2 a new line (+0x100 bytes from the line's
// start).
void f_0602fee0(uint dst, uint text, uint attr) {
    std::uint32_t line = dst;
    for (;;) {
        const std::int32_t c = G<std::int8_t>(text);
        text += 1;
        if (c == 0) return;
        const std::int32_t glyph = G<std::int8_t>(0x0602ff24 + std::uint32_t(c - 32));
        if (glyph == -2) {
            line += 0x100;
            dst = line;
            continue;
        }
        if (glyph != -1) {
            const std::uint32_t name = std::uint32_t(glyph + 2) * 2 + attr;
            G<ushort>(dst) = ushort(name);
            G<ushort>(dst + 128) = ushort(name + 82);
        }
        dst += 2;
    }
}

namespace {
constexpr std::uint32_t kScene = 0x060a001c;
constexpr std::uint32_t kState = 0x060a8c60;    // byte: the name entry's state (jump table at 0x060304D4)
constexpr std::uint32_t kFade = 0x060a8c28;     // longword: the colour offset level
constexpr std::uint32_t kCount = 0x060a8c30;    // longword: the wheel's turn within a letter, or a frame count
constexpr std::uint32_t kAngle = 0x060a8c64;    // longword: the wheel's angle
constexpr std::uint32_t kCurrent = 0x060a8c68;  // longword: the letter slot facing the player
constexpr std::uint32_t kLetter = 0x060a8c6c;   // signed byte: the name letter being entered (0..3)
constexpr std::uint32_t kStep = 0x060a8c6d;     // signed byte: the entered letter's animation step (11: done)
constexpr std::uint32_t kWound = 0x060a8c6e;    // byte: the wheel was turned back to the end mark
constexpr std::uint32_t kWheel = 0x060e4400;    // 29 letter slots of 0x80 bytes (+72 the slot after, +76 before)
constexpr std::uint32_t kClock = 0x060e5280;    // the clock's slot (0x06030ff4)
constexpr std::uint32_t kName = 0x060e5300;     // 4 entered-letter slots of 0x80 bytes (the letter at +70)

// The colour offset of all screens (VDP2 COAR / COAG / COAB).
void set_offset(std::int32_t v) {
    G<short>(0x25f80114) = short(v);
    G<short>(0x25f80116) = short(v);
    G<short>(0x25f80118) = short(v);
}

// The wheel turned one letter: the slot facing the player gets +68 = 1, its neighbour (`link`: +72 the slot after
// it, +76 the one before, around the wheel) +68 = 2 and becomes the current one.
std::uint32_t turn_wheel(std::uint32_t link) {
    const std::uint32_t old = G<uint>(kCurrent);
    G<short>(old + 68) = 1;
    const std::uint32_t now = G<uint>(old + link);
    G<short>(now + 68) = 2;
    G<uint>(kCurrent) = now;
    return now;
}

// The current letter slot of the entered name (0x060E5300 + 0x80 x `letter`, the byte shifted as the SH-2 does).
std::uint32_t name_slot(std::int8_t letter) { return kName + ((std::uint32_t(std::int32_t(letter)) << 8) >> 1); }

// 0x060304f0: state 0, the fade-in: the colour offset from 0xFF down by 10 a frame; at 0, state 1.
void name_state0() {
    f_06017b90(0x06031714);
    f_0601bb02(kWheel, 29);
    std::int32_t v = G<int>(kFade) - 10;
    if (v < 0) {
        G<byte>(kState) = 1;
        v = 0;
    }
    set_offset(v);
    G<int>(kFade) = v;
}

// 0x06030522: state 1, choosing letters. Left / right (bits 15 / 14 of 0x060AA990; with bit 2 of 0x060AA803 the
// analogue 0x060AA99C past a dead zone of 0x40) turn the wheel, 0xE0 a frame (0x40 steps analogue); 0x8D4 turns a
// letter (sound 2). Let go, the wheel runs on by 0x60 (0x40) to the next letter. Once still on a letter (or while a
// letter animates), a press of 0x0E00 (0x060AA994) enters the facing letter (the 4th only on the end marks
// 0x060E5180 / 0x060E5200): its slot gets 0x0603177c and steps on; 0x0100 takes the last letter back (sound 3).
// With all three letters entered and the wheel not yet wound back, state 2. Letter step 11 ends the entry (state 3).
void name_state1() {
    f_06017b90(0x06031714);
    f_0601bb02(kWheel, 29);
    if (G<std::int8_t>(kStep) == 8) G<std::int8_t>(kStep) = 9;
    std::int32_t step, push;
    if ((G<byte>(0x060aa803) & 4) != 0) {
        step = 0x40;
        push = (std::int32_t(G<byte>(0x060aa99c)) - 127) * 5 >> 1;
        if (push > 0) {
            if (push < 0x40) push = 0;
        } else if (push > -0x40) {
            push = 0;
        }
    } else {
        step = 0x60;
        push = 0;
        const std::uint32_t held = G<ushort>(0x060aa990);
        if ((held & 0x8000) != 0) push = -0xe0;
        if ((held & 0x4000) != 0) push = 0xe0;
    }
    bool still = false;
    if (G<std::int8_t>(kStep) > 0) {
        still = true;
    } else if (G<std::int8_t>(kLetter) == 3 && G<byte>(kWound) == 0) {
        G<byte>(kState) = byte(G<byte>(kState) + 1);
        still = true;
    } else {
        std::int32_t pos = G<int>(kCount);
        std::int32_t add;
        if (push == 0 && pos != 0) {
            add = pos > 0 ? step : -step;
            pos += add;
            G<int>(kCount) = pos;
            if (add > 0 ? pos >= 0x8d4 : pos <= -0x8d4) {
                turn_wheel(add > 0 ? 76 : 72);
                f_06016fbc(2);
                pos = 0;
                G<int>(kCount) = pos;
            }
        } else {
            add = push;
            pos += push;
            G<int>(kCount) = pos;
            if (push <= 0) {
                if (pos < -0x8d4) {
                    pos += 0x8d4;
                    G<int>(kCount) = pos;
                    turn_wheel(72);
                    f_06016fbc(2);
                }
            } else if (pos > 0x8d4) {
                pos -= 0x8d4;
                G<int>(kCount) = pos;
                turn_wheel(76);
                f_06016fbc(2);
            }
        }
        const std::int32_t angle = G<int>(kAngle) + add;
        G<int>(kAngle) = angle;
        if (G<std::int8_t>(kLetter) == 3 && (angle < -0xf730 || angle > -0xee5c)) {
            pos = 0;
            G<int>(kCount) = pos;
        }
        if (pos == 0) {
            G<int>(kAngle) = -G<int>(G<uint>(kCurrent) + 28);
            still = true;
        }
    }
    if (still) {
        const std::int8_t letter = G<std::int8_t>(kLetter);
        std::uint32_t slot = name_slot(letter);
        const std::uint32_t pressed = G<ushort>(0x060aa994);
        const std::uint32_t current = G<uint>(kCurrent);
        if (G<std::int8_t>(kStep) == 0 && (pressed & 0xe00) != 0 &&
            (letter != 3 || current == 0x060e5180 || current == 0x060e5200)) {
            G<uint>(slot) = 0x0603177cu;
            G<std::int8_t>(kLetter) = std::int8_t(letter + 1);
            G<std::int8_t>(kStep) = 1;
        } else if (G<std::int8_t>(kStep) <= 0 && (pressed & 0x100) != 0 && letter != 0) {
            slot -= 0x80;
            G<int>(slot + 56) = 0;
            G<int>(slot + 60) = 0x1e00;
            G<short>(slot + 68) = 4;
            G<std::int8_t>(kLetter) = std::int8_t(letter - 1);
            G<std::int8_t>(kStep) = std::int8_t(G<std::int8_t>(kStep) - 1);
            f_06016fbc(3);
        }
    }
    f_0601bb02(kClock, 1);
    f_0601bb02(kName, 4);
    if (G<std::int8_t>(kStep) == 11) {
        G<int>(kCount) = 0;
        G<byte>(kState) = 3;
    }
}

// 0x06030aea: state 2, the wheel winds a letter a frame back to the end mark (sound 2 on the even slots), then
// state 1 again with 0x060A8C6E set.
void name_state2() {
    f_06018634();
    f_06017b90(0x0601864a);
    f_06017b90(0x06031714);
    f_0601bb02(kWheel, 29);
    std::int32_t angle = G<int>(kAngle);
    std::uint32_t now;
    if (angle >= -0x7b98) {
        angle += 0x8d4;
        now = turn_wheel(76);
        G<int>(kAngle) = angle;
        if (((now & 0x7fffffffu) >> 7 & 1) == 0) f_06016fbc(2);
        if (angle > 0x8cc) G<byte>(kState) = 1;
    } else {
        angle -= 0x8d4;
        now = turn_wheel(72);
        G<int>(kAngle) = angle;
        if (((now & 0x7fffffffu) >> 7 & 1) == 0) f_06016fbc(2);
        if (angle < -0xee5c) G<byte>(kState) = 1;
    }
    f_0601bb02(kName, 4);
    G<byte>(kWound) = 1;
}

// 0x06030940: state 3, the name is in: 18 frames on, the name (the player's transmission and car bits as 0x0602e8ea,
// the three letters +70 + 1) through the replacement list (0x06030cb8) into the new entries (0x060A8C70 /
// 0x060A8C74, and 0x060A8C78 / 0x060A8C7C), the backup save (0x0602fc40) and state 4.
void name_state3() {
    if ((G<short>(0x060aa860) & 4) != 0) {
        f_0601bb02(kName, 4);
        f_06017b90(0x06031714);
    }
    const std::int32_t n = G<int>(kCount) + 1;
    G<int>(kCount) = n;
    if (n != 18) return;
    std::uint32_t info = std::uint32_t((G<char>(0x060aa811) * 4 + G<char>(0x060aa80a)) * 16 + G<char>(0x060aa809));
    for (std::uint32_t i = 0; i < 3; ++i)
        info = (info << 8) + std::uint32_t(std::int32_t(G<short>(kName + 0x46 + i * 0x80)) + 1);
    info = f_06030cb8(info);
    if (G<int>(0x060a8c70) > 0) {
        G<uint>(G<uint>(0x060a8c70)) = info;
        G<uint>(G<uint>(0x060a8c74)) = info;
    }
    if (G<int>(0x060a8c78) > 0) {
        G<uint>(G<uint>(0x060a8c78)) = info;
        G<uint>(G<uint>(0x060a8c7c)) = info;
    }
    f_0602fc40(0, 0, 0, 0);
    G<byte>(kState) = 4;
}

// 0x06030a08: state 4. Modes 4-7: state 6 with the fade level 0. The others close the window over 8 frames (VDP2
// window 0x25F80108 / 0x25F8010A from frame 18 on); at frame 26: BGON = 0x11, the name screen's two blocks cleared
// (0x0601d986), the scroll values (0x060AA86C.. and VDP2 0x25F80080.. / 0x25F80090..), the best-times screen
// (0x060051fc, with interrupts enabled on the SH-2) and state 5.
void name_state4() {
    if ((std::uint32_t(std::int32_t(G<short>(0x060aa860))) >> 2) == 1) {
        G<byte>(kState) = 6;
        G<int>(kFade) = 0;
        f_0601bb02(kName, 4);
        f_06017b90(0x06031714);
        return;
    }
    const std::int32_t n = G<int>(kCount) + 1;
    G<int>(kCount) = n;
    const std::int32_t w = (n - 18) * 4 - 2;
    G<short>(0x25f8010a) = short(w);
    G<short>(0x25f80108) = short(w << 8);
    if (n != 26) return;
    G<short>(0x25f80108) = 31;
    G<short>(0x25f8010a) = 31;
    G<short>(0x25f80020) = 0x11;
    G<short>(0x060aa8e6) = 0x11;
    f_0601d986(0, P<undefined2>(0x25e38046), 0x00080006);
    f_0601d986(0, P<undefined2>(0x25e3a114), 0x00190004);
    G<short>(0x060aa86c) = short(-2);
    G<short>(0x25f80080) = short(-2);
    G<short>(0x060aa870) = short(-6);
    G<short>(0x25f80084) = short(-6);
    G<short>(0x060aa876) = short(-0x90);
    G<short>(0x25f80090) = short(-0x90);
    G<short>(0x060aa87a) = short(-0x90);
    G<short>(0x25f80094) = short(-0x90);
    f_060051fc();
    G<byte>(kState) = 5;
}

// 0x06030ab0: state 5: BGON = 0x1F and the window opens again over 8 frames; at frame 34 it is gone (0x25F800EC = 0)
// and the scene ends (bit 1 of 0x060AA803).
void name_state5() {
    G<short>(0x25f80020) = 0x1f;
    G<short>(0x060aa8e6) = 0x1f;
    const std::int32_t n = G<int>(kCount) + 1;
    G<int>(kCount) = n;
    G<short>(0x25f80108) = short(((34 - n) * 4 - 2) << 8);
    if (n != 34) return;
    G<short>(0x25f80108) = 0;
    G<short>(0x25f800ec) = 0;
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
}

// 0x06030b9c: state 6 (modes 4-7): fade out by 20 a frame, or at once on a press of 0x0E00; then the next scene
// (0x06032514; 0x060262a4 in mode 6, 0x06015408 with 0x060B00F5 = 12) and the scene ends.
void name_state6() {
    f_0601bb02(kName, 4);
    f_06017b90(0x06031714);
    std::int32_t v = G<int>(kFade) + 20;
    if ((G<ushort>(0x060aa994) & 0xe00) != 0 || v >= 0xff) {
        f_06005560();
        G<uint>(kScene) = 0x06032514u;
        if (G<short>(0x060aa860) == 6) G<uint>(kScene) = 0x060262a4u;
        if (G<char>(0x060b00f5) == 12) G<uint>(kScene) = 0x06015408u;
        G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        v = 0;
    }
    set_offset(v);
    G<int>(kFade) = v;
}

// 0x0602ffda: the race result (shared by 0x0602ff84 and 0x0602ffd0); see 0x0602ff84.
void race_result() {
    f_06005560();
    G<byte>(0x060a8c6f) = 1;
    G<uint>(kScene) = 0x06031bc4u;
    G<uint>(0x060aa9ac) = 0x060d0034u;
    bool entry = false;
    if (G<char>(0x060aa810) != 2) {
        const int mode = G<short>(0x060aa860);
        if (G<char>(0x060aa82e) == 1) {
            G<char>(0x060a8c62) = -1;
            G<char>(0x060a8c63) = 1;
        } else if ((mode & 4) == 0 && G<char>(0x060aa80a) == 2) {
            G<char>(0x060a8c62) = -1;
        } else {
            G<char>(0x060a8c63) = 1;
            if (G<char>(0x060b00f5) < 10 || mode == 4 || mode == 6 || (mode == 0 && G<short>(0x060aa87e) == 3)) {
                f_06030d84();
                entry = G<char>(0x060a8c62) >= 0 || G<char>(0x060a8c63) != 1;
            }
        }
    }
    if (!entry) {
        G<uint>(kScene) = 0x06032514u;
        const int mode = G<short>(0x060aa860);
        if (mode == 6) G<uint>(kScene) = 0x060262a4u;
        if ((G<short>(0x060aa860) & 4) == 0) G<uint>(kScene) = 0x06031bc4u;
        if (G<char>(0x060b00f5) == 12) G<uint>(kScene) = 0x06015408u;
        if (G<char>(0x060a8c17) == 1) {
            f_06004600();
            G<uint>(kScene) = 0x0602cc74u;
        }
        if (G<short>(0x060aa860) == 0) G<short>(0x060aa87e) = 0;
        return;
    }

    // The name entry (interrupts masked on the SH-2 while it is set up).
    G<byte>(0x060a8c6f) = 0;
    f_06004600();
    f_06015e40();
    f_060183d4();
    f_06018408();
    f_0601ad84();
    std::uint32_t bias = 0x038a7d00;  // from the cartridge addresses of the set to where NAME.DAT is loaded
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(0x06030184);
    } else {
        bias = 0;
        f_0602d2b8(0x06030d0c, 0);
    }
    f_0602d370(f_0602d330(0x06030d28, bias));
    G<byte>(0x060aa80d) = 1;
    f_060173ac(1, 0);
    G<byte>(0x060aa80d) = 1;
    G<short>(0x060aaa24) = 0;
    f_0600f756(8, 15);
    G<uint>(0x060a8cc8) = bias;
    G<byte>(0x060aa825) = 0;
    G<short>(0x25f80110) = 0x7f;
    G<int>(kFade) = 0xff;
    set_offset(0xff);
    f_0601d694(P<undefined4>(0x25e18040), P<undefined4>(0x25e20040), 0x16c0);
    f_0601d986(0, P<undefined2>(0x25e28000), 0x002c001c);
    f_0601d938(bias + 0x0283ea3c, 0x25e40000, 0x7000);
    f_0602ef2e(0x4a, P<short>(0x25e3a114), 0x19, 4);
    f_0601d938(bias + 0x0283e65c, 0x25e3830c, 0);
    std::uint32_t title = bias + 0x0283e6dc;
    if (G<short>(0x060aa860) == 2) title += std::uint32_t((G<short>(0x060aa87e) + 1) * 0x84);
    f_0601d938(title, 0x25e3809c, 0);
    f_0601d938(bias + 0x0283e634, 0x25e38c9a, 0x3000);
    f_0601d938(bias + 0x0283ea24, 0x25e38cac, 0x3000);
    f_0601d938(bias + 0x0283e620, 0x25e38cb6, 0x3000);
    G<short>(0x060aa8b0) = 0;
    G<short>(0x060aa8b2) = 0;
    G<short>(0x060aa8b4) = 0;
    G<short>(0x060aa86c) = short(-2);
    G<short>(0x060aa870) = 0xfa;
    for (std::uint32_t p = 0x060e5500; p != 0x060e5300;) G<uint>(p -= 4) = 0;
    f_0601bb5c(0x06031438, kWheel, 29);
    for (std::uint32_t i = 0; i < 4; ++i) G<uint>(kName + i * 0x80) = 0;
    f_0601bb5c(0x06030ff4, kClock, 1);
    G<int>(kClock + 56) = 0x50;
    G<int>(kClock + 4) = 0x68;
    G<int>(kClock + 8) = 0x68;
    f_0603106c(0x50);
    G<uint>(kCurrent) = kWheel;
    f_0601bb02(kWheel, 29);
    G<short>(kWheel + 68) = 2;
    G<int>(kAngle) = 0;
    G<int>(kCount) = 0;
    G<byte>(kLetter) = 0;
    G<byte>(kStep) = 0;
    G<byte>(kWound) = 0;
    G<short>(0x25f800f8) = 0x406;
    G<short>(0x25f800fa) = 0x404;
    G<short>(0x25f800fc) = 2;
    G<int>(0x060a8c34) = -1;
    f_0600553c();
    G<byte>(kState) = 0;
    G<short>(0x060aa994) = 0;
    for (;;) {
        f_06017580();
        f_06018634();
        f_06017b90(0x0601864a);
        switch (G<byte>(kState)) {
        case 0: name_state0(); break;
        case 1: name_state1(); break;
        case 2: name_state2(); break;
        case 3: name_state3(); break;
        case 4: name_state4(); break;
        case 5: name_state5(); break;
        case 6: name_state6(); break;
        default: sat::fatal("0x0602ffda: name entry state out of range"); break;
        }
        f_06017bac();
        f_0601b284();
        G<short>(0x060aa994) = 0;
        f_0600521c(0x2e);
        if ((G<byte>(0x060aa803) & 2) != 0) {
            G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
            return;
        }
    }
}
}  // namespace

// 0x0602ff84: the scene after a race (Championship, Time Attack, ...). In a Championship not continued (0x060AA810
// != 2) that ends on Lakeside (0x060B00F5 = 8, course 3) the next scene is 0x0601e4e8 (and 0x060D0024 =
// 0x0602ffd0); in mode 2 with 0x060B00B6 = 1, 0x0600e6a4. Otherwise the race result (0x0602ffda): unless continued,
// the player's time is placed in the best-times lists (0x06030d84). Without a new entry the next scene is
// 0x06031bc4 (modes 0-3), 0x06032514 (4, 5, 7) or 0x060262a4 (6); 0x06015408 with 0x060B00F5 = 12, 0x0602cc74 with
// 0x060A8C17 = 1; the course is reset in mode 0. With one, the name entry: the NAME set (disc file NAME.DAT, list
// 0x06030184, or the cartridge), its VDP2 screen, a wheel of 29 letter slots (0x06031438), the clock (0x06030ff4,
// 50 s) and the entered letters (0x060E5300); then once a frame its state (0x060A8C60) until bit 1 of 0x060AA803.
void f_0602ff84() {
    if (G<char>(0x060aa810) != 2) {
        const int mode = G<short>(0x060aa860);
        if (mode == 0) {
            if (G<char>(0x060b00f5) == 8 && G<short>(0x060aa87e) == 3) {
                G<uint>(kScene) = 0x0601e4e8u;
                G<uint>(0x060d0024) = 0x0602ffd0u;
                return;
            }
        } else if (mode == 2 && G<char>(0x060b00b6) == 1) {
            G<uint>(kScene) = 0x0600e6a4u;
            return;
        }
    }
    race_result();
}

// 0x0602ffd0: the race result after the scene 0x0601e4e8 (0x06011ea4 first; see 0x0602ff84).
void f_0602ffd0() {
    f_06011ea4();
    race_result();
}

}  // namespace stratos::game
