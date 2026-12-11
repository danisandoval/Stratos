// Ported functions at 0x0601E000-0x0601EFFF.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"
#include "game/wide.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kEventDust = 0x060d2000;  // 32 dust puffs of 16 bytes: life (0 = free), X, Y, Z
}  // namespace

// 0x0601e146: a dust puff under the course event (gbr = `event`) when its ground kind (+124) raises dust (bytes at
// 0x0601E1B0) and it is less than 15.0 above it (+128): the first free puff gets the life (15.0 less the height)
// times 0x1851EB85 (high half) and the ground point, X and Z jittered by +-2.0 (0x0601d6cc).
void f_0601e146(uint event) {
    if (G<byte>(0x0601e1b0 + G<uint>(event + 124)) == 0) return;
    const std::int32_t height = G<int>(event + 128);
    if (height > 0xf0000) return;
    for (std::uint32_t i = 0; i < 32; ++i) {
        const std::uint32_t puff = kEventDust + i * 16;
        if (G<uint>(puff) != 0) continue;
        G<int>(puff) = sh2::mul_high(0xf0000 - height, 0x1851eb85);
        G<int>(puff + 4) = std::int32_t((uint(f_0601d6cc()) & 0x3ffff) - 0x20000 + G<uint>(event + 24));
        G<int>(puff + 8) = G<int>(event + 28) - G<int>(event + 128);
        G<int>(puff + 12) = std::int32_t((uint(f_0601d6cc()) & 0x3ffff) - 0x20000 + G<uint>(event + 32));
        return;
    }
}

// 0x0601e1bc: draw the course event's dust puffs: each live one at its point, when on screen (0x0601d8d4, radius
// 1.0), as the sprite 0x060F91D8 sized 2.0 less its |life| (0x06019936); its life then falls by 0x1EB8 and ends (0)
// at -1.5. Matrix: the master's 0x060D1000 or the slave's 0x060D1800 by BCR1.
void f_0601e1bc() {
    const Ptr<int> m = P<int>(hw::on_slave() ? 0x060d1800u : 0x060d1000u);
    for (std::uint32_t i = 0; i < 32; ++i) {
        const std::uint32_t puff = kEventDust + i * 16;
        if (G<uint>(puff) == 0) continue;
        f_06017d4e(m, m);
        const Ptr<int> top = m + 12;
        f_06017dd0(top, P<int>(puff + 4));
        if (f_0601d8d4(top, 0x10000)) {
            std::int32_t life = G<int>(puff);
            if (!(life > 0)) life = std::int32_t(0u - std::uint32_t(life));
            f_06019936(top, 0x060f91d8, 0x20000 - life);
        } else {
            wide::particle_culled(top.addr, puff, 1);  // (host-drawn in the strips)
        }
        std::int32_t life = G<int>(puff) - rate::half(0x1eb8);  // (half at tick 60; D0007)
        if (!(life > std::int32_t(0xfffe8000))) life = 0;
        G<int>(puff) = life;
    }
}

// 0x0601e228: the course event's sound (gbr = `event`): in front of the view (depth +148 > 0) the pan from the
// angle of (-X, depth) (+140, +148; 0x0601b7c0): (angle & 0x7FFF) >> 10 at most 30, else 0x21E (right) or 0x200;
// with 0x200 to +144 and queued (0x0601704c).
void f_0601e228(uint event) {
    std::int32_t value;
    if (G<int>(event + 148) > 0) {
        value = (f_0601b7c0(-G<int>(event + 140), G<int>(event + 148)) & 0x7fff) >> 10;
        if (value > 30) value = 30;
        value |= 0x200;
    } else {
        value = G<int>(event + 140) >= 0 ? 0x21e : 0x200;
    }
    G<int>(event + 144) = value;
    f_0601704c(undefined2(value));
}

// The Championship ending: the winning car on its podium at a fixed place, the animated figure beside it
// (0x0601ed24), 70 falling flakes (0x060E4800, 64 bytes each) and a spline camera (0x0601e7ce). Its time,
// 0x060D0118 (16.16 animation frames, two fields a frame), drives the camera and the hook chain at 0x060D0020.
namespace {
constexpr std::uint32_t kCar = 0x060b0000;
constexpr std::uint32_t kEndingTime = 0x060d0118;
constexpr std::uint32_t kHook = 0x060d0020;
constexpr std::uint32_t kFlakes = 0x060e4800;
constexpr int kFlakeCount = 70;
constexpr std::uint32_t kFlags = 0x060aa803;

// The car's draw kind (+92, a byte): 10 (set for car 2) draws as kind 2.
std::int32_t car_kind() {
    const std::int32_t kind = G<std::int8_t>(kCar + 92);
    return kind == 10 ? 2 : kind;
}
}  // namespace

