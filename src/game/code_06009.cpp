// Ported functions at 0x06009000-0x06009FFF: the cars' set-up tables, wheel forces and pedals.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
void copy_longs(std::uint32_t src, std::uint32_t dst, std::uint32_t count) {
    for (std::uint32_t i = 0; i < count; ++i) G<undefined4>(dst + 4 * i) = G<undefined4>(src + 4 * i).get();
}
std::int32_t sbyte_at(std::uint32_t a) { return G<std::int8_t>(a); }
// SH-2 neg / absolute value: wraps at 0x80000000.
std::int32_t wrap_neg(std::int32_t v) { return std::int32_t(0u - std::uint32_t(v)); }
std::int32_t wrap_abs(std::int32_t v) { return v < 0 ? wrap_neg(v) : v; }
// 0x0600c118's unit vector of the vector at `v` (r0, r1, r2 on the SH-2), read back from the port stack.
Sh2Vec unit9(uint v) {
    SatStack stack;
    const Ptr<int> u = stack.alloc<int>(3);
    f_0600c118(P<int>(v), u);
    return {u[0].get(), u[1].get(), u[2].get()};
}
}  // namespace

// 0x060090fc: the course path state of the car `block` (gbr): wheel blocks +144 = 0x060A9400, +152 / +156 = 0; the
// gearbox (0x0600879c) and the empty hook 0x06008748.
void f_060090fc(uint block) {
    G<uint>(block + 144) = 0x060a9400u;
    G<uint>(block + 156) = 0u;
    G<uint>(block + 152) = 0u;
    f_0600879c(block);
    f_06008748(block);
}

