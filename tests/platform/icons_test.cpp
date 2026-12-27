// Asks the real system for some icons.
#include "platform/icons.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <span>
#include <string>

#include "check.hpp"

namespace {

constexpr int kSize = 48;

mll::SurfacePtr load(const std::string& path, bool dark = false) {
    mll::SurfacePtr icon = mll::platform::load_icon({path, kSize, dark});
    CHECK(icon != nullptr && icon->w == kSize && icon->h == kSize);
    int filled = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            Uint8 red = 0;
            Uint8 green = 0;
            Uint8 blue = 0;
            Uint8 alpha = 0;
            CHECK(SDL_ReadSurfacePixel(icon.get(), x, y, &red, &green, &blue, &alpha));
            CHECK(red <= alpha && green <= alpha && blue <= alpha);
            filled += alpha > 128 ? 1 : 0;
        }
    }
    CHECK(filled > kSize * kSize / 4 && filled < kSize * kSize);
    return icon;
}

/// The system does not always draw an icon with exactly the same colours.
bool same(const mll::SurfacePtr& a, const mll::SurfacePtr& b) {
    constexpr int kTolerance = 3;
    const auto bytes = [](const mll::SurfacePtr& icon) {
        return std::span(static_cast<const Uint8*>(icon->pixels),
                         static_cast<std::size_t>(icon->pitch) * kSize);
    };
    return std::ranges::equal(bytes(a), bytes(b), [](int left, int right) {
        return std::abs(left - right) <= kTolerance;
    });
}

}  // namespace

int main() {
    const mll::SurfacePtr app = load("/System/Library/CoreServices/Finder.app");
    const mll::SurfacePtr folder = load(std::filesystem::temp_directory_path().string());
    const mll::SurfacePtr text = load("/nowhere/made up.txt");
    const mll::SurfacePtr picture = load("/nowhere/made up.png");
    CHECK(!same(app, folder) && !same(folder, text) && !same(text, picture));
    CHECK(same(text, load("/nowhere/another one.txt")));
    // A link to an app is not followed, except where the system keeps its apps.
    const auto link = std::filesystem::current_path() / "icons_test.tmp.app";
    std::filesystem::remove(link);
    std::filesystem::create_symlink("/System/Library/CoreServices/Finder.app", link);
    CHECK(!same(load(link.string()), app));
    CHECK(same(load(link.string()), load("/nowhere/made up.app")));
    std::filesystem::remove(link);
    // Safari can be such a link. It looks like the app itself, without an arrow.
    const mll::SurfacePtr safari = load("/Applications/Safari.app");
    CHECK(!same(safari, load("/nowhere/made up.app")));
    CHECK(same(safari, load(std::filesystem::canonical("/Applications/Safari.app").string())));

    // Any app has an icon in both looks. Which ones have two is up to the system.
    load("/System/Library/CoreServices/Finder.app", true);

    for (const std::string odd : {"", "/", "/nowhere/no ending", "/nowhere/a.madeupending"}) {
        load(odd);
    }
    CHECK(mll::platform::load_icon({"broken \xC3.txt", kSize}) == nullptr);
    return 0;
}
