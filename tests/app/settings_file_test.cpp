// Works in a folder of its own, next to the test.
#include "app/settings_file.hpp"

#include <sys/resource.h>

#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "check.hpp"

namespace fs = std::filesystem;
using mll::Settings;
using mll::SettingsFile;

namespace {

const fs::path kFolder = "settings_file_test_data";
const std::string kFolderName = kFolder.string() + "/";
const fs::path kFile = kFolder / "settings.txt";

void write(const std::string& text) { std::ofstream(kFile, std::ios::binary) << text; }

std::string read() {
    std::ifstream file(kFile, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

Settings defaults() { return mll::read_settings(mll::first_settings_text()); }

void start_empty() {
    fs::remove_all(kFolder);
    fs::create_directory(kFolder);
}

void test_life() {
    start_empty();
    SettingsFile file(kFolderName);
    CHECK(file.path() == kFile.string());
    CHECK(file.settings() == defaults());
    CHECK(!fs::exists(kFile));

    // The first time: the file appears, and says what already counts.
    CHECK(!file.refresh());
    CHECK(read() == mll::first_settings_text());
    CHECK(!file.refresh());

    write("clipboard_days = 30\nclipboard_skip = made up\n");
    CHECK(file.refresh());
    CHECK(file.settings().clipboard_days == 30);
    CHECK(file.settings().clipboard_skip.size() == 1);
    CHECK(!file.refresh());

    // Another note is a change of the file, but not of the settings.
    write("# hello\nclipboard_days = 30\nclipboard_skip = made up\n");
    CHECK(!file.refresh());

    // The same size, moments later.
    write("# hello\nclipboard_days = 31\nclipboard_skip = made up\n");
    CHECK(file.refresh());
    CHECK(file.settings().clipboard_days == 31);

    // An older file put back from a backup.
    write("clipboard_days = 32\n");
    fs::last_write_time(kFile, fs::file_time_type::clock::now() - std::chrono::years(1));
    CHECK(file.refresh());
    CHECK(file.settings().clipboard_days == 32);

    // An empty file is a choice; a deleted one comes back.
    write("");
    CHECK(file.refresh());
    CHECK(file.settings().clipboard_skip.empty());
    fs::remove(kFile);
    CHECK(file.refresh());
    CHECK(file.settings() == defaults());
    CHECK(read() == mll::first_settings_text());

    // The next start of the app finds the owner's file and leaves it alone.
    write("clipboard_history = no");
    SettingsFile next(kFolderName);
    CHECK(next.refresh());
    CHECK(!next.settings().clipboard_history);
    CHECK(read() == "clipboard_history = no");
}

void test_look() {
    using mll::Look;
    start_empty();
    write("# mine\nclipboard_days = 30\n");
    SettingsFile file(kFolderName);
    file.refresh();
    file.set_look(Look::kLight);
    CHECK(file.settings().look == Look::kLight && file.settings().clipboard_days == 30);
    CHECK(read() == "# mine\nclipboard_days = 30\nlook = light\n");
    CHECK(!file.refresh());
    SettingsFile next(kFolderName);
    CHECK(next.refresh() && next.settings() == file.settings());

    // Some people keep their settings in another place, with a link to it here.
    const fs::path real = kFolder / "real.txt";
    fs::rename(kFile, real);
    fs::create_symlink("real.txt", kFile);
    file.set_look(Look::kDark);
    CHECK(fs::is_symlink(kFile) && !fs::is_symlink(real));
    CHECK(read() == "# mine\nclipboard_days = 30\nlook = dark\n");

    // What cannot be saved counts until the app quits.
    fs::permissions(kFolder, fs::perms::owner_read | fs::perms::owner_exec);
    file.set_look(Look::kSystem);
    CHECK(file.settings().look == Look::kSystem);
    fs::permissions(kFolder, fs::perms::owner_all);
    CHECK(read() == "# mine\nclipboard_days = 30\nlook = dark\n");
}

void test_trouble() {
    // Cannot be read.
    start_empty();
    write("clipboard_days = 30");
    SettingsFile file(kFolderName);
    CHECK(file.refresh());
    write("clipboard_days = 7");
    fs::permissions(kFile, fs::perms::none);
    CHECK(!file.refresh());
    CHECK(file.settings().clipboard_days == 30 && file.settings().clipboard_history);
    SettingsFile unread(kFolderName);  // Nobody knows if the owner wants a clipboard history.
    CHECK(unread.refresh());
    CHECK(!unread.settings().clipboard_history);
    CHECK(!unread.refresh());
    fs::permissions(kFile, fs::perms::owner_all);
    CHECK(file.refresh() && unread.refresh());
    CHECK(file.settings().clipboard_days == 7);
    CHECK(unread.settings() == file.settings());

    // Cannot be written.
    fs::remove(kFile);
    fs::permissions(kFolder, fs::perms::owner_read | fs::perms::owner_exec);
    CHECK(!file.refresh());
    CHECK(!file.refresh());
    CHECK(file.settings().clipboard_days == 7);
    CHECK(!fs::exists(kFile));
    fs::permissions(kFolder, fs::perms::owner_all);
    CHECK(file.refresh());
    CHECK(file.settings() == defaults());
    CHECK(read() == mll::first_settings_text());

    // A folder has taken its place, or there is no folder at all.
    start_empty();
    fs::create_directory(kFile);
    SettingsFile blocked(kFolderName);
    CHECK(blocked.refresh());
    CHECK(!blocked.settings().clipboard_history);
    CHECK(fs::is_directory(kFile));
    fs::remove_all(kFolder);
    SettingsFile lost(kFolderName);
    CHECK(!lost.refresh());
    CHECK(lost.settings() == defaults());
    CHECK(!fs::exists(kFolder));
}

/// A full disk must not leave half a file: its missing lines would count as the owner's choice.
void test_full_disk() {
    start_empty();
    rlimit before = {};
    CHECK(getrlimit(RLIMIT_FSIZE, &before) == 0);
    rlimit tiny = before;
    tiny.rlim_cur = 100;
    std::signal(SIGXFSZ, SIG_IGN);
    CHECK(setrlimit(RLIMIT_FSIZE, &tiny) == 0);
    SettingsFile file(kFolderName);
    const bool changed = file.refresh();
    CHECK(setrlimit(RLIMIT_FSIZE, &before) == 0);
    CHECK(!changed);
    CHECK(file.settings() == defaults());
    CHECK(!fs::exists(kFile));
}

}  // namespace

int main() {
    test_life();
    test_look();
    test_trouble();
    test_full_disk();
    fs::remove_all(kFolder);
    return 0;
}
