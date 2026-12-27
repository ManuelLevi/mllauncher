#include "app/app.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "app/commands.hpp"
#include "app/text_keys.hpp"
#include "features/calculator/calculator.hpp"
#include "features/currency/currency.hpp"
#include "features/dates/dates.hpp"
#include "features/units/units.hpp"
#include "platform/apps.hpp"
#include "platform/files.hpp"
#include "platform/hotkey.hpp"
#include "platform/login.hpp"
#include "platform/menu_window.hpp"
#include "platform/time_zones.hpp"
#include "ui/dot_waves.hpp"
#include "ui/theme.hpp"

namespace mll {
namespace {

/// How many of the last used apps are listed before anything is typed.
constexpr std::size_t kLastApps = 5;

/// How long a picture of the backdrop stays, in milliseconds. Slow waves need fewer.
Uint64 frame_time(float speed) { return static_cast<Uint64>(std::min(50 / speed, 100.0F)); }

void push_event(Uint32 type) {
    SDL_Event event = {};
    event.type = type;
    SDL_PushEvent(&event);
}

/// Where the app keeps its files. Ends with "/".
std::string data_folder() {
    const std::unique_ptr<char, decltype(&SDL_free)> folder(SDL_GetPrefPath(nullptr, "mllauncher"),
                                                            SDL_free);
    return folder ? folder.get() : "";
}

/// The date and time where the user is.
SDL_DateTime local_time() {
    SDL_Time now = 0;
    SDL_DateTime local = {};
    if (!SDL_GetCurrentTime(&now) || !SDL_TimeToDateTime(now, &local, true)) {
        return {};
    }
    return local;
}

std::chrono::year_month_day local_date() {
    const SDL_DateTime now = local_time();
    return std::chrono::year(now.year) / std::chrono::month(static_cast<unsigned>(now.month)) /
           now.day;
}

int minutes_since_midnight() {
    const SDL_DateTime now = local_time();
    return now.hour * 60 + now.minute;
}

/// Today's sunrise in the main city of the time zone, in minutes since midnight.
int local_sunrise() {
    constexpr int kUsual = 7 * 60;
    const auto place = platform::place_of_zone(platform::zones().local());
    const std::chrono::seconds ahead(local_time().utc_offset);
    return place ? sunrise(local_date(), *place, ahead).value_or(kUsual) : kUsual;
}

/// A path from the settings, where "~" is the home folder.
std::string full_path(const std::string& path) {
    const bool in_home = path == "~" || path.starts_with("~/");
    return in_home ? platform::home_folder() + path.substr(1) : path;
}

}  // namespace

App::App()
    : data_folder_(data_folder()),
      settings_(data_folder_),
      place_(data_folder_),
      apps_(commands::all(settings_.path())),
      recent_(data_folder_),
      clipboard_(data_folder_),
      files_(data_folder_),
      rates_(data_folder_),
      times_(platform::zones()) {}

App::~App() {
    // These must go before the libraries they use.
    recent_.save();
    text_cursor_.reset();
    view_.reset();
    icons_.reset();
    window_.reset();
    TTF_Quit();
    SDL_Quit();
}

bool App::init() {
    if (data_folder_.empty()) {
        return false;
    }
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");       // No Dock icon.
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");  // SDL keeps the screen awake otherwise.
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");       // Let the system end a sleeping app.
    if (!SDL_Init(SDL_INIT_VIDEO) || !TTF_Init()) {
        return false;
    }

    window_.reset(platform::create_menu_window(MenuView::kWidth, MenuView::kBoxHeight,
                                               MenuView::kCornerRadius));
    if (!window_) {
        return false;
    }
    hotkey_event_ = SDL_RegisterEvents(1);
    rates_event_ = SDL_RegisterEvents(1);
    redraw_event_ = SDL_RegisterEvents(1);
    if (hotkey_event_ == 0 || rates_event_ == 0 || redraw_event_ == 0) {
        return false;
    }
    icons_ = std::make_unique<IconKeeper>([this] { push_event(redraw_event_); });
    view_ = MenuView::create(platform::ui_font(), [this](const std::string& path, int size) {
        return icons_->find({.path = path, .size = size, .dark = !is_light()});
    });
    if (!view_) {
        return false;
    }

    text_cursor_.reset(SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT));

