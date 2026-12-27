#pragma once

#include <SDL3/SDL.h>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "core/menu.hpp"
#include "ui/text_painter.hpp"
#include "ui/theme.hpp"

namespace mll {

/// Draws a Menu on a see-through picture, to lay over a background. Sizes are in
/// points; a picture has `density` pixels for each.
class MenuView {
  public:
    static constexpr int kWidth = 680;
    static constexpr int kBoxHeight = 64;  ///< The search box, always there.
    static constexpr int kCornerRadius = 14;
    static constexpr int kTextStart = 56;  ///< After the logo, and after the icons below it.

    /// Finds the icon of an app or file, this many pixels wide and high. Without one, such as
    /// while it is loading, its place stays empty.
    using FindIcon = std::function<SDL_Surface*(const std::string& path, int size)>;

    /// Nothing on failure; SDL_GetError() has the reason.
    static std::optional<MenuView> create(const std::filesystem::path& font, FindIcon find_icon);

    static int height(const Menu& menu);
    static int max_height();

    /// The result at this distance from the top, if there is one.
    static std::optional<std::size_t> row_at(const Menu& menu, float y);

    /// The place in the typed text that is closest to this distance from the left.
    [[nodiscard]] std::size_t text_position(const Menu& menu, float x) const;

    /// The part of the search box that is not close to typed text. Goes by the last draw().
    [[nodiscard]] SDL_Rect empty_part_of_box(const Menu& menu) const;

    /// The size in pixels of the picture that draw() needs.
    static SDL_Point picture_size(const Menu& menu, float density);

    /// Returns false on failure; SDL_GetError() has the reason.
    bool draw(SDL_Surface& target, const Menu& menu, const Theme& theme, float density);

  private:
    MenuView(TextPainter query_text, TextPainter title_text, TextPainter detail_text,
             FindIcon find_icon);

    bool set_density(float density);
    [[nodiscard]] int pixels(int points) const;
    [[nodiscard]] SDL_Rect pixels(const SDL_Rect& points) const;

    /// The part of the box for the typed text, in pixels.
    [[nodiscard]] SDL_Rect text_area(const Menu& menu) const;
    /// Changes `scroll_` as little as needed to have the caret in sight.
    void scroll_to_caret(const Menu& menu);
    bool draw_box(SDL_Surface& target, const Menu& menu, const Theme& theme) const;
    bool draw_results(SDL_Surface& target, const Menu& menu, const Theme& theme) const;
    bool draw_row(SDL_Surface& target, const SDL_Rect& row, const Result& result,
                  const Theme& theme) const;
    bool draw_icon(SDL_Surface& target, const SDL_Rect& area, const Result& result,
                   const Theme& theme) const;

    TextPainter query_text_;
    TextPainter title_text_;
    TextPainter detail_text_;
    FindIcon find_icon_;
    float density_ = 0;
    int scroll_ = 0;  ///< Pixels of a long typed text that are hidden on the left.
};

}  // namespace mll
