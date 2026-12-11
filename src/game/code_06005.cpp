// Ported functions at 0x06005000-0x06005FFF: the last vblank-in states, the vblank-out interrupt and its states,
// the frame waits, and display/interrupt set-up used at boot.
#include "game/fade.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kVblankInState = 0x060aa800;
constexpr std::uint32_t kVblankOutState = 0x060aa801;

// 0x06004e02's tail, repeated here for the states of this block that branch to it.
void tail_06004e02() {
    f_060159dc();
    hw::scu_dma2_from(G<std::uint32_t>(0x060aaa10));
    hw::scu_dma_go(1);
    G<undefined2>(0x25f80020) = G<undefined2>(0x060aa8e6);
}

// The frame wait at 0x0600520c: store `value` into the state byte at `state` (r8), enable interrupts and wait for
// the interrupt handlers to bring it back to 0.
void set_state_and_wait(std::uint32_t state, std::uint8_t value) {
    G<std::uint8_t>(state) = value;
    while (G<std::uint8_t>(state) != 0) {
        if (state == kVblankOutState)
            wait_vblank_out();
        else
            wait_field();
    }
}
}  // namespace

// 0x06005000: next states 0x20 / 0x06, then the 0x06004e02 tail.
void f_06005000() {
    G<std::uint16_t>(kVblankInState) = 0x2006;
    tail_06004e02();
}

// 0x06005008: end of a VDP1 frame for states 0x1E / 0x22 (see 0x06004e34).
uint f_06005008() {
    G<std::uint16_t>(kVblankInState) = 0x1e04;
    hw::vdp1_force_end_if_drawing();
    if ((G<byte>(0x060aa806) & 1) == 0) {
        G<undefined2>(0x25d00004) = 0;
        G<undefined1>(0x060aa800) = 0x22;
        return 0x22;
    }
    G<byte>(0x060aa806) = G<byte>(0x060aa806) & 0xfe;
    G<undefined2>(0x25d00004) = 2;
    hw::scu_dma_go(0);
    return 0;
}

// 0x0600504c: wait for a new frame (0x22 / 0x02) or start it (0x1E / 0x0A).
Ptr<undefined> f_0600504c() {
    if ((G<byte>(0x060aa806) & 1) == 0) {
        G<std::uint16_t>(kVblankInState) = 0x2202;
        return P<undefined>(0x2202);
    }
    G<byte>(0x060aa806) = G<byte>(0x060aa806) & 0xfe;
    G<std::uint16_t>(kVblankInState) = 0x1e0a;
    hw::scu_dma_go(0);
    return P<undefined>(0);
}

// 0x06005074: next states 0 / 2: VDP2 parameters, level-1 then level-0 DMA, BGON, pads, then 0x06015b08.
void f_06005074() {
    G<std::uint16_t>(kVblankInState) = 2;
    f_060159dc();
    hw::scu_dma2_from(G<std::uint32_t>(0x060aaa10));
    hw::scu_dma_go(1);
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 1) {
    }
    hw::scu_dma_go(0);
    G<undefined2>(0x25f80020) = G<undefined2>(0x060aa8e6);
    f_06005934();
    f_06015b08();
}

// 0x06005148: vblank-out interrupt. Runs the handler of the state at 0x060AA801 (16-bit offsets from 0x06005166 in
// the table at 0x0600518C); after a state, reads the pads if bit 0 of 0x060AA803 is set. Then the per-frame hook.
undefined8 f_06005148() {
    const std::uint8_t state = G<std::uint8_t>(kVblankOutState);
    if (state != 0) {
        call(0x06005166 + std::uint32_t(std::int32_t(G<short>(0x0600518c + state))));
        if (G<byte>(0x060aa803) & 1) f_06005a18();
    }
    f_060170c4();
    hw::scu_ack_interrupts();
    return 0;
}

// The vblank-out states (entered with r8 = 0x060AA801, r0 = 0).

// 0x06005198: state done.
void f_06005198() { G<std::uint8_t>(kVblankOutState) = 0; }

// 0x0600519c: state done; VDP1 FBCR = 3 (manual change, erase).
void f_0600519c() {
    G<std::uint8_t>(kVblankOutState) = 0;
    G<undefined2>(0x25d00002) = 3;
}

// 0x060051a8: state done; VDP1 FBCR = 2 (manual change).
void f_060051a8() {
    G<std::uint8_t>(kVblankOutState) = 0;
    G<undefined2>(0x25d00002) = 2;
}

// 0x060051b4: state done; FBCR = 2; vblank-in state 8, and the main loop waits with 8.
void f_060051b4() {
    G<std::uint8_t>(kVblankOutState) = 0;
    G<undefined2>(0x25d00002) = 2;
    G<undefined1>(0x060aa800) = 8;
    G<undefined1>(0x060a0013) = 8;
}

// 0x060051c8: state done; VDP1 PTMR = 1 (draw now).
void f_060051c8() {
    G<std::uint8_t>(kVblankOutState) = 0;
    G<undefined2>(0x25d00004) = 1;
}

// 0x060051fc: wait for the vblank-out handler to finish state 2 (one frame).
void f_060051fc() { set_state_and_wait(kVblankOutState, 2); }

// 0x06005208: wait for the vblank-in handler to finish state 2.
void f_06005208() { set_state_and_wait(kVblankInState, 2); }

// 0x0600520c: the frame wait itself; r8 is the main loop's 0x060AA800.
undefined4 f_0600520c(char param_1) {
    set_state_and_wait(kVblankInState, std::uint8_t(param_1));
    return 0;
}

// 0x0600521c: wait until the vblank-in handler is idle, then run state `param_1` to its end.
undefined4 f_0600521c(char param_1) {
    while (G<std::uint8_t>(kVblankInState) != 0) wait_field();
    set_state_and_wait(kVblankInState, std::uint8_t(param_1));
    return 0;
}

