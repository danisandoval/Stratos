// Ported functions at 0x0600A000-0x0600AFFF: the course objects' driving, steering and flight steps.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// (D0007) The wall push of 0x0600a5f4 / 0x0600a7f4: half the depth `depth` (at the pose a tick ahead) each tick; at
// tick 60 the pose is half a tick ahead and each step pushes 2 (1 - sqrt(1/2)) of the depth found there (as
// 0x0600b9b8's push, code_0600b.cpp). `push(d, halved)` is the game's product for the depth d, halved or not.
template <class Push>
std::int32_t wall_push(std::int32_t depth, Push push) {
    if (!rate::halves()) return push(depth) >> 1;
    return push(rate::mul_q32(rate::twice(depth), rate::ease_q32(0x8000)));
}
// The velocity factor at the end of 0x0600a5f4 / 0x0600a7f4: the per-tick `grip` (0xff3b less the wall depth's part,
// times the car data's +44; or +44 alone) on `v`; at tick 60 its two factors rooted: `wall` is the first (-1 off the
// wall: none) and `data` the second.
std::int32_t grip_scale(std::int32_t grip, std::int32_t wall, std::int32_t data, std::int32_t v) {
    if (!rate::halves()) return sh2::fixmul(grip, v);
    if (wall >= 0) v = rate::mul_q32(v, rate::root_q32(wall));
    return rate::mul_q32(v, rate::root_q32(data));
}
std::int32_t negA(std::int32_t v) { return std::int32_t(0u - std::uint32_t(v)); }
std::int32_t absA(std::int32_t v) { return v < 0 ? negA(v) : v; }
// 0x0600c118's unit vector of the vector at `v` (r0, r1, r2 on the SH-2), read back from the port stack.
Sh2Vec unitA(uint v) {
    SatStack stack;
    const Ptr<int> u = stack.alloc<int>(3);
    f_0600c118(P<int>(v), u);
    return {u[0].get(), u[1].get(), u[2].get()};
}
// An angle difference brought into (-pi, pi) when it is pi or more away (16.16 radians; cmp/ge, unlike 0x0600bf58).
std::int32_t wrapA(std::int32_t d) {
    const std::int32_t pi = 0x3243f;
    if (absA(d) >= pi) d = std::int32_t(std::uint32_t(d) - std::uint32_t(d >= 0 ? pi : -pi) * 2u);
    return d;
}
// The ground kind word `kind` as four nibbles (+180 of an object).
short kind_nibbles(short kind) {
    const std::uint32_t k = std::uint32_t(std::int32_t(kind));
    const std::uint32_t k4 = (k << 4) | k;
    return short((k4 << 8) | k4);
}
}  // namespace

// 0x0600a374: the object `block` (r14 / gbr): its velocity turned into its heading frame, forward part to +52 and summed into +56; the lean +48 = slip +312 x -0.8 when |slip| > 0x8ED at speed +296 > 0xBDA1, else 0.
void f_0600a374(uint block) {
    SatStack stack;
    const Ptr<int> m = stack.alloc<int>(12);
    f_06017d24(m);
    f_06017fbc(m, negA(G<int>(block + 16)));
    const Sh2XZ local = f_0600c08c(G<int>(block + 36), 0, G<int>(block + 44), m);
    G<int>(block + 52) = local.z;
    G<int>(block + 56) = G<int>(block + 56) + rate::half(local.z);  // (half a tick's travel at tick 60, D0007)
    const int slip = G<int>(block + 312);
    int lean = 0;
    if (absA(slip) > 0x8ed && G<int>(block + 296) > 0xbda1) lean = sh2::fixmul(slip, std::int32_t(0xffff3334));
    G<int>(block + 48) = lean;
}

