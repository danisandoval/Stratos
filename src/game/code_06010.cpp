// Ported functions at 0x06010000-0x06010FFF: the renderer's distance defaults and the drawing of a car: body,
// extras, wheels and shadow by level of detail.
//
// Car object (r14 and GBR): +12/+16/+20 rotation about X, Y, Z (radians, 16.16), +24 position, +48 steering,
// +56 wheel spin, +60..+72 wheel lift, +76..+88 ground height under each wheel, +92 model set, +93 extra part,
// +180 the surface nibbles, +896 the draw routine, +900 the draw kind.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/wide.h"

namespace stratos::game {

// 0x06010004: wrap the angle `radians` (r0, 16.16) to [-pi, pi] (one turn added or taken off).
int f_06010004(int radians) {
    constexpr int kPi = 0x3243f, kTurn = 2 * kPi;
    if (radians > 0) return radians > kPi ? radians - kTurn : radians;
    return radians >= -kPi ? radians : radians + kTurn;
}

namespace {
// The camera slot's angle word at +off plus its offset word (GBR = the slot) at +off + 6.
std::int32_t camera_angle(std::uint32_t slot, std::uint32_t off) {
    return std::int32_t(G<short>(slot + off)) + std::int32_t(G<short>(slot + off + 6));
}
// The scale the camera matrices start with (0x0601013C: X, Y, Z).
void camera_scale(Ptr<int> m) {
    f_06017ebc(m, G<int>(0x0601013c), G<int>(0x06010140), G<int>(0x06010144));
}
}  // namespace

// 0x06010070: the camera's position (slot r14 and GBR) into +8..+16: on a pushed copy of the matrix `m` (r4), the
// translation = the car's position (r13 +24) plus the slot's offset +44; rotations Y, X, Z by minus the angles plus
// their offsets; translated by the offset +32 in its own axes.
void f_06010070(Ptr<int> m, uint slot, uint car) {
    f_06017d4c(m);
    const Ptr<int> top = m + 12;
    const int x = G<int>(car + 24) + G<int>(slot + 44);
    const int y = G<int>(car + 28) + G<int>(slot + 48);
    const int z = G<int>(car + 32) + G<int>(slot + 52);
    top[3] = x;
    top[7] = y;
    top[11] = z;
    f_06017fc2(top, -camera_angle(slot, 22));
    f_06017f76(top, -camera_angle(slot, 20));
    f_06018012(top, -camera_angle(slot, 24));
    f_06017dbc(top, G<int>(slot + 32), G<int>(slot + 36), G<int>(slot + 40));
    G<int>(slot + 8) = top[3];
    G<int>(slot + 12) = top[7];
    G<int>(slot + 16) = top[11];
}

// 0x060100d8: the view matrix `m` (r4) of the camera (slot r14 and GBR): the scale, the translation minus the offset
// +32, rotations Z, X, Y by the angles plus their offsets, then translated by minus (car position + offset +44).
// (The SH-2 code adds +52 to Y and leaves Z without it: kept.)
void f_060100d8(Ptr<int> m, uint slot, uint car) {
    camera_scale(m);
    const int ox = -G<int>(slot + 32), oy = -G<int>(slot + 36), oz = -G<int>(slot + 40);
    m[3] = ox;
    m[7] = oy;
    m[11] = oz;
    f_06018012(m, camera_angle(slot, 24));
    f_06017f76(m, camera_angle(slot, 20));
    f_06017fc2(m, camera_angle(slot, 22));
    const int x = -(G<int>(car + 24) + G<int>(slot + 44));
    const int y = -(G<int>(car + 28) + G<int>(slot + 48)) + G<int>(slot + 52);
    const int z = -G<int>(car + 32);
    f_06017dbc(m, x, y, z);
}

// 0x06010148: the view matrix `m` (r4) of the camera at +8 (slot r14) without roll: the scale, rotations X and Y by
// the angle words +20 / +22, translated by the position +8..+16.
void f_06010148(Ptr<int> m, uint slot) {
    camera_scale(m);
    f_06017f76(m, G<short>(slot + 20));
    f_06017fc2(m, G<short>(slot + 22));
    f_06017dd0(m, P<int>(slot + 8));
}

// 0x0601016c: the view matrix `m` (r4) of the camera at +8 (slot r14): the scale, rotations Z, X, Y by the angle
// words (no offsets), translated by the position +8..+16.
void f_0601016c(Ptr<int> m, uint slot) {
    camera_scale(m);
    f_06018012(m, G<short>(slot + 24));
    f_06017f76(m, G<short>(slot + 20));
    f_06017fc2(m, G<short>(slot + 22));
    f_06017dd0(m, P<int>(slot + 8));
}

namespace {

// Draw `model` with the matrix `m` by the car's draw routine (+896): on either CPU (0x060186fc), here (0x06018908)
// or only counted (0x06010654).
void draw_part(std::uint32_t object, Ptr<int> m, std::uint32_t model) {
    const std::uint32_t fn = G<uint>(object + 896);
    switch (fn) {
    case 0x060186fc: f_060186fc(m, model); break;
    case 0x06018908: f_06018908(m, model); break;
    case 0x06010654: f_06010654(m, model); break;
    default: call(fn, m.addr, model); break;
    }
}

// The wheel `i` of the part set `desc`: its mount (desc +0, 12 bytes each).
std::uint32_t wheel_mount(std::uint32_t desc, int i) { return G<uint>(desc) + std::uint32_t(i) * 12; }

}  // namespace

// 0x060101b8: copy the three default longwords at 0x060101DC to 0x060D01E0.
void f_060101b8() {
    for (std::uint32_t i = 0; i < 3; ++i) G<undefined4>(0x060d01e0 + 4 * i) = G<undefined4>(0x060101dc + 4 * i).get();
}

// 0x060101e8: draw the car `object` (r14, GBR) with the view matrix `m` (r4) as `kind` (r5, +900): the draw routine
// (+896) from the table at 0x060101F8; at its position (+24) when a sphere of 3.0 there can be on screen, turned by
// its Y, X and Z rotations; by its depth against the distances at 0x060D01E0: near (0x0601029e) or middle
// (0x060103be) detail with the dust (0x0601d0e6), far (0x0601042c), or nothing past the last.
void f_060101e8(Ptr<int> m, int kind, uint object) {
    G<int>(object + 900) = kind;
    const std::uint32_t target = G<uint>(0x060101f8 + std::uint32_t(kind) * 4);
    switch (target) {
    case 0x06010208: G<uint>(object + 896) = 0x060186fcu; break;
    case 0x0601020e: G<uint>(object + 896) = 0x06018908u; break;
    case 0x06010214: G<uint>(object + 896) = 0x06010654u; break;
    default: sat::fatal("0x060101e8: draw kind outside its table");
    }
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(object + 24));
    if (!f_0601d8d4(local, 0x30000)) return wide::car_culled(local.addr, object, -1, 0);  // (host-drawn in the strips)
    f_06017fbc(local, G<int>(object + 16));
    f_06017f70(local, G<int>(object + 12));
    f_0601800c(local, G<int>(object + 20));
    wide::car_drawn(local.addr, object);  // (a check only, STRATOS_CAR_CHECK)
    wide::car_lod(local.addr, object);    // (enhanced renderer: the host draws it at near detail; host-side only)
    constexpr std::uint32_t kDistances = 0x060d01e0;
    const std::int32_t z = local[11];
    if (z > G<int>(kDistances + 8)) return;
    if (z > G<int>(kDistances + 4)) {
        f_0601042c(local, f_06010630(object, 0x0601087c), object);
        wide::car_lod_end();
        return;
    }
    if (G<int>(kDistances) > z) {
        f_0601029e(local, f_06010630(object, 0x06010874), object);
    } else {
        f_060103be(local, f_06010630(object, 0x0601087c), object);
    }
    wide::car_lod_end();
    f_0601d0e6(m, object);
}

