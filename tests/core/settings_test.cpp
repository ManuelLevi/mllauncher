#include "core/settings.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using mll::read_settings;
using mll::Settings;
using Words = std::vector<std::string>;

namespace {

/// The settings when the text says nothing.
Settings nothing_said() {
    Settings settings;
    settings.file_folders = {"~"};
    return settings;
}

void test_first_text() {
    Settings defaults;
    defaults.clipboard_skip = {"password", "PRIVATE KEY"};
    defaults.file_folders = {"~"};
    defaults.file_skip = {"node_modules", "__pycache__", "site-packages"};
    CHECK(read_settings(mll::first_settings_text()) == defaults);

    // Every value in it is really read, not only equal to what the code starts with.
    std::string text(mll::first_settings_text());
    for (auto at = text.find("= yes"); at != std::string::npos; at = text.find("= yes")) {
        text.replace(at, 5, "= no");
    }
    text.replace(text.find("= 90"), 4, "= 7");
    const Settings changed = read_settings(text);
    CHECK(!changed.start_at_login && !changed.clipboard_history);
    CHECK(changed.clipboard_days == 7);
    CHECK(changed.clipboard_skip == defaults.clipboard_skip);
}

void test_look() {
    using mll::Look;
    using mll::with_look;
    CHECK(read_settings("").look == Look::kSystem);
    CHECK(read_settings("look = Dark").look == Look::kDark);
    CHECK(read_settings("look = light\nlook = pink").look == Look::kLight);
    CHECK(read_settings("look = light\r\nLOOK=SYSTEM\r\n").look == Look::kSystem);

    // Only the value changes.
    CHECK(with_look("# look = a\n Look =  dark  \r\nclipboard_days = 7", Look::kLight) ==
          "# look = a\n Look =  light  \r\nclipboard_days = 7");
    CHECK(with_look("look = dark\nlook = pink\n", Look::kSystem) == "look = dark\nlook = system\n");
    CHECK(with_look("", Look::kDark) == "look = dark\n");
    CHECK(with_look("\n", Look::kDark) == "\nlook = dark\n");
    CHECK(with_look("clipboard_days = 7", Look::kDark) == "clipboard_days = 7\nlook = dark\n");
    CHECK(with_look("look =\n", Look::kDark) == "look =\nlook = dark\n");
    for (const Look look : {Look::kSystem, Look::kDark, Look::kLight}) {
        Settings expected = read_settings(mll::first_settings_text());
        expected.look = look;
        CHECK(read_settings(with_look(mll::first_settings_text(), look)) == expected);
    }
}

void test_values() {
    for (const std::string word : {"no", "No", "NO", "off", "OFF", "false", "False"}) {
        CHECK(!read_settings("start_at_login = " + word).start_at_login);
        CHECK(!read_settings("clipboard_history = " + word).clipboard_history);
    }
    for (const std::string word : {"yes", "YES", "on", "On", "true", "TRUE"}) {
        CHECK(read_settings("start_at_login = no\nstart_at_login = " + word).start_at_login);
    }
    CHECK(read_settings("clipboard_days = 1").clipboard_days == 1);
    CHECK(read_settings("clipboard_days = 3650").clipboard_days == 3650);

    // Values may hold commas, spaces, accents, "=" and "#".
    const Settings settings = read_settings(
        "clipboard_skip = top secret, really\n"
        "clipboard_skip = a = b # c\n"
        "file_folders = ~/My Files\n"
        "file_folders = /Volumes/Fotografías\n"
        "file_skip = old, very old\n");
    CHECK((settings.clipboard_skip == Words{"top secret, really", "a = b # c"}));
    CHECK((settings.file_folders == Words{"~/My Files", "/Volumes/Fotografías"}));
    CHECK((settings.file_skip == Words{"old, very old"}));
}

void test_layout() {
    // Spaces, tabs, Option+Space, capitals in names, Windows line ends, no last line end.
    const Settings settings = read_settings(
        "\uFEFFclipboard_days=30\r\n"
        "\r\n"
        "  start_at_login\t=\tno  \r\n"
        "Clipboard_Skip =\u00A0secret word\u00A0 \r\n"
        "clipboard_history = off");
    CHECK(settings.clipboard_days == 30);
    CHECK(!settings.start_at_login);
    CHECK((settings.clipboard_skip == Words{"secret word"}));
    CHECK(!settings.clipboard_history);
    CHECK((settings.file_folders == Words{"~"}));

    // Notes do nothing, even when they look like a setting.
    CHECK(read_settings("# clipboard_days = 5\n#start_at_login=no\n  # file_skip = x") ==
          nothing_said());
}

void test_mistakes() {
    for (const std::string days :
         {"0", "-1", "3651", "99999999999999999999", "ten", "30 days", "3.5", "+5", "0x10", ""}) {
        const Settings settings =
            read_settings("clipboard_days = " + days + "\nclipboard_history = no");
        CHECK(settings.clipboard_days == 90);
        CHECK(!settings.clipboard_history);  // The next line still counts.
    }
    CHECK(read_settings("start_at_login = maybe").start_at_login);
    CHECK(read_settings("start_at_login = noo").start_at_login);
    CHECK(read_settings("start_at_login no\nclipboard_days = 8").clipboard_days == 8);

    // An empty filter would match every text.
    CHECK(read_settings("clipboard_skip =\nclipboard_skip = \u00A0\nfile_skip =\nfile_folders =") ==
          nothing_said());

    for (const std::string text :
         {"", "\n", "\r\n\r\n", "=", "= yes", "===", "hello", "colour = blue", "\uFEFF", "\u00A0",
          "\xC2", "\xFF\xFE\n\xA0=\xC2", "file_skip", "start_at_login = "}) {
        CHECK(read_settings(text) == nothing_said());
    }
    CHECK(read_settings(std::string("a\0b", 3) + " = c\nclipboard_days = 4").clipboard_days == 4);
}

void test_huge() {
    constexpr std::size_t kMany = 100'000;
    std::string text(1'000'000, ' ');
    text += "= x\n";
    for (std::size_t i = 0; i < kMany; ++i) {
        text += "file_skip = folder\n";
    }
    text += "clipboard_skip = " + std::string(1'000'000, 'x');
    const Settings settings = read_settings(text);
    CHECK(settings.file_skip.size() == kMany);
    CHECK(settings.clipboard_skip.at(0).size() == 1'000'000);
}

}  // namespace

int main() {
    test_first_text();
    test_look();
    test_values();
    test_layout();
    test_mistakes();
    test_huge();
    return 0;
}