// 0x0600a3f0: the object `block` (r14 / gbr) on the course line 0x060B02B8: its segment +266 advanced past its position, the line height there to +272, the smoothed line point and heading half a segment on (+0x164 heading, Y 0), the view matrix `m` (r8) looking along it from that point, and the point at the lateral offset +280 into +0x10C / +0x114.
void f_0600a3f0(uint block, uint m) {
    const uint path = G<uint>(0x060b02b8);
    uint seg = path + uint(std::int32_t(G<short>(block + 266))) * 16;
    const int sx = G<int>(seg), sz = G<int>(seg + 8);
    const int dx = G<int>(seg + 16) - sx, dz = G<int>(seg + 24) - sz;
    const int rx = G<int>(block + 24) - sx, rz = G<int>(block + 32) - sz;
    int t = sh2::div64(std::int64_t(dx) * rx + std::int64_t(dz) * rz,
                       sh2::mid(std::int64_t(dx) * dx + std::int64_t(dz) * dz));
    if (t < 0) t = 0;
    if (t > 0x10000) {
        const uint whole = uint(t) >> 16;
        int index = G<short>(block + 266) + int(whole);
        t -= int(whole << 16);
        if (index >= 300) index -= 300;
        G<short>(block + 266) = short(index);
    }
    seg = path + uint(std::int32_t(G<short>(block + 266))) * 16;
    const int y0 = G<int>(seg + 4);
    G<int>(block + 272) = sh2::fixmul(G<int>(seg + 20) - y0, t) + y0;
    int index = G<short>(block + 266);
    t += 0x8000;
    if (t > 0x10000) {
        ++index;
        t -= 0x10000;
        if (index >= 300) index = 0;
    }
    const uint s = path + uint(index) * 16;
    const int lateral = G<int>(block + 280);
    // Quadratic B-spline weights of the point and of its tangent over three line points.
    const int t2 = sh2::fixmul(t, t);
    const int w1 = t + 0x8000 - t2;
    const int w2 = t2 >> 1;
    const int w0 = w2 - t + 0x8000;
    const int d0 = t - 0x10000, d1 = int(0u - uint(t) * 2u) + 0x10000, d2 = t;
    auto blend3 = [&](int a, int b, int c, uint p) {
        return sh2::mid(std::int64_t(a) * G<int>(p) + std::int64_t(b) * G<int>(p + 16) + std::int64_t(c) * G<int>(p + 32));
    };
    const int cx = blend3(w0, w1, w2, s), cz = blend3(w0, w1, w2, s + 8);
    const int hx = blend3(d0, d1, d2, s), hz = blend3(d0, d1, d2, s + 8);
    SatStack stack;
    const Ptr<int> heading = stack.alloc<int>(3);
    heading[0] = hx;
    heading[1] = 0;
    heading[2] = hz;
    const Ptr<int> view = P<int>(m);
    f_06017d24(view);
    f_0600bd0c(view, heading);
    f_06017dbc(view, negA(cx), 0, negA(cz));
    const Ptr<int> local = stack.alloc<int>(12);
    f_06017d24(local);
    f_06017dbc(local, cx, 0, cz);
    f_0600bcf0(local, heading);
    f_0600c0ce(lateral, 0, 0, local, P<int>(block + 0x10c));
    G<int>(block + 0x164) = hx;
    G<int>(block + 0x16c) = hz;
    G<int>(block + 0x168) = 0;
}

