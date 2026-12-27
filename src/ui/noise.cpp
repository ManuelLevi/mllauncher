#include "ui/noise.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace mll {
namespace {

constexpr std::size_t kPeriod = 256;

/// The numbers from 0 to 255 in a mixed-up order, twice. Always the same order.
constexpr auto kOrder = [] {
    std::array<std::uint8_t, 2 * kPeriod> order = {};
    for (std::size_t i = 0; i < kPeriod; ++i) {
        order.at(i) = static_cast<std::uint8_t>(i);
    }
    std::uint64_t random = 7;
    for (std::size_t i = kPeriod - 1; i > 0; --i) {
        random = random * 16807 % 2147483647;
        std::swap(order.at(i), order.at(random % (i + 1)));
    }
    for (std::size_t i = 0; i < kPeriod; ++i) {
        order.at(kPeriod + i) = order.at(i);
    }
    return order;
}();

float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }

/// How much a corner with this random number pulls at a point at this distance.
float pull(std::uint8_t random, float x, float y, float z) {
    const unsigned direction = random & 15U;
    const float u = direction < 8 ? x : y;
    const float v = direction < 4 ? y : direction == 12 || direction == 14 ? x : z;
    return ((direction & 1U) != 0 ? -u : u) + ((direction & 2U) != 0 ? -v : v);
}

struct Step {
    std::size_t corner;
    float past;  ///< From 0 to 1, on the way to the next corner.
};

Step split(float value) {
    const float whole = std::floor(value);
    return {static_cast<std::size_t>(static_cast<std::int64_t>(whole)) % kPeriod, value - whole};
}

}  // namespace

float noise(float x, float y, float z) {
    const Step across = split(x);
    const Step down = split(y);
    const Step deep = split(z);
    const auto corner = [&](std::size_t right, std::size_t below, std::size_t behind) {
        const std::size_t row = kOrder[across.corner + right] + down.corner + below;
        const std::size_t column = kOrder[row % kPeriod] + deep.corner + behind;
        return pull(kOrder[column % kPeriod], across.past - static_cast<float>(right),
                    down.past - static_cast<float>(below), deep.past - static_cast<float>(behind));
    };
    const float u = fade(across.past);
    const float v = fade(down.past);
    const auto layer = [&](std::size_t behind) {
        return std::lerp(std::lerp(corner(0, 0, behind), corner(1, 0, behind), u),
                         std::lerp(corner(0, 1, behind), corner(1, 1, behind), u), v);
    };
    return std::lerp(layer(0), layer(1), fade(deep.past));
}

}  // namespace mll