// 0x06005254: BIOS: change the system clock (argument 1).
void f_06005254() { (*G<Ptr<code>>(0x06000320))(1); }

// 0x0600525c: install the vblank-in/-out handlers, stop then restart the slave SH-2 with its job loop.
undefined4 f_0600525c() {
    (*G<Ptr<code>>(0x06000310))(0x40, Ptr<code>(0x06004ce4));
    (*G<Ptr<code>>(0x06000310))(0x41, Ptr<code>(0x06005148));
    f_060051fc();
    f_06017a2e();
    f_060051fc();
    G<undefined2>(0xfffffee2) = 0;  // SH-2 IPRA: no on-chip interrupt priorities
    G<undefined2>(0xfffffe60) = 0;  // VCRA
    G<undefined1>(0xfffffe10) = 1;  // FRT TIER
    return f_06017b28();
}

// 0x060052a8: BIOS: SCU interrupt mask = 0xFFFFFF7C (vblank-in, vblank-out and SMPC enabled... as the game sets).
void f_060052a8() { (*G<Ptr<code>>(0x06000340))(0xffffff7c); }

// 0x060052b4: initialise the peripheral (pad) library and read the pads once.
undefined4 f_060052b4() {
    f_060059b0();
    f_060051fc();
    f_060051fc();
    f_0603621c(0, 0, 0, 0, 0);
    G<undefined4>(0x060aa960) = f_060179e0();
    f_06005310();
    f_0601798c();
    f_060051fc();
    return 0;
}

// 0x06005310: request peripheral data twice (INTBACK through the library), parse it, then set the pad flags.
uint f_06005310() {
    G<byte>(0x060aa803) = G<byte>(0x060aa803) & 0xfe;
    f_06005208();
    f_060051fc();
    f_06005208();
    f_060051fc();
    f_0603621c(2, 0xc, 5, 0x060aff00, 0);
    f_06005208();
    f_060051fc();
    f_06005a18();
    // Re-initialise with as many records as devices were found (ports 1 + 2 from the status, 1 to 12).
    const std::uint32_t status = G<std::uint32_t>(0x060aa990 + 24);
    std::int32_t devices = std::int32_t(((status >> 16) & 0xff) + (status & 0xff));
    if (devices > 12) devices = 12;
    if (devices == 0) devices = 1;
    f_06005208();
    f_060051fc();
    f_0603621c(2, ushort(devices), 5, 0x060aff00, 0);
    f_06005208();
    f_060051fc();
    f_06005a18();
    f_060053b8();
    const uint v = uint(int(char(G<byte>(0x060aa803)))) | 1;
    G<byte>(0x060aa803) = byte(v);
    return v;
}

// 0x060053b8: pad flags in 0x060AA803 from the two port types at 0x060AA9A4/0x060AA9A6 (0x10 = connected).
byte f_060053b8() {
    byte v = G<char>(0x060aa9a4) == 0x10 ? byte((G<byte>(0x060aa803) & 0xfe) | 4) : byte(G<byte>(0x060aa803) & 0xfa);
    v = G<char>(0x060aa9a6) == 0x10 ? byte(v | 8) : byte(v & 0xf7);
    G<byte>(0x060aa803) = v;
    return v;
}

// 0x060053ec: clear VRAM, set VDP1 up and load the VDP2 register defaults.
undefined4 f_060053ec() {
    f_06005408();
    G<undefined2>(0x25e7fffe) = 0;
    f_060054b0();
    f_06005518();
    return 0;
}

// 0x06005408: clear VDP1 VRAM (0x25C00000-0x25C7FFFF) and VDP2 VRAM (0x25E00000-0x25E7FFF7).
undefined4 f_06005408() {
    fill_longs_down(0x25c80000, 0, 0x20000);
    fill_longs_down(0x25e7fffc, 0, 0x1ffff);
    return 0;
}

// 0x0600543c: clear VDP2 VRAM 0x25E28000-0x25E2BFFF, 0x25E38000-0x25E3DFFF and 0x25E40000-0x25E41FFF.
void f_0600543c() {
    fill_longs_down(0x25e2c000, 0, 0x1000);
    fill_longs_down(0x25e3a000, 0, 0x800);
    fill_longs_down(0x25e3c000, 0, 0x800);
    fill_longs_down(0x25e3e000, 0, 0x800);
    fill_longs_down(0x25e42000, 0, 0x800);
}

// 0x06005474: fill VDP2 VRAM 0x25E28000-0x25E37FFF with `param_1`.
void f_06005474(undefined4 param_1) { fill_longs_down(0x25e38000, param_1, 0x4000); }

// 0x06005480: fill VDP2 VRAM 0x25E38000-0x25E39FFF with `param_1`.
void f_06005480(undefined4 param_1) { fill_longs_down(0x25e3a000, param_1, 0x800); }

// 0x060054b0: VDP1 set-up: end-of-list command at the start of VRAM, TVMR/FBCR/PTMR/EWDR/EWLR/EWRR, then two
// frames of manual framebuffer changes (FBCR 2, 3, 2, 3) so both framebuffers get erased.
undefined4 f_060054b0() {
    G<undefined2>(0x25c00000) = 0x8000;
    G<undefined2>(0x25d00000) = 0;
    f_060051fc();
    f_060051fc();
    G<undefined2>(0x25d00002) = 3;
    G<undefined2>(0x25d00004) = 2;
    G<undefined2>(0x25d00006) = 0;
    G<undefined2>(0x25d00008) = 0;
    G<undefined2>(0x25d0000a) = 0x58df;
    f_060051fc();
    G<undefined2>(0x25d00002) = 2;
    f_060051fc();
    G<undefined2>(0x25d00002) = 3;
    f_060051fc();
    G<undefined2>(0x25d00002) = 2;
    f_060051fc();
    G<undefined2>(0x25d00002) = 3;
    return 0;
}