// 0x0600a5f4: the object `block` (r14 / gbr) steering on the ground: the ground at position + velocity (0x060083b4), kind nibbles to +180; on a floor the slope pushes +100 / +108 and the grip; the position from the ground point and normal; the angles +12..+20 eased to the ground's (0x0600adcc); the wheel heights +76..+88; the velocity scaled by the grip.
// At tick 60 (D0007): the ground point is half a tick ahead (the position moves by half the velocity), the wall push as
// 0x0600b9b8's (wall_push), the angles' easing factors and the grip rooted.
void f_0600a5f4(uint block) {
    SatStack stack;
    const uint f = stack.alloc<int>(0x30 / 4).addr;
    G<int>(f + 20) = G<int>(block + 24) + rate::half(G<int>(block + 36));
    G<int>(f + 24) = G<int>(block + 28).get();
    G<int>(f + 28) = G<int>(block + 32) + rate::half(G<int>(block + 44));
    f_060083b4(block, f + 20, f);
    const short kind = G<short>(f + 16);
    G<short>(block + 180) = kind_nibbles(kind);
    const uint table = G<uint>(block + 144);
    int wall = -1;
    if (kind == 0) {
        const int depth = G<int>(f + 12);
        const int nx = G<int>(f), nz = G<int>(f + 8);
        auto px = [&](int d) { return sh2::mul_high(int(uint(d) << 8), nx); };
        auto pz = [&](int d) { return sh2::mul_high(int(uint(d) << 8), nz); };
        G<int>(block + 100) = G<int>(block + 100) + wall_push(depth, px);
        G<int>(block + 108) = G<int>(block + 108) + wall_push(depth, pz);
        int grip = 0xff3b - sh2::fixmul(depth, G<int>(table + 48));
        if (grip < 0) grip = 0;
        wall = grip;
        G<int>(f + 44) = sh2::fixmul(grip, G<int>(table + 44));
        G<int>(f + 4) = absA(f_0600bc68(P<int>(f), P<int>(block + 0x164)));
        G<int>(f + 24) = G<int>(block + 272).get();
    } else {
        G<int>(f + 24) = G<int>(f + 24) + (G<int>(f + 12) >> 4);
        G<int>(f + 44) = G<int>(table + 44).get();
    }
    const int k = 0x004cccc0;
    // The horizontal normal offsets accumulate. Y is reset to the surface.
    G<int>(block + 24) = rate::half(sh2::mul_high(G<int>(f), k)) + G<int>(f + 20);
    G<int>(block + 28) = sh2::mul_high(G<int>(f + 4), k) + G<int>(f + 24);
    G<int>(block + 32) = rate::half(sh2::mul_high(G<int>(f + 8), k)) + G<int>(f + 28);
    G<int>(block + 60) = 0x19999;
    G<int>(block + 64) = 0x19999;
    G<int>(block + 68) = 0x19999;
    G<int>(block + 72) = 0x19999;
    f_0600adcc(P<int>(f), P<int>(block + 36), P<int>(f + 32));
    int ax = G<int>(f + 32), ay = G<int>(f + 36), az = G<int>(f + 40);
    if (G<short>(block + 264) == 0) {
        ax += rate::scale(0xf333, wrapA(G<int>(block + 12) - ax));
        // The game eases the roll too, then reuses its register for the yaw product's MACH (0x0600a768): the roll
        // stored is the high half of the yaw product.
        const int dy = wrapA(G<int>(block + 16) - ay);
        az = sh2::mul_high(dy, 0xe666);
        ay += rate::scale(0xe666, dy);
    }
    G<int>(block + 12) = ax;
    G<int>(block + 16) = ay;
    G<int>(block + 20) = az;
    const int s = f_0601b764(G<int>(block + 12));
    const int tilt = s + (s >> 2);
    const int base = G<int>(f + 24);
    G<int>(block + 76) = base + tilt;
    G<int>(block + 80) = base + tilt;
    G<int>(block + 84) = base - tilt;
    G<int>(block + 88) = base - tilt;
    const int grip = G<int>(f + 44), data = G<int>(table + 44);
    G<int>(block + 36) = grip_scale(grip, wall, data, G<int>(block + 36));
    G<int>(block + 40) = grip_scale(grip, wall, data, G<int>(block + 40));
    G<int>(block + 44) = grip_scale(grip, wall, data, G<int>(block + 44));
}

