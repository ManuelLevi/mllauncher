// Works in a folder of its own, next to the test.
#include "app/recent_apps.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"

namespace fs = std::filesystem;
using mll::RecentApps;
using Paths = std::vector<std::string>;

namespace {

const fs::path kFolder = "recent_apps_test_data";
const fs::path kFile = kFolder / "recent-apps.txt";

RecentApps make() { return RecentApps(kFolder.string() + "/"); }

Paths read(const std::string& text) {
    std::ofstream(kFile, std::ios::binary) << text;
    RecentApps apps = make();
    apps.load();
    return apps.paths();
}

}  // namespace

int main() {
    fs::remove_all(kFolder);
    fs::create_directories(kFolder);

    RecentApps apps = make();
    apps.load();
    CHECK(apps.paths().empty());
    apps.save();
    CHECK(!fs::exists(kFile));  // Nothing to save.

    apps.add("/A.app");
    apps.add("/B b.app");
    apps.add("/A.app");
    apps.add("");
    apps.add("no path");
    apps.add("/two\nlines.app");
    CHECK((apps.paths() == Paths{"/A.app", "/B b.app"}));
    apps.save();
    RecentApps next = make();
    next.load();
    CHECK(next.paths() == apps.paths());

    // The same app again needs no writing.
    fs::remove(kFile);
    apps.add("/A.app");
    apps.save();
    CHECK(!fs::exists(kFile));

    for (int i = 0; i < 100; ++i) {
        apps.add("/" + std::to_string(i) + ".app");
    }
    CHECK(apps.paths().size() == 20 && apps.paths().front() == "/99.app");

    CHECK((read("/A.app\n\n/A.app\nnonsense\n/B.app") == Paths{"/A.app", "/B.app"}));
    CHECK(read(std::string("\0\xFF\n\r\n", 5)).empty());

    // A folder that is not there: nothing is lost, only not saved.
    RecentApps nowhere("nowhere/at all/");
    nowhere.load();
    nowhere.add("/A.app");
    nowhere.save();
    CHECK(nowhere.paths().size() == 1);

    fs::remove_all(kFolder);
}
