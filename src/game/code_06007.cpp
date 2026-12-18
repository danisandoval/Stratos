// Ported functions at 0x06007000-0x06007FFF: the camera's ground lookup (which course polygon lies under a point)
// and its spline path.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
std::int32_t neg32(std::int32_t v) { return std::int32_t(0u - std::uint32_t(v)); }
// (mach << 8) | (macl >> 24): bits 24..55 of a MAC sum.
std::int32_t bits24(std::int64_t s) { return std::int32_t(std::uint32_t(std::uint64_t(s) >> 24)); }
}  // namespace

// 0x06007020: the angular velocities +112 / +116 / +120 of the car `block` (gbr) plus the high halves of the torques
// +0x290 / +0x294 (times 0x1C97E7) and +0x298 (times 0x369D03), each limited to +-0x33333.
// At tick 60 (D0007) each step adds half of each increment.
void f_06007020(uint block) {
    const uint torque = block + 0x290;
    G<uint>(block + 112) = G<uint>(block + 112) + uint(rate::half(sh2::mul_high(G<int>(torque), 0x1c97e7)));
    G<uint>(block + 116) = G<uint>(block + 116) + uint(rate::half(sh2::mul_high(G<int>(torque + 4), 0x1c97e7)));
    G<uint>(block + 120) = G<uint>(block + 120) + uint(rate::half(sh2::mul_high(G<int>(torque + 8), 0x369d03)));
    constexpr std::int32_t kMax = 0x33333;
    for (uint p = block + 112; p < block + 124; p += 4) {
        const std::int32_t v = G<int>(p);
        const std::int32_t size = v >= 0 ? v : neg32(v);
        if (kMax >= size) continue;
        G<int>(p) = v >= 0 ? kMax : -kMax;
    }
}

// 0x06007080: redo the ground contacts of the wheels flagged in +246 of the car `block` (gbr) at their moved points
// +0x190.. (times 16): the polygon's kind word to the contact +16 (+0x1c0, 20 bytes a wheel), its normal and the
// height above it (+12); a polygon of kind 0 stops the SH-2 (trapa #9, tag at +236). Then the wheel moves +0x240.. =
// +0x190.. less +0x240...
void f_06007080(uint block) {
    std::uint32_t flags = uint(std::int32_t(G<std::int8_t>(block + 246)));
    if (flags != 0) {
        for (uint i = 0; i < 4; ++i, flags >>= 1) {
            if ((flags & 1) == 0) continue;
            const uint point = block + 0x190 + 12 * i, contact = block + 0x1c0 + 20 * i;
            const std::int32_t x = std::int32_t(G<uint>(point) << 4), z = std::int32_t(G<uint>(point + 8) << 4);
            const uint poly = f_06008008(block, x, z);
            const short kind = G<short>(poly);
            G<short>(contact + 16) = kind;
            if (kind != 0) {
                const std::int32_t height = f_0600802c(x, z, poly, contact);
                G<uint>(contact + 12) = uint(height) - (G<uint>(point + 4) << 4);
            } else {
                f_06008060(x, z, poly, contact);
                G<undefined4>(block + 236) = G<undefined4>(0x060070ec).get();
                sat::fatal("0x06007080: wheel over a ground polygon of kind 0 (trapa #9)");
            }
        }
    }
    // (the points are a tick apart at both rates, the predicted pose against the pose now: a tick's move; D0007)
    for (uint i = 0; i < 4; ++i) {
        const uint now = block + 0x190 + 12 * i, last = block + 0x240 + 12 * i;
        const uint dx = G<uint>(now) - G<uint>(last);
        const uint dy = G<uint>(now + 4) - G<uint>(last + 4);
        const uint dz = G<uint>(now + 8) - G<uint>(last + 8);
        G<uint>(last) = dx;
        G<uint>(last + 4) = dy;
        G<uint>(last + 8) = dz;
    }
}

// 0x0600716c: the car `block`'s (gbr) forces in its own frame: the matrix +0x130 turned by -roll, -pitch, -yaw
// (+20, +12, +16), the wheel forces +0x210.. through it into +0x190..; the torques +0x290 (from Y and Z of the four
// with the gains at 0x060072BC..), the force sum +0x29c; on the ground (+256) the velocity +36 through the matrix
// into +0x190 and two load torques on +0x290 / +0x298.
void f_0600716c(uint block) {
    const uint m = block + 0x130;
    f_06017d24(P<int>(m));
    f_06018138(P<int>(m), neg32(G<int>(block + 20)));
    f_060180f8(P<int>(m), neg32(G<int>(block + 12)));
    f_06018118(P<int>(m), neg32(G<int>(block + 16)));
    for (uint i = 0; i < 4; ++i) f_06007c3c(m, block + 0x210 + 12 * i, block + 0x190 + 12 * i);
    const uint f = block + 0x190, torque = block + 0x290;
    auto F = [&](uint i) { return G<int>(f + 4 * i); };
    const std::int32_t gain = G<int>(0x060072bc), front = G<int>(0x060072c0), rear = G<int>(0x060072c4);
    const uint y0 = uint(F(1)), y1 = uint(F(4)), y2 = uint(F(7)), y3 = uint(F(10));
    std::int64_t s = std::int64_t(std::int32_t(y0 + y1 - y2 - y3)) * 0x0159999a;
    s += std::int64_t(gain) * std::int32_t(uint(F(5)) + uint(F(2)) + uint(F(8)) + uint(F(11)));
    const uint x0 = uint(F(0)), x1 = uint(F(3)), x2 = uint(F(6)), x3 = uint(F(9));
    const std::int32_t pull = std::int32_t(0u - (x0 + x1 + x2 + x3));
    G<int>(torque) = bits24(s);
    std::int64_t t = std::int64_t(pull) * 0x00333333;
    t += std::int64_t(front) * std::int32_t(y0 - y1);
    t += std::int64_t(rear) * std::int32_t(y2 - y3);
    const std::int32_t spread = std::int32_t(x2 + x3 - x0 - x1);
    G<int>(torque + 8) = bits24(t);
    std::int64_t u = std::int64_t(spread) * 0x0159999a;
    u += std::int64_t(front) * std::int32_t(uint(F(5)) - uint(F(2)));
    u += std::int64_t(rear) * std::int32_t(uint(F(11)) - uint(F(8)));
    for (uint k = 0; k < 3; ++k) {
        const uint w = block + 0x210 + 4 * k;
        G<uint>(block + 0x29c + 4 * k) = G<uint>(w) + G<uint>(w + 12) + G<uint>(w + 24) + G<uint>(w + 36);
    }
    G<int>(torque + 4) = bits24(u);
    if (G<int>(block + 256) == 0) return;
    f_06007c3c(m, block + 36, f);
    // (at tick 60 the wall depth +256 is in 30 Hz units and comes once a step: these per-tick torques take it
    // doubled, so that each half step adds what a tick's contact adds at 30; D0007)
    const std::int32_t load = rate::twice(G<int>(block + 256));
    G<int>(torque) = std::int32_t(G<uint>(torque) - uint(sh2::fixmul(sh2::fixmul(G<int>(f + 8), 0x01400000), load)));
    G<int>(torque + 8) = std::int32_t(G<uint>(torque + 8) + uint(sh2::fixmul(sh2::fixmul(G<int>(f), 0x03200000), load)));
}