// 0x0601e4e8: set up the ending (scene; its loop is 0x0601e664): display off, sound 0x060173ac(5, 0x52), mode 0
// with bits 0-1 of 0x060AA804 set, the hook 0x0601e6da, the course words cleared, the background (0x06004818), the
// light turned by -45 degrees about Y and X, the object and ending sets (0x0601aba2, 0x0601ae4c), the object list
// (camera 0x0601e7b4, car 0x0601e9b6, figure 0x0601ed1c) on eight cleared nodes, the car (0x0601ea76) and the
// flakes (0x0601eab2); fade in from 255 to 0 by -12, NBG2 alone on.
void f_0601e4e8() {
    f_06005560();
    f_060173ac(5, 0x52);
    G<byte>(0x060aa804) = byte(G<byte>(0x060aa804) | 3);
    G<undefined2>(0x060aa860) = 0;
    G<uint>(0x060a001c) = 0x0601e664u;  // next scene
    G<uint>(kHook) = 0x0601e6dau;
    f_0600460c();
    f_06015b80();
    for (std::uint32_t a = 0x060aa87e; a <= 0x060aa884; a += 2) G<undefined2>(a) = 0;
    f_06004818();
    f_060183d4();
    f_06018db4(G<char>(0x060aa82e));
    f_0601a6ec(0x10000);
    const Ptr<int> m = P<int>(f_06017d18());
    f_06017fc2(m, -0x2000);
    f_06017f76(m, -0x2000);
    f_0601a718(m);
    f_0601aba2();
    f_0601ae4c();
    f_0601d6bc(0, 0x060e4000, 0x80);
    G<int>(kEndingTime) = 0;
    f_0601bbdc();
    f_0601bc20(0x0601e7b4);
    f_0601bc20(0x0601e9b6);
    f_0601bc20(0x0601ed1c);
    f_0601ea76();
    f_0601eab2();
    f_0602253c(0xff, 0, -12);
    G<undefined2>(0x25f80020) = 0x10;  // BGON
    G<undefined2>(0x060aa8e6) = 0x10;
    f_0600553c();
}

// 0x0601e664: the ending's loop (scene): state 0x2404, 0x06017580, 0x060225dc, the slave's frame (job 0x0601864a),
// the master's (0x06018634), the rotation parameters (0x06015f6c into 0x060AA9F0), the object list (0x0601bbe8),
// the podium on the slave (job 0x0601ea48), the flakes (0x0601eb94), the VDP1 list (0x0601b284), the hook
// (0x0601dbe4), the pads' presses cleared, the frame wait with state 0x26; until bit 1 of 0x060AA803 is set. Then
// the next scene 0x0601ef34.
// At tick 60 (D0007) the loop takes one field a step, as the race's (code_06011.cpp): the hook (its times and counts,
// in 30 Hz frames) on the even sub-step; the fade, the camera, the figure's time (0x0601cf44) and the flakes in half
// moves every step; one wait, in which vblank-in state 0x24 also does state 0x26's work.
void f_0601e664() {
    rate::enter_scene(true);
    const bool one_field = rate::one_field();
    do {
        G<undefined2>(0x060aa800) = 0x2404;
        f_06017580();
        f_060225dc();
        f_06017b90(0x0601864a);
        f_06018634();
        f_06015f6c(0x060aa9f0);
        f_0601bbe8();
        f_06017b90(0x0601ea48);
        f_0601eb94();
        f_0601b284();
        if (rate::full()) f_0601dbe4();
        G<undefined2>(0x060aa994) = 0;
        G<undefined2>(0x060aa99a) = 0;
        if (one_field) {
            rate::end_step();
            while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
        } else {
            f_0600521c(0x26);
        }
    } while ((G<byte>(kFlags) & 2) == 0);
    rate::leave_scene();
    G<byte>(kFlags) = byte(G<byte>(kFlags) & 0xfd);
    G<uint>(0x060a001c) = 0x0601ef34u;  // next scene
}

