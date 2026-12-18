// Ported functions at 0x0600B000-0x0600BFFF: turning a 3x4 matrix (rows of four 16.16 longwords: three axes and
// a translation) to look along a vector.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

using matrix::rotate_matrix;

namespace {
// (D0007) The velocity damping of a race object at a wall, 0xff3b less the depth `depth` times the car data's +48 (not
// below 0), on the velocity `v`: at tick 60 the root of that per-tick factor (the depth is the one at the end of the
// step, which a held contact keeps from step to step).
std::int32_t wall_damp(std::int32_t keep, std::int32_t v) {
    return rate::halves() ? rate::mul_q32(v, rate::root_q32(keep)) : sh2::fixmul(v, keep);
}
// (D0007) The depth a race object's wall push takes at a step. Each tick the game pushes the share c = `share` / `mass`
// (1/2 or less) of the depth `depth` found at the pose a tick ahead into the velocity; at tick 60 that pose is half a
// tick ahead. Pushing 2 (1 - sqrt(1 - c)) of the depth found there at each step keeps the contact's per-tick decay
// (of its depth and its normal speed together) as at 30; for c = 1, the player's push (0x06007718), it is the depth
// doubled. Returned as the depth that the game's share turns into that push.
std::int32_t wall_push_depth(std::int32_t depth, std::int32_t share, std::int32_t mass) {
    if (!rate::halves()) return depth;
    const std::int32_t c = sh2::div64(sh2::widen(share), mass);
    if (c <= 0) return depth;
    const std::int32_t step = rate::mul_q32(rate::twice(depth), rate::ease_q32(c));
    return sh2::div64(sh2::widen(step), c);
}
std::int32_t neg_d(std::int32_t v) { return std::int32_t(0u - std::uint32_t(v)); }
std::int32_t abs_d(std::int32_t v) { return v < 0 ? neg_d(v) : v; }
// 0x0600c118's unit vector of the vector at `v` (r0, r1, r2 on the SH-2), read back from the port stack.
Sh2Vec unit_d(uint v) {
    SatStack stack;
    const Ptr<int> u = stack.alloc<int>(3);
    f_0600c118(P<int>(v), u);
    return {u[0].get(), u[1].get(), u[2].get()};
}
// A 16.16 dot product of the vectors at `a` and `b` as the MAC sums it.
std::int64_t dot_d(uint a, uint b) {
    return std::int64_t(G<int>(a)) * G<int>(b) + std::int64_t(G<int>(a + 4)) * G<int>(b + 4) +
           std::int64_t(G<int>(a + 8)) * G<int>(b + 8);
}
// One row of a matrix times a vector, plus the row's translation.
std::int32_t row_d(uint row, uint v) { return sh2::mid(dot_d(row, v)) + G<int>(row + 12); }
// Clamp `v` to +-`limit` keeping its sign (cmp/gt: a magnitude equal to the limit is replaced by it).
std::int32_t clamp_d(std::int32_t v, std::int32_t limit) {
    if (!(limit > abs_d(v))) v = v >= 0 ? limit : neg_d(limit);
    return v;
}
}  // namespace

