#include "app/menu_place.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "app/text_file.hpp"
#include "core/decimal.hpp"
#include "core/text.hpp"

namespace mll {
namespace {

double to_share(int distance, int space) {
    return space > 0 ? std::clamp(static_cast<double>(distance) / space, 0.0, 1.0) : 0.0;
}

int from_share(double share, int space) {
    return static_cast<int>(std::lround(share * std::max(space, 0)));
}

}  // namespace

MenuPlace::MenuPlace(const std::string& data_folder) : file_(data_folder + "menu-place.txt") {}

void MenuPlace::load() {
    const auto text = read_text_file(file_);
    if (text && !read(*text)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The saved place of the menu is damaged");
    }
}

bool MenuPlace::read(std::string_view text) {
    const auto x = take_decimal(text);
    text = trim(text);
    const auto y = take_decimal(text);
    const auto is_share = [](double value) { return value >= 0 && value <= 1; };
    if (!x || !y || !is_share(*x) || !is_share(*y)) {
        return false;
    }
    x_ = *x;
    y_ = *y;
    return true;
}

SDL_Point MenuPlace::on(const SDL_Rect& area, SDL_Point size) const {
    return {area.x + from_share(x_, area.w - size.x), area.y + from_share(y_, area.h - size.y)};
}

void MenuPlace::remember(const SDL_Rect& area, SDL_Point size, SDL_Point corner) {
    x_ = to_share(corner.x - area.x, area.w - size.x);
    y_ = to_share(corner.y - area.y, area.h - size.y);
    const std::string text = std::format("{:.4f} {:.4f}\n", x_, y_);
    if (!SDL_SaveFile(file_.c_str(), text.data(), text.size())) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not save the place of the menu: %s",
                    SDL_GetError());
    }
}

}  // namespace mll
