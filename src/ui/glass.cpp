#include "ui/glass.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace mll {
namespace {

/// How far the edge reaches into the picture, in points.
constexpr float kEdgeDepth = 3.2F;

struct Vector {
    float x = 0;
    float y = 0;
};

/// Points to the light, which comes from above and a little from the left.
constexpr Vector kLight = {-0.42F, -0.907F};

/// Goes smoothly from 0 at `start` to 1 at `end`.
float smooth(float start, float end, float value) {
    const float share = std::clamp((value - start) / (end - start), 0.0F, 1.0F);
    return share * share * (3 - 2 * share);
}

struct Outline {
    float width;
    float height;
    float radius;
};

struct Nearest {
    float distance = 0;  ///< From the outline to a point inside it.
    Vector outwards;     ///< The direction the outline faces there.
};

Nearest nearest_edge(Vector point, const Outline& outline) {
    const Vector side = {point.x < outline.width / 2 ? -1.0F : 1.0F,
                         point.y < outline.height / 2 ? -1.0F : 1.0F};
    // How far the point is past the centre of the closest corner's circle.
    const float past_x =
        std::abs(point.x - outline.width / 2) - (outline.width / 2 - outline.radius);
    const float past_y =
        std::abs(point.y - outline.height / 2) - (outline.height / 2 - outline.radius);
    if (past_x > 0 && past_y > 0) {
        const float length = std::hypot(past_x, past_y);
        return {outline.radius - length, {side.x * past_x / length, side.y * past_y / length}};
    }
    if (past_x > past_y) {
        return {outline.radius - past_x, {side.x, 0}};
    }
    return {outline.radius - past_y, {0, side.y}};
}

/// Lays some white over a pixel, and then some black. Its colours are already
/// multiplied by its opacity, so all four parts change alike.
Uint32 tint(Uint32 pixel, float white, float black) {
    constexpr float kOne = 256;
    const auto lighten = static_cast<Uint32>(std::lround(std::clamp(white, 0.0F, 1.0F) * kOne));
    const auto darken = static_cast<Uint32>(std::lround(std::clamp(black, 0.0F, 1.0F) * kOne));
    const auto towards = [](Uint32 value, Uint32 end, Uint32 amount) {
        return (value * (256U - amount) + end * amount + 128U) >> 8U;
    };
    const auto part = [&](unsigned shift, Uint32 end) {
        const Uint32 value = pixel >> shift & 255U;
        return towards(towards(value, 255U, lighten), end, darken) << shift;
    };
    return part(24, 255U) | part(16, 0) | part(8, 0) | part(0, 0);
}

/// Near the edge: bright where it faces the light, and a little on the far side.
Uint32 tint_edge(Uint32 pixel, const Nearest& edge, const Glass& glass, float sheen,
                 float density) {
    const float facing = edge.outwards.x * kLight.x + edge.outwards.y * kLight.y;
    const float lit = 0.22F + 0.78F * std::pow(std::max(facing, 0.0F), 1.3F) +
                      0.4F * std::pow(std::max(-facing, 0.0F), 2.0F);
    const float depth = edge.distance / density;
    const float line = 1 - smooth(0.6F, 1.5F, depth);
    const float shadow = smooth(1.2F, 1.8F, depth) - smooth(1.8F, kEdgeDepth, depth);
    return tint(pixel, sheen + line * lit * glass.edge, shadow * glass.edge_shadow);
}

}  // namespace

bool cover_with_glass(SDL_Surface& picture, const Glass& glass, int corner_radius, int sheen_height,
                      float density) {
    if (picture.format != SDL_PIXELFORMAT_ARGB8888) {
        return SDL_SetError("Glass needs an ARGB8888 picture");
    }
    const int width = picture.w;
    const int height = picture.h;
    const Outline outline = {static_cast<float>(width), static_cast<float>(height),
                             static_cast<float>(corner_radius)};
    const int depth = static_cast<int>(std::ceil(kEdgeDepth * density));
    auto* pixels = static_cast<std::byte*>(picture.pixels);

    for (int y = 0; y < height; ++y) {
        const std::span<Uint32> row(
            reinterpret_cast<Uint32*>(pixels + static_cast<std::ptrdiff_t>(y) * picture.pitch),
            static_cast<std::size_t>(width));
        const float middle_y = static_cast<float>(y) + 0.5F;
        const float fade = std::max(0.0F, 1 - middle_y / static_cast<float>(sheen_height));
        const float sheen = glass.sheen * std::pow(fade, 1.4F);

        // Only what is near the outline needs the slower sums.
        const int from_side = std::min(y, height - 1 - y);
        const int slow = from_side < depth           ? width
                         : from_side < corner_radius ? corner_radius
                                                     : depth;
        const int left = std::min(slow, width);
        const int right = std::max(left, width - slow);
        const auto tint_part = [&](int start, int end) {
            for (int x = start; x < end; ++x) {
                const Vector middle = {static_cast<float>(x) + 0.5F, middle_y};
                Uint32& pixel = row[static_cast<std::size_t>(x)];
                pixel = tint_edge(pixel, nearest_edge(middle, outline), glass, sheen, density);
            }
        };
        tint_part(0, left);
        tint_part(right, width);
        if (sheen > 0) {
            for (Uint32& pixel : row.subspan(static_cast<std::size_t>(left),
                                             static_cast<std::size_t>(right - left))) {
                pixel = tint(pixel, sheen, 0);
            }
        }
    }
    return true;
}

}  // namespace mll
