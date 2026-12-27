#pragma once

#include <SDL3/SDL.h>

#include <string>

#include "core/settings.hpp"

namespace mll {

/// The settings, kept in a text file that the owner edits by hand. Only the look can be changed in
/// the menu too.
class SettingsFile {
  public:
    /// `data_folder` must exist and end with "/".
    explicit SettingsFile(std::string data_folder);

    /// Reads the file if it changed, and creates it if there is none. Returns true if the settings
    /// are different from before. Costs almost nothing when the file is the same.
    bool refresh();

    /// Changes the look, also in the file, where all else stays as it is.
    void set_look(Look look);

    /// The defaults until the first refresh(). While the file cannot be read, the last ones that
    /// could; if there are none, without the clipboard history.
    [[nodiscard]] const Settings& settings() const { return settings_; }
    [[nodiscard]] const std::string& path() const { return path_; }

  private:
    void create() const;

    std::string path_;
    Settings settings_ = read_settings(first_settings_text());
    SDL_Time time_ = 0;
    Uint64 size_ = 0;
    bool was_read_ = false;
};

}  // namespace mll