// 0x0600a7f4: the object `block` (r14 / gbr) in the air: half the pushes +100 / +108 into velocity and position (+300..+308 = velocity), 0x0600aeb4, the ground under a point 0.4 below the next position; a floor pushes and grips as in 0x0600a5f4, else suspension lift on +40 and the angles eased to the ground's; gravity 0x060AA100; wheel heights +76..+88, position += velocity, velocity scaled.
// At tick 60 (D0007): the pushes go whole into the velocity and half into the position; the next position is half a
// tick ahead for walls. Lift uses the change between tick endpoints. Each half
// applies half the lift and gravity, and roots the angle and grip factors.
void f_0600a7f4(uint block) {
    SatStack stack;
    const uint f = stack.alloc<int>(0x6c / 4).addr;
    const int hx = G<int>(block + 100) >> 1, hz = G<int>(block + 108) >> 1;
    const int vx = G<int>(block + 36) + hx, vz = G<int>(block + 44) + hz;
    const int px = G<int>(block + 24) + rate::half(hx), pz = G<int>(block + 32) + rate::half(hz);
    G<int>(block + 36) = vx;
    G<int>(block + 44) = vz;
    G<int>(block + 24) = px;
    G<int>(block + 32) = pz;
    G<int>(block + 100) = 0;
    G<int>(block + 104) = 0;
    G<int>(block + 108) = 0;
    G<int>(block + 300) = vx;
    G<int>(block + 308) = vz;
    G<int>(block + 304) = G<int>(block + 40).get();
    f_0600aeb4(block);
    G<int>(f + 20) = G<int>(block + 24) + rate::half(G<int>(block + 36));
    G<int>(f + 24) = G<int>(block + 28) + rate::half(G<int>(block + 40));
    G<int>(f + 28) = G<int>(block + 32) + rate::half(G<int>(block + 44));
    const Ptr<int> m = P<int>(f + 60);
    f_06017d24(m);
    f_06017dd0(m, P<int>(f + 20));
    f_06017fbc(m, G<int>(block + 16));
    f_06017f70(m, G<int>(block + 12));
    f_0601800c(m, G<int>(block + 20));
    f_0600bfdc(0, std::int32_t(0xffff9999), 0, m, P<int>(f + 32));
    f_060083b4(block, f + 32, f);
    // Use the tick endpoint for lift, but let the wall solver see only
    // a contact reached during the current half.
    const bool first = rate::halves() && rate::full();
    const int old_load = G<int>(block + 60);
    const int old_right = G<int>(block + 64);
    if (first && G<short>(f + 16) != 0) {
        for (uint j = 0; j < 3; ++j)
            G<uint>(f + 20 + 4 * j) = G<uint>(f + 32 + 4 * j) + uint(rate::half_b(G<int>(block + 36 + 4 * j)));
        f_060083b4(block, f + 20, f);
        if (G<short>(f + 16) == 0) f_060083b4(block, f + 32, f);
        else G<int>(f + 36) = G<int>(f + 24).get();
    }
    const short kind = G<short>(f + 16);
    G<short>(block + 180) = kind_nibbles(kind);
    int wall = -1, data;
    if (kind == 0) {
        const int depth = G<int>(f + 12);
        const int nx = G<int>(f) >> 8, nz = G<int>(f + 8) >> 8;
        G<int>(block + 100) = G<int>(block + 100) + wall_push(depth, [&](int d) { return sh2::fixmul(d, nx); });
        G<int>(block + 108) = G<int>(block + 108) + wall_push(depth, [&](int d) { return sh2::fixmul(d, nz); });
        const uint table = G<uint>(block + 144);
        int grip = 0xff3b - sh2::fixmul(depth, G<int>(table + 48));
        if (grip < 0) grip = 0;
        wall = grip;
        data = G<int>(table + 44);
        G<int>(f + 56) = sh2::fixmul(grip, G<int>(table + 44));
        G<int>(f + 4) = absA(f_0600bc68(P<int>(f), P<int>(block + 0x164)));
        G<int>(block + 60) = 0x19999;
        G<int>(block + 64) = 0x19999;
        G<int>(block + 68) = 0x19999;
        G<int>(block + 72) = 0x19999;
        f_0600adcc(P<int>(f), P<int>(block + 36), P<int>(block + 12));
    } else {
        const uint table = G<uint>(block + 0x90);
        int depth = G<int>(f + 12);
        G<int>(f + 56) = G<int>(table + 44).get();
        data = G<int>(table + 44);
        if (depth < 0) {
            G<int>(block + 60) = 0;
            G<int>(block + 64) = 0;
            G<int>(block + 68) = 0;
            G<int>(block + 72) = 0;
        } else {
            const int scale = G<int>(0x060aa100);
            const int ahead = depth;
            int force = int(uint(sh2::fixmul(sh2::mul_high(scale, ahead), G<int>(table + 24) + G<int>(table + 20))) * 200u);
            if (ahead > 0x33333) force += sh2::fixmul(ahead - 0x33333, G<int>(block + 124));
            if (depth > 0x33333) depth = 0x33333;
            int damp = sh2::fixmul(old_load - depth, G<int>(table + 28) + G<int>(table + 32));
            damp = sh2::fixmul(damp, int(G<uint>(0x060aa16c) << 1));
            force -= sh2::mul_high(damp, scale);
            if (force < 0) force = 0;
            const int lift = sh2::div64(std::int64_t(G<int>(f + 4) >> 8) * force, G<int>(block + 124));
            G<int>(block + 60) = depth;
            G<int>(block + 64) = depth;
            G<int>(block + 68) = depth;
            G<int>(block + 72) = depth;
            G<int>(block + 40) = G<int>(block + 40) + rate::half(lift >> 4);
        }
        G<int>(block + 40) = G<int>(block + 40) - rate::half(int(G<uint>(0x060aa100) >> 16));
        f_0600adcc(P<int>(f), P<int>(block + 36), P<int>(f + 44));
        G<int>(f + 44) = f_0600bf58(G<int>(f + 44));
        G<int>(f + 48) = f_0600bf58(G<int>(f + 48));
        G<int>(f + 52) = f_0600bf58(G<int>(f + 52));
        const int a12 = G<int>(f + 44), a20 = G<int>(f + 52), a16 = G<int>(f + 48);
        G<int>(block + 12) = rate::scale(0xe666, wrapA(G<int>(block + 12) - a12)) + a12;
        G<int>(block + 20) = rate::scale(0xe666, wrapA(G<int>(block + 20) - a20)) + a20;
        G<int>(block + 16) = rate::scale(0xe666, wrapA(G<int>(block + 16) - a16)) + a16;
        G<int>(f + 12) = G<int>(f + 12) >> 4;
    }
    const int s = f_0601b764(G<int>(block + 12));
    const int tilt = s + (s >> 2);
    const int base = G<int>(f + 12) + G<int>(f + 36);
    G<int>(block + 76) = base + tilt;
    G<int>(block + 80) = base + tilt;
    G<int>(block + 84) = base - tilt;
    G<int>(block + 88) = base - tilt;
    const int ux = G<int>(block + 36), uy = G<int>(block + 40), uz = G<int>(block + 44);
    G<int>(block + 24) = G<int>(block + 24) + rate::half(ux);
    const int before = G<int>(block + 304);
    const int dy = first ? rate::half(before) : rate::half(uy) + (rate::sub() ? uy - before : 0);
    G<int>(block + 28) = G<int>(block + 28) + dy;
    if (first && kind != 0) {
        // The next steering test reads both front wheels before the lift.
        G<int>(block + 60) = old_load;
        G<int>(block + 64) = old_right;
    }
    G<int>(block + 32) = G<int>(block + 32) + rate::half(uz);
    const int grip = G<int>(f + 56);
    G<int>(block + 36) = grip_scale(grip, wall, data, ux);
    G<int>(block + 40) = grip_scale(grip, wall, data, uy);
    G<int>(block + 44) = grip_scale(grip, wall, data, uz);
}

