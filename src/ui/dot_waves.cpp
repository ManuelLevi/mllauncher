#include "ui/dot_waves.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "ui/menu_view.hpp"
#include "ui/noise.hpp"

namespace mll::dot_waves {
namespace {

constexpr int kStep = 1 + kEmptyBetween;

/// The opacity of a dot when no wave is on it.
constexpr float kResting = 0.09F;

float share(float value, float start, float end) {
    return std::clamp((value - start) / (end - start), 0.0F, 1.0F);
}

/// The middle of a pixel, in points.
float middle(int pixel) { return (static_cast<float>(pixel) + 0.5F) * kDotSize; }

/// Where the text of the menu usually is, in points from the left. The waves
/// come and go between these places.
constexpr float kTitles = 112;
constexpr float kAfterTitles = 352;
constexpr float kBeforeDetails = MenuView::kWidth - 216;
constexpr float kDetails = MenuView::kWidth - 136;

/// Fainter where there is text: on the left, and on the right of the results.
float calm(float x, float y) {
    const float left = 0.4F + 0.6F * share(x, kTitles, kAfterTitles);
    const float right =
        y < MenuView::kBoxHeight ? 1 : 1 - 0.65F * share(x, kBeforeDetails, kDetails);
    return left * right;
}

/// The light of a wave, from 0 to 1. Goes around once from 0 to `kTurn`.
constexpr std::size_t kTurn = 1024;
std::array<float, kTurn> wave_shape() {
    std::array<float, kTurn> shape = {};
    for (std::size_t i = 0; i < kTurn; ++i) {
        const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(i) / kTurn;
        const float height = 0.5F + 0.5F * std::sin(angle);
        shape.at(i) = height * height * height;
    }
    return shape;
}

/// How far the noise bends the waves, in turns. It changes so slowly from place
/// to place that it is only worked out at some points, with straight lines
/// between them.
class Bends {
  public:
    Bends(int dots_across, float drift)
        : drift_(drift),
          above_(static_cast<std::size_t>(dots_across / kSpacing) + 2),
          below_(above_.size()) {
        work_out(below_, 0);
    }

    /// Call for each row of dots, from the top.
    void go_to(int row) {
        if (row % kSpacing == 0) {
            std::swap(above_, below_);
            work_out(below_, row + kSpacing);
        }
        down_ = static_cast<float>(row % kSpacing) / kSpacing;
    }

    /// The bend before the point `index`, and how much it changes with each dot after that.
    struct Line {
        float start;
        float slope;
    };
    [[nodiscard]] Line line(std::size_t index) const {
        const float start = std::lerp(above_[index], below_[index], down_);
        const float end = std::lerp(above_[index + 1], below_[index + 1], down_);
        return {start, (end - start) / kSpacing};
    }

    static constexpr int kSpacing = 4;  ///< Dots between two points.

  private:
    void work_out(std::vector<float>& bends, int row) const {
        constexpr float kStrength = 9 / (2 * std::numbers::pi_v<float>);
        const float y = middle(row * kStep + kStep / 2);
        for (std::size_t i = 0; i < bends.size(); ++i) {
            const float x = middle(static_cast<int>(i) * kSpacing * kStep + kStep / 2);
            bends[i] = kStrength * noise(x * 0.0056F, y * 0.00875F, drift_);
        }
    }

    float drift_;
    float down_ = 0;
    std::vector<float> above_;
    std::vector<float> below_;
};

/// The colour from see-through to solid, as ARGB8888.
constexpr std::size_t kStrengths = 256;
std::array<Uint32, kStrengths> strengths(SDL_Color color) {
    std::array<Uint32, kStrengths> colors = {};
    for (std::size_t i = 0; i < kStrengths; ++i) {
        const float opacity = static_cast<float>(i) / (kStrengths - 1);
        const auto part = [&](Uint8 value) {
            return static_cast<Uint32>(std::lround(static_cast<float>(value) * opacity));
        };
        colors.at(i) = part(SDL_ALPHA_OPAQUE) << 24U | part(color.r) << 16U | part(color.g) << 8U |
                       part(color.b);
    }
    return colors;
}

}  // namespace

SDL_Point picture_size(SDL_Point points) {
    const auto pixels = [](int length) { return (length + kDotSize - 1) / kDotSize; };
    return {pixels(points.x), pixels(points.y)};
}

bool draw(SDL_Surface& picture, SDL_Color color, double seconds) {
    if (picture.format != SDL_PIXELFORMAT_ARGB8888) {
        return SDL_SetError("Dots need an ARGB8888 picture");
    }
    static const std::array<float, kTurn> kShape = wave_shape();
    const std::array<Uint32, kStrengths> colors = strengths(color);
    const float most = std::max(static_cast<float>(color.a) / SDL_ALPHA_OPAQUE, kResting);

    // Both start again before they are too large to be exact.
    constexpr double kNoisePeriod = 256;
    const auto drift = static_cast<float>(std::fmod(seconds * 0.08, kNoisePeriod));
    const auto travel = static_cast<float>(std::fmod(seconds * 0.175, 1.0));  // In turns.
    constexpr float kTurnsPerPoint = 0.001F;

    const int dots_across = (picture.w + kStep / 2) / kStep;
    Bends bends(dots_across, drift);
    auto* pixels = static_cast<std::byte*>(picture.pixels);
    for (int row = 0; row * kStep + kStep / 2 < picture.h; ++row) {
        const int line_number = row * kStep + kStep / 2;
        const std::span<Uint32> line(
            reinterpret_cast<Uint32*>(pixels +
                                      static_cast<std::ptrdiff_t>(line_number) * picture.pitch),
            static_cast<std::size_t>(picture.w));
        bends.go_to(row);
        for (int first = 0; first < dots_across; first += Bends::kSpacing) {
            const Bends::Line bend = bends.line(static_cast<std::size_t>(first / Bends::kSpacing));
            const int count = std::min(Bends::kSpacing, dots_across - first);
            for (int i = 0; i < count; ++i) {
                const int column = (first + i) * kStep + kStep / 2;
                const float x = middle(column);
                // Always above zero, so that the part after the point counts up.
                const float turns = 16 + bend.start + bend.slope * static_cast<float>(i) +
                                    x * kTurnsPerPoint - travel;
                const float wave = kShape[static_cast<std::size_t>(turns * kTurn) % kTurn];
                const float light =
                    kResting + (most - kResting) * wave * calm(x, middle(line_number));
                line[static_cast<std::size_t>(column)] =
                    colors[static_cast<std::size_t>(light * (kStrengths - 1) + 0.5F)];
            }
        }
    }
    return true;
}

}  // namespace mll::dot_waves
