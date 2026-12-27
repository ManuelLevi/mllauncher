#pragma once

#include <SDL3/SDL.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "app/app_catalog.hpp"
#include "app/clipboard_keeper.hpp"
#include "app/file_keeper.hpp"
#include "app/icon_keeper.hpp"
#include "app/menu_place.hpp"
#include "app/rates_keeper.hpp"
#include "app/recent_apps.hpp"
#include "app/settings_file.hpp"
#include "core/menu.hpp"
#include "features/time_zones/time_converter.hpp"
#include "ui/menu_view.hpp"

namespace mll {

/// Owns the window and turns keys and clicks into menu actions.
/// Sleeps whenever nothing happens.
class App {
  public:
    App();
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    /// Returns false on failure; SDL_GetError() has the reason.
    bool init();
    void run();

  private:
    /// Waits for an event, or until the backdrop must move.
    bool wait(SDL_Event& event) const;
    void handle(const SDL_Event& event);
    void handle_key(const SDL_KeyboardEvent& key);
    /// Returns false if it is not one of ours.
    bool handle_shortcut(SDL_Keycode key);
    void handle_press(const SDL_MouseButtonEvent& press);
    void handle_motion(const SDL_MouseMotionEvent& motion);

    void show();
    void hide();
    void place();
    void remember_place();
    void copy() const;
    void paste();
    /// Runs what is selected, or only shows where it is.
    void run_chosen(bool in_folder = false);
    void run_command(std::string_view command);
    /// Returns false if it is another command.
    bool change_look(std::string_view command);
    [[nodiscard]] bool is_light() const;
    [[nodiscard]] Theme theme() const;
    void draw();
    void draw_backdrop();

    void add_sources();
    /// The apps that were used last, without the one the user is in.
    [[nodiscard]] std::vector<Result> last_apps() const;
    void apply_settings();
    void update_rates();

    struct WindowDeleter {
        void operator()(SDL_Window* window) const { SDL_DestroyWindow(window); }
    };

    std::unique_ptr<SDL_Window, WindowDeleter> window_;
    std::unique_ptr<IconKeeper> icons_;
    std::optional<MenuView> view_;

    struct CursorDeleter {
        void operator()(SDL_Cursor* cursor) const { SDL_DestroyCursor(cursor); }
    };
    std::unique_ptr<SDL_Cursor, CursorDeleter> text_cursor_;

    std::string data_folder_;
    SettingsFile settings_;
    MenuPlace place_;
    AppCatalog apps_;
    RecentApps recent_;
    ClipboardKeeper clipboard_;
    FileKeeper files_;
    RatesKeeper rates_;
    TimeConverter times_;
    Menu menu_;

    SDL_Point opened_at_ = {};
    Uint32 hotkey_event_ = 0;
    Uint32 rates_event_ = 0;
    Uint32 redraw_event_ = 0;
    bool running_ = true;
    bool visible_ = false;
    bool needs_draw_ = false;
    bool selects_with_mouse_ = false;
    int opened_minute_ = 0;  ///< Since midnight. The colours and speed stay until it closes.
    int sunrise_ = 0;        ///< Also since midnight.
    bool moves_ = false;     ///< Whether the backdrop moves.
    Uint64 next_frame_ = 0;  ///< When it moves next, in SDL's milliseconds.
};

}  // namespace mll