// 0x0600b028: one driving step of the object `block` (r14 / gbr) on the course line `path` (r4): pushes into velocity and position, 0x0600aeb4, the body against the ground (0x0600b9b8), the four wheels' suspension (0x0600b874; contact bits to +0x194), tyre side forces from the slip +312 and the surface grip, the turning and tilting moments into the angular velocity +112..+120, the angles, velocity (gravity 0x060AA100), position, damping and angle limits.
//
// At tick 60 (D0007) each step is half a tick: the pushes (+100 / +108, impulses from the wall and the other cars,
// made per step) go whole into the velocity and half their position share into the position; the predicted pose for
// the ground and walls is the end of the step (position + half the velocity, angles + half the rates), and its rear
// wheel displacement, the slip change and the drift (per-step differences used as per-tick rates) are doubled; the
// moments, the settling, the yaw damping, the angle, velocity, gravity and position integrations take half of each
// per-tick increment; the damping factor is rooted (0x0600b9b8 for the wall pushes).
void f_0600b028(uint block, uint path) {
    SatStack stack;
    const uint f = stack.alloc<int>(0x160 / 4).addr;
    G<uint>(f) = path;
    G<int>(f + 0xc0) = 0;
    const int ax = G<int>(block + 100), az = G<int>(block + 108);
    const int vx = G<int>(block + 36) + ax, vz = G<int>(block + 44) + az;
    G<int>(block + 36) = vx;
    G<int>(block + 44) = vz;
    G<int>(block + 24) = G<int>(block + 24) + rate::half(ax >> 1);
    G<int>(block + 32) = G<int>(block + 32) + rate::half(az >> 1);
    G<int>(block + 100) = 0;
    G<int>(block + 104) = 0;
    G<int>(block + 108) = 0;
    G<int>(block + 0x12c) = vx;
    G<int>(block + 0x130) = G<int>(block + 40).get();
    G<int>(block + 0x134) = vz;
    f_0600aeb4(block);
    for (uint k = 0; k < 3; ++k) G<int>(f + 4 + 4 * k) = G<int>(block + 24 + 4 * k) + rate::half(G<int>(block + 36 + 4 * k));
    for (uint k = 0; k < 3; ++k) G<int>(f + 16 + 4 * k) = G<int>(block + 12 + 4 * k) + rate::half(G<int>(block + 112 + 4 * k));
    G<int>(f + 52) = f_0600b9b8(block, f + 4, f + 16, f + 0x110);
    // Sample suspension at the original tick endpoint. The wall solver and
    // rear-wheel slip still need the actual half-step geometry.
    const bool first = rate::halves() && rate::full();
    int previous[4]{};
    if (first) {
        const Ptr<int> pose = P<int>(f + 0xc4);
        f_06017d24(pose);
        for (uint j = 0; j < 3; ++j)
            G<uint>(f + 28 + 4 * j) = G<uint>(block + 24 + 4 * j) + G<uint>(block + 36 + 4 * j);
        f_06017dd0(pose, P<int>(f + 28));
        f_06017fbc(pose, G<int>(block + 16) + G<int>(block + 116));
        f_06017f70(pose, G<int>(block + 12) + G<int>(block + 112));
        f_0601800c(pose, G<int>(block + 20) + G<int>(block + 120));
        for (uint i = 0; i < 4; ++i) {
            previous[i] = G<int>(block + 60 + 4 * i);
            f_0600bff0(pose, P<int>(0x0600bc38 + 12 * i), P<int>(f + 40));
            f_060083b4(block, f + 40, f + 0x110 + i * 20);
        }
    }
    for (uint k = 0; k < 6; ++k) G<int>(f + 28 + 4 * k) = 0;  // force sum +28..+36, moments +40..+48
    const Ptr<int> m = P<int>(f + 0xc4);
    // The wheel points at the next position and angles, then the rear two at the current ones.
    f_06017d24(m);
    f_06017dd0(m, P<int>(f + 4));
    f_06017fbc(m, G<int>(f + 20));
    f_06017f70(m, G<int>(f + 16));
    f_0601800c(m, G<int>(f + 24));
    f_0600bff0(m, P<int>(0x0600b824), P<int>(f + 72));
    f_0600bff0(m, P<int>(0x0600b830), P<int>(f + 84));
    f_0600bff0(m, P<int>(0x0600b83c), P<int>(f + 96));
    f_0600bff0(m, P<int>(0x0600b848), P<int>(f + 108));
    f_06017d24(m);
    f_06017dd0(m, P<int>(block + 24));
    f_06017fbc(m, G<int>(block + 16));
    f_06017f70(m, G<int>(block + 12));
    f_0601800c(m, G<int>(block + 20));
    f_0600bff0(m, P<int>(0x0600b83c), P<int>(f + 0xa8));
    f_0600bff0(m, P<int>(0x0600b848), P<int>(f + 0xb4));
    for (uint k = 0; k < 6; ++k) G<int>(f + 0xa8 + 4 * k) = rate::twice(G<int>(f + 96 + 4 * k) - G<int>(f + 0xa8 + 4 * k));
    // The suspension parameter block for 0x0600b874 (r8), advanced per wheel.
    const uint pb = f + 0xf4;
    G<uint>(pb) = f + 72;
    G<uint>(pb + 4) = block + 60;
    G<uint>(pb + 8) = block + 0x4c;
    G<int>(pb + 12) = G<int>(block + 124) >> 2;
    G<uint>(pb + 16) = f + 0x78;
    G<uint>(pb + 20) = f + 56;
    G<uint>(pb + 24) = block + 0xb4;
    G<short>(block + 0xb4) = 0;
    int contact = 0;
    for (int wheel = 0; wheel < 4; ++wheel) {
        contact = contact * 2 + f_0600b874(block, pb, wheel, f + 0x110 + uint(wheel) * 20);
        G<uint>(pb) += 12u;
        G<uint>(pb + 4) += 4u;
        G<uint>(pb + 8) += 4u;
        G<uint>(pb + 16) += 12u;
        G<uint>(pb + 20) += 4u;
    }
    G<int>(f + 0xc0) = contact;
    G<std::uint8_t>(block + 0x194) = std::uint8_t(contact);
    {
        SatStack inner;
        const uint g = inner.alloc<int>(0x3c / 4).addr;
        f_06017d24(m);
        f_06017fbc(m, G<int>(block + 16));
        f_0600bfdc(0, 0, 0x10000, m, P<int>(g));  // the forward axis
        int lengths = 0, side = 0;
        for (uint k = 0; k < 2; ++k) {
            const uint d = f + 0xa8 + 12 * k;
            const int len = f_0600bcbc(P<int>(d));
            lengths += len;
            if (len > 0) {
                const Sh2Vec u = unit_d(d);
                side += sh2::fixmul(G<int>(g + 8), u.x) - sh2::fixmul(G<int>(g), u.z);
            }
        }
        G<int>(g + 28) = lengths;
        G<int>(g + 32) = side;
        if (sh2::mid(dot_d(block + 36, block + 36)) > 6) {
            const Sh2Vec u = unit_d(block + 36);
            const int sine = sh2::mid(std::int64_t(G<int>(g + 8)) * u.x + std::int64_t(G<int>(g)) * neg_d(u.z));
            const int slip = clamp_d(f_0600bf78(sine), 0x1921f);
            const int old = G<int>(block + 312);
            G<int>(block + 312) = slip;
            G<int>(block + 316) = rate::twice(slip - old);
        } else {
            G<int>(block + 312) = 0;
            G<int>(block + 316) = 0;
        }
        // The surface grip (table 0x0600B854 by the line's byte +12) and the rear tyres' side force.
        const std::int8_t surface = G<std::int8_t>(G<uint>(f) + uint(std::int32_t(G<short>(block + 266))) * 16 + 12);
        const uint grip = G<uint>(0x0600b854 + ((uint(std::int32_t(surface)) >> 2) & 0x1c0));
        const uint table = G<uint>(block + 144);
        const int base = sh2::fixmul(int(grip * 1000u), G<int>(table + 4));
        int force = sh2::mul_high(base, G<int>(0x060aa100));
        side = G<int>(g + 32);
        int angle = abs_d(sh2::fixmul(0x3243f, side));
        if (!(0x1921f > angle)) angle = 0x1921f;
        force = sh2::fixmul(f_0601b764(angle), force);
        int mag;
        if (side >= 0) {
            force = neg_d(force);
            mag = side;
        } else {
            mag = neg_d(side);
        }
        int amount = sh2::fixmul(G<int>(g + 28), mag);
        if (0x51e > amount) {
            amount = int(uint(amount) * 50u);
            force = sh2::fixmul(amount, force);
        }
        G<int>(g + 28) = amount;
        G<int>(f + 44) = G<int>(f + 44) + sh2::fixmul(force, 0x14000);
        // The drift from the velocity at the last full speed (+300 / +308) turns the body back.
        G<int>(g + 48) = rate::twice(G<int>(block + 36) - G<int>(block + 300));
        G<int>(g + 56) = rate::twice(G<int>(block + 44) - G<int>(block + 308));
        G<int>(g + 52) = 0;
        const int pull = sh2::fixmul(G<int>(block + 124), f_0600bcbc(P<int>(g + 48)) >> 1);
        const Sh2Vec d = unit_d(g + 48);
        G<int>(g + 48) = sh2::fixmul(d.x, pull);
        G<int>(g + 56) = sh2::fixmul(d.z, pull);
        f_06017d24(m);
        f_06017fbc(m, neg_d(G<int>(block + 16)));
        const Sh2XZ local = f_0600c0a0(m, P<int>(g + 48));
        G<int>(f + 44) = G<int>(f + 44) - sh2::fixmul(0x14000, local.x);
    }
    {
        f_06017d24(m);
        f_06017fbc(m, neg_d(G<int>(block + 16)));
        const Sh2XZ drift = f_0600c08c(rate::twice(G<int>(block + 36) - G<int>(block + 300)), 0,
                                       rate::twice(G<int>(block + 44) - G<int>(block + 308)), m);
        const int k = sh2::fixmul(G<int>(block + 124), 0x3333);
        const int pitch = G<int>(f + 40) + sh2::fixmul(k, drift.z);
        int roll = G<int>(f + 48) - sh2::fixmul(k, drift.x);
        const int brake = sh2::fixmul(sh2::mul_high(0x007d0000, G<int>(0x060aa100)), G<int>(G<uint>(block + 144) + 20));
        if (G<int>(block + 60) == 0 && G<int>(block + 64) > 0) roll += sh2::fixmul(G<int>(f + 56), brake);
        if (G<int>(block + 64) == 0 && G<int>(block + 60) > 0) roll -= sh2::fixmul(G<int>(f + 60), brake);
        G<int>(f + 40) = pitch;
        G<int>(f + 48) = roll;
    }
    {
        // The wheel forces (+0x78, 4 x 12) in the body's axes, and their moments.
        SatStack inner;
        const uint h = inner.alloc<int>(12).addr;
        f_06017d24(m);
        f_0601800c(m, neg_d(G<int>(block + 20)));
        f_06017f70(m, neg_d(G<int>(block + 12)));
        f_06017fbc(m, neg_d(G<int>(block + 16)));
        for (uint w = 0; w < 4; ++w) f_0600bff0(m, P<int>(f + 0x78 + 12 * w), P<int>(h + 12 * w));
        auto H = [&](uint i) { return G<int>(h + 4 * i).get(); };
        const int x0 = H(0), y0 = H(1), z0 = H(2), x1 = H(3), y1 = H(4), z1 = H(5);
        const int x2 = H(6), y2 = H(7), z2 = H(8), x3 = H(9), y3 = H(10), z3 = H(11);
        std::int64_t s = std::int64_t(y0 + y1) * 0x14000 + std::int64_t(y2 + y3) * std::int32_t(0xfffec000) +
                         std::int64_t(z0 + z1 + z2 + z3) * 0x3333;
        G<int>(f + 40) = G<int>(f + 40) + sh2::mid(s);
        s = std::int64_t(y0 - y1) * 0xa28f + std::int64_t(y2 - y3) * 0xa8f5 + std::int64_t(x0 + x1 + x2 + x3) * -0x3333;
        G<int>(f + 48) = G<int>(f + 48) + sh2::mid(s);
        s = std::int64_t(x2 + x3) * 0x14000 + std::int64_t(x0 + x1) * std::int32_t(0xfffec000) +
            std::int64_t(z1 - z0) * 0xa28f + std::int64_t(z3 - z2) * 0xa8f5;
        G<int>(f + 44) = G<int>(f + 44) + sh2::mid(s);
    }
    for (uint k = 0; k < 3; ++k) {
        int sum = G<int>(f + 28 + 4 * k);
        for (uint w = 0; w < 4; ++w) sum += G<int>(f + 0x78 + 12 * w + 4 * k);
        G<int>(f + 28 + 4 * k) = sum;
    }
    const int pitch_before = G<int>(block + 112), roll_before = G<int>(block + 120);
    for (uint k = 0; k < 3; ++k)
        G<int>(block + 112 + 4 * k) =
            G<int>(block + 112 + 4 * k) + rate::half(sh2::div64(sh2::widen(G<int>(f + 40 + 4 * k)), G<int>(block + 128 + 4 * k)));
    if (G<int>(f + 0xc0) != 15) {
        // Not on all four wheels: the roll and pitch settle back while their rates push them further.
        auto settle = [&](uint rate, uint angle) {
            const int a = G<int>(angle);
            if ((G<int>(rate) ^ a) >= 0) {
                int d = sh2::fixmul(sh2::fixmul(a, a), 0xcccc);
                if (a < 0) d = neg_d(d);
                G<int>(angle) = a - rate::half(d);
            }
        };
        settle(block + 120, block + 20);
        settle(block + 112, block + 12);
    }
    {
        const uint table = G<uint>(block + 144);
        const int k = int(G<uint>(table + 12) >> 4);
        const std::int64_t s = std::int64_t(k) * G<int>(block + 316) + std::int64_t(G<int>(table + 16)) * G<int>(block + 116);
        G<int>(block + 116) = G<int>(block + 116) - rate::half(sh2::mid(s) >> 8);
    }
    // Drift to the midpoint before the spring kick so that the second
    // ground sample does not include a full tick of acceleration. For a
    // constant force the two moves sum to the original post-kick velocity.
    const auto suspension_move = [first](int v, int old) {
        if (first) return uint(rate::half(old));
        return uint(rate::half(v)) + (rate::halves() ? uint(v) - uint(old) : 0u);
    };
    G<uint>(block + 12) += suspension_move(G<int>(block + 112), pitch_before);
    G<int>(block + 16) = G<int>(block + 16) + rate::half(G<int>(block + 116));
    G<uint>(block + 20) += suspension_move(G<int>(block + 120), roll_before);
    {
        const int mass = G<int>(block + 124);
        const int nvx = G<int>(block + 36) + rate::half(sh2::div64(sh2::widen(G<int>(f + 28)), mass));
        G<int>(block + 36) = nvx;
        const int nvy = G<int>(block + 40) +
                        rate::half(sh2::div64(sh2::widen(G<int>(f + 32)), mass) - int(G<uint>(0x060aa100) >> 16));
        G<int>(block + 40) = nvy;
        const int nvz = G<int>(block + 44) + rate::half(sh2::div64(sh2::widen(G<int>(f + 36)), mass));
        G<int>(block + 44) = nvz;
        // Same endpoint integration as the player in 0x06006c4c.
        const auto move = [](int v, int old) {
            return uint(rate::half(v)) + (rate::halves() ? uint(int(uint(v) - uint(old)) >> 2) : 0u);
        };
        G<uint>(block + 24) += move(nvx, vx);
        G<uint>(block + 28) += suspension_move(nvy, G<int>(block + 0x130));
        G<uint>(block + 32) += move(nvz, vz);
    }
    const int deepest = G<int>(f + 52);
    if (deepest >= 0) {
        int k = 0xff3b - sh2::fixmul(deepest, G<int>(G<uint>(block + 144) + 48));
        if (k < 0) k = 0;
        G<int>(block + 36) = wall_damp(k, G<int>(block + 36));
        G<int>(block + 40) = wall_damp(k, G<int>(block + 40));
        G<int>(block + 44) = wall_damp(k, G<int>(block + 44));
    } else {
        // Unreachable (0x0600b9b8 never returns below 0); the SH-2 code reads its factor at 0xC0 + 44, in the BIOS.
        int k = 0xffff;
        if (G<int>(f + 0xc0) == 0) k = G<int>(0x000000ec);
        G<int>(block + 36) = sh2::fixmul(G<int>(block + 36), k);
        G<int>(block + 44) = sh2::fixmul(G<int>(block + 44), k);
    }
    G<int>(block + 16) = f_0600bf58(G<int>(block + 16));
    G<int>(block + 12) = clamp_d(f_0600bf58(G<int>(block + 12)), 0x6488);
    G<int>(block + 20) = clamp_d(f_0600bf58(G<int>(block + 20)), 0x6488);
    // Keep the previous endpoint for the second half's damper difference.
    if (first)
        for (uint i = 0; i < 4; ++i) G<int>(block + 60 + 4 * i) = previous[i];
}

