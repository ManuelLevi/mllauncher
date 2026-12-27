#include "features/clipboard/clipboard_store.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"

namespace {

using namespace std::chrono_literals;
using mll::ClipboardStore;
using std::chrono::sys_days;
using std::chrono::sys_seconds;
using Titles = std::vector<std::string>;
namespace fs = std::filesystem;

/// One hour ahead of UTC, two in summer.
class MadeUpZones final : public mll::ZoneDatabase {
  public:
    [[nodiscard]] std::vector<std::string> names() const override { return {"Here"}; }
    [[nodiscard]] std::string local() const override { return "Here"; }
    [[nodiscard]] std::optional<std::chrono::seconds> offset(const std::string& zone,
                                                             sys_seconds when) const override {
        CHECK(zone == "Here");
        return when < sys_days(2026y / 10 / 25) ? 2h : 1h;
    }
};

constexpr std::size_t kLimit = 8;
constexpr sys_seconds kNow = sys_days(2026y / 12 / 27) + 13h;  // 14:00 here.

/// A new folder in the build folder, deleted at the end.
struct Folder {
    fs::path path = fs::current_path() / "clipboard_store_test_files";
    std::string file = (path / "clips.sqlite").string();

    Folder() {
        fs::remove_all(path);
        fs::create_directory(path);
    }
    ~Folder() { fs::remove_all(path); }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;
};

std::vector<mll::Result> find(const ClipboardStore& store, std::string_view query,
                              sys_seconds now = kNow) {
    return store.find(query, kLimit, now, MadeUpZones());
}

Titles titles(const ClipboardStore& store, std::string_view query) {
    Titles found;
    for (const mll::Result& result : find(store, query)) {
        found.push_back(result.title);
    }
    return found;
}

std::string read(const std::string& file) {
    std::ifstream stream(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}

void write(const std::string& file, std::string_view bytes) {
    std::ofstream(file, std::ios::binary) << bytes;
}

std::string repeat(std::string_view text, int times) {
    std::string repeated;
    for (int i = 0; i < times; ++i) {
        repeated.append(text);
    }
    return repeated;
}

/// Nothing of `text` is in any file of the folder.
bool is_gone(const Folder& folder, std::string_view text) {
    for (const auto& entry : fs::directory_iterator(folder.path)) {
        if (read(entry.path().string()).contains(text)) {
            return false;
        }
    }
    return true;
}

void test_find() {
    const Folder folder;
    ClipboardStore store(folder.file);
    CHECK(find(store, "clip").empty());
    store.add("Invoice 12 of the bakery", kNow - 3s);
    store.add("São Paulo,\n\n\tinvoice-número 7", kNow - 2s);
    store.add("https://example.com/Voices", kNow - 1s);

    // Newest first, in one tidy line.
    const Titles all = {"https://example.com/Voices", "São Paulo, invoice-número 7",
                        "Invoice 12 of the bakery"};
    for (const std::string_view query : {"clip", "clipboard", " CLIP ", "Clip:"}) {
        CHECK(titles(store, query) == all);
    }

    // All words, in any order. Case, accents and punctuation do not matter.
    CHECK((titles(store, "clip invoice") == Titles{all[1], all[2]}));
    CHECK((titles(store, "clip voice") == all));
    CHECK((titles(store, "clipboard 7 NUMERO sao") == Titles{all[1]}));
    CHECK((titles(store, "clip pãulo-invoice") == Titles{all[1]}));
    CHECK((titles(store, "clip example.com") == Titles{all[0]}));
    CHECK(titles(store, "clip invoice missing").empty());

    // Not for us.
    for (const std::string_view query : {"", " ", "c", "cli", "clips", "invoice", "invoice clip"}) {
        CHECK(find(store, query).empty());
    }

    // Enter gets the whole text back.
    const mll::Result result = find(store, "clip sao").front();
    CHECK(result.action == mll::Result::Action::kPasteClip);
    CHECK(store.text(result.value) == "São Paulo,\n\n\tinvoice-número 7");
    for (const std::string_view id : {"", "1", "-1", "x", "12x", "99999999999999999999999"}) {
        CHECK(!store.text(id));
    }

    // At most as many as asked for.
    for (int i = 0; i < 20; ++i) {
        store.add("number " + std::to_string(i), kNow);
    }
    CHECK(find(store, "clip").size() == kLimit);
    CHECK(titles(store, "clip number").front() == "number 19");
}

void test_same_text() {
    const Folder folder;
    ClipboardStore store(folder.file);
    store.add("first", kNow - 3min);
    store.add("second", kNow - 2min);
    const std::string id = find(store, "clip first").front().value;
    store.add("first", kNow);
    CHECK((titles(store, "clip") == Titles{"first", "second"}));
    CHECK(find(store, "clip").front().detail == "just now");
    CHECK(find(store, "clip").front().value == id);
    CHECK(store.text(id) == "first");

    // The newest stays at the top even if the clock went back.
    store.add("third", kNow - 1h);
    CHECK((titles(store, "clip") == Titles{"third", "first", "second"}));
}

void test_odd_text() {
    const Folder folder;
    ClipboardStore store(folder.file);
    for (const std::string_view blank : {"", " ", "\n\t \r\n", "\u00A0 \u00A0"}) {
        store.add(blank, kNow);
    }
    store.add(std::string(ClipboardStore::kMaxBytes + 1, 'x'), kNow);
    CHECK(find(store, "clip").empty());

    using std::string_view_literals::operator""sv;
    for (const std::string_view text : {"---"sv, "🙂"sv, "日本語のテキスト"sv, "a\0b"sv,
                                        "broken \xC3 \xF0\x9F"sv, "it's 100% \"ok\"; --"sv}) {
        store.add(text, kNow);
        const mll::Result result = find(store, "clip").front();
        CHECK(store.text(result.value) == text);
        CHECK(!result.title.empty());
    }
    CHECK((titles(store, "clip 本語") == Titles{"日本語のテキスト"}));

    const std::string largest = repeat("0123456789abcde ", ClipboardStore::kMaxBytes / 16);
    CHECK(largest.size() == ClipboardStore::kMaxBytes);
    store.add(largest, kNow);
    CHECK(store.text(find(store, "clip abcde").front().value) == largest);
}

void test_long_text() {
    const Folder folder;
    ClipboardStore store(folder.file);
    const std::string filler = repeat("many words before it ", 500);
    store.add(filler + "the lost needle is here\nand " + filler, kNow);
    CHECK(titles(store, "clip many").front().starts_with("many words before it many words"));
    CHECK(titles(store, "clip many").front().ends_with("…"));
    CHECK(titles(store, "clip needle")
              .front()
              .starts_with("…before it the lost needle is here and many"));
    CHECK(titles(store, "clip needle").front().size() < 120);

    // The same with accents, and without any space to start at.
    store.add(filler + "o último pão está aqui " + filler, kNow);
    CHECK(titles(store, "clip pao").front().contains(" pão está aqui many"));
    store.add(repeat("日本", 1000) + "à" + repeat("日本", 1000), kNow);
    CHECK(titles(store, "clip a日").front().starts_with("…à日本日本"));

    // Very far into the text, the match is found but the title shows the start.
    store.add(repeat(filler, 10) + "maçã", kNow);
    CHECK(titles(store, "clip maca").front().starts_with("many words"));

    // Found wherever it is in the text.
    for (std::size_t before = 0; before < 200; ++before) {
        const std::string text = std::string(before, 'n') + "needle" + std::to_string(before);
        store.add(text, kNow);
        CHECK(store.text(find(store, "clip needle" + std::to_string(before)).front().value) ==
              text);
    }
}

void test_times() {
    const Folder folder;
    ClipboardStore store(folder.file);
    const auto detail = [&](sys_seconds time, sys_seconds now = kNow) {
        store.clear();
        store.add("text", time);
        return find(store, "clip", now).front().detail;
    };
    CHECK(detail(kNow) == "just now");
    CHECK(detail(kNow + 1h) == "just now");
    CHECK(detail(kNow - 59s) == "just now");
    CHECK(detail(kNow - 60s) == "1 min ago");
    CHECK(detail(kNow - 59min - 59s) == "59 min ago");
    CHECK(detail(kNow - 1h) == "today 13:00");
    CHECK(detail(kNow - 14h) == "today 00:00");
    CHECK(detail(kNow - 14h - 1s) == "yesterday 23:59");
    CHECK(detail(kNow - 38h) == "yesterday 00:00");
    CHECK(detail(kNow - 38h - 1s) == "25 Dec");
    CHECK(detail(sys_days(2026y / 12 / 3) + 9h) == "3 Dec");
    // Just after midnight in summer time.
    CHECK(detail(sys_days(2026y / 7 / 1) + 22h) == "2 Jul");
    CHECK(detail(kNow - 20min, kNow) == "20 min ago");
}

void test_skip_words() {
    const Folder folder;
    ClipboardStore store(folder.file);
    store.add("my PÁSSWORD: hunter2", kNow);
    store.add("a pass word", kNow);
    CHECK(!is_gone(folder, "hunter2"));

    // What is stored already is deleted, and gone from the file.
    store.set_skip_words({"password", "sk-", " Top\n Secret ", "", "  "});
    CHECK((titles(store, "clip") == Titles{"a pass word"}));
    CHECK(is_gone(folder, "hunter2"));

    // New ones never reach the disk.
    for (const std::string_view text : {"Password=abcqqq", "x\nPÄSSWORD qqq", "passwordsqqq",
                                        "key SK-qqq", "top secret qqq", "TOP   sécret\u00A0qqq"}) {
        store.add(text, kNow);
        CHECK(titles(store, "clip").size() == 1);
        CHECK(is_gone(folder, "qqq"));
    }

    // Close, but not the same.
    for (const std::string_view text : {"ask me", "sk 1", "pass-word", "topsecret"}) {
        store.add(text, kNow);
        CHECK(titles(store, "clip").front() == text);
    }

    // The same words again, also in a store opened later, find nothing to do.
    ClipboardStore same(folder.file);
    same.set_skip_words({"PASSWORD", "sk-", "top secret"});
    CHECK(titles(same, "clip").size() == 5);
    CHECK(fs::file_size(folder.file) > 0);

    // No words, no limits.
    store.set_skip_words({});
    store.add("password", kNow);
    CHECK(titles(store, "clip").front() == "password");
}

void test_deleting() {
    const Folder folder;
    ClipboardStore store(folder.file);
    // Enough of all sizes for SQLite to move texts around in the file.
    const auto name = [](int i) { return "item" + std::to_string(i) + "end"; };
    for (int i = 0; i < 300; ++i) {
        store.add(repeat(name(i) + " ", 1 + i * i % 900), kNow - 100 * 24h + i * 1h);
    }
    std::vector<std::string> skip;
    for (int i = 0; i < 300; i += 3) {
        skip.push_back(name(i));
    }
    store.set_skip_words(skip);
    store.delete_before(kNow - 100 * 24h + 200 * 1h);
    const std::string bytes = read(folder.file);
    for (int i = 0; i < 300; ++i) {
        const bool stays = i >= 200 && i % 3 != 0;
        CHECK(find(store, "clip " + name(i)).size() == (stays ? 1 : 0));
        CHECK(bytes.contains(name(i)) == stays);
    }

    // Nothing is left over next to the file either.
    CHECK(std::distance(fs::directory_iterator(folder.path), {}) == 1);
    store.clear();
    CHECK(find(store, "clip").empty());
    CHECK(is_gone(folder, "item"));
    store.add("after", kNow);
    CHECK((titles(store, "clip") == Titles{"after"}));
}

void test_file() {
    constexpr fs::perms kPrivate = fs::perms::owner_read | fs::perms::owner_write;
    const Folder folder;
    write(folder.file, "");
    fs::permissions(folder.file, fs::perms::all);
    {
        ClipboardStore store(folder.file);
        CHECK(fs::status(folder.file).permissions() == kPrivate);
        store.add("kept", kNow);
    }
    ClipboardStore store(folder.file);
    CHECK((titles(store, "clip") == Titles{"kept"}));
    store.set_skip_words({"kept"});  // Makes a new file.
    CHECK(fs::status(folder.file).permissions() == kPrivate);
    store.clear();
    CHECK(fs::status(folder.file).permissions() == kPrivate);

    // Without a folder nothing is stored, and nothing breaks.
    ClipboardStore nowhere((folder.path / "missing" / "clips.sqlite").string());
    nowhere.set_skip_words({"a"});
    nowhere.add("text", kNow);
    nowhere.delete_before(kNow);
    nowhere.clear();
    CHECK(find(nowhere, "clip").empty());
    CHECK(!nowhere.text("1"));
}

void test_damaged_file() {
    const Folder folder;
    const auto works = [&] {
        ClipboardStore store(folder.file);
        store.add("new text", kNow);
        store.delete_before(kNow - 1h);
        return titles(store, "clip new").size() == 1;
    };
    write(folder.file, repeat("this is not a database ", 1000));
    CHECK(works());

    fs::remove(folder.file);
    {
        ClipboardStore store(folder.file);
        for (int i = 0; i < 200; ++i) {
            store.add(repeat("text" + std::to_string(i) + " ", 1 + i * 7 % 500), kNow);
        }
    }
    const std::string good = read(folder.file);
    CHECK(good.size() > 100'000);

    // Cut short.
    for (const std::size_t size : {std::size_t{1}, std::size_t{99}, good.size() / 2}) {
        write(folder.file, std::string_view(good).substr(0, size));
        CHECK(works());
    }
    // Pieces overwritten, before the start and while it is open.
    for (std::size_t round = 0; round < 60; ++round) {
        std::string bad = good;
        for (std::size_t i = 0; i < 40; ++i) {
            bad[(round * 7919 + i * i * 104729) % bad.size()] = static_cast<char>(round * 31 + i);
        }
        write(folder.file, bad);
        CHECK(works());

        write(folder.file, good);
        ClipboardStore store(folder.file);
        write(folder.file, bad);
        CHECK(find(store, "clip text").size() <= kLimit);
        CHECK(find(store, "clip nothing").empty());
        store.set_skip_words({"text7"});
        store.add("one more", kNow);
        store.delete_before(kNow - 1h);
        store.clear();
        store.add("one more", kNow);
        CHECK((titles(store, "clip") == Titles{"one more"}));
    }
}

}  // namespace

int main() {
    test_find();
    test_same_text();
    test_odd_text();
    test_long_text();
    test_times();
    test_skip_words();
    test_deleting();
    test_file();
    test_damaged_file();
    return 0;
}