// 0x06007304: the wheels' surfaces and tyre forces of the car `block` (gbr): the kind words of the contacts
// (+0x1c0 + 16, last wheel first) packed in nibbles into +180 and their bits (words at 0x06008544) into +248; +178
// moves to +179 and is rebuilt from 0x060073c8 per wheel (the car data +144: +20 / +28 front, +24 / +32 rear;
// heading +0x160 front, +0x16c rear; the paired wheel's old load +0xdc..); then +60.. to +0xdc...
void f_06007304(uint block) {
    uint bits = 0, kinds = 0;
    for (uint c = block + 0x1fc; c >= block + 0x1c0; c -= 20) {
        const std::int32_t kind = G<short>(c + 16);
        kinds = (kinds << 4) | uint(kind);
        bits |= uint(std::int32_t(G<short>(0x06008544 + uint(kind) * 2)));
    }
    G<short>(block + 248) = short(bits);
    G<short>(block + 180) = short(kinds);
    G<std::int8_t>(block + 179) = G<std::int8_t>(block + 178).get();
    G<std::int8_t>(block + 178) = 0;
    // At 60 retain two successive heights per wheel. Read both axle partners before
    // updating either one. The damper needs a full tick of travel even at a landing.
    uint previous[4]{};
    if (rate::halves()) {
        for (uint i = 0; i < 4; ++i) {
            previous[i] = G<uint>(block + 60 + 4 * i);
            G<uint>(block + 60 + 4 * i) = G<uint>(block + 0xdc + 4 * i).get();
        }
    }
    uint bit = 1;
    for (uint i = 0; i < 4; ++i, bit <<= 1) {
        uint data = G<uint>(block + 144);
        uint axis = block + 0x160;
        if (i & 2) {
            axis += 12;
            data += 4;
        }
        const std::int32_t paired = rate::halves() ? int(previous[i ^ 1]) : G<int>(block + 0xdc + 4 * (i ^ 1)).get();
        const uint hit = f_060073c8(block, G<int>(data + 20), G<int>(data + 28), block + 0x270 + 4 * i, paired,
                                    block + 0x210 + 12 * i, axis, block + 0x240 + 12 * i, block + 0x190 + 12 * i,
                                    block + 60 + 4 * i, block + 0x1c0 + 20 * i);
        if (hit != 0) G<std::int8_t>(block + 178) = std::int8_t(G<std::int8_t>(block + 178) | std::int32_t(bit));
    }
    if (rate::halves()) {
        for (uint i = 0; i < 4; ++i) G<uint>(block + 0xdc + 4 * i) = previous[i];
        return;
    }
    const uint a = G<uint>(block + 60), b = G<uint>(block + 64), c = G<uint>(block + 68), d = G<uint>(block + 72);
    G<uint>(block + 0xdc) = a;
    G<uint>(block + 0xe0) = b;
    G<uint>(block + 0xe4) = c;
    G<uint>(block + 0xe8) = d;
}

