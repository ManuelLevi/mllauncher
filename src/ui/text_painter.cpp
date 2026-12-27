#include "ui/text_painter.hpp"

#include <string>
#include <utility>

#include "ui/surface.hpp"

namespace mll {
namespace {

constexpr float kAnySize = 16;  // Replaced by set_size() before drawing.
constexpr std::string_view kEllipsis = "…";

}  // namespace

std::optional<TextPainter> TextPainter::create(const std::filesystem::path& font) {
    FontPtr opened(TTF_OpenFont(font.string().c_str(), kAnySize));
    if (!opened) {
        return std::nullopt;
    }
    TTF_SetFontHinting(opened.get(), TTF_HINTING_NONE);  // Keeps the shapes true on sharp screens.
    return TextPainter(std::move(opened));
}

bool TextPainter::set_size(float pixels) { return TTF_SetFontSize(font_.get(), pixels); }

int TextPainter::width(std::string_view text) const {
    int width = 0;
    TTF_GetStringSize(font_.get(), text.data(), text.size(), &width, nullptr);
    return text.empty() ? 0 : width;
}

std::size_t TextPainter::length_in(std::string_view text, int width) const {
    std::size_t length = 0;
    if (width > 0) {  // SDL takes zero for no limit.
        TTF_MeasureString(font_.get(), text.data(), text.size(), width, nullptr, &length);
    }
    return length;
}

bool TextPainter::draw(SDL_Surface& target, const SDL_Rect& area, std::string_view text,
                       SDL_Color color) const {
    if (width(text) <= area.w) {
        return draw_scrolled(target, area, text, color, 0);
    }
    const std::size_t length = length_in(text, area.w - width(kEllipsis));
    return draw_scrolled(target, area, std::string(text.substr(0, length)).append(kEllipsis), color,
                         0);
}

bool TextPainter::draw_scrolled(SDL_Surface& target, const SDL_Rect& area, std::string_view text,
                                SDL_Color color, int hidden) const {
    if (area.w <= 0 || width(text) == 0) {  // SDL fails when there is nothing to see.
        return true;
    }
    const SurfacePtr line(TTF_RenderText_Blended(font_.get(), text.data(), text.size(), color));
    if (!line) {
        return false;
    }
    SDL_Rect place = {area.x - hidden, area.y + (area.h - line->h) / 2, 0, 0};
    return SDL_SetSurfaceClipRect(&target, &area) &&
           SDL_BlitSurface(line.get(), nullptr, &target, &place) &&
           SDL_SetSurfaceClipRect(&target, nullptr);
}

}  // namespace mll
