// The logic rate's square-root factors (D0007, rate.h): computed at run time from the game's constants as they are
// first used, never tabled in the repository.
#include "game/rate.h"

#include <cmath>
#include <unordered_map>

namespace stratos::game::rate {

namespace {
// round(x * 2^32) for 0 <= x < 4 (IEEE square roots are exact to the last bit, so every machine gets the same value).
std::uint64_t q32(double x) { return std::uint64_t(std::llround(x * 4294967296.0)); }
}  // namespace

std::uint64_t root_q32(std::int32_t k) {
    static std::unordered_map<std::int32_t, std::uint64_t> cache;
    const auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const std::uint64_t r = k <= 0 ? 0 : q32(std::sqrt(double(k) / 65536.0));
    cache.emplace(k, r);
    return r;
}

std::uint64_t ease_q32(std::int32_t k) {
    static std::unordered_map<std::int32_t, std::uint64_t> cache;
    const auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const double keep = k >= 0x10000 ? 0.0 : 1.0 - double(k) / 65536.0;
    const std::uint64_t r = k <= 0 ? 0 : q32(1.0 - std::sqrt(keep));
    cache.emplace(k, r);
    return r;
}

}  // namespace stratos::game::rate
