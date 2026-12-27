#include "app/recent_apps.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <utility>

#include "app/text_file.hpp"

namespace mll {
namespace {

/// More than the menu shows, because some may be gone by then.
constexpr std::size_t kMaxApps = 20;

}  // namespace

RecentApps::RecentApps(const std::string& data_folder) : file_(data_folder + "recent-apps.txt") {}

void RecentApps::load() {
    const std::string text = read_text_file(file_).value_or("");
    paths_.clear();
    std::string_view rest = text;
    while (!rest.empty() && paths_.size() < kMaxApps) {
        const std::string_view line = rest.substr(0, rest.find('\n'));
        if (line.starts_with('/') && !std::ranges::contains(paths_, line)) {
            paths_.emplace_back(line);
        }
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));
    }
    is_saved_ = true;
}

void RecentApps::save() {
    if (is_saved_) {
        return;
    }
    std::string text;
    for (const std::string& path : paths_) {
        text.append(path).append(1, '\n');
    }
    is_saved_ = SDL_SaveFile(file_.c_str(), text.data(), text.size());
    if (!is_saved_) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not save the last used apps: %s",
                    SDL_GetError());
    }
}

void RecentApps::add(std::string_view path) {
    const bool is_one_line = path.starts_with('/') && !path.contains('\n');
    if (!is_one_line || (!paths_.empty() && paths_.front() == path)) {
        return;
    }
    std::string added(path);
    std::erase(paths_, added);
    paths_.insert(paths_.begin(), std::move(added));
    paths_.resize(std::min(paths_.size(), kMaxApps));
    is_saved_ = false;
}

}  // namespace mll