// 0x0601e6da (hook): from time 92 on, fade out (0 to 255 by 12), sound 0x06016f3c(0, 0, 48) and the hook 0x0601e708.
void f_0601e6da() {
    if (G<short>(kEndingTime) < 0x5c) return;
    G<uint>(kHook) = 0x0601e708u;
    f_0602253c(0, 0xff, 12);
    f_06016f3c(0, 0, 48);
}

// 0x0601e708 (hook): from time 103 on, the countdown 0x060D009C = 0 and the hook 0x0601e726.
void f_0601e708() {
    if (G<short>(kEndingTime) < 0x67) return;
    G<uint>(0x060d009c) = 0u;
    G<uint>(kHook) = 0x0601e726u;
}

// 0x0601e726 (hook): count 0x060D009C down; at 0x708 or above (unsigned: from 0 it is at once) end the loop (bit 1
// of 0x060AA803).
void f_0601e726() {
    const std::uint32_t count = G<uint>(0x060d009c) - 1u;
    G<uint>(0x060d009c) = count;
    if (count >= 0x708u) G<byte>(kFlags) = byte(G<byte>(kFlags) | 2);
}

// 0x0601e7b4 (object handler): the camera node's start: position (0, 4.01, -112.0) (+20..+28), angles (+32..+40)
// and +16 cleared; then the handler 0x0601e7ce, run at once.
void f_0601e7b4(Ptr<int> m, uint node) {
    G<int>(node + 20) = 0;
    G<int>(node + 24) = 0x0004028f;
    G<int>(node + 28) = std::int32_t(0xff900000u);
    G<int>(node + 32) = 0;
    G<int>(node + 36) = 0;
    G<int>(node + 40) = 0;
    G<int>(node + 16) = 0;
    G<uint>(node) = 0x0601e7ceu;
    f_0601e7ce(m, node);
}

// 0x0601e7ce (object handler): the camera: the time (0x060D0118) * 2 / 210 (division unit, at most 1.0) along the
// B-spline (0x0601ba04, weights at +48) of the four points at 0x0601E940 (12 bytes each) to its position (+20..+28),
// aimed at the car's position 1.0 higher (0x0601ba6c: pitch +32, heading +36; both negated to the camera slot's words
// 0x060AA9C4 / 0x060AA9C6, 0x060AA9C8 = 0); the view matrix from the identity (0x06017d18; mirrored by 0x06017f34),
// turned by minus the roll (+40), pitch and heading and moved by minus the position, copied to the slave's
// (0x060D1800); +16 steps by 0x80 (16 bits); the slave's cache purged (job 0x0601d5b8).
void f_0601e7ce(Ptr<int>, uint node) {
    const std::int32_t twice = std::int32_t(G<uint>(kEndingTime) << 1);
    std::int32_t t = sh2::div64(sh2::widen(twice), 0xd20000);
    if (!(0x10000 > t)) t = 0x10000;
    const Ptr<int> w = P<int>(node + 48);
    f_0601ba04(t, w);
    for (std::uint32_t axis = 0; axis < 3; ++axis) {
        std::int64_t sum = 0;
        for (std::uint32_t k = 0; k < 4; ++k) {
            sum += std::int64_t(G<int>(0x0601e940 + axis * 4 + k * 12)) * w[std::int32_t(k)];
        }
        G<int>(node + 20 + axis * 4) = sh2::mid(sum);
    }
    {
        SatStack frame;
        const Ptr<int> target = frame.alloc<int>(3);
        const Ptr<int> heading = frame.alloc<int>(1);
        target[0] = G<int>(kCar + 24).get();
        target[1] = G<int>(kCar + 28) + 0x10000;
        target[2] = G<int>(kCar + 32).get();
        const int pitch = f_0601ba6c(P<int>(node + 20), target, heading);
        G<int>(node + 32) = pitch;
        G<int>(node + 36) = heading[0].get();
        G<short>(0x060aa9b0 + 20) = short(-pitch);
        G<short>(0x060aa9b0 + 22) = short(-heading[0].get());
        G<short>(0x060aa9b0 + 24) = 0;
    }
    const Ptr<int> m = P<int>(f_06017d18());
    if (G<byte>(0x060aa82e) != 0) f_06017f34(m);
    f_06018012(m, -G<int>(node + 40));
    f_06017f76(m, -G<int>(node + 32));
    f_06017fc2(m, -G<int>(node + 36));
    f_06017dbc(m, -G<int>(node + 20), -G<int>(node + 24), -G<int>(node + 28));
    f_06017d88(m, P<int>(0x060d1800));
    G<int>(node + 16) = (G<int>(node + 16) + rate::half(0x80)) & 0xffff;
    f_06017b90(0x0601d5b8);
}

