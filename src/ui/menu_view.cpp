#include "ui/menu_view.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "ui/logo.hpp"

namespace mll {
namespace {

// All sizes in points.
constexpr float kQuerySize = 24;
constexpr float kTitleSize = 15;
constexpr float kDetailSize = 12;

constexpr int kMargin = 20;
constexpr int kIconGap = 12;
constexpr int kIconSize = MenuView::kTextStart - kMargin - kIconGap;  // Also of the logo.
constexpr int kDivider = 1;
constexpr int kRowHeight = 40;
constexpr int kListPadding = 8;
constexpr int kSelectionInset = 8;
constexpr int kSelectionRadius = 8;
constexpr int kDetailGap = 16;
constexpr int kCaretWidth = 2;
constexpr int kCaretHeight = 28;
constexpr int kHintGap = 2;
constexpr int kAnswerGap = 8;
/// The mouse can still grab the text this far after its end: about two letters.
constexpr int kTextReach = 28;

constexpr std::string_view kHint = "Search apps and files, calculate or convert";

constexpr int kListTop = MenuView::kBoxHeight + kDivider + kListPadding;
constexpr int kRowWidth = MenuView::kWidth - 2 * kMargin;
constexpr SDL_Rect kLogo = {kMargin, (MenuView::kBoxHeight - kIconSize) / 2, kIconSize, kIconSize};
/// The part of the box for the typed text and what comes after it.
constexpr SDL_Rect kText = {MenuView::kTextStart, 0,
                            MenuView::kWidth - kMargin - MenuView::kTextStart,
                            MenuView::kBoxHeight};

int to_pixels(int points, float density) {
    return static_cast<int>(std::lround(static_cast<float>(points) * density));
}

/// What comes after the typed text: the hint or the answer.
std::string_view text_after(const Menu& menu) {
    if (menu.query().empty()) {
        return kHint;
    }
    return menu.answer() ? std::string_view(menu.answer()->title) : std::string_view();
}

int height_with(int rows) { return kListTop + rows * kRowHeight + kListPadding; }

SDL_Rect row_area(int row) { return {kMargin, kListTop + row * kRowHeight, kRowWidth, kRowHeight}; }

bool fill(SDL_Surface& target, const SDL_Rect& area, SDL_Color color) {
    return SDL_FillSurfaceRect(&target, &area,
                               SDL_MapSurfaceRGB(&target, color.r, color.g, color.b));
}

bool fill_rounded(SDL_Surface& target, const SDL_Rect& area, int radius, SDL_Color color) {
    bool ok = fill(target, {area.x, area.y + radius, area.w, area.h - 2 * radius}, color);
    for (int line = 0; line < radius; ++line) {
        const double up = radius - line - 0.5;
        const int inset =
            radius - static_cast<int>(std::lround(std::sqrt(radius * radius - up * up)));
        const int width = area.w - 2 * inset;
        ok = fill(target, {area.x + inset, area.y + line, width, 1}, color) &&
             fill(target, {area.x + inset, area.y + area.h - 1 - line, width, 1}, color) && ok;
    }
    return ok;
}

}  // namespace

std::optional<MenuView> MenuView::create(const std::filesystem::path& font, FindIcon find_icon) {
    auto query_text = TextPainter::create(font);
    auto title_text = TextPainter::create(font);
    auto detail_text = TextPainter::create(font);
    if (!query_text || !title_text || !detail_text) {
        return std::nullopt;
    }
    return MenuView(*std::move(query_text), *std::move(title_text), *std::move(detail_text),
                    std::move(find_icon));
}

MenuView::MenuView(TextPainter query_text, TextPainter title_text, TextPainter detail_text,
                   FindIcon find_icon)
    : query_text_(std::move(query_text)),
      title_text_(std::move(title_text)),
      detail_text_(std::move(detail_text)),
      find_icon_(std::move(find_icon)) {}

int MenuView::height(const Menu& menu) {
    const int rows = static_cast<int>(menu.results().size());
    return rows == 0 ? kBoxHeight : height_with(rows);
}

int MenuView::max_height() { return height_with(static_cast<int>(Menu::kMaxResults)); }

std::optional<std::size_t> MenuView::row_at(const Menu& menu, float y) {
    if (y < kListTop) {
        return std::nullopt;
    }
    const auto row = static_cast<std::size_t>((y - kListTop) / kRowHeight);
    return row < menu.results().size() ? std::optional(row) : std::nullopt;
}

SDL_Point MenuView::picture_size(const Menu& menu, float density) {
    return {to_pixels(kWidth, density), to_pixels(height(menu), density)};
}

bool MenuView::draw(SDL_Surface& target, const Menu& menu, const Theme& theme, float density) {
    if (!set_density(density)) {
        return false;
    }
    scroll_to_caret(menu);
    return SDL_FillSurfaceRect(&target, nullptr, 0) && draw_box(target, menu, theme) &&
           draw_results(target, menu, theme) &&
           cover_with_glass(target, theme.glass, pixels(kCornerRadius), pixels(kBoxHeight),
                            density);
}

bool MenuView::set_density(float density) {
    if (density == density_) {
        return true;
    }
    density_ = density;
    return query_text_.set_size(kQuerySize * density) &&
           title_text_.set_size(kTitleSize * density) &&
           detail_text_.set_size(kDetailSize * density);
}

int MenuView::pixels(int points) const { return to_pixels(points, density_); }

SDL_Rect MenuView::pixels(const SDL_Rect& points) const {
    return {pixels(points.x), pixels(points.y), pixels(points.w), pixels(points.h)};
}

SDL_Rect MenuView::text_area(const Menu& menu) const {
    // The caret and what comes after the text always fit.
    const std::string_view after = text_after(menu);
    const int after_width = after.empty() ? 0 : query_text_.width(after) + pixels(kAnswerGap);
    SDL_Rect area = pixels(kText);
    area.w = std::min(query_text_.width(menu.query().text()),
                      std::max(area.w - pixels(kCaretWidth) - after_width, 0));
    return area;
}

void MenuView::scroll_to_caret(const Menu& menu) {
    const std::string_view text = menu.query().text();
    const int caret = query_text_.width(text.substr(0, menu.query().caret()));
    const int visible = text_area(menu).w;
    scroll_ = std::clamp(scroll_, std::max(caret - visible, 0), caret);
    scroll_ = std::min(scroll_, std::max(query_text_.width(text) - visible, 0));
}

std::size_t MenuView::text_position(const Menu& menu, float x) const {
    const Query& query = menu.query();
    const std::string_view text = query.text();
    const auto in_text = static_cast<int>(std::lround(x * density_)) - text_area(menu).x + scroll_;
    // The last character that fits may be only a part of what the eye takes for one.
    std::size_t before = 0;
    const std::size_t fits = query_text_.length_in(text, in_text);
    while (before < text.size() && query.after(before) <= fits) {
        before = query.after(before);
    }
    const std::size_t after = query.after(before);
    const int middle =
        (query_text_.width(text.substr(0, before)) + query_text_.width(text.substr(0, after))) / 2;
    return in_text > middle ? after : before;
}

SDL_Rect MenuView::empty_part_of_box(const Menu& menu) const {
    if (menu.query().empty()) {
        return {0, 0, kWidth, kBoxHeight};
    }
    const SDL_Rect area = text_area(menu);
    const auto text_end =
        static_cast<int>(std::ceil(static_cast<float>(area.x + area.w) / density_));
    const int start = std::min(text_end + kTextReach, kWidth);
    return {start, 0, kWidth - start, kBoxHeight};
}

bool MenuView::draw_box(SDL_Surface& target, const Menu& menu, const Theme& theme) const {
    const Query& query = menu.query();
    const std::string_view text = query.text();
    const SDL_Rect area = text_area(menu);
    const auto x_of = [&](std::size_t position) {
        return area.x + query_text_.width(text.substr(0, position)) - scroll_;
    };

    if (!draw_logo(target, pixels(kLogo), theme.text)) {
        return false;
    }

    // The caret, or the mark behind the selected text.
    SDL_Rect mark = pixels(SDL_Rect{0, (kBoxHeight - kCaretHeight) / 2, kCaretWidth, kCaretHeight});
    // Between two letters, not on top of the next one.
    mark.x = x_of(query.caret()) - (query.caret() < text.size() ? mark.w / 2 : 0);
    if (query.has_selection()) {
        mark.x = std::max(x_of(query.selection_start()), area.x);
        mark.w = std::min(x_of(query.selection_end()), area.x + area.w) - mark.x;
    }
    if (!fill(target, mark, query.has_selection() ? theme.marked : theme.accent) ||
        !query_text_.draw_scrolled(target, area, text, theme.text, scroll_)) {
        return false;
    }

    SDL_Rect rest = pixels(kText);
    const int right = rest.x + rest.w;
    rest.x = area.x + area.w + pixels(kCaretWidth) + pixels(query.empty() ? kHintGap : kAnswerGap);
    rest.w = right - rest.x;
    return query_text_.draw(target, rest, text_after(menu),
                            query.empty() ? theme.dim_text : theme.accent);
}

bool MenuView::draw_results(SDL_Surface& target, const Menu& menu, const Theme& theme) const {
    if (menu.results().empty()) {
        return true;
    }
    if (!fill(target, pixels(SDL_Rect{0, kBoxHeight, kWidth, kDivider}), theme.divider)) {
        return false;
    }
    int row = 0;
    for (const Result& result : menu.results()) {
        const SDL_Rect area = row_area(row);
        if (menu.selected_row() == static_cast<std::size_t>(row)) {
            const SDL_Rect selection = {kSelectionInset, area.y, kWidth - 2 * kSelectionInset,
                                        area.h};
            if (!fill_rounded(target, pixels(selection), pixels(kSelectionRadius),
                              theme.selection)) {
                return false;
            }
        }
        if (!draw_row(target, pixels(area), result, theme)) {
            return false;
        }
        ++row;
    }
    return true;
}

bool MenuView::draw_row(SDL_Surface& target, const SDL_Rect& row, const Result& result,
                        const Theme& theme) const {
    const int size = pixels(kIconSize);
    const SDL_Rect icon_area = {row.x, row.y + (row.h - size) / 2, size, size};
    // The detail gets at most half of the row, the title all that is left.
    const int detail_width = std::min(detail_text_.width(result.detail), row.w / 2);
    const SDL_Rect detail_area = {row.x + row.w - detail_width, row.y, detail_width, row.h};
    const int title_start = pixels(kTextStart);
    const SDL_Rect title_area = {title_start, row.y,
                                 detail_area.x - pixels(kDetailGap) - title_start, row.h};
    return draw_icon(target, icon_area, result, theme) &&
           title_text_.draw(target, title_area, result.title, theme.text) &&
           detail_text_.draw(target, detail_area, result.detail, theme.dim_text);
}

/// The menu's own commands have its logo. Answers and copied texts have nothing.
bool MenuView::draw_icon(SDL_Surface& target, const SDL_Rect& area, const Result& result,
                         const Theme& theme) const {
    if (result.action == Result::Action::kRunCommand) {
        return draw_logo(target, area, theme.text);
    }
    SDL_Surface* const icon =
        result.action == Result::Action::kOpen ? find_icon_(result.value, area.w) : nullptr;
    return icon == nullptr || SDL_BlitSurface(icon, nullptr, &target, &area);
}

}  // namespace mll
