#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "core/name_index.hpp"

namespace mll::platform {

/// The folders where the system keeps apps, and the folders in them, such as
/// /Applications/Utilities. Some may not exist.
std::vector<std::filesystem::path> app_folders();

/// Every app that is directly in one of `app_folders()`.
std::vector<Findable> installed_apps();

/// The paths of the open apps that have a Dock icon, the last opened one first.
std::vector<std::string> open_apps();

/// The path of the app that the user is in, or "".
std::string app_in_front();

/// From now on, calls `on_use` (on the main thread) with the path of each app
/// that comes to the front.
void watch_used_apps(std::function<void(const std::string& path)> on_use);

/// Opens an app, a folder or a file, like a double click on it.
void open(const std::string& path);

/// Shows an app, a folder or a file in its folder.
void show_in_folder(const std::string& path);

/// The system's interface font.
std::filesystem::path ui_font();

}  // namespace mll::platform
