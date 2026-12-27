#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace mll {

/// The apps that the user worked with last, also after a restart. Kept in a
/// text file, on this computer only.
class RecentApps {
  public:
    /// `data_folder` ends with "/".
    explicit RecentApps(const std::string& data_folder);

    /// Reads the list saved last time, if there is one.
    void load();
    /// Does nothing if the list is still the same.
    void save();

    /// Puts an app at the start of the list.
    void add(std::string_view path);

    /// The last one first.
    [[nodiscard]] const std::vector<std::string>& paths() const { return paths_; }

  private:
    std::string file_;
    std::vector<std::string> paths_;
    bool is_saved_ = true;
};

}  // namespace mll
