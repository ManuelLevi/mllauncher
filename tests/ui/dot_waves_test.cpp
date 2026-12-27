#include "ui/dot_waves.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "ui/surface.hpp"

namespace {

namespace dot_waves = mll::dot_waves;
using mll::SurfacePtr;

constexpr SDL_Color kBlue = {0, 100, 224, 204};
constexpr SDL_Point kMenu = {680, 401};

/// The opacity of every pixel, row by row.
std::vector<int> draw(SDL_Point points, double seconds) {
    const SDL_Point size = dot_waves::picture_size(points);
    const SurfacePtr picture(SDL_CreateSurface(size.x, size.y, SDL_PIXELFORMAT_ARGB8888));
    CHECK(picture != nullptr);
    CHECK(dot_waves::draw(*picture, kBlue, seconds));
    std::vector<int> opacity;
    for (int y = 0; y < size.y; ++y) {
        for (int x = 0; x < size.x; ++x) {
            Uint8 red = 0;
            Uint8 blue = 0;
            Uint8 alpha = 0;
            CHECK(SDL_ReadSurfacePixel(picture.get(), x, y, &red, nullptr, &blue, &alpha));
            CHECK(red == 0 && blue <= alpha);
            opacity.push_back(alpha);
        }
    }
    return opacity;
}

int biggest_change(const std::vector<int>& before, const std::vector<int>& after) {
    int most = 0;
    for (std::size_t i = 0; i < before.size(); ++i) {
        most = std::max(most, std::abs(before[i] - after[i]));
    }
    return most;
}

void test_grid() {
    CHECK(dot_waves::picture_size(kMenu).x == 340 && dot_waves::picture_size(kMenu).y == 201);
    const std::vector<int> picture = draw(kMenu, 4);
    int least = 255;
    int most = 0;
    for (int y = 0; y < 201; ++y) {
        for (int x = 0; x < 340; ++x) {
            const int opacity = picture[static_cast<std::size_t>(y * 340 + x)];
            const bool is_dot = x % 3 == 1 && y % 3 == 1;  // A dot, then two empty places.
            CHECK((opacity > 0) == is_dot);
            if (is_dot) {
                least = std::min(least, opacity);
                most = std::max(most, opacity);
            }
        }
    }
    CHECK(least < 40);  // Some dots rest while others shine, but never too much.
    CHECK(most > 120 && most <= kBlue.a);
}

void test_movement() {
    // Smooth from one picture to the next, also after the Mac was on for a year.
    for (const double start : {0.0, 4.0, 3199.99, 31.6e6}) {
        const std::vector<int> now = draw(kMenu, start);
        CHECK(now == draw(kMenu, start));
        CHECK(biggest_change(now, draw(kMenu, start + 0.05)) < 20);
        CHECK(biggest_change(now, draw(kMenu, start + 2)) > 60);
    }
    // The dots of the box stay the same when results appear below it.
    const std::vector<int> box = draw({680, 64}, 4);
    const std::vector<int> menu = draw(kMenu, 4);
    CHECK(std::equal(box.begin(), box.end(), menu.begin()));
}

}  // namespace

int main() {
    test_grid();
    test_movement();
    draw({1, 1}, 0);
    draw({3, 700}, 0);
    const SurfacePtr wrong(SDL_CreateSurface(10, 10, SDL_PIXELFORMAT_RGB24));
    CHECK(!dot_waves::draw(*wrong, kBlue, 0));
}
