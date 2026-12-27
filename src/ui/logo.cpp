#include "ui/logo.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "ui/surface.hpp"

namespace mll {
namespace {

struct Point {
    float x;
    float y;
};
using Corners = std::array<Point, 4>;  ///< Clockwise.

// The same drawing as resources/logo_small.svg: 7 wide and 7 high, with a hole, and
// a smaller square in that hole.
constexpr float kSize = 7;
constexpr Corners kHole = {{{3, 0}, {7, 3}, {4, 7}, {0, 4}}};
constexpr Corners kMiddle = {
    {{33.0F / 7, 9.0F / 7}, {40.0F / 7, 33.0F / 7}, {16.0F / 7, 40.0F / 7}, {9.0F / 7, 16.0F / 7}}};

/// How much of a pixel lies inside, from 0 to 1. `point` is the middle of the
/// pixel, and `scale` the number of pixels for each unit of the drawing.
float share_inside(Point point, const Corners& corners, float scale) {
    float share = 1;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const Point from = corners.at(i);
        const Point to = corners.at((i + 1) % corners.size());
        const Point side = {to.x - from.x, to.y - from.y};
        const float distance = (side.x * (point.y - from.y) - side.y * (point.x - from.x)) /
                               std::hypot(side.x, side.y);
        share = std::min(share, std::clamp(distance * scale + 0.5F, 0.0F, 1.0F));
    }
    return share;
}

}  // namespace

bool draw_logo(SDL_Surface& target, const SDL_Rect& area, SDL_Color color) {
    const SurfacePtr logo(SDL_CreateSurface(area.w, area.h, SDL_PIXELFORMAT_ARGB8888));
    if (!logo) {
        return false;
    }
    const float scale = static_cast<float>(area.w) / kSize;
    for (int y = 0; y < area.h; ++y) {
        for (int x = 0; x < area.w; ++x) {
            const Point point = {(static_cast<float>(x) + 0.5F) / scale,
                                 (static_cast<float>(y) + 0.5F) / scale};
            const float share =
                1 - share_inside(point, kHole, scale) + share_inside(point, kMiddle, scale);
            const auto opacity = static_cast<Uint8>(
                std::lround(std::min(share, 1.0F) * static_cast<float>(color.a)));
            if (!SDL_WriteSurfacePixel(logo.get(), x, y, color.r, color.g, color.b, opacity)) {
                return false;
            }
        }
    }
    return SDL_BlitSurface(logo.get(), nullptr, &target, &area);
}

}  // namespace mll
