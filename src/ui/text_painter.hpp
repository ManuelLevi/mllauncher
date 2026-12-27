#pragma once

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace mll {

/// Draws lines of text in one size. All positions and widths are in pixels.
class TextPainter {
  public:
    /// Nothing on failure; SDL_GetError() has the reason.
    static std::optional<TextPainter> create(const std::filesystem::path& font);

    bool set_size(float pixels);

    [[nodiscard]] int width(std::string_view text) const;
    /// How many bytes from the start of `text` fit in a width.
    [[nodiscard]] std::size_t length_in(std::string_view text, int width) const;

    /// Draws at the left of `area`, centred from top to bottom, and never outside
    /// it. A text that is too long ends with "…". Returns false on failure.
    bool draw(SDL_Surface& target, const SDL_Rect& area, std::string_view text,
              SDL_Color color) const;

    /// The same without "…", and with this much of the start of the text hidden.
    bool draw_scrolled(SDL_Surface& target, const SDL_Rect& area, std::string_view text,
                       SDL_Color color, int hidden) const;

  private:
    struct FontDeleter {
        void operator()(TTF_Font* font) const { TTF_CloseFont(font); }
    };
    using FontPtr = std::unique_ptr<TTF_Font, FontDeleter>;

    explicit TextPainter(FontPtr font) : font_(std::move(font)) {}

    FontPtr font_;
};

}  // namespace mll
