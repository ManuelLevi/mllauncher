// Asks the real system which apps there are, and uses a made-up home folder. Opens nothing.
#include "app/app_catalog.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "check.hpp"

namespace fs = std::filesystem;
using mll::Result;

namespace {

/// Apps come and go while the menu runs, also in a folder inside the app folders.
void test_changes() {
    const fs::path home = fs::current_path() / "app_catalog_test.tmp";
    fs::remove_all(home);
    fs::create_directories(home / "Applications/Games/Old Made-up Game.app");
    setenv("CFFIXED_USER_HOME", home.c_str(), 1);  // The home folder, for the system.

    mll::AppCatalog apps({});
    apps.refresh();
    CHECK(apps.find("old made-up game").size() == 1);
    CHECK(apps.find("new made-up game").empty());
    fs::create_directory(home / "Applications/Games/New Made-up Game.app");
    CHECK(apps.refresh() && !apps.refresh());
    CHECK(apps.find("new made-up game").size() == 1);
    fs::remove(home / "Applications/Games/Old Made-up Game.app");
    apps.refresh();
    CHECK(apps.find("old made-up game").empty());
    fs::remove_all(home);
}

}  // namespace

int main() {
    test_changes();

    mll::AppCatalog apps({{.result = {.title = "Made-up command", .detail = "", .value = "made up"},
                           .other_name = ""}});
    CHECK(apps.find("made-up command").size() == 1);
    CHECK(apps.find("finder").empty());
    apps.refresh();
    CHECK(apps.find("made-up command").front().value == "made up");
    CHECK(std::ranges::any_of(apps.find("finder"),
                              [](const Result& app) { return app.value.ends_with("Finder.app"); }));

    CHECK(!apps.app_at("/nowhere/Made Up.app"));
    CHECK(!apps.app_at(""));

    // On many Macs, Safari is a link where people see it, and runs from another place.
    const auto found = apps.find("safari");
    const auto safari = std::ranges::find_if(
        found, [](const Result& app) { return app.value.ends_with("/Safari.app"); });
    CHECK(safari != found.end());
    CHECK(apps.app_at(safari->value)->title == safari->title);
    const std::string real = fs::canonical(safari->value).string();
    CHECK(apps.app_at(real)->value == safari->value);
    return 0;
}
