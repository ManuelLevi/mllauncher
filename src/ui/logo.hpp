#pragma once

#include <SDL3/SDL.h>

namespace mll {

/// Draws the small logo, which has no letters. `area` is in pixels and as
/// wide as it is high. Leave a seventh of that empty around it, and never turn
/// or stretch it. Returns false on failure; SDL_GetError() has the reason.
bool draw_logo(SDL_Surface& target, const SDL_Rect& area, SDL_Color color);

}  // namespace mll
