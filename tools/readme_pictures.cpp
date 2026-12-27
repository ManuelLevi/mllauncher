// Draws the pictures of the README into a folder, with the real menu and made-up things in it.
// Nothing comes from the user of this computer.
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "app/commands.hpp"
#include "core/menu.hpp"
#include "core/name_index.hpp"
#include "features/calculator/calculator.hpp"
#include "features/clipboard/clipboard_store.hpp"
#include "features/currency/currency.hpp"
#include "features/dates/dates.hpp"
#include "features/time_zones/time_converter.hpp"
#include "features/units/units.hpp"
#include "platform/apps.hpp"
#include "platform/icons.hpp"
#include "platform/menu_window.hpp"
#include "platform/time_zones.hpp"
#include "ui/dot_waves.hpp"
#include "ui/menu_view.hpp"
#include "ui/theme.hpp"

namespace {

using namespace std::chrono_literals;
using mll::MenuView;
using mll::Result;
using mll::SurfacePtr;

constexpr int kDensity = 2;
constexpr int kSunrise = 7 * 60;
constexpr std::chrono::year_month_day kToday = 2027y / 3 / 10;
constexpr std::chrono::sys_seconds kNow = std::chrono::sys_days(kToday) + 14h;

[[noreturn]] void fail(std::string_view what) {
    SDL_Log("Could not make %s: %s", std::string(what).c_str(), SDL_GetError());
    std::exit(1);
}

Result app(const std::string& name, const std::string& folder = "/System/Applications") {
    return {.title = name, .detail = folder, .value = folder + "/" + name + ".app"};
}

Result file(const std::string& folder, const std::string& name) {
    return {.title = name, .detail = folder, .value = "/made up/" + name};
}

/// How much of a pixel is inside the rounded corners of the menu, from 0 to 1.
float part_inside(int x, int y, SDL_Point size) {
    constexpr float kRadius = MenuView::kCornerRadius * kDensity;
    const auto beyond = [](int place, int length) {
        const float middle = static_cast<float>(place) + 0.5F;
        return std::max({kRadius - middle, middle - (static_cast<float>(length) - kRadius), 0.0F});
    };
    return std::clamp(kRadius + 0.5F - std::hypot(beyond(x, size.x), beyond(y, size.y)), 0.0F,
                      1.0F);
}

class Painter {
  public:
    explicit Painter(std::filesystem::path folder)
        : folder_(std::move(folder)),
          view_(
              MenuView::create(mll::platform::ui_font(), [this](const std::string& path, int size) {
                  const mll::platform::IconRequest request = {path, size, !light_};
                  SurfacePtr& icon = icons_[request];
                  if (!icon) {
                      icon = mll::platform::load_icon(request);
                  }
                  return icon.get();
              })) {
        if (!view_) {
            fail("the menu");
        }
    }
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    /// Whether the next pictures are in the light look.
    void set_light(bool light) { light_ = light; }

    /// Saves the menu as it looks at a time of the day, in minutes since midnight. `seconds` moves
    /// the waves.
    void paint(const std::string& name, const mll::Menu& menu, int minute, double seconds = 20) {
        const mll::Theme theme = mll::theme_at(minute, kSunrise, light_);
        const SurfacePtr front =
            mll::platform::create_picture(MenuView::picture_size(menu, kDensity));
        if (!front || !view_->draw(*front, menu, theme, kDensity)) {
            fail(name);
        }

        const SDL_Point size = {front->w, front->h};
        const SDL_Point dots_size =
            mll::dot_waves::picture_size({MenuView::kWidth, MenuView::height(menu)});
        const SurfacePtr dots(
            SDL_CreateSurface(dots_size.x, dots_size.y, SDL_PIXELFORMAT_ARGB8888));
        const SurfacePtr whole(SDL_CreateSurface(size.x, size.y, SDL_PIXELFORMAT_ARGB8888));
        constexpr int kDotPixels = mll::dot_waves::kDotSize * kDensity;
        const SDL_Rect dots_area = {0, 0, dots_size.x * kDotPixels, dots_size.y * kDotPixels};
        const SDL_Color back = theme.background;
        const bool done =
            dots && whole && SDL_FillSurfaceRect(dots.get(), nullptr, 0) &&
            mll::dot_waves::draw(*dots, theme.dots, seconds * theme.dots_speed) &&
            SDL_FillSurfaceRect(whole.get(), nullptr,
                                SDL_MapSurfaceRGBA(whole.get(), back.r, back.g, back.b, 255)) &&
            SDL_SetSurfaceBlendMode(dots.get(), SDL_BLENDMODE_BLEND_PREMULTIPLIED) &&
            SDL_BlitSurfaceScaled(dots.get(), nullptr, whole.get(), &dots_area,
                                  SDL_SCALEMODE_NEAREST) &&
            SDL_SetSurfaceBlendMode(front.get(), SDL_BLENDMODE_BLEND_PREMULTIPLIED) &&
            SDL_BlitSurface(front.get(), nullptr, whole.get(), nullptr) && round_corners(*whole) &&
            SDL_SavePNG(whole.get(), (folder_ / (name + ".png")).c_str());
        if (!done) {
            fail(name);
        }
    }

