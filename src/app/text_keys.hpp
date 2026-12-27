#pragma once

#include <SDL3/SDL.h>

#include "core/query.hpp"

namespace mll {

/// Held down for shortcuts such as copy and paste.
#ifdef __APPLE__
inline constexpr SDL_Keymod kCommandKey = SDL_KMOD_GUI;
#else
inline constexpr SDL_Keymod kCommandKey = SDL_KMOD_CTRL;
#endif

/// Moves the caret, selects or erases, with the same keys as in other apps of
/// this system. Does nothing for other keys.
void edit_with_key(Query& query, SDL_Keycode key, SDL_Keymod held);

}  // namespace mll