// 0x0601029e: the car at near detail with its matrix `m` (r4) and parts `desc` (r8): body (+12), extra (0x0601039c),
// the four wheels (+8, mounts +0) lifted by +60.., the front two steered (+48), all spun (-(+56)), each drawn when a
// sphere of 0.25 can be on screen; then the shadow (+4) at the car's position on the average ground height under
// the wheels (less 0.02), turned by its heading and tilted by the height differences, when a sphere of 3.0 can be
// on screen.
void f_0601029e(Ptr<int> m, uint desc, uint object) {
    wide::car_desc(desc, object);  // (D0005 step 2: a debug print only)
    draw_part(object, m, G<uint>(desc + 12));
    f_0601039c(m, desc, object);
    const Ptr<int> wheel = m + 12;
    for (int i = 0; i < 4; ++i) {
        f_06017d4e(m, m);
        const std::uint32_t at = wheel_mount(desc, i);
        f_06017dbc(wheel, G<int>(at), G<int>(at + 4) + (G<int>(object + 60 + std::uint32_t(i) * 4) >> 4), G<int>(at + 8));
        if (f_0601d8d4(wheel, 0x4000)) {
            if (i <= 1) f_06017fbc(wheel, G<int>(object + 48));
            f_06017f70(wheel, -G<int>(object + 56));
            draw_part(object, wheel, G<uint>(G<uint>(desc + 8) + std::uint32_t(i) * 4));
        } else {
            wide::car_culled(wheel.addr, object, i, desc);  // (host-drawn in the strips)
        }
    }
    const Ptr<int> view = m + -12;
    const Ptr<int> shadow = m;
    f_06017d4e(view, view);
    const std::int32_t h0 = G<int>(object + 76), h1 = G<int>(object + 80), h2 = G<int>(object + 84),
                       h3 = G<int>(object + 88);
    f_06017dbc(shadow, G<int>(object + 24), ((h0 + h1 + h2 + h3) >> 2) - 0x51e, G<int>(object + 32));
    f_06017fbc(shadow, G<int>(object + 16));
    f_06017f70(shadow, sh2::mul_high(0x3ced9168, (h0 + h1) - (h2 + h3)));
    f_0601800c(shadow, sh2::mul_high(0x553f7cee, (h0 + h2) - (h1 + h3)));
    if (f_0601d8d4(shadow, 0x30000)) draw_part(object, shadow, G<uint>(desc + 4));
    else wide::car_culled(shadow.addr, object, 4, desc);  // (host-drawn in the strips)
}

