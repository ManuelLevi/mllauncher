#include "ui/theme.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace mll {
namespace {

struct Colors {
    SDL_Color background;
    SDL_Color accent;
    SDL_Color dots;
};

struct Stage {
    int minute;  ///< Since midnight.
    Colors dark;
    Colors light;
    float speed;
};

constexpr Colors kDarkRed = {{48, 16, 17, 255}, {240, 92, 74, 255}, {232, 66, 50, 125}};
constexpr Colors kDarkPeach = {{60, 38, 36, 255}, {240, 170, 150, 255}, {240, 170, 150, 170}};
constexpr Colors kDarkSky = {{16, 48, 68, 255}, {105, 208, 255, 255}, {105, 208, 255, 220}};
constexpr Colors kDarkBlue = {{17, 38, 74, 255}, {80, 165, 255, 255}, {80, 165, 255, 230}};
constexpr Colors kDarkPink = {{54, 32, 46, 255}, {208, 142, 164, 255}, {208, 142, 164, 180}};
constexpr Colors kDarkCopper = {{56, 35, 22, 255}, {218, 134, 80, 255}, {218, 134, 80, 140}};
constexpr Colors kDarkEmber = {{54, 27, 20, 255}, {230, 112, 74, 255}, {226, 100, 64, 132}};

constexpr Colors kLightRed = {{230, 194, 188, 255}, {160, 26, 20, 255}, {184, 32, 26, 125}};
constexpr Colors kLightPeach = {{247, 224, 215, 255}, {160, 72, 58, 255}, {186, 92, 78, 160}};
constexpr Colors kLightSky = {{212, 236, 249, 255}, {0, 104, 164, 255}, {0, 128, 196, 200}};
constexpr Colors kLightBlue = {{208, 224, 251, 255}, {0, 92, 206, 255}, {0, 100, 224, 204}};
constexpr Colors kLightPink = {{241, 219, 228, 255}, {150, 66, 94, 255}, {158, 78, 104, 170}};
constexpr Colors kLightCopper = {{242, 220, 200, 255}, {146, 74, 28, 255}, {160, 84, 36, 140}};
constexpr Colors kLightEmber = {{236, 206, 190, 255}, {160, 52, 26, 255}, {172, 58, 30, 132}};

constexpr int at(int hour) { return hour * 60; }

/// The colours change evenly from each stage to the next one. Pink and peach
/// are there because blue turns grey on the way to copper or red.
std::array<Stage, 10> stages(int sunrise) {
    const int morning = std::clamp(sunrise, at(3), at(11));  // Before the other stages.
    return {{
        {morning, kDarkRed, kLightRed, 0.25F},
        {morning + 15, kDarkPeach, kLightPeach, 0.55F},
        {morning + 30, kDarkSky, kLightSky, 0.9F},
        {at(12), kDarkSky, kLightSky, 0.9F},
        {at(12) + 30, kDarkBlue, kLightBlue, 1},
        {at(17), kDarkBlue, kLightBlue, 1},
        {at(18), kDarkPink, kLightPink, 0.75F},
        {at(19), kDarkCopper, kLightCopper, 0.5F},
        {at(20), kDarkEmber, kLightEmber, 0.37F},
        {at(21), kDarkRed, kLightRed, 0.25F},
    }};
}

SDL_Color mix(SDL_Color from, SDL_Color to, float share) {
    const auto part = [&](Uint8 start, Uint8 end) {
        return static_cast<Uint8>(
            std::lround(std::lerp(static_cast<float>(start), static_cast<float>(end), share)));
    };
    return {part(from.r, to.r), part(from.g, to.g), part(from.b, to.b), part(from.a, to.a)};
}

/// What is not coloured itself is the background with some white or black in it.
Theme make_theme(const Colors& colors, float speed, bool light) {
    const SDL_Color ink = light ? SDL_Color{0, 0, 0, 255} : SDL_Color{255, 255, 255, 255};
    const auto with_ink = [&](float share) { return mix(colors.background, ink, share); };
    return {
        .background = colors.background,
        .text = light ? SDL_Color{28, 28, 30, 255} : SDL_Color{240, 240, 242, 255},
        .dim_text = with_ink(light ? 0.68F : 0.69F),
        .accent = colors.accent,
        .marked = mix(colors.background, colors.accent, light ? 0.28F : 0.4F),
        .divider = with_ink(light ? 0.11F : 0.13F),
        .selection = with_ink(light ? 0.08F : 0.14F),
        .dots = colors.dots,
        .dots_speed = speed,
        .glass = light ? Glass{.sheen = 0.5F, .edge = 1, .edge_shadow = 0.05F}
                       : Glass{.sheen = 0.11F, .edge = 0.42F, .edge_shadow = 0},
    };
}

}  // namespace

Theme theme_at(int minute, int sunrise, bool light) {
    const std::array all = stages(sunrise);
    // Before the first stage of the day, it is still the night of the day before.
    std::size_t next = 0;
    while (next < all.size() && all.at(next).minute <= minute) {
        ++next;
    }
    const Stage& from = all.at((next + all.size() - 1) % all.size());
    const Stage& to = all.at(next % all.size());
    const float share = from.minute < to.minute ? static_cast<float>(minute - from.minute) /
                                                      static_cast<float>(to.minute - from.minute)
                                                : 0;
    const Colors& start = light ? from.light : from.dark;
    const Colors& end = light ? to.light : to.dark;
    return make_theme({mix(start.background, end.background, share),
                       mix(start.accent, end.accent, share), mix(start.dots, end.dots, share)},
                      std::lerp(from.speed, to.speed, share), light);
}

}  // namespace mll