// 0x06005502: wait for the frame (0x060051fc), then VDP1 FBCR = 0 (automatic change).
void f_06005502() {
    f_060051fc();
    G<undefined2>(0x25d00002) = 0;
}

// 0x06005518: write the VDP2 register lists from PRGDATA.DAT (loaded at 0x00298000: a count, then entries of
// source address, register offset and word count), then BGON shadow = 0x0F.
void f_06005518() {
    std::uint32_t entry = 0x00298004;
    for (std::int32_t lists = G<std::int32_t>(0x00298000); lists != 0; --lists, entry += 8) {
        std::uint32_t src = G<std::uint32_t>(entry);
        std::int32_t reg = G<short>(entry + 4);
        for (std::int32_t n = G<short>(entry + 6); n != 0; --n, src += 2, reg += 2)
            G<undefined2>(0x25f80000 + std::uint32_t(reg)) = G<undefined2>(src);
    }
    G<undefined2>(0x060aa8e6) = 0xf;
}

// 0x0600553c: display on after the next frame: back-screen colour 0x0421, TVMD.DISP set.
void f_0600553c() {
    f_06005208();
    G<undefined2>(0x25e7fffc) = 0x421;
    G<undefined2>(0x25f80000) = G<undefined2>(0x25f80000) | 0x8000;
}

// 0x06005560: display off at the next frame: back-screen colour 0x7BDE, wait, TVMD.DISP cleared.
void f_06005560() {
    G<undefined2>(0x25e7fffc) = 0x7bde;
    f_06005208();
    G<undefined2>(0x25f80000) = G<undefined2>(0x25f80000) & 0x7fff;
}

// 0x06005580: display off: VDP2 back-screen colour word at the end of VRAM, TVMD.DISP cleared.
void f_06005580() {
    G<undefined2>(0x25e7fffc) = 0x7bde;
    G<undefined2>(0x25f80000) = G<undefined2>(0x25f80000) & 0x7fff;
}

// 0x06005674: copy `count` longwords from `src` (r8) to `dst` (r9); returns the last one (see hw.h).
uint f_06005674(uint count, uint src, uint dst) { return fill_copy_longs(src, dst, count); }

// 0x060056a0: store `value` into `count` longwords below `end` (r8) (see hw.h).
void f_060056a0(uint value, uint count, uint end) { fill_longs_down(end, value, count); }

// 0x060056b4: 0x06005798 with a row stride of 0x100 bytes (r8).
int f_060056b4(Ptr<short> src, Ptr<int> dst, int cols, int rows, int add) {
    return f_06005798(src, dst, cols, rows, 0x100, add);
}

// 0x060056bc: 0x060057b4 with a row stride of 0x100 bytes (r8).
int f_060056bc(Ptr<byte> src, Ptr<int> dst, int cols, int rows, int add) {
    return f_060057b4(src, dst, cols, rows, 0x100, add);
}

// 0x060056c4: 0x060057d0 with a row stride of 0x100 bytes (r8).
int f_060056c4(Ptr<byte> src, Ptr<int> dst, int cols, int rows, int add) {
    return f_060057d0(src, dst, cols, rows, 0x100, add);
}

// 0x060056d4: 0x06005740 with a row stride of 0x80 bytes (r8; the same as 0x060056e4).
int f_060056d4(Ptr<byte> src, Ptr<undefined2> dst, int cols, int rows, int add) {
    return f_06005740(src, dst, cols, rows, 0x80, add);
}

// 0x060056dc: 0x06005724 with a row stride of 0x80 bytes (r8).
int f_060056dc(Ptr<short> src, Ptr<undefined2> dst, int cols, int rows, int add) {
    return f_06005724(src, dst, cols, rows, 0x80, add);
}

// 0x060056e4: 0x06005740 with a row stride of 0x80 bytes (a 64-cell-wide pattern name table).
int f_060056e4(Ptr<byte> src, Ptr<undefined2> dst, int cols, int rows, int add) {
    return f_06005740(src, dst, cols, rows, 0x80, add);
}

// 0x060056ec: 0x06005724 with a row stride of 0x80 bytes (r8; the same as 0x060056dc).
int f_060056ec(Ptr<short> src, Ptr<undefined2> dst, int cols, int rows, int add) {
    return f_06005724(src, dst, cols, rows, 0x80, add);
}

// 0x060056f4: 0x06005740 with a row stride of 0x80 bytes (r8; the same as 0x060056e4).
int f_060056f4(Ptr<byte> src, Ptr<undefined2> dst, int cols, int rows, int add) {
    return f_06005740(src, dst, cols, rows, 0x80, add);
}

// 0x06005704: 0x0600580c with a row stride of 0x100 bytes (r8).
int f_06005704(int first, Ptr<int> dst, int cols, int rows, int base) {
    return f_0600580c(first, dst, cols, rows, 0x100, base);
}

// 0x06005714: 0x060057f0 with a row stride of 0x80 bytes (a 64-cell-wide pattern name table).
void f_06005714(int first, Ptr<undefined2> dst, int cols, int rows, int base) {
    f_060057f0(first, dst, cols, rows, 0x80, base);
}

// 0x0600571c: 0x060057f0 with a row stride of 0x80 bytes (r8; the same as 0x06005714).
int f_0600571c(int first, Ptr<undefined2> dst, int cols, int rows, int base) {
    return f_060057f0(first, dst, cols, rows, 0x80, base);
}