// 0x06009124: the wheel forces of the car `block` (r14 / gbr): the surface (highest of bits 10..1 of +248) into +250
// and the wheel set +144 (0x06009D80, +0xD0 for the other car); the drive force (0x06008810) split front / rear by
// the set's share (0x3333 for model set 2, +95) when both axles carry load (+60 + +64, +68 + +72), the axle balances
// and the load transfer +156; the steer angle +260 eased by 0x28F; the lateral forces of each axle from the steer
// (+260 front, +264 rear) and the load, both limited to the grip circle (+152); the engine speed change
// (0x06008af8); then the force (turned by +48, then by the heading +16) is added to `velocity_delta` (r5, +668) and
// the turning moments to `spin_delta` (r6, +656). Writes 0x06009754 / 0x06009758 (0x06009718).
void f_06009124(uint block, uint velocity_delta, uint spin_delta) {
    const std::int32_t surface = G<short>(block + 248);
    std::int32_t n = 10;
    for (std::uint32_t bit = 0x400; n != 0; --n, bit >>= 1)
        if ((std::uint32_t(surface) & bit) != 0) break;
    G<short>(block + 250) = short(n);
    std::uint32_t wheels = G<uint>(0x06009d80 + std::uint32_t(n) * 4);
    if (block != 0x060b0000u) wheels += 0xd0;
    G<uint>(block + 144) = wheels;
    // (r7 from the caller goes to a frame slot that only feeds the empty hooks' arguments)
    // +93 still holds the previous step's brake flag until 0x06008d64.
    // Use the same first-half decision even if the pedal changes mid-tick.
    const bool braking = rate::full() ? G<int>(block + 164) != 0 : G<byte>(block + 93) != 0;
    const std::int32_t drive = f_06008810(block, block + 152);

    const std::int32_t w0 = G<int>(block + 60), w1 = G<int>(block + 64), w2 = G<int>(block + 68),
                       w3 = G<int>(block + 72);
    std::int32_t load_front = w0 + w1, load_rear = w2 + w3;
    std::int32_t bal_front = 0, bal_rear = 0;
    if (load_front != 0) bal_front = sh2::div64(std::int64_t(0x00119999) * (w1 - w0), load_front);
    if (load_rear != 0) bal_rear = sh2::div64(std::int64_t(0x00119999) * (w3 - w2), load_rear);
    std::int32_t drive_front = 0, drive_rear = 0;
    if (load_front != 0 && load_rear != 0) {
        std::int32_t share = 0x3333;
        if (G<std::int8_t>(block + 95) != 2) share = G<int>(G<uint>(block + 144) + 8);
        drive_front = sh2::fixmul(share, drive);
        drive_rear = drive - drive_front;
    }
    const std::int32_t grip = sh2::fixmul(G<int>(block + 148), 0x2666) + 0x10000;

    // Load transfer: the axle difference over the total, eased by the set's rates (+36 / +40), through a sine.
    const std::int32_t total = load_front + load_rear;
    if (total == 0) {
        G<int>(block + 156) = 0;
    } else {
        const std::int32_t ratio = sh2::div64(sh2::widen((load_front - load_rear) << 4), total);
        std::int32_t lag = ratio - std::int32_t(G<uint>(block + 156) & 0xfe);
        const std::uint32_t set = G<uint>(block + 144);
        // (the old value is read through `and #0xfe` at 0x0600924A: no memory to speak of, so no rate in it; the
        // same at tick 60, D0007)
        lag = sh2::fixmul(lag > 0 ? G<int>(set + 36) : G<int>(set + 40), lag);
        const std::int32_t transfer = ratio - lag;
        const std::int32_t s = f_0601b764(sh2::mul_high(0x3243f000, transfer));
        const std::int32_t gain = transfer > 0 ? 0x000147ae : 0;
        const std::int32_t t = sh2::fixmul(gain, s) + transfer;
        G<int>(block + 156) = t;
        load_front = sh2::fixmul(G<int>(set), t + 0x100000);
        load_rear = sh2::fixmul(G<int>(set + 4), 0x100000 - t);
    }

    {
        const std::int32_t v = G<int>(block + 260);
        std::int32_t eased = 0;
        if (!(0x28f > wrap_abs(v))) eased = v >= 0 ? v - 0x28f : v + 0x28f;
        G<int>(block + 260) = eased;
    }

    // Front axle.
    std::int32_t power = sh2::fixmul(grip, sh2::fixmul(G<int>(block + 684), std::int32_t(std::uint32_t(load_front) >> 4)));
    power = sh2::mul_high(0x003e8000, power) << 4;
    const std::int32_t steer = G<int>(block + 260);
    std::int32_t a = wrap_abs(sh2::fixmul(0x0002182a, steer));
    if (a > 0x00019220) a = 0x00019220;
    std::int32_t lat_front = sh2::fixmul(f_0601b764(a), power);
    if (steer >= 0) lat_front = wrap_neg(lat_front);
    {
        const std::int32_t sum = sh2::fixmul(drive_front, drive_front) + sh2::fixmul(lat_front, lat_front);
        const std::int32_t limit = sh2::fixmul(G<int>(block + 152) + 0x10000, std::int32_t(f_0601b8cc(uint(sum))));
        if (limit > power) {
            const std::int32_t q = sh2::div64(sh2::widen(power), limit);
            const std::int32_t low = sh2::fixmul(std::int32_t(0xffffcccd), sh2::fixmul(q, q));
            const std::int32_t k = sh2::fixmul(0x00013333, std::int32_t(f_0601b8cc(uint(q)))) + low;
            drive_front = sh2::fixmul(drive_front, k);
            lat_front = sh2::fixmul(lat_front, sh2::fixmul(0x00011999, k));
        }
    }
    {
        const std::int32_t r = sh2::fixmul(wrap_abs(G<int>(block + 260)), G<int>(block + 268));
        if (0x51e > r) lat_front = sh2::fixmul(std::int32_t(std::uint32_t(r) * 50u), lat_front);
    }
    if (0x5ed > G<int>(block + 148)) f_06008770();
    else f_06008798();
    if (drive_front < 0) bal_front = 0;

    // Rear axle.
    power = sh2::fixmul(grip, sh2::fixmul(G<int>(block + 684) >> 2, load_rear));
    power = sh2::mul_high(0x003e8000, power) << 2;
    a = wrap_abs(sh2::fixmul(0x0003243f, G<int>(block + 264)));
    if (a > (0x0003243f >> 1)) a = 0x0003243f >> 1;
    std::int32_t lat_rear = sh2::fixmul(power, f_0601b764(a));
    {
        const std::int32_t sum = sh2::fixmul(drive_rear, drive_rear) + sh2::fixmul(lat_rear, lat_rear);
        const std::int32_t limit = sh2::fixmul(G<int>(block + 152) + 0x10000, std::int32_t(f_0601b8cc(uint(sum))));
        if (limit > power) {
            const std::int32_t q = sh2::div64(sh2::widen(power), limit);
            const std::int32_t low = sh2::fixmul(0x0000999a, sh2::fixmul(q, q));
            const std::int32_t k = sh2::fixmul(0x00006666, std::int32_t(f_0601b8cc(uint(q)))) + low;
            drive_rear = sh2::fixmul(k, drive_rear);
            lat_rear = sh2::fixmul(lat_rear, sh2::fixmul(k, 0x00011999));
        }
    }
    if (G<int>(block + 264) >= 0) lat_rear = wrap_neg(lat_rear);
    {
        const std::int32_t r = sh2::fixmul(G<int>(block + 272), wrap_abs(G<int>(block + 264)));
        if (0x51e > r) lat_rear = sh2::fixmul(lat_rear, std::int32_t(std::uint32_t(r) * 50u));
    }
    if (drive_rear < 0) bal_rear = 0;

    // Brake drag needs immediate feedback. Under power the second half
    // finishes the RPM change before the new grip shortfall feeds back.
    if (!rate::halves() || rate::full() == braking) f_06008af8(block, drive_front + drive_rear, drive);
    if (drive_front == 0 || drive_rear == 0) G<int>(block + 152) = 0;
    if (G<std::int8_t>(block + 95) == 2) {
        if (0x2666 > G<int>(block + 152)) {
            std::int32_t slip = 0;
            if (wrap_abs(G<int>(block + 212)) > 0x6666 && G<int>(block + 272) > 0x3333) slip = 0x2666;
            G<int>(block + 152) = slip;
        }
    } else if (G<int>(block + 152) == 0) {
        if (wrap_abs(G<int>(block + 212)) > 0x6666 && G<int>(block + 272) > 0x3333) G<int>(block + 152) = 0x28f;
    }

    // The force in the car's frame: the front axle's lateral and the drive, turned by +48.
    std::int32_t df = drive_front, dr = drive_rear;
    if (df < 0) {
        dr += df;
        df = 0;
    }
    df <<= 4;
    dr <<= 4;
    SatStack frame;
    const Ptr<int> force = frame.alloc<int>(3);
    force[2] = df;
    force[0] = lat_front << 4;
    force[1] = 0;
    f_06009718(force, G<int>(block + 48));
    std::int32_t moment = sh2::fixmul(bal_rear, sh2::fixmul(dr, 0x000a8f5c) >> 4) >> 4;
    moment -= sh2::fixmul(df, sh2::fixmul(bal_front, 0x000a28f5) >> 4) >> 4;
    const std::int32_t rear = lat_rear << 4;
    const std::int32_t front = force[0];
    moment += (rear + (rear >> 2)) - (front + (front >> 2));
    force[0] = rear + front;
    force[2] = force[2] + dr;

    const std::int32_t s0 = G<int>(spin_delta), s1 = G<int>(spin_delta + 4), s2 = G<int>(spin_delta + 8);
    G<int>(spin_delta) = s0 + (sh2::fixmul(0x00033333, force[2]) >> 4);
    G<int>(spin_delta + 4) = s1 + moment;
    G<int>(spin_delta + 8) = s2 - (sh2::fixmul(0x00033333, force[0]) >> 4);

    f_06009718(force, G<int>(block + 16));
    for (std::uint32_t i = 0; i < 3; ++i)
        G<int>(velocity_delta + 4 * i) =
            std::int32_t(std::uint32_t(G<int>(velocity_delta + 4 * i).get()) + std::uint32_t(force[i].get()));
}

