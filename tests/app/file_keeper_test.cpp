// Works on a small made-up home folder, inside the folder it runs in.
#include "app/file_keeper.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using mll::FileKeeper;
using Names = std::vector<std::string>;

void write(const fs::path& path, const std::string& text = "") {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << text;
}

/// "folder/name" of every result, in order of the alphabet.
Names find(const FileKeeper& keeper, const std::string& query) {
    Names names;
    for (const mll::Result& result : keeper.find(query)) {
        CHECK(result.action == mll::Result::Action::kOpen);
        CHECK(result.value.ends_with("/" + result.title));
        names.push_back(result.detail + "/" + result.title);
    }
    std::ranges::sort(names);
    return names;
}

/// Changes take a moment to arrive.
bool soon(const std::function<bool()>& test) {
    const auto end = std::chrono::steady_clock::now() + 30s;
    while (!test()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(20ms);
    }
    return true;
}

bool soon_finds(const FileKeeper& keeper, const std::string& query, const Names& expected) {
    return soon([&] { return find(keeper, query) == expected; });
}

struct Place {
    fs::path root = fs::canonical(fs::current_path()) / "file_keeper_test.tmp";
    fs::path home = root / "home";
    fs::path data = root / "data";
    FileKeeper::Choice choice = {.folders = {home.string()}, .skip = {"node_modules"}};

    Place() {
        if (fs::exists(data)) {
            fs::permissions(data, fs::perms::owner_all);  // A failed test can leave it locked.
        }
        fs::remove_all(root);
        fs::create_directories(home);
        fs::create_directories(data);
    }
    ~Place() { fs::remove_all(root); }
    Place(const Place&) = delete;
    Place& operator=(const Place&) = delete;

    [[nodiscard]] FileKeeper make_keeper() const { return FileKeeper(data.string() + "/"); }
    [[nodiscard]] fs::path index_file() const { return data / "files.index"; }
};

void test_avoided_folders(const Place& place) {
    write(place.home / "Desktop/secret plan.txt");
    write(place.home / "Desktop/deep/secret map.txt");
    write(place.home / "work/secret list.txt");
    FileKeeper::Choice choice = place.choice;
    choice.avoid = {(place.home / "Desktop").string()};
    {
        FileKeeper keeper = place.make_keeper();
        keeper.configure(choice);
        CHECK(soon_finds(keeper, "secret", {"~/work/secret list.txt"}));
        CHECK(soon_finds(keeper, "desktop", {"~/Desktop"}));  // Its name is no secret.
        // News from it does not come in either.
        write(place.home / "Desktop/secret song.mp3");
        write(place.home / "work/secret song.txt");
        CHECK(soon_finds(keeper, "secret song", {"~/work/secret song.txt"}));
        // The user can still choose it, also without a restart.
        choice.folders.push_back((place.home / "Desktop").string());
        keeper.configure(choice);
        CHECK(soon([&] { return find(keeper, "secret").size() == 5; }));
    }
    // Once nothing has to be avoided, the old index is not enough.
    FileKeeper keeper = place.make_keeper();
    keeper.configure(place.choice);
    CHECK(soon([&] { return find(keeper, "secret").size() == 5; }));
}

void test_what_is_left_out(const Place& place) {
    write(place.home / "Documents/report one.txt");
    write(place.home / "Documents/.report");
    write(place.home / ".hidden/report.txt");
    write(place.home / "Library/report.txt");
    write(place.home / "Projects/Library/report two.txt");
    write(place.home / "Projects/node_modules/report.js");
    write(place.home / "Projects/Report.app/Contents/report.txt");
    write(place.home / "Projects/Trip.photoslibrary/report.jpg");
    fs::create_directory_symlink(place.home / "Documents", place.home / "Report link");

    FileKeeper keeper = place.make_keeper();
    CHECK(find(keeper, "report").empty());
    keeper.configure(place.choice);
    CHECK(soon_finds(keeper, "report",
                     {"~/Documents/report one.txt", "~/Projects/Library/report two.txt",
                      "~/Projects/Report.app", "~/Report link"}));
    CHECK((find(keeper, "library") ==
           Names{"~/Library", "~/Projects/Library", "~/Projects/Trip.photoslibrary"}));
    CHECK((find(keeper, "node modules") == Names{"~/Projects/node_modules"}));
    CHECK((find(keeper, "trip") == Names{"~/Projects/Trip.photoslibrary"}));
    CHECK(find(keeper, "hidden").empty());
    CHECK(find(keeper, "r").empty());
    CHECK(keeper.find("report one").front().value ==
          (place.home / "Documents/report one.txt").string());
    CHECK(!fs::exists(place.index_file().string() + ".new"));

    // Another choice. A folder inside another one counts once.
    FileKeeper::Choice other = place.choice;
    other.skip = {"Library"};
    other.folders.push_back((place.home / "Projects").string());
    other.folders.push_back((place.home / ".hidden").string());
    other.folders.push_back((place.home / "nowhere").string());
    keeper.configure(other);
    CHECK(soon_finds(keeper, "report",
                     {"~/.hidden/report.txt", "~/Documents/report one.txt", "~/Projects/Report.app",
                      "~/Projects/node_modules/report.js", "~/Report link"}));
    keeper.configure({});
    CHECK(soon([&] { return find(keeper, "report").empty(); }));
    CHECK(soon([&] { return !fs::exists(place.index_file()); }));
}

