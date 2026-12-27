#include "app/icon_keeper.hpp"

#include <algorithm>
#include <utility>

#include "core/menu.hpp"
#include "platform/files.hpp"

namespace mll {

IconKeeper::IconKeeper(std::function<void()> on_new, Load load)
    : on_new_(std::move(on_new)), load_(std::move(load)), worker_([this] { work(); }) {}

IconKeeper::~IconKeeper() {
    {
        const std::lock_guard lock(lock_);
        stop_ = true;
    }
    changed_.notify_one();
    worker_.join();
}

SDL_Surface* IconKeeper::find(const platform::IconRequest& request) {
    take_loaded();
    if (const auto found = icons_.find(request); found != icons_.end()) {
        found->second.last_use = ++uses_;
        return found->second.picture.get();
    }
    {
        const std::lock_guard lock(lock_);
        // It may have arrived just now. Then its news are on the way too.
        if (loading_ == request || loaded_.contains(request)) {
            return nullptr;
        }
        std::erase(wanted_, request);
        wanted_.push_back(request);
        // Older ones are not on the screen any more.
        if (wanted_.size() > Menu::kMaxResults) {
            wanted_.erase(wanted_.begin());
        }
    }
    changed_.notify_one();
    return nullptr;
}

void IconKeeper::forget() {
    take_loaded();
    icons_.clear();
}

void IconKeeper::take_loaded() {
    std::map<platform::IconRequest, SurfacePtr> loaded;
    {
        const std::lock_guard lock(lock_);
        loaded.swap(loaded_);
    }
    for (auto& [request, picture] : loaded) {
        icons_[request] = {.picture = std::move(picture), .last_use = ++uses_};
    }
    while (icons_.size() > kMaxIcons) {
        icons_.erase(std::ranges::min_element(
            icons_, {}, [](const auto& entry) { return entry.second.last_use; }));
    }
}

void IconKeeper::work() {
    platform::refuse_downloads();
    std::unique_lock lock(lock_);
    while (true) {
        changed_.wait(lock, [this] { return stop_ || !wanted_.empty(); });
        if (stop_) {
            return;
        }
        const platform::IconRequest request = wanted_.front();  // From the top of the list down.
        wanted_.erase(wanted_.begin());
        loading_ = request;
        lock.unlock();
        SurfacePtr picture = load_(request);
        lock.lock();
        loaded_[request] = std::move(picture);
        loading_.reset();
        lock.unlock();
        on_new_();
        lock.lock();
    }
}

}  // namespace mll
