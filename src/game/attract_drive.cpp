// The attract demo's closed-loop drive at tick 60 (attract_drive.h; D0007 decision 5).
#include "game/attract_drive.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <string>
#include <vector>

#include "game/fixed.h"
#include "game/functions.h"
#include "game/rate.h"

namespace stratos::game::attract {

namespace {
constexpr std::uint32_t kCar0 = 0x060b0000, kCar1 = 0x060b0600;
constexpr std::uint32_t kDirector = 0x060b2800;  // +24 the frames in the current shot
constexpr std::uint32_t kRecords0 = 0x00248000, kRecords1 = 0x002cf800;  // 80 bytes a 30 Hz frame
constexpr std::uint32_t kRecordSize = 80;
constexpr double kUnit = 65536.0;
constexpr double kPi = std::numbers::pi;

double wrap(double a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

std::uint32_t records(uint object) { return object == kCar0 ? kRecords0 : kRecords1; }

// The record frame the director set for this 30 Hz frame (0x0600df6c writes the pointer +0x508 on the even step).
std::int32_t frame_of(uint object) {
    return std::int32_t((G<uint>(object + 0x508) - records(object)) / kRecordSize);
}

struct Rec {
    double x = 0, y = 0, z = 0, yaw = 0, wheel = 0, speed = 0, vx = 0, vz = 0;
};

Rec read(uint object, std::int32_t n) {
    const std::uint32_t a = records(object) + std::uint32_t(std::max(n, 0)) * kRecordSize;
    Rec r;
    r.yaw = G<int>(a + 4) / kUnit;
    r.x = G<int>(a + 12) / kUnit;
    r.y = G<int>(a + 16) / kUnit;
    r.z = G<int>(a + 20) / kUnit;
    r.wheel = G<int>(a + 24) / kUnit;
    r.speed = G<int>(a + 72) / kUnit;
    r.vx = double(std::int32_t(G<short>(a + 76)) << 4) / kUnit;
    r.vz = double(std::int32_t(G<short>(a + 78)) << 4) / kUnit;
    return r;
}

// The record at the fractional frame t (linear between frames; the yaw the short way round).
Rec at(uint object, double t) {
    const std::int32_t n = std::int32_t(std::floor(t));
    const double f = t - n;
    const Rec a = read(object, n), b = read(object, n + 1);
    if (f == 0) return a;
    Rec r;
    r.x = a.x + (b.x - a.x) * f;
    r.y = a.y + (b.y - a.y) * f;
    r.z = a.z + (b.z - a.z) * f;
    r.yaw = wrap(a.yaw + wrap(b.yaw - a.yaw) * f);
    r.wheel = a.wheel + (b.wheel - a.wheel) * f;
    r.speed = a.speed + (b.speed - a.speed) * f;
    r.vx = a.vx + (b.vx - a.vx) * f;
    r.vz = a.vz + (b.vz - a.vz) * f;
    return r;
}

std::int32_t wrap_angle(std::int32_t d) {  // a difference of 16.16 radians into -pi..pi
    constexpr std::int32_t kPiFixed = 0x3243f, kTwoPi = 0x6487f;
    if (d > kPiFixed) d -= kTwoPi;
    if (d < -kPiFixed) d += kTwoPi;
    return d;
}

// The car takes the record's state of frame n, as 0x0600d684 copies it, plus what the record lacks: the vertical
// speed and the angular rates from the next frame, the steering filter and the speed words.
void snap(uint object, std::int32_t n) {
    const std::uint32_t a = records(object) + std::uint32_t(std::max(n, 0)) * kRecordSize, b = a + kRecordSize;
    for (std::uint32_t i = 0; i < 6; ++i) G<int>(object + 12 + 4 * i) = G<int>(a + 4 * i).get();
    G<int>(object + 48) = G<int>(a + 24).get();
    G<int>(object + 56) = G<int>(a + 28).get();
    for (std::uint32_t i = 0; i < 9; ++i) G<int>(object + 60 + 4 * i) = G<int>(a + 32 + 4 * i).get();
    G<undefined2>(object + 180) = undefined2(G<std::uint32_t>(a + 68).get());
    G<int>(object + 236) = G<int>(a + 72).get();
    G<int>(object + 148) = G<int>(a + 72).get();
    G<int>(object + 36) = std::int32_t(G<short>(a + 76)) << 4;
    G<int>(object + 44) = std::int32_t(G<short>(a + 78)) << 4;
    G<int>(object + 40) = G<int>(b + 16) - G<int>(a + 16);
    for (std::uint32_t i = 0; i < 3; ++i)
        G<int>(object + 112 + 4 * i) = wrap_angle(G<int>(b + 4 * i) - G<int>(a + 4 * i)) * 16;
    G<int>(object + 172) = -G<int>(object + 16);
    const std::int32_t wheel = G<int>(a + 24);
    G<int>(object + 808) = -wheel;
    G<int>(object + 168) = std::clamp(std::int32_t(std::int64_t(-wheel) * 0x10000 / 0xd70a), -0x10000, 0x10000);
    for (std::uint32_t i = 0; i < 3; ++i) G<int>(object + 100 + 4 * i) = 0;
    // The gearbox and the engine as a car at that speed would have them (the record has neither): the highest gear
    // whose engine speed (the ratio times the speed's resistance, 0x06008810) is above the automatic box's
    // change-down speed at full throttle, the engine at that speed, its change +836 at rest, and the box's count
    // ready (0x06008ce8).
    const std::int32_t speed = G<int>(a + 72);
    int gear = 1;
    std::int32_t rpm = 0;
    for (int g = 4; g >= 1; --g) {
        const std::int32_t ratio =
            sh2::fixmul(G<int>(object + 888), G<int>(G<uint>(object + 904) + std::uint32_t(g + 1) * 4));
        const std::int32_t r = sh2::fixmul(ratio, sh2::fixmul(speed, G<int>(0x060aa174)));
        gear = g;
        rpm = r;
        if (r >= 0x0ce40000 + 0x0abe0000) break;
    }
    G<short>(object + 176) = short(gear);
    rpm = std::clamp(rpm, 0, 0x22600000 - 1);
    G<int>(object + 140) = rpm;
    G<int>(object + 840) = rpm;
    G<int>(object + 836) = 0;
    G<int>(object + 832) = 15;
    G<int>(object + 860) = 0;
}

// Development log (STRATOS_ATTRACT_LOG=path): a line a car a step.
std::FILE* log_file() {
    static std::FILE* f = [] {
        const char* path = std::getenv("STRATOS_ATTRACT_LOG");
        if (path == nullptr || *path == 0) return static_cast<std::FILE*>(nullptr);
        std::FILE* out = std::fopen(path, "w");
        if (out != nullptr)
            std::fprintf(out, "field\tcourse\tcar\tframe\tsub\tshot\tsnap\tdist\talong\tlateral\tdy\tdyaw\tv\tvrec\tsteer\tpedal\twall\tground\tshown\n");
        return out;
    }();
    return f;
}

// The controller's gains (in course units, radians and 30 Hz ticks). The wheel angle asked for is the record's plus
// heading x the yaw error, rate x the yaw rate error, less lateral x the lateral error and lateral_rate x its speed
// (that sum within lateral_cap radians).
// The defaults are the best of a search over the whole attract loop (D0007, "Built: the attract demo"), searched
// again after the player's contacts went to a whole-tick horizon (D0007, worker BC: along, lateral, heading, slide).
struct Gains {
    double lead = 0.5;          // the record's wheel angle and yaw this far ahead (ticks): the steering filter's lag
    double heading = 1.5;       // wheel angle per radian of yaw error
    double rate = 4.0;          // wheel angle per radian a tick of yaw rate error
    double lateral = 0.3;       // wheel angle per unit of lateral error
    double lateral_rate = 3.0;  // wheel angle per unit a tick of lateral speed error
    double lateral_cap = 0.7;   // the lateral terms' limit (radians)
    double along = 0.04;        // target speed less this times the along-track lead (units a tick per unit)
    double speed_lead = 2.0;    // the target speed is the record's this far ahead (ticks): braking starts in time
    double brake = 0.16;        // speed above the target that brakes (0.12 until worker BD's braking and position fixes)
    double cut = 4.0;           // at a shot's first frame, an error above this (units) is a cut: take the record
    double slide = 1;           // 1: the throttle alone at full lock when the yaw lags the record's (0: off)
    double slide_yaw = 0.2;     // the yaw lag (radians) that counts as behind the turn
};

// The gains; a development run may set them (STRATOS_ATTRACT_GAINS=key=value,...).
const Gains& gains() {
    static const Gains g = [] {
        Gains out;
        const char* text = std::getenv("STRATOS_ATTRACT_GAINS");
        for (const char* p = text; p != nullptr && *p;) {
            const char* eq = std::strchr(p, '=');
            if (eq == nullptr) break;
            const std::string key(p, eq);
            char* end = nullptr;
            const double v = std::strtod(eq + 1, &end);
            if (key == "lead") out.lead = v;
            else if (key == "heading") out.heading = v;
            else if (key == "rate") out.rate = v;
            else if (key == "lateral") out.lateral = v;
            else if (key == "lateral_rate") out.lateral_rate = v;
            else if (key == "lateral_cap") out.lateral_cap = v;
            else if (key == "along") out.along = v;
            else if (key == "speed_lead") out.speed_lead = v;
            else if (key == "brake") out.brake = v;
            else if (key == "cut") out.cut = v;
            else if (key == "slide") out.slide = v;
            else if (key == "slide_yaw") out.slide_yaw = v;
            p = *end == ',' ? end + 1 : end;
        }
        return out;
    }();
    return g;
}

}  // namespace

namespace {
constexpr std::uint32_t kCollisionFrom = 0x00240000, kCollisionSize = 0x50000;  // to 0x0028FFFF
struct Collision {
    int course = -1;
    std::vector<std::uint8_t> bytes;
};
Collision& collision() {
    static Collision c;
    return c;
}

// The course's collision in work RAM-L while alive (a physics step); the attract's data back after it.
class CollisionIn {
public:
    CollisionIn() { swap(); }
    ~CollisionIn() { swap(); }
    CollisionIn(const CollisionIn&) = delete;
    CollisionIn& operator=(const CollisionIn&) = delete;

private:
    static void swap() {
        std::uint8_t* ram = mem().host(kCollisionFrom, kCollisionSize);
        std::vector<std::uint8_t>& b = collision().bytes;
        std::swap_ranges(b.begin(), b.end(), ram);
    }
};
}  // namespace

bool sixty() { return rate::halves(); }

bool driven() {
    return rate::halves() && collision().course == G<short>(0x060aa87e) && !collision().bytes.empty();
}

void load_collision() {
    const int course = G<short>(0x060aa87e);
    f_0600f354(G<Ptr<char>>(0x06004780 + std::uint32_t(course) * 4));  // BG<course>.DAT, as the race's 0x06004770
    const std::uint8_t* ram = mem().host(kCollisionFrom, kCollisionSize);
    collision().bytes.assign(ram, ram + kCollisionSize);
    collision().course = course;
}

void start_car(uint object) {
    // Car 1's car data and wheel blocks as car 0's (0x06009938 sets up one car in the attract): the analog steering
    // gain +720 and the steering rates, and the wheel sets 0x060A94D0 that 0x06009124 uses for any car but car 0.
    if (object == kCar1) {
        for (std::uint32_t i = 0; i < 5; ++i) G<int>(kCar1 + 0x2c0 + 4 * i) = G<int>(kCar0 + 0x2c0 + 4 * i).get();
        for (std::uint32_t i = 0; i < 0x34; ++i) G<int>(0x060a94d0 + 4 * i) = G<int>(0x060a9400 + 4 * i).get();
    }
    // As the ghost car's start (0x06006078): the handling constants and the race's, the gearbox; then under way.
    f_0600609c(object, 0x002996d0);
    f_060090fc(object);
    G<byte>(object + 182) = byte(object == kCar0 ? 1 : 2);
    G<short>(object + 10) = 1;
    snap(object, frame_of(object) - 1);  // 0x0600d684 has moved the pointer past the record it took
    {
        const CollisionIn in;
        f_06007eac(object);
    }
    f_06007cf8(object);
}

void step_car(uint object) {
    const std::int32_t n = frame_of(object);
    const int sub = rate::sub();
    const bool even = sub == 0;
    const double t_end = n + 0.5 * sub;  // the record time the car should reach at the end of this step
    const Rec r = at(object, t_end);
    const double x = G<int>(object + 24) / kUnit, y = G<int>(object + 28) / kUnit, z = G<int>(object + 32) / kUnit;
    const double yaw = G<int>(object + 16) / kUnit;
    const double vx = G<int>(object + 36) / kUnit, vz = G<int>(object + 44) / kUnit;
    const double ex = x - r.x, ez = z - r.z;
    const double dist = std::hypot(ex, ez);
    const std::int32_t in_shot = G<int>(kDirector + 24);
    bool snapped = false;
    if (even && in_shot <= 1 && dist > gains().cut) {
        // A cut: the shot plays another part of the recording. The car takes the record's state, as at 30, and this
        // step is the record's.
        snap(object, n);
        {
            const CollisionIn in;
            f_06007eac(object);
        }
        f_06007cf8(object);
        snapped = true;
    }
    double along = 0, lateral = 0, dyaw = 0;
    std::uint16_t word = 0;
    if (!snapped) {
        // The record's direction of travel (its heading when standing).
        double tx = r.vx, tz = r.vz;
        const double tl = std::hypot(tx, tz);
        if (tl > 0.05) tx /= tl, tz /= tl;
        else tx = -std::sin(r.yaw), tz = std::cos(r.yaw);
        const double ux = -tz, uz = tx;  // towards a larger yaw
        along = ex * tx + ez * tz;
        lateral = ex * ux + ez * uz;
        const Gains& k = gains();
        const Rec ahead = at(object, t_end + k.lead);
        dyaw = wrap(ahead.yaw - yaw);
        const double speed = vx * tx + vz * tz;
        // The yaw rates (radians a tick): the record's over the step's tick, the car's from +116 (angles += rate >> 4).
        const double rate_rec = wrap(at(object, t_end + 0.5).yaw - at(object, t_end - 0.5).yaw);
        const double rate_car = G<int>(object + 116) / 16.0 / kUnit;
        // The lateral speed against the record's (units a tick).
        const double lateral_speed = (vx - r.vx) * ux + (vz - r.vz) * uz;
        const double correction =
            std::clamp(k.lateral * lateral + k.lateral_rate * lateral_speed, -k.lateral_cap, k.lateral_cap);
        double wheel = ahead.wheel + k.heading * dyaw + k.rate * (rate_rec - rate_car) - correction;
        // The wheel angle +48 is -0.84 x the steering +168 (0x06008774); the analog byte sets +168 (0x0600975c).
        const double steer = std::clamp(-wheel / (double(0xd70a) / kUnit), -1.0, 1.0);
        const double gain = G<int>(object + 720) / kUnit;
        int s = gain > 0 ? int(std::lround(steer * 128.0 / gain)) : 0;
        int analog = G<std::int8_t>(0x060aa82e) != 0 ? 126 - s : s + 127;
        analog = std::clamp(analog, 0, 255);
        const double target = at(object, t_end + k.speed_lead).speed - k.along * along;
        bool accelerate = speed < target;
        bool brake = speed > target + k.brake;
        // At full lock with the yaw more than slide_yaw behind the record's: the throttle alone. Where the record
        // turns tighter than full lock (the Mountain hairpin) this beat coasting (a spin) and braking (wider), and the
        // car leaves the bend sooner; it still runs wide there (D0007, worker BC).
        if (k.slide != 0 && std::fabs(steer) >= 1.0 && dyaw * steer < -k.slide_yaw) {
            accelerate = true;
            brake = false;
        }
        word = std::uint16_t(analog << 8 | 0x08 | (accelerate ? 0x01 : 0) | (brake ? 0x02 : 0));
        G<undefined2>(object + 276) = word;
        {
            const CollisionIn in;  // the ground grid 0x00244000 too (0x06007eac)
            f_06006c4c(object);
            f_06007eac(object);
        }
        f_06007cf8(object);
    }
    if (object == kCar1) f_0600c628();
    if (std::FILE* f = log_file()) {
        const std::uint32_t shot = G<std::uint32_t>(kDirector + 16);
        const Rec now = at(object, t_end);
        const double nx = G<int>(object + 24) / kUnit, nz = G<int>(object + 32) / kUnit;
        const double vnow = G<int>(object + 148) / kUnit;
        const int shown = (G<byte>(shot + 1) >> (object == kCar0 ? 0 : 1)) & 1;
        std::fprintf(f, "%llu\t%d\t%d\t%d\t%d\t%d\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%d\t%d\t%d\t%d\t%d\t%d\t%x\t%x\t%x\t%x\n",
                     static_cast<unsigned long long>(sat::machine().field), int(G<short>(0x060aa87e)),
                     object == kCar0 ? 0 : 1, n, sub, in_shot, snapped ? 1 : 0, std::hypot(nx - now.x, nz - now.z),
                     along, lateral, G<int>(object + 28) / kUnit - now.y, dyaw, vnow, now.speed, word >> 8, word & 7,
                     int(G<int>(object + 256)), int(G<std::int8_t>(object + 178)), shown, int(G<short>(object + 176)),
                     unsigned(G<uint>(object + 140)), unsigned(G<uint>(object + 160)), unsigned(G<uint>(object + 164)),
                     unsigned(G<uint>(object + 860)));
        if (const char* extra = std::getenv("STRATOS_ATTRACT_WORDS")) {  // offsets (hex, comma separated) to add
            std::fprintf(f, "#");
            for (const char* p = extra; *p;) {
                char* end = nullptr;
                const unsigned long off = std::strtoul(p, &end, 16);
                if (end == p) break;
                std::fprintf(f, " %lx=%x", off, unsigned(G<uint>(object + std::uint32_t(off))));
                p = *end == ',' ? end + 1 : end;
            }
            std::fprintf(f, "\n");
        }
    }
}

}  // namespace stratos::game::attract
