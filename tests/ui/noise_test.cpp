#include "ui/noise.hpp"

#include <algorithm>
#include <cmath>

#include "check.hpp"

int main() {
    float least = 0;
    float most = 0;
    for (int i = 0; i < 20000; ++i) {
        const float at = static_cast<float>(i) * 0.037F - 300;
        const float value = mll::noise(at, at * 0.7F, at * 0.3F);
        CHECK(std::abs(value - mll::noise(at + 0.001F, at * 0.7F, at * 0.3F)) < 0.01F);
        least = std::min(least, value);
        most = std::max(most, value);
    }
    CHECK(least > -1.1F && least < -0.4F && most < 1.1F && most > 0.4F);
    // It repeats without a jump.
    CHECK(std::abs(mll::noise(1.5F, 2.5F, 255.999F) - mll::noise(1.5F, 2.5F, 0)) < 0.01F);
    return 0;
}