// 0x0600ab60: the object `block` (r14 / gbr) with its view matrix `m` (r4): the bend of its line +352 ahead (+24 in the frame), the steering aim +280 and target speed +328 from the object +340 ahead (lateral place) and the object +344 near (overtaking), the braking state +256 / +324.
void f_0600ab60(uint block, Ptr<int> m) {
    SatStack stack;
    const uint f = stack.alloc<int>(0x88 / 4).addr;
    f_0600c0ce(G<int>(block + 24), 0, G<int>(block + 32), m, P<int>(f + 40));
    const uint ahead = G<uint>(block + 340);
    f_0600c0ce(G<int>(ahead + 24), 0, G<int>(ahead + 32), m, P<int>(f + 52));
    G<int>(f + 64) = G<int>(block + 36).get();
    G<int>(f + 68) = 0;
    G<int>(f + 72) = G<int>(block + 44).get();
    Sh2Vec u = unitA(f + 64);
    G<int>(f + 64) = u.x;
    G<int>(f + 72) = u.z;
    uint seg = G<uint>(block + 352) + uint(std::int32_t(G<short>(block + 266))) * 16;
    int bend = 0;
    for (int k = 0; k < 2; ++k, seg += 32) {
        G<int>(f + 76) = G<int>(seg + 16) - G<int>(seg);
        G<int>(f + 84) = G<int>(seg + 24) - G<int>(seg + 8);
        G<int>(f + 80) = 0;
        u = unitA(f + 76);
        G<int>(f + 76) = u.x;
        G<int>(f + 84) = u.z;
        bend += f_0600bc68(P<int>(f + 64), P<int>(f + 76));
        G<int>(f + 64) = G<int>(f + 76).get();
        G<int>(f + 68) = G<int>(f + 80).get();
        G<int>(f + 72) = G<int>(f + 84).get();
    }
    bend = absA(bend >> 1);
    G<int>(f + 24) = bend;
    G<int>(f + 36) = G<int>(block + 320).get();
    G<int>(f + 28) = G<int>(block + 280).get();
    G<int>(f + 32) = 0x10000;
    const uint near = G<uint>(block + 344);
    const int dx = G<int>(block + 24) - G<int>(near + 24), dz = G<int>(block + 32) - G<int>(near + 32);
    if (sh2::mul_high(dx, dx) + sh2::mul_high(dz, dz) > 30) {
        const int steer = G<int>(block + 0x15c);
        G<int>(f + 28) = G<int>(f + 52) >= 0 ? negA(steer) : steer;
        G<int>(f + 32) = 0xff7c;
    } else {
        G<int>(f + 12) = dx;
        G<int>(f + 16) = 0;
        G<int>(f + 20) = dz;
        G<int>(f) = G<int>(near + 36) - G<int>(block + 36);
        G<int>(f + 4) = 0;
        G<int>(f + 8) = G<int>(near + 44) - G<int>(block + 44);
        u = unitA(f);
        G<int>(f) = u.x;
        G<int>(f + 4) = u.y;
        G<int>(f + 8) = u.z;
        u = unitA(f + 12);
        G<int>(f + 12) = u.x;
        G<int>(f + 16) = u.y;
        G<int>(f + 20) = u.z;
        if (f_0601b910(P<int>(f + 12), P<int>(f)) > 0) {
            // The game works out the steer +0x15c signed by the side but stores the side's size (r3, not r2, at
            // 0x0600ac92) as the aim.
            const int side = absA(f_0600bc68(P<int>(f + 12), P<int>(f)));
            if (side > 0x2c8b) {
                G<int>(f + 28) = side;
                G<int>(f + 32) = 0xff7c;
            }
        }
    }
    int index = G<short>(block + 266) + 20;
    if (index >= 300) index -= 300;
    int gap = f_0600bc7c(P<int>(block + 24), P<int>(G<uint>(block + 352) + uint(index) * 16));
    if (!(0x00c80000 >= gap)) gap = 0x00c80000;
    const short mode = G<short>(block + 256);
    if (mode == 1) {
        const int b = G<int>(f + 24);
        int limit = int(0x00960000u + uint(gap >> 2) - uint(b) * 300u);
        const int floor = G<int>(0x0600d200);
        if (floor > limit) limit = floor;
        const int target = G<int>(block + 324);
        if (target > limit) G<int>(block + 324) = limit;
        else limit = target;
        G<int>(f + 36) = limit;
        if (0x1999 > b) G<short>(block + 256) = 0;
    } else if (mode == 0) {
        if (G<int>(f + 24) > 0x1999 || 0x00be0000 > gap) {
            const int s = G<int>(block + 320);
            if (s > 0) {
                G<int>(block + 324) = s;
                G<short>(block + 256) = 1;
            }
        }
    }
    if (G<int>(block + 60) + G<int>(block + 64) > 0) {
        if (G<short>(0x060aa02c) != 0) {
            const int aim = G<int>(f + 28), old = G<int>(block + 280), k = G<int>(f + 32);
            const int next = (aim - sh2::fixmul(aim - old, k)) >> 1;
            if (rate::halves()) {
                // (D0007) A linear filter, x' = r + b (x - r) with b = k / 2 a tick: half a tick is x' = r + sqrt(b)
                // (x - r), which is the per-tick change times (1 - sqrt(b)) / (1 - b) = 1 / (1 + sqrt(b)).
                const std::uint64_t q = ~std::uint64_t(0) / ((std::uint64_t(1) << 32) + rate::root_q32(k >> 1));
                G<int>(block + 280) = old + rate::mul_q32(next - old, q);
            } else {
                G<int>(block + 280) = next;
            }
        }
        G<int>(block + 328) = G<int>(f + 36).get();
    } else {
        const int x = G<int>(f + 40), limit = G<int>(block + 0x15c);
        int mag = x, edge = limit;
        if (x < 0) {
            mag = negA(x);
            edge = negA(limit);
        }
        G<int>(block + 280) = limit > mag ? x : edge;
    }
}