// 0x06009718: turn the vector `v` (r4; X and Z) about Y by `radians` (r5, 16.16; the 16-bit angle is the high half
// of its product with 0x28BE60DB): x' = c x - s z, z' = s x + c z (64-bit sums, middle 32 bits). The cosine and
// sine are kept at 0x06009754 / 0x06009758 (the SH-2 multiplies from there).
void f_06009718(Ptr<int> v, int radians) {
    const matrix::SinCos t = matrix::sin_cos(std::uint32_t(sh2::mul_high(radians, 0x28be60db)));
    const std::int32_t z = v[2];
    G<int>(0x06009754) = t.c;
    const std::int32_t x = v[0];
    G<int>(0x06009758) = t.s;
    v[0] = sh2::mid(std::int64_t(z) * -t.s + std::int64_t(x) * t.c);
    v[2] = sh2::mid(std::int64_t(z) * t.c + std::int64_t(x) * t.s);
}

// 0x0600975c: the pedals and steering of the car `block` (r14 / gbr) from its controls +276 (word): analog (bit 3)
// steer +168 = (byte +276 - 127, mirrored with 0x060AA82E) * 512 * +720 within +-1.0; digital: towards the held side
// (0x80 / 0x40) by |steer| * +704 + +708, back to 0 by +716 (other side) or +712 (none), within +-1.0; the
// accelerator +160 (bit 0) and brake +164 (bits 1 / 2) by the pedal tables (0x060098c8) within 0..1.0; with a manual
// gearbox (+244 bit 0) the gear +176 up (0x20) or down (0x10) within 0..4. At tick 60 (D0007) the steering and
// pedal steps are halved.
void f_0600975c(uint block) {
    const std::int32_t controls = G<short>(block + 276);
    if ((controls & 8) != 0) {
        std::int32_t s = std::int32_t((std::uint32_t(controls) >> 8) & 0xff) - 127;
        if (G<std::int8_t>(0x060aa82e) != 0) s = -s - 1;
        s = sh2::fixmul(s << 9, G<int>(block + 720));
        if (!(0x10000 >= s)) s = 0x10000;
        if (!(s >= -0x10000)) s = -0x10000;
        G<int>(block + 168) = s;
    } else {
        std::int32_t steer = G<int>(block + 168);
        auto recentre = [&](std::int32_t speed) {
            speed = rate::half(speed);
            if (steer < 0) speed = wrap_neg(speed);
            const std::int32_t next = steer + speed;
            steer = (steer ^ next) < 0 ? 0 : next;
        };
        if ((controls & 0xc0) == 0) {
            recentre(G<int>(block + 712));
        } else {
            std::int32_t dir = (controls & 0x80) != 0 ? 1 : -1;
            if (G<std::int8_t>(0x060aa82e) != 0) dir = -dir;
            if (steer == 0 || (steer ^ dir) > 0) {
                const int gain = G<int>(block + 704);
                std::int32_t step = sh2::fixmul(gain, wrap_abs(steer)) + G<int>(block + 708);
                if (rate::halves()) {
                    // The held input maps the magnitude to (1 + gain) * s + bias.
                    // Compose two affine half steps by dividing the increment
                    // by 1 + sqrt(1 + gain), including the bias.
                    constexpr std::int64_t one = std::int64_t(1) << 32;
                    const auto divisor = one + std::int64_t(rate::root_q32(0x10000 + gain));
                    step = int((std::int64_t(step) * one + divisor / 2) / divisor);
                }
                if (dir < 0) step = wrap_neg(step);
                steer += step;
                if (!(0x10000 >= steer)) steer = 0x10000;
                if (!(steer >= -0x10000)) steer = -0x10000;
            } else {
                recentre(G<int>(block + 716));
            }
        }
        G<int>(block + 168) = steer;
    }

    auto pedal = [&](std::uint32_t at, std::uint32_t table) {
        std::int32_t v = G<int>(at);
        v += rate::half(f_060098c8(table, v));
        if (!(0x10000 >= v)) v = 0x10000;
        if (!(v >= 0)) v = 0;
        G<int>(at) = v;
    };
    pedal(block + 160, (G<short>(block + 276) & 1) != 0 ? 0x06009914u : 0x0600991cu);
    pedal(block + 164, (G<short>(block + 276) & 6) != 0 ? 0x06009924u : 0x0600992cu);

    if ((G<std::int8_t>(block + 244) & 1) == 0) return;
    const std::int32_t buttons = G<short>(block + 276);
    std::int32_t shift;
    if ((buttons & 0x20) != 0) shift = 1;
    else if ((buttons & 0x10) != 0) shift = -1;
    else return;
    std::int32_t gear = G<short>(block + 176) + shift;
    if (!(4 >= gear)) gear = 4;
    if (!(gear >= 0)) gear = 0;
    G<short>(block + 176) = short(gear);
}

