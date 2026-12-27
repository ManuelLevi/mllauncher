#pragma once

#include <SDL3/SDL.h>

#include <functional>

#include "ui/surface.hpp"

namespace mll::platform {

/// Creates the hidden menu window. It must float above other apps and take the
/// keyboard without making the app the user is in lose its place.
/// Returns nullptr on failure; SDL_GetError() has the reason.
SDL_Window* create_menu_window(int width, int height, int corner_radius);

/// Dragging this part of the window moves it. Each press there calls `on_press`,
/// and is not a mouse event for SDL.
void set_handle(SDL_Window& window, const SDL_Rect& area, std::function<void()> on_press);

/// Creates a see-through ARGB8888 picture, sized in pixels. What is drawn in it
/// must have its colours multiplied by its opacity, as SDL does when it blends.
/// Its memory must go back to the system as soon as it is freed: each one can
/// take over 4 MB. Returns nullptr on failure; SDL_GetError() has the reason.
SurfacePtr create_picture(SDL_Point size);

/// Fills the window with a picture from create_picture(), over the backdrop. It
/// must not use the graphics chip in this app: on a Mac that alone costs over
/// 300 MB of memory for a moment.
void set_picture(SDL_Window& window, SurfacePtr picture);

/// Fills the window behind the picture with a colour, and lays a small ARGB8888
/// picture on it that `draw` fills in; it starts out see-through. The system
/// stretches it with hard edges: each pixel becomes a square of this many
/// points. Cheap enough for an animation. Returns false on failure;
/// SDL_GetError() has the reason.
bool draw_backdrop(SDL_Window& window, SDL_Color color, SDL_Point size, int points_per_pixel,
                   const std::function<bool(SDL_Surface& picture)>& draw);

/// Frees the last picture and backdrop. For when the window is hidden.
void clear_pictures(SDL_Window& window);

/// Whether the user asked the system for less movement on the screen.
bool wants_less_motion();

}  // namespace mll::platform
