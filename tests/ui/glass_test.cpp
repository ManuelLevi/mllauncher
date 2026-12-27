#include "ui/glass.hpp"

#include "check.hpp"
#include "ui/surface.hpp"

namespace {

using mll::SurfacePtr;

constexpr mll::Glass kGlass = {.sheen = 0.5F, .edge = 1, .edge_shadow = 0.1F};
constexpr int kRadius = 28;
constexpr int kSheenHeight = 100;

SurfacePtr grey(int width, int height, SDL_PixelFormat format = SDL_PIXELFORMAT_ARGB8888) {
    SurfacePtr picture(SDL_CreateSurface(width, height, format));
    CHECK(picture != nullptr);
    CHECK(SDL_FillSurfaceRect(picture.get(), nullptr,
                              SDL_MapSurfaceRGB(picture.get(), 100, 100, 100)));
    return picture;
}

/// The brightness of a pixel. Glass over grey must stay grey.
int light(SDL_Surface& picture, int x, int y) {
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;
    CHECK(SDL_ReadSurfacePixel(&picture, x, y, &r, &g, &b, nullptr));
    CHECK(r == g && g == b);
    return r;
}

void test_light() {
    const SurfacePtr picture = grey(400, 300);
    CHECK(mll::cover_with_glass(*picture, kGlass, kRadius, kSheenHeight, 2));

    // The sheen fades from the top and ends where it should.
    CHECK(light(*picture, 200, 12) > light(*picture, 200, 40));
    CHECK(light(*picture, 200, 40) > light(*picture, 200, 80));
    CHECK(light(*picture, 200, kSheenHeight) == 100);
    CHECK(light(*picture, 200, 200) == 100);

    // It is even from side to side.
    CHECK(light(*picture, 40, 40) == light(*picture, 360, 40));

    // The edge is bright all around, the most where the light comes from.
    CHECK(light(*picture, 200, 0) > light(*picture, 200, 12));
    CHECK(light(*picture, 200, 299) > 100);
    CHECK(light(*picture, 0, 200) > light(*picture, 399, 200));
    CHECK(light(*picture, 399, 200) > 100);

    // It follows the round corner: the middle of its curve is as bright as an edge.
    CHECK(light(*picture, 9, 9) > light(*picture, 20, 20));
}

void test_odd_sizes() {
    for (const SDL_Point size : {SDL_Point{1, 1}, {2, 3}, {7, 200}, {200, 7}, {57, 57}}) {
        const SurfacePtr picture = grey(size.x, size.y);
        CHECK(mll::cover_with_glass(*picture, kGlass, kRadius, kSheenHeight, 2));
        CHECK(mll::cover_with_glass(*picture, kGlass, kRadius, kSheenHeight, 1));
    }
}

void test_no_glass() {
    const SurfacePtr picture = grey(200, 200);
    CHECK(mll::cover_with_glass(*picture, {}, kRadius, kSheenHeight, 2));
    for (int i = 0; i < 200; ++i) {
        CHECK(light(*picture, i, i) == 100);
    }
}

/// Lays a half see-through grey over white, like the system does with the menu.
int over_white(SDL_Surface& picture, int x, int y) {
    Uint8 grey = 0;
    Uint8 opacity = 0;
    CHECK(SDL_ReadSurfacePixel(&picture, x, y, &grey, nullptr, nullptr, &opacity));
    return grey + 255 - opacity;
}

void test_see_through() {
    // The glass must look the same whether it is laid on before or after the background.
    const SurfacePtr before = grey(200, 200);
    CHECK(SDL_FillSurfaceRect(before.get(), nullptr, 0x80323232U));  // 100 at half opacity.
    const SurfacePtr after = grey(200, 200);
    CHECK(SDL_FillSurfaceRect(after.get(), nullptr, 0xFFB1B1B1U));  // The same over white.
    CHECK(mll::cover_with_glass(*before, kGlass, kRadius, kSheenHeight, 2));
    CHECK(mll::cover_with_glass(*after, kGlass, kRadius, kSheenHeight, 2));
    for (int i = 0; i < 200; ++i) {
        CHECK(SDL_abs(over_white(*before, 100, i) - light(*after, 100, i)) <= 2);
        CHECK(SDL_abs(over_white(*before, i, 150) - light(*after, i, 150)) <= 2);
    }
}

}  // namespace

int main() {
    test_light();
    test_odd_sizes();
    test_no_glass();
    test_see_through();
    CHECK(!mll::cover_with_glass(*grey(10, 10, SDL_PIXELFORMAT_RGB24), kGlass, kRadius,
                                 kSheenHeight, 2));
}