// 0x06005724: write a `cols` x `rows` block of 16-bit pattern names at `dst` from the words at `src` (read on across
// rows), each plus `add` (r9); rows are `stride` (r8) bytes apart. Returns the last value written.
int f_06005724(Ptr<short> src, Ptr<undefined2> dst, int cols, int rows, int stride, int add) {
    int v = 0;
    std::uint32_t s = src.addr;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            v = int(G<short>(s).get()) + add;
            s += 2;
            G<undefined2>(p) = undefined2(v);
            p += 2;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return v;
}

// 0x06005740: write a `cols` x `rows` block of 16-bit pattern names at `dst` from the bytes at `src`, each plus
// `add` (r9); rows are `stride` (r8) bytes apart. Returns the last value written.
int f_06005740(Ptr<byte> src, Ptr<undefined2> dst, int cols, int rows, int stride, int add) {
    int v = 0;
    std::uint32_t s = src.addr;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            v = int(G<std::uint8_t>(s++).get()) + add;
            G<undefined2>(p) = undefined2(v);
            p += 2;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return v;
}

// 0x0600575c: write a `cols` x `rows` block of 16-bit pattern names at `dst` from the bytes at `src`, each doubled
// plus `add` (r9); rows are `stride` (r8) bytes apart.
void f_0600575c(Ptr<byte> src, Ptr<undefined2> dst, int cols, int rows, int stride, int add) {
    std::uint32_t s = src.addr;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            G<undefined2>(p) = undefined2(int(G<std::uint8_t>(s++).get()) * 2 + add);
            p += 2;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
}

// 0x06005798: write a `cols` x `rows` block of longword pattern names at `dst` from the signed 16-bit words at
// `src`, each plus `add` (r9); rows are `stride` (r8) bytes apart. Returns the last value written.
int f_06005798(Ptr<short> src, Ptr<int> dst, int cols, int rows, int stride, int add) {
    int v = 0;
    std::uint32_t s = src.addr;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            v = int(G<short>(s).get()) + add;
            s += 2;
            G<int>(p) = v;
            p += 4;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return v;
}

// 0x060057b4: write a `cols` x `rows` block of longword pattern names at `dst` from the bytes at `src`, each plus
// `add` (r9); rows are `stride` (r8) bytes apart. Returns the last value written.
int f_060057b4(Ptr<byte> src, Ptr<int> dst, int cols, int rows, int stride, int add) {
    int v = 0;
    std::uint32_t s = src.addr;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            v = int(G<std::uint8_t>(s++).get()) + add;
            G<int>(p) = v;
            p += 4;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return v;
}

// 0x060057d0: as 0x060057b4 with each byte doubled (character numbers in steps of 2).
int f_060057d0(Ptr<byte> src, Ptr<int> dst, int cols, int rows, int stride, int add) {
    int v = 0;
    std::uint32_t s = src.addr;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            v = int(std::uint32_t(G<std::uint8_t>(s++).get()) << 1) + add;
            G<int>(p) = v;
            p += 4;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return v;
}

// 0x060057f0: fill a `cols` x `rows` block of 16-bit pattern names at `dst` with consecutive character numbers
// (`first`, stepping by 2, plus `base` (r9)); rows are `stride` (r8) bytes apart. Returns the last value written.
int f_060057f0(int first, Ptr<undefined2> dst, int cols, int rows, int stride, int base) {
    int v = 0;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            v = first + base;
            first += 2;
            G<undefined2>(p) = undefined2(v);
            p += 2;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return v;
}