    add_sources();
    apps_.refresh();
    recent_.load();
    if (recent_.paths().empty()) {
        for (const std::string& path : platform::open_apps() | std::views::reverse) {
            recent_.add(path);
        }
    }
    platform::watch_used_apps([this](const std::string& path) { recent_.add(path); });
    place_.load();
    rates_.load();
    update_rates();

    if (!platform::register_hotkey([this] { push_event(hotkey_event_); })) {
        return SDL_SetError("Command+Space is not available");
    }
    settings_.refresh();
    apply_settings();
    return true;
}

void App::add_sources() {
    menu_.set_start_list([this] { return last_apps(); });
    // Dates come first, because 25/12/2026 is also a sum.
    menu_.add_answerer([](const std::string& query) { return dates_answer(query, local_date()); });
    menu_.add_answerer(units_answer);
    menu_.add_answerer(calculator_answer);
    menu_.add_source(
        [this](const std::string& query) { return currency_results(query, rates_.rates()); });
    menu_.add_source([this](const std::string& query) {
        const auto now = std::chrono::system_clock::now();
        return times_.results(query, std::chrono::floor<std::chrono::seconds>(now));
    });
    menu_.add_source([this](const std::string& query) { return clipboard_.find(query); });
    menu_.add_source([this](const std::string& query) { return apps_.find(query); });
    menu_.add_source([this](const std::string& query) { return files_.find(query); });
}

std::vector<Result> App::last_apps() const {
    std::vector<Result> apps;
    const std::string in_front = platform::app_in_front();
    for (const std::string& path : recent_.paths()) {
        if (apps.size() == kLastApps) {
            break;
        }
        const std::optional<Result> app = path == in_front ? std::nullopt : apps_.app_at(path);
        if (app) {
            apps.push_back(*app);
        }
    }
    return apps;
}

void App::apply_settings() {
    const Settings& settings = settings_.settings();
    platform::set_start_at_login(settings.start_at_login);
    clipboard_.configure({.on = settings.clipboard_history,
                          .days = settings.clipboard_days,
                          .skip = settings.clipboard_skip});
    std::vector<std::string> folders;
    std::ranges::transform(settings.file_folders, std::back_inserter(folders), full_path);
    files_.configure({.folders = std::move(folders),
                      .skip = settings.file_skip,
                      .avoid = platform::guarded_folders()});
}

void App::update_rates() {
    rates_.update_if_old([this] { push_event(rates_event_); });
}

void App::run() {
    SDL_Event event = {};
    while (running_) {
        if (wait(event)) {
            do {
                handle(event);
            } while (running_ && SDL_PollEvent(&event));
        }
        if (visible_ && needs_draw_) {
            draw();
        }
        if (visible_ && moves_ && SDL_GetTicks() >= next_frame_) {
            draw_backdrop();
        }
    }
}

bool App::wait(SDL_Event& event) const {
    if (!visible_ || !moves_) {
        return SDL_WaitEvent(&event);
    }
    const Uint64 now = SDL_GetTicks();
    // Look for keys also when the next picture is late: a slow Mac must not lock the menu.
    return now < next_frame_ ? SDL_WaitEventTimeout(&event, static_cast<Sint32>(next_frame_ - now))
                             : SDL_PollEvent(&event);
}

void App::handle(const SDL_Event& event) {
    if (event.type == hotkey_event_) {
        if (visible_) {
            hide();
        } else {
            show();
        }
        return;
    }
    if (event.type == SDL_EVENT_QUIT) {
        running_ = false;
        return;
    }
    if (!visible_) {
        return;  // Such as a second Enter while the menu was closing.
    }
    if (event.type == redraw_event_) {
        needs_draw_ = true;
        return;
    }
    if (event.type == rates_event_) {
        menu_.refresh();
        needs_draw_ = true;
        return;
    }
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
            handle_key(event.key);
            break;
        case SDL_EVENT_TEXT_INPUT:
            menu_.type(event.text.text);
            needs_draw_ = true;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            handle_press(event.button);
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            selects_with_mouse_ = false;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            handle_motion(event.motion);
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            hide();
            break;
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        case SDL_EVENT_SYSTEM_THEME_CHANGED:
            needs_draw_ = true;
            break;
        default:
            break;
    }
}