// 0x060098c8: a pedal's step from its `table` (r6: a 16-bit case offset into the jump table at 0x060098D4, then two
// longwords) for the pedal value `value` (r7): the first longword, or |value| times it plus the second (r0).
int f_060098c8(uint table, int value) {
    const std::uint32_t at = G<uint>(0x060098d4 + std::uint32_t(std::int32_t(G<short>(table))));
    switch (at) {
    case 0x060098dc: return G<int>(table + 4);
    case 0x060098e0: return sh2::fixmul(G<int>(table + 4), wrap_abs(value)) + G<int>(table + 8);
    default: unported(at);
    }
}

// 0x06009938: set up the cars (two when 0x060AA860 > 2): per car, from its choices (car type at 0x060AA817, three
// more bytes after it; 5 bytes per car) a longword and four longwords of car data (tables at 0x06009A98 and
// 0x06009AAC) into the car object (+0x2C0), and its four wheel blocks (4 x 52 bytes at 0x060A9400, 0xD0 per car):
// the fixed set at 0x06009DBC in mode 2 of 0x060AA80A (9 bytes per car), else the defaults at 0x060A14D0 and, when
// 0x060AA811 (5 bytes per car) is 1, the chosen settings from the tables at 0x06009AFC, 0x06009B4C, 0x06009B9C and
// 0x06009BEC. Returns 0xD0 (r0).
undefined4 f_06009938() {
    const int cars = G<short>(0x060aa860) > 2 ? 2 : 1;
    for (int car = 0; car < cars; ++car) {
        const std::uint32_t object = car == 0 ? 0x060b02c0 : 0x060b08c0;
        const std::uint32_t manual = 0x060aa811 + 5 * std::uint32_t(car);
        const std::uint32_t wheels = 0x060a9400 + 0xd0 * std::uint32_t(car);
        const std::uint32_t choice = 0x060aa817 + 5 * std::uint32_t(car);
        const std::uint32_t mode = 0x060aa80a + 9 * std::uint32_t(car);
        const std::int32_t type = sbyte_at(choice);
        G<undefined4>(object + 16) = G<undefined4>(0x06009a98 + 4 * std::uint32_t(type)).get();
        copy_longs(0x06009aac + 16 * std::uint32_t(type), object, 4);
        if (sbyte_at(mode) == 2) {
            f_06009a7e(P<undefined4>(wheels));
            continue;
        }
        copy_longs(0x060a14d0, wheels, 0x34);
        if (sbyte_at(manual) != 1) continue;
        const std::uint32_t c0 = std::uint32_t(sbyte_at(choice + 1));
        const std::uint32_t c1 = std::uint32_t(sbyte_at(choice + 2));
        const std::uint32_t c2 = std::uint32_t(sbyte_at(choice + 3));
        for (std::uint32_t k = 0; k < 4; ++k) {
            const std::uint32_t row = wheels + 52 * k;
            const std::uint32_t v = G<std::uint32_t>(0x06009afc + 16 * c0 + 4 * k);
            G<std::uint32_t>(row + 0) = v;
            G<std::uint32_t>(row + 4) = v;
        }
        for (std::uint32_t k = 0; k < 4; ++k) {
            const std::uint32_t row = wheels + 52 * k;
            G<std::uint32_t>(row + 20) = G<std::uint32_t>(0x06009b4c + 16 * c1 + 4 * k).get();
            G<std::uint32_t>(row + 24) = G<std::uint32_t>(0x06009b4c + 16 * c2 + 4 * k).get();
        }
        for (std::uint32_t k = 0; k < 4; ++k) {
            const std::uint32_t row = wheels + 52 * k;
            G<std::uint32_t>(row + 28) = G<std::uint32_t>(0x06009b9c + 16 * c1 + 4 * k).get();
            G<std::uint32_t>(row + 32) = G<std::uint32_t>(0x06009b9c + 16 * c2 + 4 * k).get();
        }
        const std::uint32_t e = 0x06009bec + (c1 * 5 + c2) * 16;
        const std::uint32_t v0 = G<std::uint32_t>(e), v1 = G<std::uint32_t>(e + 4), v2 = G<std::uint32_t>(e + 8);
        const std::uint32_t v3 = G<std::uint32_t>(e + 12);
        for (std::uint32_t k = 0; k < 4; ++k) {
            const std::uint32_t row = wheels + 52 * k;
            G<std::uint32_t>(row + 12) = v0;
            G<std::uint32_t>(row + 16) = k == 3 ? v2 : v1;
            if (v3 != 0) G<std::uint32_t>(row + 8) = v3;
        }
    }
    return 0xd0;
}