// 0x0601e970: the direction from the point `from` to the point `to` (x, y, z, 16.16): the pitch, the angle of
// (dz, dy) (returned in r0), and the heading, the angle of (dx, dz) less a quarter turn (r1, here into `heading`).
int f_0601e970(Ptr<int> from, Ptr<int> to, Ptr<int> heading) {
    const int yaw = f_0601b7c0(to[0] - from[0], to[2] - from[2]);
    const int pitch = f_0601b7c0(to[2] - from[2], to[1] - from[1]);
    *heading = yaw - 0x4000;
    return pitch;
}

// 0x0601e9b6 (object handler): the car node's start: the car's draw kind (+92) from 0x060AA80A (2 becomes 10);
// then the handler 0x0601e9d2, run at once.
void f_0601e9b6(Ptr<int> m, uint node) {
    G<uint>(node) = 0x0601e9d2u;
    const std::int8_t kind = G<std::int8_t>(0x060aa80a);
    G<std::int8_t>(kCar + 92) = kind == 2 ? std::int8_t(10) : kind;
    f_0601e9d2(m, node);
}

// 0x0601e9d2 (object handler): draw the car (0x060101e8, kind 0, view matrix 0x060D1000), then the podium of its
// kind (16 bytes each at 0x0601EA18: position, model) turned half a turn about Y (0x06018908) with the matrix
// 0x060101e8 leaves in r4: the view matrix, or its pushed copy when the car was not drawn (off screen or past the
// last distance at 0x060D01E8).
void f_0601e9d2(Ptr<int>, uint) {
    Ptr<int> m = P<int>(0x060d1000);
    f_060101e8(m, 0, kCar);
    const Ptr<int> pushed = m + 12;
    if (!f_0601d8d4(pushed, 0x30000) || pushed[11] > G<int>(0x060d01e0 + 8)) m = pushed;
    const std::uint32_t entry = 0x0601ea18 + std::uint32_t(car_kind()) * 16;
    f_06017d4e(m, m);
    const Ptr<int> local = m + 12;
    f_06017dd0(local, P<int>(entry));
    f_06017fc2(local, 0x8000);
    f_06018908(local, G<uint>(entry + 12));
}

// 0x0601ea48 (slave job): the podium's base, model 0x06048348 with the slave's view matrix (0x060D1800) and
// near-plane clipping: the near plane at 1.5 and loader 0x06018AE8, then the near plane at 0.5 and loader 0x06018AB8.
void f_0601ea48() {
    hw::AsSlave slave;
    constexpr std::uint32_t kSlaveBlock = 0x060d1c00;
    G<undefined1>(0xfffffe92) = 0x11;
    G<uint>(kSlaveBlock + 148) = 0x06018ae8u;
    f_060186a6(kSlaveBlock, 0x18000);
    f_06018a10(P<int>(0x060d1800), 0x06048348);
    G<uint>(kSlaveBlock + 148) = 0x06018ab8u;
    f_060186a6(kSlaveBlock, 0x8000);
}

// 0x0601ea76: place the car (0x060B0000) for the ending: position (0.42, 2.12, -100.69), heading 0xFFFCDBC1, the
// other angles, speeds (+36..+56) and the draw kind (+92) cleared, +180 = 0x1111, +60 / +64 / +68 = 0x23D70.
void f_0601ea76() {
    G<int>(kCar + 24) = 0x6b85;
    G<int>(kCar + 28) = 0x21eb8;
    G<int>(kCar + 32) = std::int32_t(0xff9b4f5du);
    G<int>(kCar + 16) = std::int32_t(0xfffcdbc1u);
    G<int>(kCar + 12) = 0;
    G<int>(kCar + 20) = 0;
    for (std::uint32_t a = kCar + 36; a <= kCar + 56; a += 4) G<int>(a) = 0;
    G<byte>(kCar + 92) = byte(0);
    G<undefined2>(kCar + 180) = 0x1111;
    G<int>(kCar + 60) = 0x23d70;
    G<int>(kCar + 64) = 0x23d70;
    G<int>(kCar + 68) = 0x23d70;
}

// 0x0601eab2: start the 70 flakes (0x0601eade), each at a height of 1.0 plus a random 0..6.5 (+4).
void f_0601eab2() {
    std::uint32_t flake = kFlakes;
    for (int n = kFlakeCount; n != 0; --n, flake += 64) {
        f_0601eade(flake);
        G<int>(flake + 4) = sh2::mul_high(std::int32_t(uint(f_0601d6cc()) << 16), 0x68db8) + 0x10000;
    }
}

