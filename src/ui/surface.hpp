#pragma once

#include <SDL3/SDL.h>

#include <memory>

namespace mll {

struct SurfaceDeleter {
    void operator()(SDL_Surface* surface) const { SDL_DestroySurface(surface); }
};

/// A picture in memory, freed by itself.
using SurfacePtr = std::unique_ptr<SDL_Surface, SurfaceDeleter>;

}  // namespace mll