// 0x060073c8: the tyre of one wheel of the car `block` (gbr): `load` +16 (r12) = the local Y force +4 (r11) plus the
// contact height +12 (r13) >> 4. Off the ground (kind +16 == 0 or height < 0): load, force (r8) and slip (r6, +0 and
// +16) cleared, with the paired wheel's old load (r7) > 0 a Y force from the normal; returns 0. Else the spring
// (grip r4 x 100 x +684) on the height (capped at 0x33333, stored back, the excess times 0xfa0000 added), less the
// damping (r5 x 0x060AA16C x +684) on the height change (its size when below 0x80), not below 0, along the normal
// into the force; the slip from the wheel velocity (r10) and heading (r9) by 0x060074ec; returns 1.
uint f_060073c8(uint block, int grip, int damping, uint slip, int paired, uint force, uint axis, uint velocity,
                uint local, uint load, uint contact) {
    G<uint>(load + 16) = G<uint>(local + 4) + uint(G<int>(contact + 12) >> 4);
    std::int32_t height = G<int>(contact + 12);
    if (G<short>(contact + 16) == 0 || height < 0) {
        G<uint>(load) = 0u;
        G<uint>(force) = 0u;
        G<uint>(force + 4) = 0u;
        G<uint>(force + 8) = 0u;
        if (paired > 0) {
            const std::int32_t k = sh2::mul_high(0x0c000000, G<int>(contact + 4));
            G<int>(force + 4) = sh2::fixmul(k, G<int>(contact + 12));
        }
        G<uint>(slip) = 0u;
        G<uint>(slip + 16) = 0u;
        return 0;
    }
    const std::int32_t stiffness = G<int>(block + 684);
    const std::int32_t spring = bits24(std::int64_t(sh2::fixmul(0x00640000, grip)) * stiffness);
    // (the height targets the tick endpoint at both rates, 0x06007718; that look-ahead is part of the
    // suspension's damping, D0007)
    const std::int64_t pressed = std::int64_t(height) * spring;
    constexpr std::int32_t kMaxHeight = 0x33333;
    std::int32_t push;
    if (height > kMaxHeight) {
        const std::int32_t excess = height - kMaxHeight;
        G<int>(contact + 12) = kMaxHeight;
        push = std::int32_t(uint(bits24(pressed)) + uint(sh2::fixmul(excess, 0x00fa0000)));
        height = kMaxHeight;
    } else {
        push = bits24(pressed);
    }
    const std::int32_t damper = sh2::mul_high(stiffness, sh2::fixmul(damping, G<int>(0x060aa16c)));
    const std::int32_t change = std::int32_t(G<uint>(load) - uint(height));
    std::int32_t rate = change;
    const std::int32_t size = change >= 0 ? change : neg32(change);
    if (size < 0x80) rate = size;
    G<int>(load) = height;
    push = std::int32_t(uint(push) - uint(sh2::fixmul(damper, rate)));
    if (push < 0) push = 0;
    G<int>(force) = bits24(std::int64_t(G<int>(contact)) * push);
    G<int>(force + 4) = bits24(std::int64_t(G<int>(contact + 4)) * push);
    G<int>(force + 8) = bits24(std::int64_t(G<int>(contact + 8)) * push);
    const std::int32_t speed = std::int32_t(f_06007bac(velocity));
    if (speed > 0) {
        G<int>(slip + 16) = speed;
        G<int>(slip) = f_060074ec(axis, velocity, slip);
    } else {
        G<uint>(slip) = 0u;
        G<uint>(slip + 16) = 0u;
    }
    return 1;
}

// 0x060074ec: the sine of the slip angle between the wheel velocity `velocity` (r10) and the heading `axis` (r9) in
// the XZ plane: sqrt(1 - (v.a)^2 / |v|^2), signed by the cross product; 0 (and `slip` +16, r11, cleared) for no XZ
// velocity, 0 when the ratio reaches 1.
int f_060074ec(uint axis, uint velocity, uint slip) {
    const std::int32_t vx = G<int>(velocity), vz = G<int>(velocity + 8);
    const std::int32_t xz = sh2::mid(std::int64_t(vx) * vx + std::int64_t(vz) * vz);
    if (xz == 0) {
        G<uint>(slip + 16) = 0u;
        return 0;
    }
    const std::int32_t dot = sh2::mid(std::int64_t(vx) * G<int>(axis) + std::int64_t(vz) * G<int>(axis + 8));
    const std::int32_t ratio = sh2::div64(std::int64_t(dot) * dot, xz);
    const std::int32_t side =
        std::int32_t((std::int64_t(neg32(vz)) * G<int>(axis) + std::int64_t(vx) * G<int>(axis + 8)) >> 32);
    if (ratio >= 0x10000) return 0;
    std::int32_t r = std::int32_t(f_0601b8cc(0x10000u - uint(ratio)));
    if (side < 0) r = neg32(r);
    return r;
}

// 0x0600755c: the heading of the car `block` (gbr): the matrix +0x130 turned by the yaw +16, its Z axis to +0x16c;
// above the squared speed 0x199A the slip angle of the velocity against it (0x0601b794, signed, within +-pi/2) to
// +0xd4 and its change to +0xd8 (else both 0); then turned on by +48, its Z axis to +0x160.
void f_0600755c(uint block) {
    const std::int32_t vx = G<int>(block + 36), vy = G<int>(block + 40), vz = G<int>(block + 44);
    const uint m = block + 0x130;
    f_06017d24(P<int>(m));
    const std::int32_t speed2 = sh2::mid(std::int64_t(vx) * vx + std::int64_t(vy) * vy + std::int64_t(vz) * vz);
    f_06018118(P<int>(m), G<int>(block + 16));
    const uint ahead = block + 0x16c;
    f_060075f0(m, ahead);
    if (speed2 > 0x199a) {
        const std::int32_t cross = sh2::mid(std::int64_t(neg32(G<int>(ahead))) * G<int>(block + 44) +
                                            std::int64_t(G<int>(ahead + 8)) * G<int>(block + 36));
        const std::int32_t cross2 = sh2::fixmul(cross, cross);
        std::int32_t angle = f_0601b794(std::int32_t(uint(speed2) - uint(cross2)), cross2);
        if (cross < 0) angle = neg32(angle);
        constexpr std::int32_t kLimit = 0x19220;
        if (angle > kLimit) angle = kLimit;
        else if (-kLimit > angle) angle = -kLimit;
        const std::int32_t old = G<int>(block + 0xd4);
        G<int>(block + 0xd4) = angle;
        G<uint>(block + 0xd8) = uint(rate::twice(std::int32_t(uint(angle) - uint(old))));  // per tick (D0007)
    } else {
        G<uint>(block + 0xd4) = 0u;
        G<uint>(block + 0xd8) = 0u;
    }
    f_06018118(P<int>(m), G<int>(block + 48));
    f_060075f0(m, block + 0x160);
}

