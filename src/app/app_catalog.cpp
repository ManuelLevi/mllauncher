#include "app/app_catalog.hpp"

#include <system_error>
#include <utility>

#include "core/menu.hpp"
#include "platform/apps.hpp"

namespace mll {

AppCatalog::AppCatalog(std::vector<Findable> commands)
    : commands_(std::move(commands)), index_(commands_) {}

AppCatalog::FolderTimes AppCatalog::folder_times() {
    FolderTimes times;
    for (const std::filesystem::path& folder : platform::app_folders()) {
        std::error_code error;
        const auto time = std::filesystem::last_write_time(folder, error);
        if (!error) {
            times[folder] = time;
        }
    }
    return times;
}

bool AppCatalog::refresh() {
    FolderTimes times = folder_times();
    if (times == times_) {
        return false;
    }
    times_ = std::move(times);
    std::vector<Findable> items = platform::installed_apps();
    items.insert(items.end(), commands_.begin(), commands_.end());
    index_ = NameIndex(std::move(items));
    return true;
}

std::vector<Result> AppCatalog::find(std::string_view query) const {
    return index_.find(query, Menu::kMaxResults);
}

std::optional<Result> AppCatalog::app_at(const std::string& path) const {
    namespace fs = std::filesystem;
    const auto found = index_.find_first([&](const Result& app) { return app.value == path; });
    if (found) {
        return found;
    }
    // Safari is not really where the system shows it.
    const fs::path name = fs::path(path).filename();
    return index_.find_first([&](const Result& app) {
        std::error_code ignored;
        return fs::path(app.value).filename() == name && fs::equivalent(app.value, path, ignored);
    });
}

}  // namespace mll