// 0x0600b874: suspension of wheel `wheel` (r9) of the object `block` (gbr / r14), parameters at `params` (r8: point, spring +60.., height +76.., mass/4, force out, depth out, kind word) and ground record `record` (r13, looked up again when its kind is 0); returns 1 (r0) with a force along the ground normal, else 0.
int f_0600b874(uint block, uint params, int wheel, uint record) {
    if (G<short>(record + 16) == 0) f_060083b4(block, G<uint>(params), record);
    const uint point = G<uint>(params);
    const int depth16 = G<int>(record + 12) >> 4;
    const int y = G<int>(point + 4);
    G<int>(G<uint>(params + 20)) = depth16;
    G<int>(G<uint>(params + 8)) = depth16 + y;
    const uint kinds = G<uint>(params + 24);
    uint bits = uint(std::int32_t(G<short>(record + 16))) & 0xf;
    for (uint n = uint(wheel); n != 0; --n) bits <<= 4;
    G<short>(kinds) = short(uint(std::int32_t(G<short>(kinds))) | bits);
    const short kind = G<short>(record + 16);
    int depth = G<int>(record + 12);
    const uint spring = G<uint>(params + 4);
    const uint out = G<uint>(params + 16);
    if (kind == 0 || depth < 0) {
        G<int>(spring) = 0;
        G<int>(out) = 0;
        G<int>(out + 4) = 0;
        G<int>(out + 8) = 0;
        return 0;
    }
    const uint table = G<uint>(block + 144);
    const int stiffness = 2 > wheel ? G<int>(table + 20) : G<int>(table + 24);
    const int damping = 2 > wheel ? G<int>(table + 28) : G<int>(table + 32);
    const int scale = G<int>(0x060aa100);
    const int ahead = depth;
    int force = int(uint(sh2::mul_high(sh2::fixmul(stiffness, ahead), scale)) * 100u);
    if (ahead > 0x33333) force += sh2::fixmul(ahead - 0x33333, G<int>(params + 12));
    if (depth > 0x33333) depth = 0x33333;
    int damp = sh2::fixmul(G<int>(spring) - depth, damping);
    damp = sh2::mul_high(damp, scale);
    force -= sh2::fixmul(damp, G<int>(0x060aa16c));
    if (force < 0) force = 0;
    force >>= 4;
    const int nx = G<int>(record) >> 8;
    G<int>(spring) = depth;
    G<int>(out) = sh2::fixmul(force, nx);
    G<int>(out + 4) = sh2::fixmul(force, G<int>(record + 4) >> 8);
    G<int>(out + 8) = sh2::fixmul(force, G<int>(record + 8) >> 8);
    return 1;
}