void test_changes(const Place& place) {
    FileKeeper keeper = place.make_keeper();
    keeper.configure(place.choice);
    CHECK(soon([&] { return !find(keeper, "report").empty(); }));

    write(place.home / "Documents/new budget.xlsx");
    write(place.home / "Documents/deep/er/budget old.xlsx");
    CHECK(soon_finds(keeper, "budget",
                     {"~/Documents/deep/er/budget old.xlsx", "~/Documents/new budget.xlsx"}));

    // Gone at once.
    fs::remove(place.home / "Documents/new budget.xlsx");
    CHECK((find(keeper, "budget") == Names{"~/Documents/deep/er/budget old.xlsx"}));

    // A folder gets another name, and another folder takes its place.
    write(place.home / "Documents/other/budget new.xlsx");
    CHECK(soon([&] { return find(keeper, "budget").size() == 2; }));
    fs::rename(place.home / "Documents/deep", place.home / "Documents/deepest");
    fs::rename(place.home / "Documents/other", place.home / "Documents/deep");
    CHECK(
        soon_finds(keeper, "budget",
                   {"~/Documents/deep/budget new.xlsx", "~/Documents/deepest/er/budget old.xlsx"}));
    fs::remove_all(place.home / "Documents/deepest");
    CHECK((find(keeper, "budget") == Names{"~/Documents/deep/budget new.xlsx"}));

    // Still nothing from folders to leave out.
    write(place.home / "Projects/node_modules/budget/budget.js");
    write(place.home / "Projects/.git/budget");
    write(place.home / "Projects/budget last.txt");
    CHECK(soon_finds(keeper, "budget",
                     {"~/Documents/deep/budget new.xlsx", "~/Projects/budget last.txt"}));
}

/// A good index without any names, that says it is up to date in another history of changes.
void replace_by_empty_index(const Place& place) {
    const auto label = [&] {
        const auto file = mll::platform::MappedFile::open(place.index_file().string());
        CHECK(file.has_value());
        return mll::FileIndex::open(file->bytes())->label();
    }();
    std::ofstream file(place.index_file(), std::ios::binary);
    mll::FileIndexWriter writer({place.home.string()}, [&](std::string_view bytes) {
        file << bytes;
        return file.good();
    });
    while (!writer.done()) {
        writer.add({});
    }
    CHECK(writer.finish({label.rules, label.history + 1, label.last_change}));
    file.close();
    // The system always knows the changes since tomorrow, so only the other history counts.
    fs::last_write_time(place.index_file(), fs::file_time_type::clock::now() + 24h);
}