// 0x060075f0: the point (0, 0, 1) through the matrix `m` (r4) into `out` (r9).
void f_060075f0(uint m, uint out) {
    const uint x = G<uint>(m + 8) + G<uint>(m + 12);
    G<uint>(out) = x;
    const uint y = G<uint>(m + 28) + G<uint>(m + 24);
    const uint z = G<uint>(m + 40) + G<uint>(m + 44);
    G<uint>(out + 4) = y;
    G<uint>(out + 8) = z;
}

// 0x0600760c: the four wheel points of the car `block` (gbr): the matrix +0x130 = a translation to `position` (r13)
// turned by the angles `angles` (r12: yaw +4, pitch +0, roll +8), the wheel offsets at 0x06007674 through it into
// `out` (r11, 12 bytes a wheel).
void f_0600760c(uint block, uint out, uint angles, uint position) {
    const uint m = block + 0x130;
    G<int>(m + 0) = 0x10000;
    G<int>(m + 4) = 0;
    G<int>(m + 8) = 0;
    G<uint>(m + 12) = G<uint>(position).get();
    G<int>(m + 16) = 0;
    G<int>(m + 20) = 0x10000;
    G<int>(m + 24) = 0;
    G<uint>(m + 28) = G<uint>(position + 4).get();
    G<int>(m + 32) = 0;
    G<int>(m + 36) = 0;
    G<int>(m + 40) = 0x10000;
    G<uint>(m + 44) = G<uint>(position + 8).get();
    f_06018118(P<int>(m), G<int>(angles + 4));
    f_060180f8(P<int>(m), G<int>(angles));
    f_06018138(P<int>(m), G<int>(angles + 8));
    for (uint i = 0; i < 4; ++i) f_0601b97c(P<int>(m), P<int>(0x06007674 + 12 * i), P<int>(out + 12 * i));
}