// 0x0600b9b8: the body of the object `block` (gbr / r14) at the position `pos` (r8) and angles `angles` (r9) against the ground at its four corners (table 0x0600BC38): records to `records` (r10, 4 x 20 bytes); penetration impulses into +100 / +108 and the yaw rate +116; pos X / Z reset to position + velocity when any corner is in; returns the deepest penetration (r0).
int f_0600b9b8(uint block, uint pos, uint angles, uint records) {
    SatStack stack;
    const uint f = stack.alloc<int>(0x110 / 4).addr;
    G<uint>(f + 20) = pos;
    G<uint>(f + 0x10c) = records;
    G<int>(f + 28) = 0;
    G<int>(f + 32) = 0;
    G<int>(f + 36) = 0;
    G<int>(f + 24) = 0;
    G<int>(f + 40) = 0;
    G<int>(f + 44) = 0;
    G<int>(f + 48) = 0;
    const Ptr<int> m = P<int>(f + 0xdc);
    f_06017d24(m);
    f_06017fbc(m, G<int>(angles + 4));
    f_06017f70(m, G<int>(angles));
    f_0601800c(m, G<int>(angles + 8));
    for (uint i = 0; i < 4; ++i) {
        const Sh2Vec r = f_0600bff0(m, P<int>(0x0600bc38 + 12 * i), P<int>(f + 0xac + 12 * i));
        const uint p = f + 76 + 12 * i;
        G<int>(p) = r.x + G<int>(pos);
        G<int>(p + 4) = r.y + G<int>(pos + 4);
        G<int>(p + 8) = r.z + G<int>(pos + 8);
    }
    for (uint i = 0; i < 4; ++i) {
        const uint offset = f + 0xac + 12 * i, impulse = f + 124 + 12 * i;
        f_060083b4(block, f + 76 + 12 * i, f);
        const uint out = G<uint>(f + 0x10c);
        for (uint k = 0; k < 5; ++k) G<uint>(out + 4 * k) = G<uint>(f + 4 * k).get();
        G<uint>(f + 0x10c) = out + 20;
        int ix = 0, iy = 0, iz = 0;
        if (G<short>(f + 16) == 0 && G<int>(f + 12) > 0) {
            G<int>(f) = G<int>(f) >> 8;
            G<int>(f + 4) = G<int>(f + 4) >> 8;
            G<int>(f + 8) = G<int>(f + 8) >> 8;
            f_0601b924(P<int>(f), P<int>(offset), P<int>(f + 64));
            f_0601b924(P<int>(f + 64), P<int>(f), P<int>(f + 52));
            const Sh2Vec u = unit_d(f + 52);
            G<int>(f + 52) = u.x;
            G<int>(f + 56) = u.y;
            G<int>(f + 60) = u.z;
            const int along = f_0601b910(P<int>(f + 52), P<int>(offset));
            const int mass = G<int>(block + 124), inertia = G<int>(block + 132);
            const int divisor = sh2::fixmul(sh2::fixmul(along, along), mass) + inertia;
            const std::int64_t dividend = std::int64_t(mass >> 1) * inertia;
            const int depth = G<int>(f + 12);
            if (!(G<int>(f + 24) > depth)) G<int>(f + 24) = depth;
            const int share = sh2::div64(dividend, divisor);
            const int k = sh2::fixmul(share, wall_push_depth(depth, share, mass));
            ix = sh2::fixmul(G<int>(f), k);
            iy = sh2::fixmul(G<int>(f + 4), k);
            iz = sh2::fixmul(G<int>(f + 8), k);
        }
        G<int>(impulse) = ix;
        G<int>(impulse + 4) = iy;
        G<int>(impulse + 8) = iz;
    }
    const int deepest = G<int>(f + 24);
    if (deepest == 0) return 0;
    for (uint i = 0; i < 4; ++i) {
        const uint offset = f + 0xac + 12 * i, impulse = f + 124 + 12 * i;
        G<int>(offset + 4) = 0;
        G<int>(impulse + 4) = 0;
        f_0601b924(P<int>(offset), P<int>(impulse), P<int>(f + 64));
        int turn = f_0600bcbc(P<int>(f + 64));
        if (G<int>(f + 68) < 0) turn = neg_d(turn);
        G<int>(f + 44) = G<int>(f + 44) - turn;
        G<int>(f + 28) = G<int>(f + 28) + G<int>(impulse);
        G<int>(f + 36) = G<int>(f + 36) + G<int>(impulse + 8);
    }
    const int mass = G<int>(block + 124);
    G<int>(block + 100) = G<int>(block + 100) + sh2::div64(sh2::widen(G<int>(f + 28)), mass);
    G<int>(block + 108) = G<int>(block + 108) + sh2::div64(sh2::widen(G<int>(f + 36)), mass);
    G<int>(block + 116) = G<int>(block + 116) + sh2::div64(sh2::widen(G<int>(f + 44)), G<int>(block + 132));
    const uint p = G<uint>(f + 20);
    G<int>(p) = G<int>(block + 24) + rate::half(G<int>(block + 36));
    G<int>(p + 8) = G<int>(block + 32) + rate::half(G<int>(block + 44));
    return G<int>(f + 24);
}