// 0x0601eade: a flake (r14) anew (0x0601d6cc random numbers, in order): X and Z within 8.0 of the car's (+0, +8),
// spins (+24..+32) of 0..1.57, angles (+12..+20) of -6.5..6.5 and one of the eight models at 0x0601EB74 (+36 its
// index, +40 the model).
void f_0601eade(uint flake) {
    G<int>(flake + 0) = std::int32_t((uint(f_0601d6cc()) & 0xfffff) - 0x80000 + G<uint>(kCar + 24));
    G<int>(flake + 8) = std::int32_t((uint(f_0601d6cc()) & 0xfffff) - 0x80000 + G<uint>(kCar + 32));
    for (std::uint32_t at = 24; at <= 32; at += 4) {
        G<int>(flake + at) = sh2::mul_high(std::int32_t(uint(f_0601d6cc()) & 0x7fffffff), 0x192a6);
    }
    for (std::uint32_t at = 12; at <= 20; at += 4) G<int>(flake + at) = sh2::mul_high(f_0601d6cc(), 0x68db8);
    const std::uint32_t model = uint(f_0601d6cc()) & 7;
    G<uint>(flake + 36) = model;
    G<uint>(flake + 40) = G<uint>(0x0601eb74 + model * 4);
}

// 0x0601eb94: move and draw the 70 flakes (0x0601ebb0) with the view matrix 0x060D1000.
void f_0601eb94() {
    std::uint32_t flake = kFlakes;
    for (int n = kFlakeCount; n != 0; --n, flake += 64) f_0601ebb0(P<int>(0x060d1000), flake);
}

// 0x0601ebb0: one flake (r14): above the ground (+4 > 0) drawn at its position when it can be on screen (radius:
// the view's depth, as 0x06017dd0 leaves r5), turned by its Z, X and Y angles (+20, +12, +16; 0x06018908, model
// +40); its angles then step by its spins and it falls by |Y| of (0, 0.03, 0) so turned, plus 0.06, and drifts by
// the X and Z of it. At or below the ground it goes back up 10.0 and starts anew (0x0601eade).
// At tick 60 (D0007) the angles and the fall take half steps, and a flake starts anew only on the even sub-step (its
// random draws on the 30 Hz cadence).
void f_0601ebb0(Ptr<int> m, uint flake) {
    if (!(G<int>(flake + 4) > 0)) {
        if (!rate::full()) return;
        G<int>(flake + 4) = G<int>(flake + 4) + 0xa0000;
        f_0601eade(flake);
        return;
    }
    f_06017d4e(m, m);
    const Ptr<int> local = m + 12;
    const std::int32_t radius = local[11];
    f_06017dd0(local, P<int>(flake));
    const auto turn = [&] {
        f_0601800c(local, G<int>(flake + 20));
        f_06017f70(local, G<int>(flake + 12));
        f_06017fbc(local, G<int>(flake + 16));
    };
    if (f_0601d8d4(local, radius)) {
        turn();
        f_06018908(local, G<uint>(flake + 40));
    }
    f_06017d24(local);
    turn();
    for (std::uint32_t at = 12; at <= 20; at += 4) {
        G<int>(flake + at) = G<int>(flake + at) + rate::half(G<int>(flake + at + 12));
    }
    SatStack frame;
    const Ptr<int> out = frame.alloc<int>(3);
    f_0601b9c4(local, P<int>(0x0601ec4c), out);
    std::int32_t fall = out[1];
    if (!(fall > 0)) fall = -fall;
    G<int>(flake + 4) = G<int>(flake + 4) - rate::half(fall + 0xf5c);
    G<int>(flake + 0) = G<int>(flake + 0) + rate::half(out[0]);
    G<int>(flake + 8) = G<int>(flake + 8) + rate::half(out[2]);
}

// 0x0601ed1c (object handler): the figure node's start: time +12 = 0; then the handler 0x0601ed24, run at once.
void f_0601ed1c(Ptr<int> m, uint node) {
    G<int>(node + 12) = 0;
    G<uint>(node) = 0x0601ed24u;
    f_0601ed24(m, node);
}