  private:
    static bool round_corners(SDL_Surface& picture) {
        for (int y = 0; y < picture.h; ++y) {
            for (int x = 0; x < picture.w; ++x) {
                const float inside = part_inside(x, y, {picture.w, picture.h});
                Uint8 red = 0;
                Uint8 green = 0;
                Uint8 blue = 0;
                if (inside < 1 &&
                    (!SDL_ReadSurfacePixel(&picture, x, y, &red, &green, &blue, nullptr) ||
                     !SDL_WriteSurfacePixel(&picture, x, y, red, green, blue,
                                            static_cast<Uint8>(std::lround(inside * 255))))) {
                    return false;
                }
            }
        }
        return true;
    }

    std::filesystem::path folder_;
    std::map<mll::platform::IconRequest, SurfacePtr> icons_;
    bool light_ = false;
    std::optional<MenuView> view_;
};

/// A menu that finds `results`, whatever is typed.
mll::Menu menu_with(const std::string& typed, std::vector<Result> results) {
    mll::Menu menu;
    menu.add_source([results = std::move(results)](const std::string&) { return results; });
    menu.type(typed);
    return menu;
}

mll::Menu menu_with_answer(const std::string& typed, mll::Menu::Answerer answerer) {
    mll::Menu menu;
    menu.add_answerer(std::move(answerer));
    menu.type(typed);
    return menu;
}

std::vector<Result> last_apps() {
    return {app("Safari", "/Applications"), app("Calendar"), app("Notes"), app("Music"),
            app("Terminal", "/System/Applications/Utilities")};
}

mll::Menu start_menu() {
    mll::Menu menu;
    menu.set_start_list(last_apps);
    menu.clear();
    return menu;
}

std::vector<Result> copied_texts(const std::filesystem::path& folder) {
    const std::string file = (folder / "made_up_clips.sqlite").string();
    std::vector<Result> results;
    {
        mll::ClipboardStore store(file);
        store.add("Milk, eggs, coffee, bread", kNow - 26h);
        store.add("The meeting moved to Thursday at 10:00", kNow - 5h);
        store.add("ctest --preset release", kNow - 47min);
        store.add("https://www.libsdl.org", kNow - 3min);
        results = store.find("clip", mll::Menu::kMaxResults, kNow, mll::platform::zones());
    }
    mll::ClipboardStore::delete_file(file);
    return results;
}

void paint_all(const std::filesystem::path& folder) {
    Painter painter(folder);
    constexpr int kHour = 60;

    painter.paint("apps", start_menu(), 9 * kHour);
    painter.paint("files",
                  menu_with("budget", {file("~/Documents", "Budget 2027.numbers"),
                                       file("~/Documents/House", "budget kitchen.pdf"),
                                       file("~/Projects/boat", "budget.txt")}),
                  13 * kHour);
    painter.paint("clipboard", menu_with("clip", copied_texts(folder)), 18 * kHour);

    painter.paint("calculator", menu_with_answer("(120 + 30) * 4 - 15%", mll::calculator_answer),
                  9 * kHour);
    const auto rates =
        mll::ExchangeRates::parse(R"({"result":"success","time_last_update_unix":1804636800,)"
                                  R"("time_next_update_unix":1804723200,"base_code":"EUR",)"
                                  R"("rates":{"EUR":1,"USD":1.1,"AED":4.04,"DKK":7.46}})");
    if (!rates) {
        fail("the made-up exchange rates");
    }
    painter.paint("currency",
                  menu_with("100 usd to aed", mll::currency_results("100 usd to aed", *rates)),
                  14 * kHour);
    const mll::TimeConverter times(mll::platform::zones());
    painter.paint("time_zones",
                  menu_with("3pm new york to tokyo", times.results("3pm new york to tokyo", kNow)),
                  18 * kHour);
    painter.paint(
        "dates",
        menu_with_answer("days until 25 dec",
                         [](const std::string& query) { return mll::dates_answer(query, kToday); }),
        19 * kHour + 30);
    painter.paint("units", menu_with_answer("6 ft to cm", mll::units_answer), 22 * kHour);

    painter.set_light(true);
    mll::Menu commands;
    commands.add_source(
        [index = mll::NameIndex(mll::commands::all("/made up/settings.txt"))](
            const std::string& query) { return index.find(query, mll::Menu::kMaxResults); });
    commands.type("mode");
    commands.select(1);
    painter.paint("look", commands, 10 * kHour);
    painter.set_light(false);

    mll::Menu text_box = menu_with("select, copy, paste, click", {});
    text_box.edit([](mll::Query& query) {
        const std::size_t start = query.text().find("paste");
        query.move_to(start, false);
        query.move_to(start + std::string_view("paste").size(), true);
    });
    painter.paint("text_box", text_box, 22 * kHour);
}

/// The pictures of an animation: a day in some seconds, with the time as the typed text.
void paint_day(const std::filesystem::path& folder) {
    Painter painter(folder);
    constexpr int kMinutesPerPicture = 10;
    constexpr double kSecondsPerPicture = 0.12;
    int count = 0;
    for (int minute = 8 * 60; minute <= 23 * 60; minute += kMinutesPerPicture) {
        const std::string time = std::format("{:02}:{:02}", minute / 60, minute % 60);
        painter.paint(std::format("day_{:03}", count), menu_with(time, {}), minute,
                      20 + count * kSecondsPerPicture);
        ++count;
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        SDL_Log("Usage: readme_pictures <folder> <folder for the pictures of the animation>");
        return 1;
    }
    setenv("TZ", "UTC", 1);  // Not the time zone of whoever draws the pictures.
    if (!TTF_Init()) {
        fail("any text");
    }
    paint_all(argv[1]);
    paint_day(argv[2]);
    TTF_Quit();
    return 0;
}