void App::handle_key(const SDL_KeyboardEvent& key) {
    const bool command = (key.mod & kCommandKey) != 0;
    needs_draw_ = true;
    if (command && handle_shortcut(key.key)) {
        return;
    }
    switch (key.key) {
        case SDLK_ESCAPE:
            hide();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            run_chosen(command);
            break;
        case SDLK_DOWN:
            menu_.select_next();
            break;
        case SDLK_UP:
            menu_.select_previous();
            break;
        default:
            menu_.edit([&](Query& query) { edit_with_key(query, key.key, key.mod); });
            break;
    }
}

bool App::handle_shortcut(SDL_Keycode key) {
    switch (key) {
        case SDLK_A:
            menu_.edit([](Query& query) { query.select_all(); });
            return true;
        case SDLK_C:
            copy();
            return true;
        case SDLK_X:
            copy();
            if (menu_.query().has_selection()) {
                menu_.edit([](Query& query) { query.erase_left(Query::Step::kCharacter); });
            }
            return true;
        case SDLK_V:
            paste();
            return true;
        case SDLK_Q:
            running_ = false;
            return true;
        default:
            return false;
    }
}

/// One click puts the caret there, two select a word and three everything.
void App::handle_press(const SDL_MouseButtonEvent& press) {
    if (press.button != SDL_BUTTON_LEFT) {
        return;
    }
    if (const auto row = MenuView::row_at(menu_, press.y)) {
        menu_.select(*row);
        run_chosen();
        return;
    }
    if (press.y >= MenuView::kBoxHeight) {
        return;
    }
    const std::size_t position = view_->text_position(menu_, press.x);
    const bool selecting = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
    menu_.edit([&](Query& query) {
        if (press.clicks >= 3) {
            query.select_all();
        } else if (press.clicks == 2) {
            query.select_word_at(position);
        } else {
            query.move_to(position, selecting);
        }
    });
    selects_with_mouse_ = press.clicks == 1;
    needs_draw_ = true;
}

void App::handle_motion(const SDL_MouseMotionEvent& motion) {
    if (selects_with_mouse_) {
        const std::size_t position = view_->text_position(menu_, motion.x);
        menu_.edit([&](Query& query) { query.move_to(position, true); });
        needs_draw_ = true;
        return;
    }
    const bool on_text = motion.y < MenuView::kBoxHeight && motion.x >= MenuView::kTextStart &&
                         motion.x < static_cast<float>(view_->empty_part_of_box(menu_).x);
    SDL_Cursor* const cursor = on_text ? text_cursor_.get() : SDL_GetDefaultCursor();
    if (cursor != nullptr && cursor != SDL_GetCursor()) {
        SDL_SetCursor(cursor);
    }
}

void App::show() {
    if (settings_.refresh()) {
        apply_settings();
    }
    clipboard_.clean_if_due();
    if (apps_.refresh()) {
        icons_->forget();
    }
    menu_.clear();
    update_rates();
    place();
    opened_minute_ = minutes_since_midnight();
    sunrise_ = local_sunrise();
    moves_ = !platform::wants_less_motion();
    // Draw first, so the menu never appears with old text in it.
    draw();
    SDL_ShowWindow(window_.get());
    SDL_StartTextInput(window_.get());
    visible_ = true;
}

void App::hide() {
    if (!visible_) {
        return;
    }
    visible_ = false;
    selects_with_mouse_ = false;
    remember_place();
    recent_.save();
    SDL_StopTextInput(window_.get());
    SDL_HideWindow(window_.get());
    platform::clear_pictures(*window_);
}

/// Puts the menu on the screen the mouse is on.
void App::place() {
    SDL_FPoint mouse = {};
    SDL_GetGlobalMouseState(&mouse.x, &mouse.y);
    const SDL_Point point = {static_cast<int>(mouse.x), static_cast<int>(mouse.y)};
    SDL_Rect area = {};
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForPoint(&point), &area)) {
        const SDL_Point corner = place_.on(area, {MenuView::kWidth, MenuView::max_height()});
        SDL_SetWindowPosition(window_.get(), corner.x, corner.y);
    }
    SDL_GetWindowPosition(window_.get(), &opened_at_.x, &opened_at_.y);
}