// 0x0600bc68: the Y component of the cross product of `a` (r4) and `b` (r5): a.z * b.x - a.x * b.z (r0).
int f_0600bc68(Ptr<int> a, Ptr<int> b) {
    return sh2::mid(std::int64_t(neg_d(a[0])) * b[2] + std::int64_t(a[2]) * b[0]);
}

// 0x0600bc7c: the distance between the points `a` (r4) and `b` (r5) (r0; 0x0601b8cc square root, +127 when large).
int f_0600bc7c(Ptr<int> a, Ptr<int> b) {
    const std::int64_t dx = std::int32_t(std::uint32_t(b[0]) - std::uint32_t(a[0]));
    const std::int64_t dy = std::int32_t(std::uint32_t(b[1]) - std::uint32_t(a[1]));
    const std::int64_t dz = std::int32_t(std::uint32_t(b[2]) - std::uint32_t(a[2]));
    return sh2::sqrt_of_sum(dz * dz + dy * dy + dx * dx, 127);
}

// 0x0600bcbc: the length of the vector `v` (r4) (r0; 0x0601b8cc square root, +127 when large).
int f_0600bcbc(Ptr<int> v) {
    const std::int64_t x = v[0], y = v[1], z = v[2];
    return sh2::sqrt_of_sum(x * x + y * y + z * z, 127);
}