void test_next_start(const Place& place) {
    // The changes while nobody was looking, without reading everything again.
    const auto written = fs::last_write_time(place.index_file());
    // After a crash the system can start to count changes again. For the next hour the keeper is
    // then right to read everything.
    const bool is_new_history = !mll::platform::knows_changes_since(
        place.home.string(), std::chrono::system_clock::now() - 65min);
    write(place.home / "Documents/budget later.txt");
    fs::remove_all(place.home / "Documents/deep");
    {
        FileKeeper keeper = place.make_keeper();
        keeper.configure(place.choice);
        CHECK(soon_finds(keeper, "budget",
                         {"~/Documents/budget later.txt", "~/Projects/budget last.txt"}));
        CHECK(is_new_history || fs::last_write_time(place.index_file()) == written);
    }

    // The changes go into an old index file.
    {
        FileKeeper keeper = place.make_keeper();
        keeper.configure(place.choice);
        const Names expected = {"~/Documents/budget later.txt", "~/Projects/budget last.txt"};
        CHECK(soon_finds(keeper, "budget", expected));
        const auto long_ago = fs::file_time_type::clock::now() - 48h;
        fs::last_write_time(place.index_file(), long_ago);
        write(place.home / "Documents/something else.txt");
        CHECK(soon_finds(keeper, "something", {"~/Documents/something else.txt"}));
        CHECK(soon([&] { return fs::last_write_time(place.index_file()) != long_ago; }));
        CHECK(soon_finds(keeper, "budget", expected));
        CHECK(soon_finds(keeper, "something", {"~/Documents/something else.txt"}));
    }

    // The system has forgotten the changes since then: read everything again. Until that is done,
    // which is never while the disk is full, the old names are better than none.
    write(place.home / "Documents/something more.txt");
    fs::last_write_time(place.index_file(), fs::file_time_type::clock::now() - 24h * 365);
    fs::permissions(place.data, fs::perms::owner_read | fs::perms::owner_exec);
    {
        FileKeeper keeper = place.make_keeper();
        keeper.configure(place.choice);
        CHECK(soon_finds(keeper, "budget",
                         {"~/Documents/budget later.txt", "~/Projects/budget last.txt"}));
    }
    fs::permissions(place.data, fs::perms::owner_all);
    {
        const auto old = fs::last_write_time(place.index_file());
        FileKeeper keeper = place.make_keeper();
        keeper.configure(place.choice);
        CHECK(soon([&] { return fs::last_write_time(place.index_file()) != old; }));
        CHECK(soon_finds(keeper, "something",
                         {"~/Documents/something else.txt", "~/Documents/something more.txt"}));
    }

    // The system started to count changes again, so the number in the file says nothing.
    replace_by_empty_index(place);
    {
        FileKeeper keeper = place.make_keeper();
        keeper.configure(place.choice);
        CHECK(soon_finds(keeper, "budget",
                         {"~/Documents/budget later.txt", "~/Projects/budget last.txt"}));
    }

    // An index file that is cut, damaged, empty or something else.
    const auto size = fs::file_size(place.index_file());
    const std::vector<std::function<void()>> accidents = {
        [&] { fs::resize_file(place.index_file(), size / 2); },
        [&] { fs::resize_file(place.index_file(), 0); },
        [&] {
            std::fstream file(place.index_file(), std::ios::in | std::ios::out | std::ios::binary);
            file.seekp(20);
            file.put('#');
        },
        [&] { write(place.index_file(), std::string(5000, 'x')); },
        [&] { fs::remove(place.index_file()); },
    };
    for (const auto& accident : accidents) {
        accident();
        FileKeeper keeper = place.make_keeper();
        keeper.configure(place.choice);
        CHECK(soon_finds(keeper, "budget",
                         {"~/Documents/budget later.txt", "~/Projects/budget last.txt"}));
        CHECK(fs::file_size(place.index_file()) > 0);
    }
}

void test_trouble(const Place& place) {
    // Stopping in the middle of anything is quick.
    for (const auto wait : {0ms, 1ms, 5ms, 30ms}) {
        fs::remove(place.index_file());
        const auto start = std::chrono::steady_clock::now();
        {
            FileKeeper keeper = place.make_keeper();
            keeper.configure(place.choice);
            keeper.configure({.folders = {place.root.string()}, .skip = {}});
            std::this_thread::sleep_for(wait);
        }
        CHECK(std::chrono::steady_clock::now() - start < 1s);
    }

    // Nowhere to write the index, and nothing to read.
    FileKeeper no_data((place.root / "nowhere").string() + "/");
    no_data.configure(place.choice);
    FileKeeper no_folder = place.make_keeper();
    no_folder.configure({.folders = {(place.root / "nowhere").string()}, .skip = {}});
    std::this_thread::sleep_for(100ms);
    CHECK(find(no_data, "budget").empty());
    CHECK(find(no_folder, "budget").empty());
}

}  // namespace

int main() {
    const Place place;
    setenv("CFFIXED_USER_HOME", place.home.c_str(), 1);  // The home folder, for the system.
    test_what_is_left_out(place);
    test_avoided_folders(place);
    test_changes(place);
    test_next_start(place);
    test_trouble(place);
    return 0;
}