// 0x06007718: the wheels' ground contacts of the car `block` (gbr) at the predicted position (`x`, `y`, `z`: r9,
// r10, r11) and angles (+292 / +296 / +300): the wheel offsets at 0x06007924 turned into +0x160.. (>> 4) and the
// wheel points (times 16) into +0x190..; per wheel the ground polygon (0x06008008), its kind word to the contact
// +16 (+0x1c0, 20 bytes a wheel): a surface gives the normal and the height above it (+12) and no push (+0x210..);
// kind 0 (a wall) gives the depth (0x06008060, the deepest in +256, which goes to +12) and the push 0x060078a4, its
// wheel bit in +246. With any depth (0x06007818): the pushes move the velocity +36 / +44 (and +280 / +288 =
// position + velocity) and their turning moment the yaw rate +116 (+296 = yaw + rate >> 4).
void f_06007718(uint block, int x, int y, int z) {
    const uint m = block + 0x130;
    // Both halves sample the end of the same original tick. On the second
    // half, recompute the remaining translation and rotation from the live car.
    // Keep the full-tick offsets for the wall solver and wheel slip below.
    const bool second = rate::sub() != 0;
    uint endpoint[4][3]{};
    if (second) {
        const auto angle = [block](uint axis) {
            return int(G<uint>(block + 12 + axis) + uint(G<int>(block + 112 + axis) >> 5));
        };
        f_06017d24(P<int>(m));
        f_06018118(P<int>(m), angle(4));
        f_060180f8(P<int>(m), angle(0));
        f_06018138(P<int>(m), angle(8));
        for (uint i = 0; i < 4; ++i) {
            const uint point = block + 0x190 + 12 * i;
            f_06007c3c(m, 0x06007924 + 12 * i, point);
            for (uint j = 0; j < 3; ++j) {
                const uint axis = 4 * j;
                endpoint[i][j] = G<uint>(point + axis) + (G<uint>(block + 24 + axis) << 4)
                                 + (G<uint>(block + 36 + axis) << 3);
            }
        }
    }
    f_06017d24(P<int>(m));
    f_06018118(P<int>(m), G<int>(block + 296));
    f_060180f8(P<int>(m), G<int>(block + 292));
    f_06018138(P<int>(m), G<int>(block + 300));
    const uint px = uint(x) << 4, py = uint(y) << 4, pz = uint(z) << 4;
    for (uint i = 0; i < 4; ++i) {
        const uint offset = block + 0x160 + 12 * i, point = block + 0x190 + 12 * i;
        f_06007c3c(m, 0x06007924 + 12 * i, offset);
        const std::int32_t ox = G<int>(offset), oy = G<int>(offset + 4), oz = G<int>(offset + 8);
        G<int>(offset) = ox >> 4;
        G<int>(offset + 4) = oy >> 4;
        G<int>(offset + 8) = oz >> 4;
        G<uint>(point) = uint(ox) + px;
        G<uint>(point + 4) = uint(oy) + py;
        G<uint>(point + 8) = uint(oz) + pz;
    }
    const uint prior_wheels = G<byte>(block + 246);
    const int prior_depth = second ? G<int>(block + 256).get() : 0;
    G<int>(block + 256) = 0;
    int endpoint_depth = 0;
    uint walls = 0;
    uint bit = 1;
    for (uint i = 0; i < 4; ++i, bit <<= 1) {
        const uint contact = block + 0x1c0 + 20 * i, force = block + 0x210 + 12 * i;
        const uint point = block + 0x190 + 12 * i, offset = block + 0x160 + 12 * i;
        int wx = second ? int(endpoint[i][0]) : G<int>(point).get();
        uint wy = second ? endpoint[i][1] : G<uint>(point + 4).get();
        int wz = second ? int(endpoint[i][2]) : G<int>(point + 8).get();
        uint poly = f_06008008(block, wx, wz);
        if (second && G<short>(poly) == 0) {
            const int depth = f_06008060(wx, wz, poly, contact);
            if (depth > endpoint_depth) endpoint_depth = depth;
            // The push must clear the full predicted wheel checked by 0x06007080.
            wx = G<int>(point);
            wy = G<uint>(point + 4);
            wz = G<int>(point + 8);
            poly = f_06008008(block, wx, wz);
        }
        const short kind = G<short>(poly);
        G<short>(contact + 16) = kind;
        if (kind != 0) {
            const std::int32_t height = f_0600802c(wx, wz, poly, contact);
            G<uint>(contact + 12) = uint(height) - wy;
            G<uint>(force) = 0u;
            G<uint>(force + 4) = 0u;
            G<uint>(force + 8) = 0u;
        } else {
            walls |= bit;
            // (at tick 60 too the depth of the point a tick ahead, taken whole at each step; D0007)
            const std::int32_t depth = f_06008060(wx, wz, poly, contact);
            std::int32_t deepest = G<int>(block + 256);
            if (deepest < depth) {
                deepest = depth;
                G<int>(block + 256) = depth;
            }
            G<int>(contact + 12) = deepest;
            f_060078a4(block, contact, force, offset);
        }
    }
    G<std::int8_t>(block + 246) = std::int8_t(walls);
    if (G<int>(block + 256) == 0) return;
    const uint f = block + 0x210;
    constexpr std::int32_t k = 0x418937;
    // The push sets the velocity so that the predicted point, +280.., leaves the wall, which 0x06007080 then
    // requires. (At tick 60 too the point is a tick ahead and the push whole, as at 30; D0007.)
    const uint fx = G<uint>(f + 36) + G<uint>(f) + G<uint>(f + 12) + G<uint>(f + 24);
    // The full projection clears the wheel for the ground query. Only the
    // penetration reached by the end of this tick contributes to momentum.
    const int projected = G<int>(block + 256);
    // A wheel still inside the same contact patch has already supplied the
    // first penetration impulse. Charge only additional penetration.
    if (prior_depth > 0 && (walls & ~prior_wheels) == 0)
        endpoint_depth = endpoint_depth > prior_depth ? endpoint_depth - prior_depth : 0;
    const auto impulse = [&](int change) {
        if (!second || endpoint_depth >= projected) return uint(change);
        return uint(std::int64_t(change) * endpoint_depth / projected);
    };
    if (second && endpoint_depth < projected) G<int>(block + 256) = endpoint_depth;
    const int dx = sh2::mul_high(std::int32_t(fx), k);
    const uint vx = uint(dx) + G<uint>(block + 36);
    G<uint>(block + 36) += impulse(dx);
    G<uint>(block + 280) = vx + G<uint>(block + 24);
    const uint fz = G<uint>(f + 44) + G<uint>(f + 8) + G<uint>(f + 20) + G<uint>(f + 32);
    const int dz = sh2::mul_high(std::int32_t(fz), k);
    const uint vz = uint(dz) + G<uint>(block + 44);
    G<uint>(block + 44) += impulse(dz);
    G<uint>(block + 288) = vz + G<uint>(block + 32);
    uint moment = 0;
    for (uint i = 0; i < 4; ++i) {
        const uint o = block + 0x160 + 12 * i, fi = f + 12 * i;
        moment -= uint(sh2::mid(std::int64_t(neg32(G<int>(o))) * G<int>(fi + 8) +
                                std::int64_t(G<int>(o + 8)) * G<int>(fi)));
    }
    const int turn = sh2::mul_high(0x01c97e70, std::int32_t(moment));
    const uint spin = G<uint>(block + 116) + uint(turn);
    G<uint>(block + 116) += impulse(turn);
    G<uint>(block + 296) = uint(std::int32_t(spin) >> 4) + G<uint>(block + 16);
}

// 0x060078a4: the push of a wall on one wheel of the car `block` (gbr): the wall normal `contact` (r7, depth +12)
// crossed with the wheel offset `offset` (r13) and back (+0x130, +0x13c), its component along the offset (0x06007b6c)
// gives the stiffness +128 + +124 x it; the force `force` (r10) = the normal x depth x 0x117C90 / stiffness (bits
// 24..55).
void f_060078a4(uint block, uint contact, uint force, uint offset) {
    const uint a = block + 0x130, b = block + 0x13c;
    f_06007b0c(contact, offset, a);
    f_06007b0c(a, contact, b);
    const std::int32_t along = f_06007b6c(b, offset);
    const std::int32_t stiffness = std::int32_t(G<uint>(block + 128) + uint(sh2::fixmul(G<int>(block + 124), along)));
    const std::int32_t q = sh2::div64(std::int64_t(0x00117c90) << 32, stiffness);
    const std::int32_t nx = G<int>(contact), ny = G<int>(contact + 4), nz = G<int>(contact + 8);
    const std::int32_t push = sh2::fixmul(q, G<int>(contact + 12));
    G<int>(force) = bits24(std::int64_t(push) * nx);
    G<int>(force + 4) = bits24(std::int64_t(push) * ny);
    G<int>(force + 8) = bits24(std::int64_t(push) * nz);
}

