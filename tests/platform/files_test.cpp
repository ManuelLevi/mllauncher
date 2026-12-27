// Works in a folder of its own, next to the test, with a made-up home folder.
#include "platform/files.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "check.hpp"

int main() {
    namespace fs = std::filesystem;
    namespace platform = mll::platform;

    // The home folder can be a link, for example to another disk. Its guarded folders must have
    // the paths that a search meets, or macOS would ask the user about each of them.
    const fs::path root = fs::canonical(fs::current_path()) / "files_test.tmp";
    fs::remove_all(root);
    fs::create_directories(root / "real home/Desktop");
    fs::create_directory_symlink(root / "real home", root / "home");
    setenv("CFFIXED_USER_HOME", (root / "home").c_str(), 1);  // The home folder, for the system.
    const std::string home = (root / "real home").string();
    CHECK(platform::home_folder() == home);
    const auto guarded = platform::guarded_folders();
    CHECK(std::ranges::contains(guarded, home + "/Desktop"));
    CHECK(std::ranges::all_of(
        guarded, [&](const std::string& folder) { return folder.starts_with(home + "/"); }));

    CHECK(platform::real_folder((root / "home/Desktop").string()) == home + "/Desktop");
    CHECK(!platform::real_folder((root / "nowhere").string()));
    fs::remove_all(root);
    return 0;
}
