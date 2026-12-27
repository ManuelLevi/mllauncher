#include "ui/theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "check.hpp"

namespace {

using mll::Theme;
using mll::theme_at;

constexpr int kDay = 24 * 60;

bool same(SDL_Color a, SDL_Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

int biggest_change(SDL_Color a, SDL_Color b) {
    return std::max(
        {std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b), std::abs(a.a - b.a)});
}

/// How bright a colour looks, from 0 to 1, as in the web's rules for readable text.
double brightness(SDL_Color color) {
    const auto part = [](Uint8 value) {
        const double share = value / 255.0;
        return share <= 0.04045 ? share / 12.92 : std::pow((share + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * part(color.r) + 0.7152 * part(color.g) + 0.0722 * part(color.b);
}

double contrast(SDL_Color a, SDL_Color b) {
    const double bright = std::max(brightness(a), brightness(b));
    const double dim = std::min(brightness(a), brightness(b));
    return (bright + 0.05) / (dim + 0.05);
}

void test_day(int sunrise, bool light) {
    // One blue until 12:00, another one until 17:00.
    const auto lasts = [&](int first, int last) {
        const Theme start = theme_at(first, sunrise, light);
        CHECK(start.background.b > start.background.g && start.background.g > start.background.r);
        CHECK(start.dots.b > start.dots.g && start.dots.g > start.dots.r);
        for (int minute = first; minute <= last; ++minute) {
            const Theme theme = theme_at(minute, sunrise, light);
            CHECK(same(theme.background, start.background) && same(theme.dots, start.dots));
            CHECK(theme.dots_speed == start.dots_speed);
        }
        return start;
    };
    const Theme morning = lasts(11 * 60 + 30, 12 * 60);
    const Theme afternoon = lasts(12 * 60 + 30, 17 * 60);
    CHECK(!same(morning.background, afternoon.background) && afternoon.dots_speed == 1);
}

void test_evening(int sunrise, bool light) {
    // Always slower and fainter from 17:00 to 21:00.
    for (int minute = 17 * 60; minute < 21 * 60; ++minute) {
        const Theme now = theme_at(minute, sunrise, light);
        const Theme next = theme_at(minute + 1, sunrise, light);
        CHECK(next.dots_speed < now.dots_speed && next.dots.a <= now.dots.a);
    }
    // Copper at 19:00, and no blue from then until sunrise.
    for (int minute = 19 * 60; minute < kDay + sunrise; ++minute) {
        const Theme theme = theme_at(minute % kDay, sunrise, light);
        for (const SDL_Color color : {theme.accent, theme.dots}) {
            CHECK(color.r > color.g && color.g > color.b);
        }
        CHECK(theme.background.r > theme.background.g + 15);
        CHECK(theme.background.r > theme.background.b + 25);
    }
    // The same red all night.
    const Theme night = theme_at(21 * 60, sunrise, light);
    CHECK(night.accent.r > 2 * night.accent.g && night.dots_speed == 0.25F);
    for (const int minute : {23 * 60, 0, 3 * 60, sunrise}) {
        const Theme theme = theme_at(minute, sunrise, light);
        CHECK(same(theme.background, night.background) && same(theme.dots, night.dots));
        CHECK(theme.dots_speed == night.dots_speed);
    }
    CHECK(!same(theme_at(sunrise + 5, sunrise, light).background, night.background));
}

void test_whole_day(int sunrise, bool light) {
    for (int minute = 0; minute < kDay; ++minute) {
        const Theme now = theme_at(minute, sunrise, light);
        const Theme next = theme_at((minute + 1) % kDay, sunrise, light);
        // No jumps, not even around midnight.
        CHECK(biggest_change(now.background, next.background) <= 5);
        CHECK(biggest_change(now.accent, next.accent) <= 15);
        // Easy to read, also on the selected row. Small text needs 4.5 and large text 3.
        for (const SDL_Color behind : {now.background, now.selection}) {
            CHECK(contrast(now.text, behind) > 7);
            CHECK(contrast(now.dim_text, behind) > 4.5);
        }
        CHECK(contrast(now.accent, now.background) > 4);
        CHECK(contrast(now.text, now.marked) > 4.5);
        CHECK(contrast(now.marked, now.background) > 1.3);
        CHECK(now.background.a == 255 && now.selection.a == 255 && now.divider.a == 255);
    }
}

}  // namespace

int main() {
    for (const bool light : {false, true}) {
        for (const int sunrise : {3 * 60, 6 * 60 + 11, 7 * 60 + 53, 11 * 60}) {
            test_day(sunrise, light);
            test_evening(sunrise, light);
            test_whole_day(sunrise, light);
        }
        // Far north, or on a clock that does not fit the place.
        for (const int sunrise : {0, 60, 13 * 60, 23 * 60}) {
            test_day(sunrise, light);
            test_whole_day(sunrise, light);
        }
    }
}