// 0x06007954: the air drift of the car `block` (gbr): +104 limited to +-0x199A; when the squared length of +100 /
// +104 / +108 passes 0x0B73 (unsigned), 0x999A of +100 / +108 goes to the velocity +36 / +44, the rest (x 0x6666)
// and +104 to the position +24 / +32 / +28, and +100..+108 are cleared.
void f_06007954(uint block) {
    constexpr std::int32_t kMax = 0x199a;
    std::int32_t up = G<int>(block + 104);
    std::int32_t limit = kMax;
    if (up < 0) {
        up = neg32(up);
        limit = -kMax;
    }
    if (up > kMax) {
        up = limit;
        G<int>(block + 104) = up;
    }
    const std::int32_t side = G<int>(block + 100), fore = G<int>(block + 108);
    const std::uint32_t size =
        std::uint32_t(sh2::mid(std::int64_t(up) * up + std::int64_t(side) * side + std::int64_t(fore) * fore));
    // The per-step push is halved at 60. Its squared threshold scales by 1/4.
    if ((rate::halves() ? 0x0b73u >> 2 : 0x0b73u) >= size) return;
    constexpr std::int32_t kShare = 0x999a;
    G<uint>(block + 36) = G<uint>(block + 36) + uint(sh2::fixmul(side, kShare));
    G<uint>(block + 44) = G<uint>(block + 44) + uint(sh2::fixmul(fore, kShare));
    const std::int32_t sx = sh2::fixmul(0x10000 - kShare, side);
    G<int>(block + 100) = sx;
    const std::int32_t sz = sh2::fixmul(0x10000 - kShare, fore);
    G<int>(block + 108) = sz;
    const uint px = G<uint>(block + 24) + uint(sx);
    const uint py = G<uint>(block + 28);
    const uint pz = G<uint>(block + 32) + uint(sz);
    G<uint>(block + 24) = px;
    G<uint>(block + 32) = pz;
    G<uint>(block + 28) = py + G<uint>(block + 104);
    G<uint>(block + 100) = 0u;
    G<uint>(block + 104) = 0u;
    G<uint>(block + 108) = 0u;
}

// 0x060079e8: the two-player catch-up (bit 0 of 0x060AA826): the lead (+182 == 1) over the other car in course
// points ((+202 << 8) + +96), at most 38, plus 37, << 8 = d: the leader's +0x378 = 0x30000 and +0x2AC = 0x060AA100's
// value; the other's +0x378 = 0x30000 - d and +0x2AC = that value + (d << 10).
uint f_060079e8() {
    if ((G<byte>(0x060aa826) & 1) == 0) return 0;
    const std::uint32_t base = G<uint>(0x060aa100);
    const bool car0_leads = G<std::int8_t>(0x060b0000 + 182) == 1;
    const std::uint32_t leader = car0_leads ? 0x060b0000u : 0x060b0600u;
    const std::uint32_t other = car0_leads ? 0x060b0600u : 0x060b0000u;
    const auto progress = [](std::uint32_t car) {
        return (std::int32_t(G<short>(car + 202)) << 8) + G<short>(car + 96);
    };
    std::int32_t lead = progress(leader) - progress(other);
    if (lead >= 38) lead = 38;
    const std::uint32_t d = std::uint32_t(lead + 37) << 8;
    G<uint>(leader + 0x378) = 0x30000u;
    G<uint>(other + 0x378) = 0x30000u - d;
    G<uint>(leader + 0x2ac) = base;
    G<uint>(other + 0x2ac) = base + (d << 10);
    return 0;
}

// 0x06007ab0: put the car `block` (r14 / gbr) at the finish pose of the course 0x060AA87E (36 bytes per course
// from 0x00299520): position +24 / +28 / +32, angles +12 / +16 / +20 and velocity +36 / +40 / +44; +100..+120 and
// +48 cleared, 0x23D70 to +60, +64, +68 and +72.
void f_06007ab0(uint block) { f_06007ab2(block, 0x00299520); }

// 0x06007ab2: as 0x06007ab0 from the pose table `table` (r0; two players: 0x002995B0 car 0, 0x00299640 car 1).
void f_06007ab2(uint block, uint table) {
    std::uint32_t src = table + 36u * std::uint32_t(G<ushort>(0x060aa87e).get());
    for (std::uint32_t off : {24u, 28u, 32u, 12u, 16u, 20u, 36u, 40u, 44u}) {
        G<uint>(block + off) = G<uint>(src).get();
        src += 4;
    }
    for (std::uint32_t off : {100u, 104u, 108u, 112u, 116u, 120u, 48u}) G<uint>(block + off) = 0u;
    for (std::uint32_t off : {60u, 64u, 68u, 72u}) G<uint>(block + off) = 0x00023d70u;
}

// 0x06007b0c: the cross product `a` x `b` (r4, r5) into `out` (r6), each component bits 24..55 of its sum.
void f_06007b0c(uint a, uint b, uint out) {
    std::int64_t s = std::int64_t(neg32(G<int>(a + 8))) * G<int>(b + 4) + std::int64_t(G<int>(a + 4)) * G<int>(b + 8);
    std::int32_t n = neg32(G<int>(a)), w = G<int>(b + 8);
    G<int>(out) = bits24(s);
    s = std::int64_t(n) * w + std::int64_t(G<int>(a + 8)) * G<int>(b);
    n = neg32(G<int>(a + 4));
    w = G<int>(b);
    G<int>(out + 4) = bits24(s);
    s = std::int64_t(n) * w + std::int64_t(G<int>(a)) * G<int>(b + 4);
    G<int>(out + 8) = bits24(s);
}