// 0x0600bcf0: turn the matrix `m` (r4) to look along `v` (r5), heading first (0x0600bd24, 0x0600bea8, then 0x0600bf00).
void f_0600bcf0(Ptr<int> m, Ptr<int> v) {
    SatStack frame;
    const Ptr<int> trig = frame.alloc<int>(4);
    f_0600bd24(v, trig);
    f_0600bea8(m, trig);
    f_0600bf00(m, trig);
}

// 0x0600bd0c: turn the matrix `m` (r4) to look along the vector `v` (r5): the heading and pitch of `v` as sines
// and cosines (0x0600bde4), then the pitch (0x0600bf00) and the heading (0x0600bea8) rotations.
void f_0600bd0c(Ptr<int> m, Ptr<int> v) {
    SatStack frame;
    const Ptr<int> trig = frame.alloc<int>(4);
    f_0600bde4(v, trig);
    f_0600bf00(m, trig);
    f_0600bea8(m, trig);
}

// 0x0600bd24: the direction of `v` (r5) as four 16.16 values at `trig` (r6): z / h and x / h (h the horizontal length), y / l and h / l (l the full length); the signs of 0x0600bde4 swapped.
void f_0600bd24(Ptr<int> v, Ptr<int> trig) {
    const std::int64_t x = v[0], y = v[1], z = v[2];
    const std::int32_t horizontal = sh2::sqrt_of_sum(x * x + z * z, 127);
    const std::int32_t full = sh2::sqrt_of_sum(x * x + z * z + y * y, 127);
    trig[0] = sh2::div64(sh2::widen(v[2]), horizontal);
    trig[1] = sh2::div64(sh2::widen(v[0]), horizontal);
    trig[2] = sh2::div64(sh2::widen(v[1]), full);
    trig[3] = sh2::div64(sh2::widen(horizontal), full);
}

