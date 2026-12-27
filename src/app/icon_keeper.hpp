#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "platform/icons.hpp"

namespace mll {

/// The icons of the apps and files in the list. Loads them on a thread of its
/// own, so that the menu never waits for one, and keeps the last used ones.
class IconKeeper {
  public:
    using Load = std::function<SurfacePtr(const platform::IconRequest& icon)>;

    static constexpr std::size_t kMaxIcons = 64;  ///< About 9 KB each.

    /// Calls `on_new` each time an icon arrives, on another thread.
    explicit IconKeeper(std::function<void()> on_new, Load load = platform::load_icon);
    ~IconKeeper();
    IconKeeper(const IconKeeper&) = delete;
    IconKeeper& operator=(const IconKeeper&) = delete;

    /// If the icon is not there yet, nullptr, and it starts to load. Valid until the next call.
    SDL_Surface* find(const platform::IconRequest& request);

    /// Loads all icons again when they are needed, because some may have changed.
    void forget();

  private:
    struct Icon {
        SurfacePtr picture;  ///< Empty if the system has none.
        std::uint64_t last_use = 0;
    };

    void work();
    void take_loaded();

    std::map<platform::IconRequest, Icon> icons_;
    std::uint64_t uses_ = 0;

    // Shared with the thread.
    std::mutex lock_;
    std::condition_variable changed_;
    std::vector<platform::IconRequest> wanted_;  ///< The newest last.
    std::optional<platform::IconRequest> loading_;
    std::map<platform::IconRequest, SurfacePtr> loaded_;
    bool stop_ = false;

    std::function<void()> on_new_;
    Load load_;
    std::thread worker_;
};

}  // namespace mll