// 0x0601039c: the car's extra part with its matrix `m`: parts +20 when +93 is set, else +16; none when 0.
void f_0601039c(Ptr<int> m, uint desc, uint object) {
    const std::uint32_t model = G<uint>(desc + (G<byte>(object + 93) != 0 ? 20u : 16u));
    if (model != 0) draw_part(object, m, model);
}

// 0x060103be: the car at middle detail: body, the four wheels lifted and the front two steered, no spin, no test.
void f_060103be(Ptr<int> m, uint desc, uint object) {
    wide::car_desc(desc, object);  // (D0005 step 2: a debug print only)
    draw_part(object, m, G<uint>(desc + 12));
    const Ptr<int> wheel = m + 12;
    for (int i = 0; i < 4; ++i) {
        f_06017d4e(m, m);
        const std::uint32_t at = wheel_mount(desc, i);
        f_06017dbc(wheel, G<int>(at), G<int>(at + 4) + (G<int>(object + 60 + std::uint32_t(i) * 4) >> 4), G<int>(at + 8));
        if (i <= 1) f_06017fbc(wheel, G<int>(object + 48));
        draw_part(object, wheel, G<uint>(G<uint>(desc + 8) + std::uint32_t(i) * 4));
    }
}

// 0x0601042c: the car at far detail: body, the four wheels lifted by the average of +60..+72.
void f_0601042c(Ptr<int> m, uint desc, uint object) {
    wide::car_desc(desc, object);  // (D0005 step 2: a debug print only)
    draw_part(object, m, G<uint>(desc + 12));
    const std::int32_t lift =
        (G<int>(object + 60) + G<int>(object + 64) + G<int>(object + 68) + G<int>(object + 72)) >> 6;
    const Ptr<int> wheel = m + 12;
    for (int i = 0; i < 4; ++i) {
        f_06017d4e(m, m);
        const std::uint32_t at = wheel_mount(desc, i);
        f_06017dbc(wheel, G<int>(at), G<int>(at + 4) + lift, G<int>(at + 8));
        draw_part(object, wheel, G<uint>(G<uint>(desc + 8) + std::uint32_t(i) * 4));
    }
}