// 0x0600bde4: the direction of `v` (r5) as four 16.16 values at `trig` (r6): the heading's sine and cosine,
// -x / h and z / h (h the horizontal length), and the pitch's, -y / l and h / l (l the full length).
void f_0600bde4(Ptr<int> v, Ptr<int> trig) {
    const std::int64_t x = v[0], y = v[1], z = v[2];
    const std::int32_t horizontal = sh2::sqrt_of_sum(x * x + z * z, 127);
    const std::int32_t full = sh2::sqrt_of_sum(x * x + z * z + y * y, 127);
    trig[0] = -sh2::div64(sh2::widen(v[0]), horizontal);
    trig[1] = sh2::div64(sh2::widen(v[2]), horizontal);
    trig[2] = -sh2::div64(sh2::widen(v[1]), full);
    trig[3] = sh2::div64(sh2::widen(horizontal), full);
}

// 0x0600bea8: rotate the matrix `m` (r4) about its Y axis: columns 0 and 2 by the sine and cosine at `trig` (r6).
void f_0600bea8(Ptr<int> m, Ptr<int> trig) { rotate_matrix(m.addr, 0, 2, trig[0], trig[1]); }

// 0x0600bf00: rotate the matrix `m` (r4) about its X axis: columns 1 and 2 by the sine and cosine at `trig` + 8.
void f_0600bf00(Ptr<int> m, Ptr<int> trig) { rotate_matrix(m.addr, 1, 2, trig[2], trig[3]); }

