#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/name_index.hpp"

namespace mll {

/// The installed apps and the menu's own commands, ready to search together.
class AppCatalog {
  public:
    explicit AppCatalog(std::vector<Findable> commands);

    /// Reads the apps again if one was added, removed or updated since the last time.
    /// Returns false if not.
    bool refresh();

    [[nodiscard]] std::vector<Result> find(std::string_view query) const;

    /// The app at a path, also if the system knows it by another path.
    [[nodiscard]] std::optional<Result> app_at(const std::string& path) const;

  private:
    using FolderTimes = std::map<std::filesystem::path, std::filesystem::file_time_type>;
    static FolderTimes folder_times();

    std::vector<Findable> commands_;
    NameIndex index_;
    FolderTimes times_;
};

}  // namespace mll