// 0x06007b6c: the component of `w` (r13) along `v` (r4): their dot product over the length of `v` (r1; r0 = the
// length); with a zero length, `w`'s Z (+8).
int f_06007b6c(uint v, uint w) {
    const std::int32_t x = G<int>(v), y = G<int>(v + 4), z = G<int>(v + 8);
    const std::int32_t len =
        std::int32_t(f_0601b8cc(uint(sh2::mid(std::int64_t(x) * x + std::int64_t(y) * y + std::int64_t(z) * z))));
    if (len == 0) return G<int>(w + 8);
    const std::int64_t dot = std::int64_t(G<int>(v)) * G<int>(w) + std::int64_t(G<int>(v + 4)) * G<int>(w + 4) +
                             std::int64_t(G<int>(v + 8)) * G<int>(w + 8);
    return sh2::div64(dot, len);
}

// 0x06007bac: the length of the vector `v` (r4): the square root (0x0601b8cc) of its squared length (r0).
uint f_06007bac(uint v) {
    const std::int32_t x = G<int>(v), y = G<int>(v + 4), z = G<int>(v + 8);
    return f_0601b8cc(uint(sh2::mid(std::int64_t(x) * x + std::int64_t(y) * y + std::int64_t(z) * z)));
}

// 0x06007c3c: the direction `v` (r5) turned by the matrix `m` (r4), without its translation, into `out` (r6).
void f_06007c3c(uint m, uint v, uint out) {
    for (uint row = 0; row < 3; ++row) {
        const uint r = m + 16 * row;
        G<int>(out + 4 * row) = sh2::mid(std::int64_t(G<int>(r)) * G<int>(v) +
                                         std::int64_t(G<int>(r + 4)) * G<int>(v + 4) +
                                         std::int64_t(G<int>(r + 8)) * G<int>(v + 8));
    }
}

// 0x06007c7c: the signed angle between the vectors `a` (r4) and `b` (r5; three 16.16 longwords each): the arctangent
// (0x0601b794) of |a|^2 |b|^2 - (a.b)^2 against (a.b)^2, negated when a.b < 0, taken from pi/2 (0x19220), negated
// when a.x * b.z - a.z * b.x < 0 (the sign of MACH). Result r0.
int f_06007c7c(uint a, uint b) {
    auto dot = [](std::uint32_t p, std::uint32_t q) {
        std::int64_t sum = 0;
        for (std::uint32_t i = 0; i < 12; i += 4) sum += std::int64_t(G<int>(p + i).get()) * G<int>(q + i).get();
        return sum;
    };
    const std::int32_t aa = sh2::mid(dot(a, a));
    const std::int32_t bb = sh2::mid(dot(b, b));
    const std::int32_t lengths = sh2::fixmul(aa, bb);
    const std::int32_t ab = sh2::mid(dot(a, b));
    const std::int32_t ab2 = sh2::fixmul(ab, ab);
    std::int32_t angle = f_0601b794(std::int32_t(std::uint32_t(lengths) - std::uint32_t(ab2)), ab2);
    if (ab < 0) angle = neg32(angle);
    std::int32_t result = std::int32_t(0x19220u - std::uint32_t(angle));
    const std::int64_t cross = std::int64_t(neg32(G<int>(a + 8))) * G<int>(b).get() +
                               std::int64_t(G<int>(a).get()) * G<int>(b + 8).get();
    if (std::int32_t(std::uint64_t(cross) >> 32) < 0) result = neg32(result);
    return result;
}

// 0x06007cf8: the car's heading against its course direction (r14 / gbr = car object `block`): the vector (+184, 0,
// +188) to +400..+408, its signed angle to the vector at +364 (0x06007c7c) to +192, and that angle in quarter turns
// ((high half of angle * 0x28BE60DB) - 0x6000, bits 14..15) to the byte +197.
void f_06007cf8(uint block) {
    const std::uint32_t v = block + 0x190;
    G<uint>(v) = G<uint>(block + 184).get();
    G<uint>(v + 4) = 0u;
    G<uint>(v + 8) = G<uint>(block + 188).get();
    const std::int32_t angle = f_06007c7c(v, block + 0x16c);
    G<int>(block + 192) = angle;
    const std::uint32_t high = std::uint32_t(sh2::mul_high(angle, 0x28be60db));
    G<byte>(block + 197) = byte((((high + 0xffffa000u) << 2) >> 16) & 3);
}

// 0x06007d2c: 0x06007d2e with the camera slot 0x060AA9B0 in r13 (the same result as 0x06007d68).
void f_06007d2c(uint block) { f_06007d2e(block, 0x060aa9b0); }

// 0x06007d2e: 0x06007d68 with the angles at +0x16 / +0x1C of the camera slot `slot` (r13; 0x060AAA64 for car 1).
void f_06007d2e(uint block, uint slot) {
    int angle = f_0601b7c0(G<int>(block + 184), G<int>(block + 188)) - 0x4000;
    angle = short(angle);
    angle += G<short>(slot + 0x16) + G<short>(slot + 0x1c);
    angle = short(angle);
    G<undefined1>(block + 199) = undefined1((std::uint32_t(-angle) >> 12) & 0xf);
}

// 0x06007d68: the view sector of the block `block` (GBR): the angle of the pair at +184 / +188 (from the ground
// record, 0x06007eac) less a quarter turn, plus the two angles at 0x060AA9C6 / 0x060AA9CC, negated, in sixteenths
// of a turn, into the byte at +199.
void f_06007d68(uint block) {
    int angle = f_0601b7c0(G<int>(block + 184), G<int>(block + 188)) - 0x4000;
    angle = short(angle);
    angle += G<short>(0x060aa9c6) + G<short>(0x060aa9cc);
    angle = short(angle);
    G<undefined1>(block + 199) = undefined1((std::uint32_t(-angle) >> 12) & 0xf);
}