namespace {
// 0x060104fc's body (0x06010502) with the part-set table `sets` (r5).
void draw_select_car(Ptr<int> m, int kind, uint object, std::uint32_t sets);
}  // namespace

// 0x060104f4: as 0x060104fc with the part sets at 0x06010E64 (the menus' preview cars).
void f_060104f4(Ptr<int> m, int kind, uint object) { draw_select_car(m, kind, object, 0x06010e64); }

// 0x060104fc: draw the car `object` (r14, GBR) on this CPU for the car select, in its own space: `kind` to +900;
// the part set from the table at 0x06010874 (+4 when +94 is set; 16 bytes per model set +92); the view (`m` + 48)
// set to the identity and pushed, moved to the car's position (+24) and turned by its X, Y and Z angles (+12, +16,
// +20; 16-bit angles); body (+12) and extra (+16, when there is one); with kind 0 the shadow (+4) moved by the
// vector at 0x0601060C (0x06010618 for model sets other than 0); the four wheels (+8, mounts +0) lifted by the
// table at 0x06010624 (by model set, 10 counting as 2).
void f_060104fc(Ptr<int> m, int kind, uint object) { draw_select_car(m, kind, object, 0x06010874); }

namespace {
void draw_select_car(Ptr<int> m, int kind, uint object, std::uint32_t sets) {
    G<int>(object + 900) = kind;
    const std::uint32_t table = sets + (G<byte>(object + 94) != 0 ? 4u : 0u);
    const std::uint32_t desc = G<uint>(table + std::uint32_t(std::int32_t(G<std::int8_t>(object + 92))) * 16);
    const Ptr<int> view = m + 12, car = m + 24, part = m + 36;
    f_06017d24(view);
    f_06017d4e(view, view);
    f_06017dd0(car, P<int>(object + 24));
    f_06017f76(car, G<int>(object + 12));
    f_06017fc2(car, G<int>(object + 16));
    f_06018012(car, G<int>(object + 20));
    f_060189b8(car, G<uint>(desc + 12));
    if (G<uint>(desc + 16) != 0) f_060189b8(car, G<uint>(desc + 16));
    if (G<int>(object + 900) == 0 && G<uint>(desc + 4) != 0) {
        f_06017d4e(car, car);
        f_06017dd0(part, P<int>(G<byte>(object + 92) != 0 ? 0x06010618u : 0x0601060cu));
        f_060189b8(part, G<uint>(desc + 4));
    }
    std::int32_t set = G<std::int8_t>(object + 92);
    if (set == 10) set = 2;
    const std::int32_t lift = G<int>(0x06010624 + std::uint32_t(set) * 4);
    std::uint32_t mount = G<uint>(desc);
    for (std::uint32_t i = 0; i < 4; ++i, mount += 12) {
        f_06017d4e(car, car);
        f_06017dbc(part, G<int>(mount), G<int>(mount + 4) + lift, G<int>(mount + 8));
        f_060189b8(part, G<uint>(G<uint>(desc + 8) + i * 4));
    }
}
}  // namespace

