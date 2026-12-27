#pragma once

#include <SDL3/SDL.h>

namespace mll {

/// How a pane of glass catches the light. All from 0, not at all, to 1.
struct Glass {
    float sheen;        ///< The soft light at the top.
    float edge;         ///< The bright line around it.
    float edge_shadow;  ///< The thin shadow just inside that line.
};

/// Lays a pane of glass over a finished picture, so that the light falls on the
/// text too. It also falls on what will be seen through the picture. Sizes in
/// pixels: the sheen fades out at `sheen_height`. Returns false if the picture
/// is not ARGB8888; SDL_GetError() has the reason.
bool cover_with_glass(SDL_Surface& picture, const Glass& glass, int corner_radius, int sheen_height,
                      float density);

}  // namespace mll
