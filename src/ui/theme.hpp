#pragma once

#include <SDL3/SDL.h>

#include "ui/glass.hpp"

namespace mll {

struct Theme {
    SDL_Color background;
    SDL_Color text;
    SDL_Color dim_text;
    SDL_Color accent;  ///< The caret and answers.
    SDL_Color marked;  ///< Behind the selected part of the typed text.
    SDL_Color divider;
    SDL_Color selection;
    SDL_Color dots;    ///< How they look in the middle of a wave.
    float dots_speed;  ///< 1 by day.
    Glass glass;
};

/// The look for a time of the day. Both times are in minutes since midnight.
/// A fresh sky blue in the morning and a deeper blue after 12:00. Then the menu
/// gets sleepy: from 17:00 it fades to a dim copper, and by 21:00 to a slow red
/// that stays until sunrise.
Theme theme_at(int minute, int sunrise, bool light);

}  // namespace mll