// 0x06010630: the car's part set (r8) from the table `table` (r5; 16 bytes per model set +92): its second entry
// for draw kind 2, or when the surface nibbles (+180) less 0x1111 have a borrow bit (0x8888).
uint f_06010630(uint object, uint table) {
    if (G<int>(object + 900) == 2) {
        table += 4;
    } else if (((std::int32_t(G<short>(object + 180)) - 0x1111) & 0x8888) != 0) {
        table += 4;
    }
    return G<uint>(table + std::uint32_t(G<byte>(object + 92)) * 16);
}

// 0x06010654: count the model `model` (r5) in the master's projection block (+168 vertices, +170 polygons) without
// drawing it.
void f_06010654(Ptr<int>, uint model) {
    constexpr std::uint32_t kMaster = 0x060d1400;
    const std::uint32_t counts = G<uint>(model);
    G<ushort>(kMaster + 168) = ushort(G<ushort>(kMaster + 168) + (counts >> 16));
    G<ushort>(kMaster + 170) = ushort(G<ushort>(kMaster + 170) + (counts & 0xffff));
}

// 0x06010680: the speed gauge needle (gbr = car object `block`; r4 the matrix `m`, kept): +960 = 0xFF840048 (the
// draw offset, through 0x060186e4) and +964 = 0x1000 (the scale); on the identity at `m` + 48, translated by the
// vector at 0x06010704, turned about Z by the speed +140 (at least 0x03200000) times 0xE8BA: below 0x0FA00000 by
// its high product with 0x20C49, else 0x2000 plus the high product of the excess with 0x83127; scaled by +964 on
// all three axes; model 0x060F0890 drawn (0x060189b8); then the draw offset back to 0.
namespace {
void gauge(uint block, Ptr<int> m);
}

// 0x06010674: the two-player gauge: as 0x06010680 with the draw offset 0xFF840010 and the scale 0x2000.
void f_06010674(uint block, Ptr<int> m) {
    G<uint>(block + 960) = 0xff840010u;
    G<uint>(block + 964) = 0x2000u;
    gauge(block, m);
}

void f_06010680(uint block, Ptr<int> m) {
    G<uint>(block + 960) = 0xff840048u;
    G<uint>(block + 964) = 0x1000u;
    gauge(block, m);
}

namespace {
// 0x06010688: the gauge of 0x06010680 / 0x06010674 with the offset +960 and the scale +964 set.
void gauge(uint block, Ptr<int> m) {
    f_060186e4(G<uint>(block + 960));
    const Ptr<int> top = m + 12;
    f_06017d24(top);
    f_06017dd0(top, P<int>(0x06010704));
    std::int32_t speed = G<int>(block + 140);
    constexpr std::int32_t kMinSpeed = 0x03200000;
    if (!(speed > kMinSpeed)) speed = kMinSpeed;
    const std::int32_t v = sh2::fixmul(0xe8ba, speed);
    constexpr std::int32_t kKnee = 0x0fa00000;
    if (v >= kKnee) {
        f_06018012(top, sh2::mul_high(v - kKnee, 0x00083127) + 0x2000);
    } else {
        f_06018012(top, sh2::mul_high(v, 0x00020c49));
    }
    const std::int32_t scale = G<int>(block + 964);
    f_06017ebc(top, scale, scale, scale);
    f_060189b8(top, 0x060f0890);
    f_060186e4(0);
}
}  // namespace

// 0x06010710: the start countdown's model (r4 the matrix `m`, kept; r5 `digit` 0..3, r6 `t` the zoom time): nothing
// when `t` is 0; else on the identity at `m` + 48, translated by the vector at 0x060107A8, scaled on all three axes
// by fixmul(a, t) + b from the 8-byte entry `digit` of the table at 0x060107B4, the model of the longword table at
// 0x060107D4 drawn here (0x06018908).
void f_06010710(Ptr<int> m, int digit, int t) {
    if (t == 0) return;
    const Ptr<int> top = m + 12;
    f_06017d24(top);
    f_06017dd0(top, P<int>(0x060107a8));
    const std::uint32_t entry = 0x060107b4 + std::uint32_t(digit) * 8;
    const std::int32_t scale =
        std::int32_t(std::uint32_t(sh2::fixmul(G<int>(entry), t)) + std::uint32_t(G<int>(entry + 4).get()));
    f_06017ebc(top, scale, scale, scale);
    f_06018908(top, G<uint>(0x060107d4 + std::uint32_t(digit) * 4));
}