// 0x0600580c: fill a `cols` x `rows` block of longword pattern names at `dst` with consecutive character numbers
// (`first`, stepping by 2, plus `base` (r9)); rows are `stride` (r8) bytes apart. Returns the last value written.
int f_0600580c(int first, Ptr<int> dst, int cols, int rows, int stride, int base) {
    int v = 0;
    std::uint32_t row = dst.addr;
    do {
        std::uint32_t p = row;
        int n = cols;
        do {
            v = first + base;
            first += 2;
            G<int>(p) = v;
            p += 4;
        } while (--n != 0);
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return v;
}

// 0x06005828: clear a `cols` x `rows` block of longwords at `dst` (r5), rows `stride` (r8) bytes apart.
void f_06005828(uint dst, int cols, int rows, int stride) {
    do {
        std::uint32_t p = dst;
        for (int n = cols; n != 0; --n, p += 4) G<uint>(p) = 0u;
        dst += std::uint32_t(stride);
    } while (--rows != 0);
}

// 0x06005840: clear a `cols` x `rows` block of 16-bit words at `dst`, rows `stride` (r8) bytes apart.
undefined4 f_06005840(undefined4, Ptr<undefined2> dst, int cols, int rows, int stride) {
    std::uint32_t row = dst.addr;
    do {
        for (int n = 0; n < cols; ++n) G<undefined2>(row + 2 * std::uint32_t(n)) = 0;
        row += std::uint32_t(stride);
    } while (--rows != 0);
    return 0;
}

// 0x0600585c: start fade `index` of the table at 0x0600588C (ten 16-bit words per entry: frames per step, start,
// target and step colours, red/green/blue each) with 0x06022564 (game/fade.h). Returns the last word, which is what
// 0x06022564 leaves in r0.
undefined4 f_0600585c(uint index) {
    const std::uint32_t e = 0x0600588c + (index & 0xffff) * 0x14;
    auto word = [&](std::uint32_t i) { return G<short>(e + 2 * i); };
    const short start[3] = {word(1), word(2), word(3)};
    const short target[3] = {word(4), word(5), word(6)};
    const short step[3] = {word(7), word(8), word(9)};
    start_fade(word(0), start, target, step);
    return undefined4(std::int32_t(step[2]));
}

// 0x060058f0: copy 7 bytes from the buffer *0x0603DA9C to 0x06040000-0x06040006 in reverse order (r8 =
// 0x06040000 at its only call).
void f_060058f0() {
    const std::uint32_t src = G<std::uint32_t>(0x0603da9c);
    for (std::uint32_t i = 0; i < 7; ++i) G<std::uint8_t>(0x06040006 - i) = G<std::uint8_t>(src + i);
}

// 0x060059b0: reset the parsed pad data.
void f_060059b0() {
    G<undefined2>(0x060aff02) = 0xffff;
    G<undefined1>(0x060aff09) = 0xff;
    G<undefined1>(0x060aff0a) = 0xff;
    G<undefined2>(0x060aff10) = 0xffff;
    G<undefined1>(0x060aff17) = 0xff;
    G<undefined1>(0x060aff18) = 0xff;
    G<undefined2>(0x060aa996) = 0;
    G<undefined2>(0x060aa992) = 0;
    G<undefined2>(0x060aa994) = 0;
    G<undefined2>(0x060aa998) = 0;
    G<undefined2>(0x060aa99a) = 0;
    G<undefined4>(0x060aa99c) = 0;
    G<undefined4>(0x060aa9a0) = 0;
}

// 0x06005934: read the CD drive status into 0x060AAAC8 (0x06038a6a); with the tray open (status 6) leave the game
// to the BIOS CD player (0x06036084(0)). Saves r0-r7 on the Saturn (it runs from the interrupt handlers).
undefined4 f_06005934() {
    f_06038a6a(P<byte>(0x060aaac8));
    if ((G<byte>(0x060aaac8) & 0xf) == 6) f_06036084(0);
    return 0;
}

namespace {
// The pad record at 0x060AA990: held / pressed-this-frame / pressed-since-cleared words for pad 1 (+0, +2, +4) and
// pad 2 (+6, +8, +10), extra byte of pad 1 (+12) and word of pad 2 (+16), the two device ids (+20, +22) and the
// raw library status (+24).
constexpr std::uint32_t kPads = 0x060aa990;
constexpr std::uint32_t kNoDevice = 0x0f;  // peripheral entry byte 1 once consumed / absent

// 0x06005b08 (register helper of 0x06005a18): decode the 7-byte peripheral entry at `entry` (r8). Buttons are
// active low in bytes 2-3; held = their complement (r4), newly pressed = held & ~old held (r5), the accumulated
// presses or-ed with it (r6), the device id from bytes 0-1 (r3) and byte 4 (r0).
struct PadEntry {
    std::uint32_t held, pressed, accumulated, id;
    std::int32_t extra;
};
PadEntry decode_pad_entry(std::uint32_t entry, std::uint32_t old_held, std::uint32_t old_accumulated) {
    PadEntry e;
    e.id = (std::uint32_t(std::int32_t(G<std::int8_t>(entry))) << 8) | std::uint32_t(std::int32_t(G<std::int8_t>(entry + 1)));
    const std::uint32_t raw = (std::uint32_t(std::int32_t(G<std::int8_t>(entry + 2))) << 8) | G<std::uint8_t>(entry + 3);
    e.held = ~raw;
    e.pressed = (old_held ^ e.held) & e.held;
    e.accumulated = old_accumulated | e.pressed;
    e.extra = G<std::int8_t>(entry + 4);
    return e;
}
}  // namespace

// 0x06005a18: read the pads. The peripheral library fills the entry list (*0x060AA988, 7 bytes per device) and the
// status (*0x060AA98C: devices on port 1 in bits 16-23, on port 2 in bits 0-7; at most 12 are scanned). The first
// unconsumed entry of port 1 becomes pad 1 and the next unconsumed entry pad 2. A + B + C + Start on pad 1 (held ==
// 0x0F00) is the soft reset (0x06005b2a).
undefined4 f_06005a18() {
    f_060363b6(P<undefined4>(0x060aa988), P<int>(0x060aa98c));
    std::uint32_t entry = G<std::uint32_t>(0x060aa988);
    const std::uint32_t status = G<std::uint32_t>(G<std::uint32_t>(0x060aa98c));
    G<std::uint32_t>(kPads + 24) = status;
    std::uint32_t port1 = (status >> 16) & 0xff;
    std::int32_t left = std::int32_t((status & 0xff) + port1);
    if (left > 12) left = 12;
    auto clear_all = [] {
        G<std::uint32_t>(kPads + 20) = 0xf00ff00f;
        for (std::uint32_t o = 0; o < 20; o += 4) G<std::uint32_t>(kPads + o) = 0;
        return 0u;
    };
    if (left == 0) return clear_all();

    if (port1 == 0) {
        G<undefined2>(kPads + 20) = 0xf00f;
        G<std::uint32_t>(kPads + 0) = 0;
        G<undefined2>(kPads + 4) = 0;
        G<std::uint32_t>(kPads + 12) = 0;
    } else {
        // Pad 1: the first entry of port 1 that is not consumed.
        while (G<std::uint8_t>(entry + 1) == kNoDevice) {
            --left;
            entry += 7;
            if (--port1 == 0) return clear_all();
        }
        const PadEntry e = decode_pad_entry(entry, std::uint32_t(std::int32_t(G<short>(kPads + 0))),
                                            std::uint32_t(std::int32_t(G<short>(kPads + 4))));
        G<std::int8_t>(kPads + 12) = std::int8_t(e.extra);
        G<undefined2>(kPads + 20) = undefined2(e.id);
        G<undefined2>(kPads + 0) = undefined2(e.held);
        G<undefined2>(kPads + 2) = undefined2(e.pressed);
        G<undefined2>(kPads + 4) = undefined2(e.accumulated);
        G<std::uint8_t>(entry + 1) = kNoDevice;
        if (e.held == 0x0f00) {
            f_06005b2a();
            return 0;
        }
        // Pad 2 starts at the next entry.
        --left;
        entry += 7;
        if (left == 0) {
            G<undefined2>(kPads + 22) = 0xf00f;
            G<undefined2>(kPads + 6) = 0;
            G<std::uint32_t>(kPads + 8) = 0;
            G<std::uint32_t>(kPads + 16) = 0;
            return 0;
        }
    }
    // Pad 2: the next entry that is not consumed.
    while (G<std::uint8_t>(entry + 1) == kNoDevice) {
        --left;
        entry += 7;
        if (left == 0) {
            G<undefined2>(kPads + 22) = 0xf00f;
            G<undefined2>(kPads + 6) = 0;
            G<std::uint32_t>(kPads + 8) = 0;
            G<std::uint32_t>(kPads + 16) = 0;
            return 0;
        }
    }
    const PadEntry e = decode_pad_entry(entry, std::uint32_t(std::int32_t(G<short>(kPads + 6))),
                                        std::uint32_t(std::int32_t(G<short>(kPads + 10))));
    G<undefined2>(kPads + 16) = undefined2(std::uint32_t(e.extra) << 8);
    G<undefined2>(kPads + 22) = undefined2(e.id);
    G<undefined2>(kPads + 6) = undefined2(e.held);
    G<undefined2>(kPads + 8) = undefined2(e.pressed);
    G<undefined2>(kPads + 10) = undefined2(e.accumulated);
    // Mark it consumed; when it was the last one scanned, the entry after it too.
    do {
        G<std::uint8_t>(entry + 1) = kNoDevice;
        entry += 7;
    } while (--left == 0);
    return kNoDevice;
}

// 0x06005b2a: soft reset: stop the slave and the sound (0x06017bac, 0x06017514), then restart the game at the
// entry point, or, when 0x060AA82B is set, return to the BIOS (peripheral library call 0x06036084(0)).
void f_06005b2a() {
    f_06017bac();
    f_06017514();
    if (G<char>(0x060aa82b) == 0) {
        f_06004000();
        return;
    }
    f_06036084(0);
}

// 0x06005b78: the race frame's work by the mode 0x060AA860 (16-bit offsets at 0x06005B84). Modes 0 / 2: the slave
// starts its frame (job 0x0601864a), the master's frame (0x06018634), the player car's step callback (+0), the
// two-player camera switch (0x0600fc94), the camera hook, the player car's draw callback (+4) and both callbacks of
// the objects 0x060B0600-0x060B2200 (0x400 apart; none when +0 is 0) with the view matrix 0x060D1000; the cars'
// positions (0x060067d0), 0x0600cad0, the course (0x0601bcb8 with the list 0x060AA140 and the count 0x060AA002),
// 0x0601d410 while the player's +245 is under 8, the models listed at 0x060AA104 (count 0x060AA000), 0x06005e54,
// the slave's result (0x06017bac) to 0x060D0040, 0x0601d756 and 0x0601b284. Modes 4-8: two_car_work; mode 10 not
// ported.
namespace {
// 0x06005c30, the race frame's work in modes 4, 6 and 8 (the player and the ghost or record car 0x060B0600): the
// step callbacks on the slave (job 0x06005f18) and the master (0x06005ef8), the camera switch and hook, the slave's
// frame job and the master's frame, the draw callbacks the same way (0x06005f70 / 0x06005f50), the cars' positions
// (0x060067a4), then as modes 0 / 2 from the course on.
void two_car_work() {
    f_06017b90(0x06005f18);
    f_06005ef8();
    f_0600fc94();
    f_06005e20();
    f_06017b90(0x0601864a);
    f_06018634();
    G<undefined1>(0xfffffe92) = 0x11;
    f_06017b90(0x06005f70);
    f_06005f50();
    G<undefined1>(0xfffffe92) = 0x11;
    f_060067a4();
    f_0601bcb8(P<byte>(0x060aa140), G<short>(0x060aa002));
    if (G<std::int8_t>(0x060b00f5) < 8) f_0601d410();
    const std::int32_t models = G<short>(0x060aa000);
    if (models != 0) f_060187c0(P<int>(0x060d1000), 0x060aa104, models);
    f_06005e54();
    G<undefined2>(0x060d0040) = undefined2(f_06017bac());
    f_0601d756();
    f_0601b284();
}

// 0x06005cb8, the race frame's work in mode 10 (2 Player Battle): the step callbacks on the slave (job 0x06005f18)
// and the master (0x06005ef8), the master's frame and player 1's camera (0x06005e28), the slave's frame job and
// player 2's camera (0x06005e34), the draw callbacks (0x06005f70 / 0x06005f50), the cars against each other
// (0x0600c628), their places (0x060084d0), the catch-up (0x060079e8), the splits (0x06015224), both views' scenery
// (0x0601be3c), 0x0601d410 while car 0's +245 is under 8, the models of player 2's view on the slave (job
// 0x06005e08) and of player 1's here (0x06018750), the hooks in slots 0x060AA9F0 and 0x060AAAA4, the slave's result
// to 0x060D0040, 0x0601d756 and the split-screen command list 0x0601b370.
void battle_work() {
    // The master's cache line of player 2's car 0x060B0600..0F (+0 step callback, +12 X angle): 0x06005ef8 reads +0
    // while the slave is only starting player 2's step, and the master purges its cache only after player 2's camera
    // (0x06005cda). So the camera reads the X angle of before the step (the bumper view's pitch), as the oracle
    // shows (2P race, 2026-12-03). Slave jobs run where posted here, so the line is taken before the post.
    constexpr std::uint32_t kLine = 0x060b0600;
    std::int32_t cached[4];
    for (std::uint32_t i = 0; i < 4; ++i) cached[i] = G<int>(kLine + 4 * i);
    f_06017b90(0x06005f18);
    f_06005ef8();
    f_06018634();
    f_06005e28();
    f_06017b90(0x0601864a);
    std::int32_t now[4];
    for (std::uint32_t i = 0; i < 4; ++i) {
        now[i] = G<int>(kLine + 4 * i);
        G<int>(kLine + 4 * i) = cached[i];
    }
    f_06005e34();  // (reads nothing else of the line and writes none of it)
    for (std::uint32_t i = 0; i < 4; ++i) G<int>(kLine + 4 * i) = now[i];
    G<undefined1>(0xfffffe92) = 0x11;
    f_06017b90(0x06005f70);
    f_06005f50();
    f_0600c628();
    // At tick 60 (D0007 step 6) everything here runs at every step (both cars' physics, both cameras and views, the
    // cars against each other in per-step form), except the places and the catch-up, which keep their 30 Hz cadence on
    // the even sub-step (the catch-up sets two parameters from the places; at 30 they change once a tick). The splits
    // (0x06015224) run at every step: they take the checkpoint bits 0x060AA307 the laps set in this step, which the race
    // screen of the next even step (0x06013508, before this work) would otherwise move to 0x060AA308 first.
    // The cache line above keeps its meaning per step: player 2's camera reads car 1's X angle of before this step. Car
    // 1's step (the slave job, run where posted) comes before car 0's, so car 1 reads car 0's state of before car 0's
    // step at every step, as at 30.
    if (rate::full()) {
        f_060084d0();
        f_060079e8();
    }
    f_06015224();
    G<undefined1>(0xfffffe92) = 0x11;
    f_0601be3c(P<byte>(0x060aa140), G<short>(0x060aa002), 0x060aa1d4, G<short>(0x060aa022));
    if (G<std::int8_t>(0x060b00f5) < 8) f_0601d410();
    f_06017b90(0x06005e08);
    const std::int32_t models = G<short>(0x060aa000);
    if (models != 0) f_06018750(P<int>(0x060d1000), 0x060aa104, models);
    for (const std::uint32_t slot : {0x060aa9f0u, 0x060aaaa4u}) call(G<uint>(slot), 0, slot);
    G<undefined2>(0x060d0040) = undefined2(f_06017bac());
    f_0601d756();
    f_0601b370();
}
}  // namespace

// 0x06005e08 (slave job posted by 0x06005cb8): the models listed at 0x060AA198 (count 0x060AA020) with player 2's
// view matrix 0x060D1800 (0x06018750).
void f_06005e08() {
    hw::AsSlave slave;
    const std::int32_t models = G<short>(0x060aa020);
    if (models != 0) f_06018750(P<int>(0x060d1800), 0x060aa198, models);
}

void f_06005b78() {
    const std::int32_t mode = G<short>(0x060aa860);
    const std::uint32_t at = 0x06005b84 + std::uint32_t(std::int32_t(G<short>(0x06005b84 + std::uint32_t(mode))));
    if (at == 0x06005c30) return two_car_work();
    if (at == 0x06005cb8) return battle_work();
    if (at != 0x06005b90) unported(at);
    constexpr std::uint32_t kView = 0x060d1000, kCar = 0x060b0000;
    f_06017b90(0x0601864a);
    f_06018634();
    call(G<uint>(kCar), 0x0601864a, kCar);  // (r4 still holds the job address)
    f_0600fc94();
    f_06005e20();
    call(G<uint>(kCar + 4), kView, kCar);
    // At tick 60 (D0007) the CPU cars' step (0x06009e8c, and its first frame 0x0600c958) runs at every step, converted
    // (D0007 step 2); any other step callback still runs on the even sub-step in whole 30 Hz ticks (rate::WholeTicks:
    // a converted function it reaches, such as a ghost's physics, takes the whole tick). The cars' interactions
    // (0x0600cad0) run at every step and keep their order and places on the even one. Draw callbacks run every step.
    for (std::uint32_t object = 0x060b0600; object <= 0x060b2200; object += 0x400) {
        const std::uint32_t step = G<uint>(object);
        if (step == 0) continue;
        const std::uint32_t entry = step & ~1u;
        if (entry == 0x06009e8cu || entry == 0x0600c958u) {
            call(step, kView, object);
        } else if (rate::full()) {
            const rate::WholeTicks whole;
            call(step, kView, object);
        }
        const std::uint32_t draw = G<uint>(object + 4);
        if (draw != 0) call(draw, kView, object);
    }
    f_060067d0();
    f_0600cad0();
    f_0601bcb8(P<byte>(0x060aa140), G<short>(0x060aa002));
    if (G<std::int8_t>(0x060b00f5) < 8) f_0601d410();
    const std::int32_t models = G<short>(0x060aa000);
    if (models != 0) f_060187c0(P<int>(kView), 0x060aa104, models);
    f_06005e54();
    G<undefined2>(0x060d0040) = undefined2(f_06017bac());
    f_0601d756();
    f_0601b284();
}

// The per-frame hooks. A hook slot (0x060AA9B0: the camera, 0x060AA9F0, ...) holds the hook's address at +0 and its
// work area after it; the two car objects at 0x060B0000 and 0x060B0600 (0x600 bytes each) hold two callbacks, at +0
// and +4, each run on the master (even address) or, with bit 0 set, on the slave. The SH-2 code calls a hook or callback with r14 = GBR = its slot or object and
// r4 = the object's output area (0x060D1000 on the master, 0x060D1800 on the slave). Here the slot or object rides
// in the r5 slot of call(): the callbacks take it as their second parameter.
namespace {
constexpr std::uint32_t kCars[2] = {0x060b0000, 0x060b0600};
constexpr std::uint32_t kMasterOut = 0x060d1000;
constexpr std::uint32_t kSlaveOut = 0x060d1800;
}  // namespace

// 0x06005e20: run the camera hook (slot 0x060AA9B0).
void f_06005e20() { call(G<std::uint32_t>(0x060aa9b0), 0, 0x060aa9b0); }

// 0x06005e28 / 0x06005e34: the two-player cameras: the hook in slot 0x060AA9B0 for car 0x060B0000 (output
// 0x060D1000) and in slot 0x060AAA64 for car 0x060B0600 (output 0x060D1800). The SH-2 code passes the car in r13;
// here it rides in r6.
void f_06005e28() { call(G<std::uint32_t>(0x060aa9b0), kMasterOut, 0x060aa9b0, 0x060b0000); }
void f_06005e34() { call(G<std::uint32_t>(0x060aaa64), kSlaveOut, 0x060aaa64, 0x060b0600); }

// 0x06005e44: install `hook` in the hook slot `slot` (r14) and clear the 15 longwords of its work area.
void f_06005e44(Ptr<code> hook, uint slot) {
    G<std::uint32_t>(slot) = hook.addr;
    fill_longs_down(slot + 0x40, 0, 15);
}

// 0x06005e54: run the hook in slot 0x060AA9F0.
void f_06005e54() { call(G<std::uint32_t>(0x060aa9f0), 0, 0x060aa9f0); }

// 0x06005e74: install `hook` in the small hook slot `slot` (r14) and clear the 7 longwords of its work area.
void f_06005e74(Ptr<code> hook, uint slot) {
    G<std::uint32_t>(slot) = hook.addr;
    fill_longs_down(slot + 0x20, 0, 7);
}

// 0x06005e84: after a cache purge (CCR = 0x11), the master callbacks of the player car and of the eight objects
// 0x060B0600..0x060B2200 (0x400 apart); an even address that is not 0 (as 0x06005f04).
void f_06005e84() {
    G<undefined1>(0xfffffe92) = 0x11;
    f_06005f04(0x060b0000);
    for (std::uint32_t object = 0x060b0600; object <= 0x060b2200; object += 0x400) f_06005f04(object);
}

// 0x06005ec4: clear the car objects (0x060B0000-0x060B04FF), the area after them (0x060B0600-0x060B25FF) and
// 0x060B2600-0x060B2AFF.
void f_06005ec4() {
    fill_longs_down(0x060b0500, 0, 0x140);
    fill_longs_down(0x060b2600, 0, 0x800);
    fill_longs_down(0x060b2b00, 0, 0x140);
}

// 0x06005ee4: one step of both cars: their slave callbacks as a slave job (0x06005f18), then, after a cache purge
// (CCR = 0x11), their master callbacks.
void f_06005ee4() {
    f_06017b90(0x06005f18);
    G<undefined1>(0xfffffe92) = 0x11;
    f_06005f04(kCars[0]);
    f_06005f04(kCars[1]);
}

// 0x06005ef8: the master callbacks (+0) of both cars.
void f_06005ef8() {
    f_06005f04(kCars[0]);
    f_06005f04(kCars[1]);
}

// 0x06005f04: run the master callback of `object` (r14): an even address that is not 0.
void f_06005f04(uint object) {
    const std::uint32_t cb = G<std::uint32_t>(object);
    if (cb != 0 && (cb & 1) == 0) call(cb, kMasterOut, object);
}

// 0x06005f18 (slave job posted by 0x06005ee4): cache purge, then the slave callbacks of both cars.
void f_06005f18() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    f_06005f2c(kCars[0]);
    f_06005f2c(kCars[1]);
}