// 0x06007ddc: a point on a uniform cubic B-spline: `t` (r8, 16.16 in 0..1) through the four control points at
// `points` (r9: the four X, then the four Y, then the four Z values), into `out` (r10).
void f_06007ddc(int t, Ptr<int> points, Ptr<int> out) {
    const std::int32_t t2 = sh2::fixmul(t, t);
    const std::int32_t t3 = sh2::fixmul(t, t2);
    const std::int32_t u = 0x10000 - t;
    const std::int32_t u3 = sh2::fixmul(sh2::fixmul(u, u), u);
    constexpr std::int32_t kSixth = 0x2aaaaaab;  // 1/6 as a 0.32 fraction (multiplied, high half kept)
    std::int32_t basis[4];
    basis[0] = sh2::mul_high(kSixth, u3);                         // (1 - t)^3 / 6
    basis[1] = (t3 >> 1) - t2 + 0xaaab;                           // t^3 / 2 - t^2 + 2/3
    basis[2] = (t2 >> 1) - (t3 >> 1) + (t >> 1) + 0x2aab;         // -t^3 / 2 + t^2 / 2 + t / 2 + 1/6
    basis[3] = sh2::mul_high(kSixth, t3);                         // t^3 / 6
    for (std::int32_t axis = 0; axis < 3; ++axis) {
        std::int64_t sum = 0;
        for (std::int32_t i = 0; i < 4; ++i) sum += std::int64_t(basis[i]) * points[axis * 4 + i];
        out[axis] = sh2::mid(sum);
    }
}

// 0x06007eac: find the course polygon under the camera block `block` (GBR; X at +24, Z at +32): the grid cell
// (64 x 64 cells of 0x200000 from -0x4000000) gives a list in the table at 0x00244000 of polygons at 0x00290000
// (36 bytes each); the polygon's bytes give the block's surface (+241: low nibble and next nibble by mode), the
// previous and new ground index (+183 / +240) and a second lookup in the lists at 0x00296000 of 44-byte records at
// 0x00293000: its normal pair (+184 / +188), bytes 0 and 1 (+196 / +247) and byte 3 (+96, old value to +98).
void f_06007eac(uint block) {
    const int x = G<int>(block + 24), z = G<int>(block + 32);
    const std::uint32_t col = std::uint32_t(x + 0x04000000) >> 21;
    const std::uint32_t row = ((std::uint32_t(0x04000000 - z) >> 16) & 0xffffffe0u) << 1;
    const std::uint32_t cell = 0x00244000 + (row + col) * 4;
    const std::uint32_t poly = f_06007f3c(x, z, cell, 0x00290000, 36, block);
    const std::uint32_t hi = std::uint32_t(G<std::uint8_t>(poly + 1)) << 4;
    const std::uint32_t lo = G<short>(0x060aa860) == 10 ? G<std::uint8_t>(poly + 2) : G<std::uint8_t>(poly + 0);
    G<undefined1>(block + 241) = undefined1(lo | hi);
    G<undefined1>(block + 183) = G<undefined1>(block + 240).get();
    const std::uint8_t ground = G<std::uint8_t>(poly + 3);
    G<undefined1>(block + 240) = ground;
    const std::uint32_t rec =
        f_06007f3c(x, z, 0x00296000 + std::uint32_t(std::int32_t(std::int8_t(ground))) * 4, 0x00293000, 44, block);
    G<undefined2>(block + 98) = G<undefined2>(block + 96).get();
    G<undefined4>(block + 184) = G<undefined4>(rec + 36).get();
    G<undefined4>(block + 188) = G<undefined4>(rec + 40).get();
    G<undefined1>(block + 196) = G<undefined1>(rec + 0).get();
    G<undefined1>(block + 247) = G<undefined1>(rec + 1).get();
    G<undefined2>(block + 96) = undefined2(G<std::uint8_t>(rec + 3).get());
}

// 0x06007f3c: the first quadrilateral containing the point (`x`, `z`) among those listed at *`list` (a count, then
// indices of `size`-byte records at `base`; the corners' X / Z at +4..+32): all four edge cross products
// non-negative. A point outside every listed quadrilateral, or inside one wound the other way, is a data error the
// SH-2 code stops on (trapa #9, with a tag at +236 of the caller's block `block`).
uint f_06007f3c(int x, int z, uint list, uint base, uint size, uint block) {
    std::uint32_t p = G<std::uint32_t>(list);
    std::uint32_t count = std::uint32_t(std::int32_t(G<std::int8_t>(p++)));
    for (;;) {
        const std::uint32_t r = base + std::uint32_t(G<std::uint8_t>(p++)) * size;
        auto cross = [&](std::uint32_t a, std::uint32_t b) {  // corner offsets of an edge
            const std::int64_t ax = G<std::int32_t>(r + a) - x, az = G<std::int32_t>(r + a + 4) - z;
            const std::int64_t bx = G<std::int32_t>(r + b) - x, bz = G<std::int32_t>(r + b + 4) - z;
            return std::int32_t((ax * bz - bx * az) >> 32);
        };
        const std::int32_t e0 = cross(4, 12), e1 = cross(12, 20), e2 = cross(20, 28), e3 = cross(28, 4);
        if ((e0 | e1 | e2 | e3) >= 0) return r;
        if ((e0 & e1 & e2 & e3) < 0) {
            G<undefined4>(block + 236) = G<undefined4>(0x06007fe4).get();
            sat::fatal("0x06007f3c: point inside a reversed ground polygon (trapa #9)");
        }
        if (--count == 0) {
            G<undefined4>(block + 236) = G<undefined4>(0x06008000).get();
            sat::fatal("0x06007f3c: point outside every listed ground polygon (trapa #9)");
        }
    }
}

}  // namespace stratos::game
