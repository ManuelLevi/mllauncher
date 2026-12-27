#pragma once

#include <SDL3/SDL.h>

#include <string>
#include <string_view>

namespace mll {

/// Where the menu opens: a little above the middle of the screen, or where the
/// user dragged it. Kept as shares of the free space around it, so that one
/// place fits every screen. The menu never opens partly outside.
class MenuPlace {
  public:
    /// `data_folder` ends with "/".
    explicit MenuPlace(const std::string& data_folder);

    /// Reads the place saved last time, if there is one.
    void load();

    /// The top left corner for a menu of this size in this part of the screen.
    [[nodiscard]] SDL_Point on(const SDL_Rect& area, SDL_Point size) const;

    /// Opens the menu here from now on. Also saves it.
    void remember(const SDL_Rect& area, SDL_Point size, SDL_Point corner);

  private:
    bool read(std::string_view text);

    std::string file_;
    double x_ = 0.5;   ///< From 0, at the left, to 1.
    double y_ = 0.38;  ///< From 0, at the top, to 1.
};

}  // namespace mll