// 0x06009a7e: copy the fixed wheel set (0x34 longwords at 0x06009DBC) to `dst` (r12).
void f_06009a7e(Ptr<undefined4> dst) { copy_longs(0x06009dbc, dst.addr, 0x34); }

// 0x06009e8c: the object `object` (r14 / gbr) each frame: speed set (+400) to +332/+336, the surface value to +348, the state +258 moving to +260 (table 0x06009EF0), the lap boost +320, then by state (table 0x06009FBC) 0 driving (0x0600a3f0, 0x0600a374, 0x0600ab60, 0x0600b028), 1 airborne (0x0600a7f4), 2 steering to +268 / +276 (0x0600a5f4), 3 on the course line; the course position (0x06008360), the lap +202, +236 = speed +296.
void f_06009e8c(uint out, uint object) {
    (void)out;
    const uint block = object;
    {
        const uint set = G<uint>(block + 400) + (0x7684 > G<int>(block + 296) ? 0u : 8u);
        G<uint>(block + 332) = G<uint>(set).get();
        G<uint>(block + 336) = G<uint>(set + 4).get();
    }
    {
        const uint path = G<uint>(block + 0x160);
        const uint surface = uint(std::int32_t(G<std::int8_t>(path + uint(std::int32_t(G<short>(block + 266))) * 16 + 12))) & 7;
        G<uint>(block + 348) = G<uint>(0x0600a354 + surface * 4).get();
    }
    // The state change steps down one state a call: at tick 60 (D0007) on the even sub-step only, so that a state passed
    // through lasts a tick, as at 30.
    if (rate::full()) G<short>(block + 0x108) = 0;
    int state = G<short>(block + 260);
    if (rate::full() && state != G<short>(block + 258) && G<int>(block + 60) + G<int>(block + 64) > 0) {
        const int was = G<short>(block + 258);
        if (was > state) state = was - 1;
        G<short>(block + 0x108) = 1;
        const uint at = 0x06009ef0 + uint(std::int32_t(G<short>(0x06009ef0 + uint(state) * 2)));
        switch (at) {
        case 0x06009ef8:  // to 0: stopped turning
            G<short>(block + 256) = 0;
            G<int>(block + 112) = 0;
            G<int>(block + 116) = 0;
            G<int>(block + 120) = 0;
            G<int>(block + 312) = 0;
            G<int>(block + 316) = 0;
            break;
        case 0x06009f74:  // to 1
            state = 1;
            break;
        case 0x06009f14:  // to 2: landing from 3, settle on the ground
            if (G<short>(block + 258) == 3) {
                SatStack stack;
                const uint f = stack.alloc<int>(5).addr;
                f_060083b4(block, block + 24, f);
                f_0600adcc(P<int>(f), P<int>(block + 36), P<int>(block + 12));
                const int k = 0x00666660;
                G<int>(block + 24) = G<int>(block + 24) + sh2::mul_high(k, G<int>(f));
                G<int>(block + 28) = G<int>(block + 28) + sh2::mul_high(k, G<int>(f + 4)) + (G<int>(block + 12) >> 4);
                G<int>(block + 32) = G<int>(block + 32) + sh2::mul_high(k, G<int>(f + 8));
            }
            break;
        case 0x06009f78:  // to 3
            G<int>(block + 60) = 0x19999;
            G<int>(block + 64) = 0x19999;
            G<int>(block + 68) = 0x19999;
            G<int>(block + 72) = 0x19999;
            break;
        default: unported(at);
        }
        G<short>(block + 258) = short(state);
    }
    {
        int boost = 0;
        if (G<short>(0x060b000a) != 0) {
            int lap = G<short>(block + 202);
            if (lap < 0) lap = 0;
            if (!(7 >= lap)) lap = 7;
            boost = G<int>(block + 0x170 + uint(lap) * 4);
        }
        G<int>(block + 320) = boost;
    }
    const uint at = 0x06009fba + uint(std::int32_t(G<short>(0x06009fbc + uint(std::int32_t(G<short>(block + 258))) * 2)));
    switch (at) {
    case 0x06009fc4: {  // 0: driving
        {
            SatStack stack;
            const Ptr<int> m = stack.alloc<int>(12);
            f_0600a3f0(block, m.addr);
            f_0600a374(block);
            f_0600ab60(block, m);
        }
        f_0600b028(block, G<uint>(block + 0x160));
        break;
    }
    case 0x06009fea: {  // 1: airborne
        {
            SatStack stack;
            const Ptr<int> m = stack.alloc<int>(12);
            f_0600a3f0(block, m.addr);
            f_0600a374(block);
            f_0600ab60(block, m);
        }
        f_0600a7f4(block);
        break;
    }
    case 0x0600a00e: {  // 2: steer towards the point +268 / +276
        {
            SatStack stack;
            const uint f = stack.alloc<int>(0x3c / 4).addr;
            // 0x0600a3f0 builds its matrix at f; f+4 (its row 0, column 1) is read below as the Y of the first vector.
            f_0600a3f0(block, f);
            const Ptr<int> m = P<int>(f + 12);
            f_06017d24(m);
            f_06017fbc(m, wrap_neg(G<int>(block + 16)));
            const Sh2XZ local = f_0600c08c(G<int>(block + 36), 0, G<int>(block + 44), m);
            G<int>(block + 52) = local.z;
            // (At tick 60, D0007: half a tick's travel; the pushes whole into the velocity and half into the
            // position; the speed's easing factor rooted and the turn's blend share a half step's.)
            G<int>(block + 56) = G<int>(block + 56) + rate::half(local.z);
            G<int>(block + 328) = G<int>(block + 320).get();
            const int hx = G<int>(block + 100) >> 1, hz = G<int>(block + 108) >> 1;
            G<int>(block + 24) = G<int>(block + 24) + rate::half(hx);
            G<int>(block + 32) = G<int>(block + 32) + rate::half(hz);
            const int vx = G<int>(block + 36) + hx, vz = G<int>(block + 44) + hz;
            G<int>(block + 36) = vx;
            G<int>(block + 44) = vz;
            G<int>(block + 100) = 0;
            G<int>(block + 104) = 0;
            G<int>(block + 108) = 0;
            G<int>(block + 300) = vx;
            G<int>(block + 308) = vz;
            G<int>(f) = G<int>(block + 268) - G<int>(block + 24);
            G<int>(f + 8) = G<int>(block + 276) - G<int>(block + 32);
            Sh2Vec u = unit9(f);
            G<int>(block + 0x11c) = u.x;
            G<int>(block + 0x120) = u.y;
            G<int>(block + 0x124) = u.z;
            G<int>(f) = G<int>(block + 36).get();
            G<int>(f + 4) = 0;
            G<int>(f + 8) = G<int>(block + 44).get();
            const int length = f_0600bcbc(P<int>(f));
            const int top = sh2::fixmul(G<int>(block + 328), 0x25e);
            const int keep = top > G<int>(block + 296) ? G<int>(block + 332) : G<int>(block + 336);
            G<int>(block + 0x128) = top - rate::scale(keep, top - length);
            u = unit9(f);
            int blend = 0x10000 - sh2::mid(std::int64_t(G<int>(block + 284)) * u.x + std::int64_t(G<int>(block + 0x124)) * u.z);
            if (!(0x10000 > blend)) blend = 0x10000;
            G<int>(f) = u.x + rate::ease(blend, G<int>(block + 284) - u.x);
            G<int>(f + 8) = u.z + rate::ease(blend, G<int>(block + 292) - u.z);
            u = unit9(f);
            const int speed = G<int>(block + 296);
            G<int>(block + 36) = sh2::fixmul(u.x, speed);
            G<int>(block + 44) = sh2::fixmul(u.z, speed);
        }
        f_0600a5f4(block);
        break;
    }
    case 0x0600a194: {  // 3: follow the course line (+0x160) at the speed +328
        G<int>(block + 328) = G<int>(block + 320).get();
        const int px = G<int>(block + 24) + G<int>(block + 100), pz = G<int>(block + 32) + G<int>(block + 108);
        G<int>(block + 24) = px;
        G<int>(block + 32) = pz;
        G<int>(block + 100) = 0;
        G<int>(block + 104) = 0;
        G<int>(block + 108) = 0;
        G<int>(block + 0x12c) = G<int>(block + 36).get();
        G<int>(block + 0x130) = G<int>(block + 40).get();
        G<int>(block + 0x134) = G<int>(block + 44).get();
        const uint path = G<uint>(block + 0x160);
        uint seg = path + uint(std::int32_t(G<short>(block + 266))) * 16;
        const int sx = G<int>(seg), sz = G<int>(seg + 8);
        const int dx = G<int>(seg + 16) - sx, dz = G<int>(seg + 24) - sz;
        const int rx = px - sx, rz = pz - sz;
        int t = sh2::div64(std::int64_t(dx) * rx + std::int64_t(dz) * rz,
                           sh2::mid(std::int64_t(dx) * dx + std::int64_t(dz) * dz));
        if (t < 0) t = 0;
        if (t > 0x10000) {
            const uint whole = uint(t) >> 16;
            int index = G<short>(block + 266) + int(whole);
            if (index >= 300) index -= 300;
            G<short>(block + 266) = short(index);
            t -= int(whole << 16);
        }
        int index = G<short>(block + 266) + 1;
        t += 0x8000;
        if (t > 0x10000) {
            ++index;
            t -= 0x10000;
        }
        const int rest = 0x10000 - t;
        seg = path + uint(index) * 16;
        SatStack stack;
        const uint f = stack.alloc<int>(3).addr;
        G<int>(f) = sh2::mid(std::int64_t(G<int>(seg)) * rest + std::int64_t(G<int>(seg + 16)) * t) - G<int>(block + 24);
        G<int>(f + 4) = sh2::mid(std::int64_t(G<int>(seg + 4)) * rest + std::int64_t(G<int>(seg + 20)) * t) - G<int>(block + 28);
        G<int>(f + 8) = sh2::mid(std::int64_t(G<int>(seg + 8)) * rest + std::int64_t(G<int>(seg + 24)) * t) - G<int>(block + 32);
        const Sh2Vec u = unit9(f);
        G<int>(block + 0x11c) = u.x;
        G<int>(block + 0x120) = u.y;
        G<int>(block + 0x124) = u.z;
        const int speed = sh2::fixmul(G<int>(block + 328), 0x25e);
        G<int>(block + 296) = speed;
        const int vz = sh2::fixmul(u.z, speed), vy = sh2::fixmul(u.y, speed), vx = sh2::fixmul(u.x, speed);
        G<int>(block + 44) = vz;
        G<int>(block + 40) = vy;
        G<int>(block + 36) = vx;
        // (half a tick's move at tick 60, D0007; the pushes above are per step already, 0x0600c550)
        G<int>(block + 24) = G<int>(block + 24) + rate::half(vx);
        G<int>(block + 28) = G<int>(block + 28) + rate::half(vy);
        G<int>(block + 32) = G<int>(block + 32) + rate::half(vz);
        G<short>(block + 180) = 0x1111;
        G<int>(block + 16) = f_0601b794(G<int>(block + 0x124), wrap_neg(G<int>(block + 0x11c)));
        const int ground = G<int>(block + 28) + std::int32_t(0xffffb333);
        G<int>(block + 76) = ground;
        G<int>(block + 80) = ground;
        G<int>(block + 84) = ground;
        G<int>(block + 88) = ground;
        break;
    }
    default: unported(at);
    }
    const std::int8_t before = G<std::int8_t>(block + 240);
    f_06008360(block, block + 24);
    const std::int8_t after = G<std::int8_t>(block + 240);
    if (!(after >= before) && before > 125) G<short>(block + 202) = short(G<short>(block + 202) + 1);
    G<int>(block + 236) = G<int>(block + 296).get();
}

}  // namespace stratos::game