// 0x0600adcc: the angles (pitch, heading, roll: `out` r6 +0, +4, +8) of an object standing on the normal `normal` (r4, >> 8) and heading along `dir` (r5).
void f_0600adcc(Ptr<int> normal, Ptr<int> dir, Ptr<int> out) {
    SatStack stack;
    const uint f = stack.alloc<int>(0x54 / 4).addr;
    G<int>(f + 24) = normal[0] >> 8;
    G<int>(f + 28) = normal[1] >> 8;
    G<int>(f + 32) = normal[2] >> 8;
    const Sh2Vec u = unitA(dir.addr);
    G<int>(f) = u.x;
    G<int>(f + 4) = u.y;
    G<int>(f + 8) = u.z;
    f_0601b924(P<int>(f + 24), P<int>(f), P<int>(f + 12));
    f_0601b924(P<int>(f + 12), P<int>(f + 24), P<int>(f));
    out[1] = f_0601b794(G<int>(f + 8), negA(G<int>(f)));
    const Ptr<int> m = P<int>(f + 36);
    f_06017d24(m);
    f_06017fbc(m, negA(out[1]));
    Sh2Vec r = f_0600c04c(m, P<int>(f));
    out[0] = f_0601b794(r.z, r.y);
    f_06017d24(m);
    f_06017f70(m, negA(out[0]));
    f_06017fbc(m, negA(out[1]));
    r = f_0600c04c(m, P<int>(f + 12));
    out[2] = f_0601b794(r.x, r.y);
}

