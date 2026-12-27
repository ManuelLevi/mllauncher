#include "app/settings_file.hpp"

#include <filesystem>
#include <string_view>
#include <system_error>
#include <utility>

#include "app/text_file.hpp"
#include "platform/files.hpp"

namespace mll {

SettingsFile::SettingsFile(std::string data_folder)
    : path_(std::move(data_folder) + "settings.txt") {}

bool SettingsFile::refresh() {
    SDL_PathInfo info = {};
    if (!SDL_GetPathInfo(path_.c_str(), &info)) {
        create();
        if (!SDL_GetPathInfo(path_.c_str(), &info)) {
            info = {};
        }
    }
    if (info.modify_time == time_ && info.size == size_) {
        return false;
    }
    time_ = info.modify_time;
    size_ = info.size;
    Settings settings = settings_;
    if (const auto text = read_text_file(path_)) {
        settings = read_settings(*text);
        was_read_ = true;
    } else {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not read the settings: %s",
                    SDL_GetError());
        time_ = 0;  // Try again next time.
        // The owner may have said no to this one.
        settings.clipboard_history = settings.clipboard_history && was_read_;
    }
    if (settings == settings_) {
        return false;
    }
    settings_ = std::move(settings);
    return true;
}

void SettingsFile::set_look(Look look) {
    settings_.look = look;
    const auto text = read_text_file(path_);
    std::error_code error;
    // Behind a link, change the real file.
    const std::filesystem::path real = std::filesystem::canonical(path_, error);
    if (text && !error) {
        platform::NewFile file(real.string());
        if (file.append(with_look(*text, look)) && file.keep()) {
            return;
        }
    }
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not save the look in the settings");
}

void SettingsFile::create() const {
    const std::string_view text = first_settings_text();
    const bool saved = SDL_SaveFile(path_.c_str(), text.data(), text.size());
    // On a full disk SDL can say "saved" and leave half a file. Its missing lines would count as
    // the owner's choice, so look at the size and rather have no file.
    SDL_PathInfo info = {};
    const bool exists = SDL_GetPathInfo(path_.c_str(), &info);
    if (saved && exists && info.size == text.size()) {
        return;
    }
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not create the settings file");
    if (exists) {
        SDL_RemovePath(path_.c_str());
    }
}

}  // namespace mll