// 0x0601ed24 (object handler): the figure beside the car: at the car's position raised and moved by the pair at
// 0x0601EDC8 (+8 for draw kind 10), when a sphere of 1.0 there can be on screen, turned by the car's X, Z and Y
// angles and animated (0x0601cf44) by the animation of the car's kind (0x0601EDD8); the ending's time (0x060D0118)
// = the node's (+12).
void f_0601ed24(Ptr<int>, uint node) {
    const Ptr<int> m = P<int>(0x060d1000);
    f_06017d4e(m, m);
    const Ptr<int> local = m + 12;
    const std::uint32_t offset = 0x0601edc8 + (G<std::int8_t>(kCar + 92) == 10 ? 8u : 0u);
    f_06017dbc(local, G<int>(kCar + 24), G<int>(kCar + 28) + G<int>(offset), G<int>(kCar + 32) + G<int>(offset + 4));
    if (f_0601d8d4(local, 0x10000)) {
        f_06017f70(local, G<int>(kCar + 12));
        f_0601800c(local, G<int>(kCar + 20));
        f_06017fbc(local, G<int>(kCar + 16));
        f_0601cf44(local, G<uint>(0x0601edd8 + std::uint32_t(car_kind()) * 4), node);
    }
    G<int>(kEndingTime) = G<int>(node + 12).get();
}

// 0x0601ef34: set up the staff roll (scene; its loop is 0x0601f0a0), a drive round the last course: display off,
// sound 0x060173ac(0, 0), the course (0x0601eff4), the race state (0x06004844, 0x060043c0, 0x060059b0), the camera
// slot pointer 0x060AA9AC = 0x060AA9B8, mode 0, VDP1 PTMR 2, main loop states 2 / 2, the staff data (0x0601f32a),
// the hook 0x0601f230 (camera set 3 at 0x060D0089, count 0x060D009C = 0), the cars and camera (0x0601f048), CD-DA
// track 12 (0x0600f756(12, 15)), the projection (0x060183d4), the car distances (0x060101b8), the mirror set-up
// (0x06018db4); NBG0-3 and RBG0 on.
void f_0601ef34() {
    f_06005560();
    f_060173ac(0, 0);
    f_0600460c();
    f_0601eff4();
    f_06004844();
    f_060043c0();
    f_060059b0();
    G<uint>(0x060aa9ac) = 0x060aa9b8u;
    G<byte>(0x060aa807) = byte(0);
    G<undefined2>(0x25d00004) = 2;  // VDP1 PTMR: draw at each frame change
    G<uint>(0x060a001c) = 0x0601f0a0u;  // next scene
    G<byte>(0x060aa806) = byte(G<byte>(0x060aa806) & 0xfe);
    G<undefined1>(0x060a0001) = 2;  // main loop: vblank-out state 2, wait with vblank-in state 2
    G<undefined1>(0x060a0013) = 2;
    f_0601f32a();
    G<uint>(kHook) = 0x0601f230u;
    G<byte>(0x060d0089) = byte(3);
    G<uint>(0x060d009c) = 0u;
    f_0601f048();
    f_0600f756(12, 15);
    f_060183d4();
    f_060101b8();
    f_06018db4(G<char>(0x060aa82e));
    G<undefined2>(0x25f80020) = 0x1f;  // BGON
    G<undefined2>(0x060aa8e6) = 0x1f;
    f_0600553c();
}

// 0x0601eff4: the staff roll's course: bit 0 of 0x060AA825 cleared, mode 0, 0x060AA810 = 2, the course words
// 3 / 6 / 12 / 24 (0x060AA87E..), the replay's byte +2 (0x060AFE00) to 0x060AA300 and its longword +12 to
// 0x060AAA5C and car 1's +116 (+120 = it + 0xF7FE); the course background (0x06004770) and graphics (0x0601ab6c).
void f_0601eff4() {
    G<byte>(0x060aa825) = byte(G<byte>(0x060aa825) & 0xfe);
    G<undefined2>(0x060aa860) = 0;
    G<byte>(0x060aa810) = byte(2);
    G<short>(0x060aa87e) = 3;
    G<short>(0x060aa880) = 6;
    G<short>(0x060aa882) = 12;
    G<short>(0x060aa884) = 24;
    G<byte>(0x060aa300) = G<byte>(0x060afe00 + 2).get();
    const std::uint32_t value = G<uint>(0x060afe00 + 12);
    G<uint>(0x060aaa5c) = value;
    G<uint>(0x060b0500 + 116) = value;
    G<uint>(0x060b0500 + 120) = value + 0xf7feu;
    f_06004770();
    f_0601ab6c();
}

}  // namespace stratos::game