// 0x0600aeb4: with the wheels loaded (+60 + +64 > 0), the object `block` (r14 / gbr) turns its velocity towards the point +268 / +276 (as seen from a point ahead of it, to +284 / +292) and its speed +296 eases to +328 x 0x25E at the rate +0x14C / +0x150.
void f_0600aeb4(uint block) {
    if (!(G<int>(block + 60) + G<int>(block + 64) > 0)) return;
    SatStack stack;
    const uint f = stack.alloc<int>(0x54 / 4).addr;
    const Ptr<int> m = P<int>(f + 36);
    f_06017d24(m);
    f_06017dd0(m, P<int>(block + 24));
    f_06017fbc(m, G<int>(block + 16));
    f_06017f70(m, G<int>(block + 12));
    f_0601800c(m, G<int>(block + 20));
    f_0600c0ce(0, std::int32_t(0xffff9999), 0x14000, m, P<int>(f));
    G<int>(block + 284) = G<int>(block + 268) - G<int>(f);
    G<int>(block + 288) = 0;
    G<int>(block + 292) = G<int>(block + 276) - G<int>(f + 8);
    Sh2Vec u = unitA(block + 0x11c);
    G<int>(block + 0x11c) = u.x;
    G<int>(block + 0x124) = u.z;
    int speed = sh2::fixmul(G<int>(block + 328), 0x25e);
    G<int>(f + 12) = G<int>(block + 36).get();
    G<int>(f + 20) = G<int>(block + 44).get();
    G<int>(f + 16) = 0;
    // (At tick 60 the easing factor is rooted and the turn's blend share is a half step's, D0007.)
    const int keep = G<int>(block + (speed > G<int>(block + 296) ? 0x14cu : 0x150u));
    speed -= rate::scale(keep, speed - f_0600bcbc(P<int>(f + 12)));
    G<int>(block + 296) = speed;
    u = unitA(f + 12);
    G<int>(f + 12) = u.x;
    G<int>(f + 20) = u.z;
    int blend = 0x10000 - sh2::mid(std::int64_t(G<int>(f + 12)) * G<int>(block + 0x11c) +
                                   std::int64_t(G<int>(f + 20)) * G<int>(block + 0x124));
    if (!(0x10000 >= blend)) blend = 0x10000;
    const int dx = G<int>(f + 12);
    G<int>(f + 12) = dx + rate::ease(blend, G<int>(block + 284) - dx);
    const int dz = G<int>(f + 20);
    G<int>(f + 20) = dz + rate::ease(blend, G<int>(block + 292) - dz);
    u = unitA(f + 12);
    G<int>(f + 12) = u.x;
    G<int>(f + 20) = u.z;
    G<int>(block + 36) = sh2::fixmul(G<int>(block + 296), G<int>(f + 12));
    G<int>(block + 44) = sh2::fixmul(G<int>(block + 296), G<int>(f + 20));
}

}  // namespace stratos::game
