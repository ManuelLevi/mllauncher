// Uses made-up icons.
#include "app/icon_keeper.hpp"

#include <atomic>
#include <chrono>
#include <string>
#include <thread>

#include "check.hpp"

namespace {

using namespace std::chrono_literals;
using mll::IconKeeper;

/// Takes the place of the system. Each icon has the size that was asked for.
struct System {
    std::atomic<int> loads = 0;
    std::atomic<int> news = 0;
    std::atomic<bool> is_stuck = false;

    IconKeeper make_keeper() {
        return IconKeeper(
            [this] { ++news; },
            [this](const mll::platform::IconRequest& icon) {
                while (is_stuck) {
                    std::this_thread::sleep_for(1ms);
                }
                std::this_thread::sleep_for(1ms);  // A real one takes at least this long.
                ++loads;
                return mll::SurfacePtr(
                    icon.path == "none"
                        ? nullptr
                        : SDL_CreateSurface(icon.size, icon.size, SDL_PIXELFORMAT_ARGB8888));
            });
    }

    void wait_for_news(int count) const {
        const auto end = std::chrono::steady_clock::now() + 30s;
        while (news < count) {
            CHECK(std::chrono::steady_clock::now() < end);
            std::this_thread::sleep_for(1ms);
        }
    }
};

void test_loading() {
    System system;
    IconKeeper keeper = system.make_keeper();
    CHECK(keeper.find({"a", 24}) == nullptr);
    system.wait_for_news(1);
    SDL_Surface* const icon = keeper.find({"a", 24});
    CHECK(icon != nullptr && icon->w == 24);
    CHECK(keeper.find({"a", 24}) == icon && system.loads == 1);

    // On a sharper screen, the same icon is another picture.
    CHECK(keeper.find({"a", 48}) == nullptr);
    system.wait_for_news(2);
    CHECK(keeper.find({"a", 48})->w == 48);

    // And so is its dark version.
    CHECK(keeper.find({"a", 48, true}) == nullptr);
    system.wait_for_news(3);
    CHECK(keeper.find({"a", 48, true}) != keeper.find({"a", 48, false}));

    // What the system has no icon for is only asked once.
    CHECK(keeper.find({"none", 24}) == nullptr);
    system.wait_for_news(4);
    CHECK(keeper.find({"none", 24}) == nullptr && keeper.find({"none", 24}) == nullptr);
    CHECK(system.loads == 4);

    keeper.forget();
    CHECK(keeper.find({"a", 24}) == nullptr);
    system.wait_for_news(5);
    CHECK(keeper.find({"a", 24}) != nullptr);
}

/// The menu asks for all its icons again each time that one arrives.
void test_drawing_again() {
    System system;
    IconKeeper keeper = system.make_keeper();
    constexpr int kRows = 8;
    const auto draw = [&] {
        int missing = 0;
        for (int row = 0; row < kRows; ++row) {
            missing += keeper.find({std::to_string(row), 24}) == nullptr ? 1 : 0;
        }
        return missing;
    };
    draw();
    for (int i = 1; i <= kRows; ++i) {
        system.wait_for_news(i);
        draw();
    }
    CHECK(draw() == 0);
    CHECK(system.loads == kRows);
}

/// The user types faster than the system loads.
void test_hurry() {
    System system;
    system.is_stuck = true;
    IconKeeper keeper = system.make_keeper();
    for (int i = 0; i < 1000; ++i) {
        CHECK(keeper.find({std::to_string(i), 24}) == nullptr);
    }
    system.is_stuck = false;
    system.wait_for_news(8);
    std::this_thread::sleep_for(20ms);
    // One that it was busy with, and the eight that are on the screen.
    CHECK(system.loads <= 9);
    for (int i = 992; i < 1000; ++i) {
        CHECK(keeper.find({std::to_string(i), 24}) != nullptr);
    }
}

void test_limit() {
    System system;
    IconKeeper keeper = system.make_keeper();
    constexpr int kMany = static_cast<int>(IconKeeper::kMaxIcons) + 10;
    for (int i = 0; i < kMany; ++i) {
        keeper.find({"often", 24});
        keeper.find({std::to_string(i), 24});
        system.wait_for_news(i + 2);
    }
    CHECK(keeper.find({"often", 24}) != nullptr);
    CHECK(keeper.find({std::to_string(kMany - 1), 24}) != nullptr);
    CHECK(keeper.find({"0", 24}) == nullptr);
}

}  // namespace

int main() {
    test_loading();
    test_drawing_again();
    test_hurry();
    test_limit();
    return 0;
}