// 0x06010f0c: the race set-up (scene; the next one is the race 0x06011170, 0x06011108 in mode 10). Interrupts
// masked (SR = 0xF0, nothing to do in the port); 0x06005560, 0x06005310, the cars (0x06004844, 0x060049b8), the
// course (0x060043c0), 0x060059b0; race words 0x060AA00A / 0x060AA00C / 0x060AA807 cleared, bit 6 of 0x060AA803
// cleared, 0x25D00004 = 2; bit 0 of 0x060AA806 cleared, bytes 0x060A0001 / 0x060A0013 = 2; then 0x06017418,
// 0x06016a20, the first frame of the cars (0x06010fe0), the race screen (0x0601151c) and 0x0600553c.
void f_06010f0c() {
    f_06005560();
    f_06005310();
    f_06004844();
    f_060049b8();
    f_060043c0();
    f_060059b0();
    G<undefined2>(0x060aa00a) = 0;
    G<undefined2>(0x060aa00c) = 0;
    G<byte>(0x060aa807) = byte(0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xbf);
    G<undefined2>(0x25d00004) = 2;
    G<uint>(0x060a001c) = G<short>(0x060aa860) == 10 ? 0x06011108u : 0x06011170u;
    G<byte>(0x060aa806) = byte(G<byte>(0x060aa806) & 0xfe);
    G<byte>(0x060a0001) = byte(2);
    G<byte>(0x060a0013) = byte(2);
    f_06017418();
    f_06016a20();
    f_06010fe0();
    f_0601151c();
    f_0600553c();
}

// 0x06010fb0 / 0x06010fd4 (slave jobs posted by 0x06010fe0): a cache purge (CCR = 0x11).
void f_06010fb0() { G<undefined1>(0xfffffe92) = 0x11; }
void f_06010fd4() { G<undefined1>(0xfffffe92) = 0x11; }

// 0x06010fe0: the cars' first frame before the race (CCR = 0x11 first), by the mode 0x060AA860 (16-bit offsets at
// 0x06010FF4). Modes 0 / 2: the cars' callbacks (0x06005e84, 0x06006214), the camera hook, again, 0x06006668,
// 0x0600cad0 and 0x0600585c(0); then 0x060183d4, 0x06018db4(0x060AA82E) and the slave job 0x06010fb0. Mode 10: both
// cars twice (0x06005ee4), both cameras (0x06005e28 / 0x06005e34), 0x0600585c(0), 0x060185c0, 0x06018db4 and the
// slave job 0x06010fd4. The other modes: both cars twice, the camera hook, 0x0600585c(0), then as modes 0 / 2.
void f_06010fe0() {
    G<undefined1>(0xfffffe92) = 0x11;
    const std::uint32_t at = 0x06010ff2 + std::uint32_t(std::int32_t(G<short>(0x06010ff4 + std::uint32_t(G<short>(0x060aa860)))));
    if (at == 0x06011000) {
        f_06005e84();
        f_06006214();
        f_06005e20();
        f_06005e84();
        f_06005e20();
        f_06006668();
        f_0600cad0();
        f_0600585c(0);
    } else if (at == 0x06011034) {
        f_06005ee4();
        f_06005ee4();
        f_06005e20();
        f_0600585c(0);
    } else if (at == 0x06011050) {
        f_06005ee4();
        f_06005ee4();
        f_06005e28();
        f_06005e34();
        f_0600585c(0);
        f_060185c0();
        f_06018db4(G<char>(0x060aa82e));
        f_06017b90(0x06010fd4);
        return;
    } else {
        unported(at);
    }
    f_060183d4();
    f_06018db4(G<char>(0x060aa82e));
    f_06017b90(0x06010fb0);
}

}  // namespace stratos::game
