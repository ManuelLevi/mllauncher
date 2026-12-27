#include "ui/logo.hpp"

#include <cmath>

#include "check.hpp"
#include "ui/surface.hpp"

namespace {

constexpr SDL_Color kColor = {16, 18, 20, 255};

mll::SurfacePtr draw(int size) {
    mll::SurfacePtr picture(SDL_CreateSurface(size, size, SDL_PIXELFORMAT_ARGB8888));
    CHECK(picture != nullptr);
    CHECK(mll::draw_logo(*picture, {0, 0, size, size}, kColor));
    return picture;
}

int opacity(const mll::SurfacePtr& picture, int x, int y) {
    Uint8 alpha = 0;
    CHECK(SDL_ReadSurfacePixel(picture.get(), x, y, nullptr, nullptr, nullptr, &alpha));
    return alpha;
}

}  // namespace

int main() {
    // The corners and the middle are filled, and the four gaps between them are empty.
    const mll::SurfacePtr logo = draw(70);
    CHECK(opacity(logo, 1, 1) == 255 && opacity(logo, 68, 68) == 255);
    CHECK(opacity(logo, 35, 35) == 255);
    CHECK(opacity(logo, 32, 8) == 0 && opacity(logo, 61, 32) == 0);
    CHECK(opacity(logo, 37, 61) == 0 && opacity(logo, 8, 37) == 0);
    // It is not mirrored.
    CHECK(opacity(logo, 25, 10) == 0);

    for (const int size : {14, 24, 48, 70}) {
        const mll::SurfacePtr picture = draw(size);
        double sum = 0;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                sum += opacity(picture, x, y);
                // It looks the same after a quarter turn.
                CHECK(std::abs(opacity(picture, x, y) - opacity(picture, size - 1 - y, x)) <= 1);
            }
        }
        // The drawing covers three quarters of its square: 49 - 25 + 12.755 of 49.
        CHECK(std::abs(sum / 255 / (size * size) - 0.750) < 0.01);
    }
    return 0;
}