// 0x0600bf58: the angle `angle` (r4, 16.16 radians) less a turn towards 0 unless it is within (-pi, pi) (returns r4).
int f_0600bf58(int angle) {
    const std::int32_t pi = 0x3243f;
    if (pi > abs_d(angle)) return angle;
    return std::int32_t(std::uint32_t(angle) - std::uint32_t(angle >= 0 ? pi : -pi) * 2u);
}

// 0x0600bf78: the arcsine of `x` (r4, 16.16) in 16.16 radians (r0): 0 beyond +-1, +-pi/2 at +-1, else the angle of (1, x / sqrt(1 - x x)) (0x0601b794).
int f_0600bf78(int x) {
    const std::int32_t mag = abs_d(x);
    if (mag > 0x10000) return 0;
    if (mag == 0x10000) return x > 0 ? 0x1921f : -0x1921f;
    const std::int32_t root = std::int32_t(f_0601b8cc(std::uint32_t(0x10000 - sh2::fixmul(x, x))));
    return f_0601b794(0x10000, sh2::div64(sh2::widen(x), root));
}

// 0x0600bfdc: the point (`x`, `y`, `z`: r1, r2, r3, put on the stack) through the matrix `m` (r4) into `out` (r6) (0x0600bff0).
void f_0600bfdc(int x, int y, int z, Ptr<int> m, Ptr<int> out) {
    SatStack frame;
    const Ptr<int> v = frame.alloc<int>(3);
    v[0] = x;
    v[1] = y;
    v[2] = z;
    f_0600bff0(m, v, out);
}

// 0x0600bff0: the point `v` (r5) through the matrix `m` (r4) (rows plus translations) into `out` (r6); the three values are also left in r1, r2, r3 (returned).
Sh2Vec f_0600bff0(Ptr<int> m, Ptr<int> v, Ptr<int> out) {
    const Sh2Vec r{row_d(m.addr, v.addr), row_d(m.addr + 16, v.addr), row_d(m.addr + 32, v.addr)};
    out[0] = r.x;
    out[1] = r.y;
    out[2] = r.z;
    return r;
}

}  // namespace stratos::game
