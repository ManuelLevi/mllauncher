#pragma once

#include <SDL3/SDL.h>

namespace mll {

/// Waves of light that run through a grid of small dots, behind the text.
/// They are drawn in a small picture with one pixel for each dot, or empty place
/// for a dot. The system stretches it, which costs far less than a full picture.
namespace dot_waves {

/// The size of a dot in points, and so of a pixel of the picture.
constexpr int kDotSize = 2;
constexpr int kEmptyBetween = 2;

/// The size in pixels of the picture that covers this many points.
SDL_Point picture_size(SDL_Point points);

/// Draws the dots as they are at this time. `picture` must be see-through and
/// ARGB8888. Only the top of a wave has the full opacity of `color`.
bool draw(SDL_Surface& picture, SDL_Color color, double seconds);

}  // namespace dot_waves
}  // namespace mll