// 0x06005f2c: run the slave callback of `object` (r14): the callback at +0 when its address is odd (bit 0 marks a
// slave callback; the code is at the even address below).
void f_06005f2c(uint object) {
    const std::uint32_t cb = G<std::uint32_t>(object);
    if ((cb & ~1u) != 0 && (cb & 1) != 0) call(cb - 1, kSlaveOut, object);
}

// 0x06005f50: the master draw callbacks (+4) of both cars.
void f_06005f50() {
    f_06005f5c(kCars[0]);
    f_06005f5c(kCars[1]);
}

// 0x06005f5c: run the master draw callback (+4) of `object` (r14): an even address that is not 0.
void f_06005f5c(uint object) {
    const std::uint32_t cb = G<std::uint32_t>(object + 4);
    if (cb != 0 && (cb & 1) == 0) call(cb, kMasterOut, object);
}

// 0x06005f70 (slave job posted by 0x0600d908): cache purge, then the slave draw callbacks of both cars.
void f_06005f70() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    f_06005f82(kCars[0]);
    f_06005f82(kCars[1]);
}

// 0x06005f82: run the slave draw callback (+4) of `object` (r14) when its address is odd.
void f_06005f82(uint object) {
    const std::uint32_t cb = G<std::uint32_t>(object + 4);
    if ((cb & ~1u) != 0 && (cb & 1) != 0) call(cb - 1, kSlaveOut, object);
}

// 0x06005ff4: the player car's callbacks: master 0x06006030, slave 0x06006638 (0x06006710 with 0x060AA810 == 2).
void f_06005ff4() {
    G<uint>(0x060b0004) = G<char>(0x060aa810) == 2 ? 0x06006710u : 0x06006638u;
    G<uint>(0x060b0000) = 0x06006030u;
}

// 0x0600600c: the ghost car's master callback 0x06006078.
void f_0600600c() { G<uint>(0x060b0600) = 0x06006078u; }

}  // namespace stratos::game