/// Only if the user dragged the menu since it opened.
void App::remember_place() {
    SDL_Point corner = {};
    SDL_Rect area = {};
    SDL_GetWindowPosition(window_.get(), &corner.x, &corner.y);
    const bool dragged = corner.x != opened_at_.x || corner.y != opened_at_.y;
    if (dragged && SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window_.get()), &area)) {
        place_.remember(area, {MenuView::kWidth, MenuView::max_height()}, corner);
    }
}

/// Copies the selected part of the typed text.
void App::copy() const {
    if (menu_.query().has_selection()) {
        SDL_SetClipboardText(menu_.query().selected_text().c_str());
    }
}

void App::paste() {
    const std::unique_ptr<char, decltype(&SDL_free)> text(SDL_GetClipboardText(), SDL_free);
    if (text) {
        menu_.type(text.get());
    }
}

void App::run_chosen(bool in_folder) {
    if (menu_.chosen() == nullptr) {
        return;
    }
    const Result chosen = *menu_.chosen();
    if (chosen.action == Result::Action::kRunCommand && change_look(chosen.value)) {
        return;  // The menu stays, to show how it looks now.
    }
    // First, so that the app in use has the keyboard back and nothing can delay the menu closing.
    hide();
    switch (chosen.action) {
        case Result::Action::kOpen:
            if (in_folder) {
                platform::show_in_folder(chosen.value);
            } else {
                platform::open(chosen.value);
            }
            break;
        case Result::Action::kCopy:
            SDL_SetClipboardText(chosen.value.c_str());
            break;
        case Result::Action::kPasteClip:
            clipboard_.paste(chosen.value);
            break;
        case Result::Action::kRunCommand:
            run_command(chosen.value);
            break;
    }
}

void App::run_command(std::string_view command) {
    if (command == commands::kQuit) {
        running_ = false;
    } else if (command == commands::kForgetCopies) {
        clipboard_.clear();
    } else if (command == commands::kAllowFiles) {
        platform::open_file_permission();
    }
}

bool App::change_look(std::string_view command) {
    if (command == commands::kDarkLook) {
        settings_.set_look(Look::kDark);
    } else if (command == commands::kLightLook) {
        settings_.set_look(Look::kLight);
    } else if (command == commands::kSystemLook) {
        settings_.set_look(Look::kSystem);
    } else {
        return false;
    }
    needs_draw_ = true;
    return true;
}

bool App::is_light() const {
    const Look look = settings_.settings().look;
    return look == Look::kLight ||
           (look == Look::kSystem && SDL_GetSystemTheme() == SDL_SYSTEM_THEME_LIGHT);
}

Theme App::theme() const { return theme_at(opened_minute_, sunrise_, is_light()); }

void App::draw() {
    needs_draw_ = false;
    const float density = SDL_GetWindowPixelDensity(window_.get());
    SurfacePtr picture = platform::create_picture(MenuView::picture_size(menu_, density));
    if (!picture || !view_->draw(*picture, menu_, theme(), density)) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Could not draw: %s", SDL_GetError());
        return;
    }
    SDL_SetWindowSize(window_.get(), MenuView::kWidth, MenuView::height(menu_));
    platform::set_picture(*window_, std::move(picture));
    platform::set_handle(*window_, view_->empty_part_of_box(menu_), [this] {
        menu_.edit([](Query& query) { query.move_right(Query::Step::kAll, false); });
        push_event(redraw_event_);
    });
    draw_backdrop();
}

void App::draw_backdrop() {
    const Uint64 now = SDL_GetTicks();
    const Theme colors = theme();
    next_frame_ = now + frame_time(colors.dots_speed);
    const bool drawn = platform::draw_backdrop(
        *window_, colors.background,
        dot_waves::picture_size({MenuView::kWidth, MenuView::height(menu_)}), dot_waves::kDotSize,
        [&](SDL_Surface& picture) {
            return dot_waves::draw(picture, colors.dots,
                                   static_cast<double>(now) / 1000 * colors.dots_speed);
        });
    if (!drawn) {
        SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Could not draw the dots: %s", SDL_GetError());
    }
}

}  // namespace mll
