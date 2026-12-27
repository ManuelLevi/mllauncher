# Linux

Nothing here yet. mllauncher runs on macOS only for now.

To support Linux, write the functions in the headers of `..` here, using the same
file names as `../macos`:

- `menu_window.cpp`: `create_menu_window`, `set_handle`, `create_picture`, `set_picture`,
  `draw_backdrop`, `clear_pictures`, `wants_less_motion`
- `hotkey.cpp`: `register_hotkey`
- `icons.cpp`: `load_icon`
- `apps.cpp`: `app_folders`, `installed_apps`, `open_apps`, `app_in_front`, `watch_used_apps`,
  `open`, `show_in_folder`, `ui_font`
- `time_zones.cpp`: `zones`, `place_of_zone`
- `download.cpp`: `download`
- `login.cpp`: all of `../login.hpp`
- `clipboard.cpp`: all of `../clipboard.hpp`
- `files.cpp`: all of `../files.hpp`

Then pick the folder in `CMakeLists.txt`. The rest of the code stays the same.

Check first whether the computer uses Wayland. It can stop apps from using a
global shortcut, choosing where their window opens, or watching the clipboard.
