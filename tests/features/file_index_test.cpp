#include "features/files/file_index.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "check.hpp"
#include "core/fold.hpp"
#include "core/text.hpp"

namespace {

using mll::FileIndex;
using mll::FileIndexWriter;
using mll::FolderContents;
using Found = FileIndex::Found;
using Names = std::vector<std::string>;

constexpr std::size_t kNoLimit = 1'000'000;
constexpr mll::FileIndexLabel kLabel = {.rules = 7, .history = 8, .last_change = 1234};

/// A made-up disk: its folders and the names of the files in them.
class Disk {
  public:
    explicit Disk(Names tops = {"/Home"}) : tops_(std::move(tops)) {
        for (const std::string& top : tops_) {
            folders_[top].id = 1;
        }
    }

    /// Makes the folders on the way too.
    void add(const std::string& path) {
        const auto [folder, name] = split(path);
        add_folder(folder);
        folders_[folder].files.insert(name);
    }
    void add_folder(const std::string& path) {
        if (!folders_.contains(path)) {
            add_folder(split(path).first);
            folders_[path].id = ++last_id_;
        }
    }
    void remove(const std::string& path) {
        const auto [folder, name] = split(path);
        folders_[folder].files.erase(name);
        std::erase_if(folders_, [&](const auto& entry) {
            return entry.first == path || entry.first.starts_with(path + "/");
        });
    }

    [[nodiscard]] std::optional<FolderContents> read(const std::string& path) const {
        const auto folder = folders_.find(path);
        if (folder == folders_.end()) {
            return std::nullopt;
        }
        FolderContents contents;
        for (const std::string& name : folder->second.files) {
            contents.add(name);
        }
        for (const auto& [other, inside] : folders_) {
            if (other != path && split(other).first == path) {
                contents.add_folder(split(other).second, inside.id);
            }
        }
        return contents;
    }

    /// Everything on it, except the top folders.
    [[nodiscard]] std::set<std::pair<std::string, std::string>> all() const {
        std::set<std::pair<std::string, std::string>> all;
        for (const auto& [path, folder] : folders_) {
            for (const std::string& name : folder.files) {
                all.emplace(path, name);
            }
            if (std::ranges::find(tops_, path) == tops_.end()) {
                all.insert(split(path));
            }
        }
        return all;
    }

    [[nodiscard]] Names folders() const {
        Names names;
        for (const auto& [path, folder] : folders_) {
            names.push_back(path);
        }
        return names;
    }
    [[nodiscard]] const Names& tops() const { return tops_; }

    static std::pair<std::string, std::string> split(const std::string& path) {
        const std::size_t slash = path.rfind('/');
        return {path.substr(0, slash), path.substr(slash + 1)};
    }

  private:
    struct Folder {
        std::uint64_t id = 0;
        std::set<std::string> files;
    };
    Names tops_;
    std::map<std::string, Folder> folders_;
    std::uint64_t last_id_ = 1;
};

/// The bytes of an index, at an address that suits it.
class Bytes {
  public:
    explicit Bytes(const std::string& bytes) : words_(bytes.size() / 8 + 1), size_(bytes.size()) {
        std::memcpy(words_.data(), bytes.data(), bytes.size());
    }
    [[nodiscard]] std::span<const char> span() const {
        return {reinterpret_cast<const char*>(words_.data()), size_};
    }
    [[nodiscard]] FileIndex open() const {
        auto index = FileIndex::open(span());
        CHECK(index);
        return std::move(*index);
    }

  private:
    std::vector<std::uint64_t> words_;
    std::size_t size_;
};

std::string write_index(const Disk& disk) {
    std::string bytes;
    FileIndexWriter writer(disk.tops(), [&](std::string_view part) {
        bytes += part;
        return true;
    });
    while (!writer.done()) {
        if (const auto contents = disk.read(writer.next_path())) {
            writer.add(*contents);
        } else {
            writer.add_unreadable();
        }
    }
    CHECK(writer.finish(kLabel));
    return bytes;
}

std::string copy(const FileIndex& index, const Disk& disk) {
    std::string bytes;
    FileIndexWriter writer(disk.tops(), [&](std::string_view part) {
        bytes += part;
        return true;
    });
    index.copy_to(writer);
    CHECK(writer.finish(kLabel));
    return bytes;
}

/// What the app does when a folder changes.
void read_again(FileIndex& index, const Disk& disk, const std::string& path) {
    Names waiting = {path};
    while (!waiting.empty()) {
        const std::string folder = waiting.back();
        waiting.pop_back();
        if (auto contents = disk.read(folder); contents && index.has_folder(folder)) {
            std::ranges::move(index.replace(folder, *contents), std::back_inserter(waiting));
        }
    }
}

void run_backwards(std::size_t count, const std::function<void(std::size_t)>& job) {
    while (count > 0) {
        job(--count);
    }
}

std::vector<Found> find(const FileIndex& index, std::string_view query,
                        std::size_t limit = kNoLimit) {
    return index.find(query, limit, run_backwards);
}

Names names(const std::vector<Found>& all) {
    Names names;
    for (const Found& found : all) {
        names.push_back(found.name);
    }
    return names;
}

/// `query` must be in the name of everything on the disk.
void check_same(const FileIndex& index, const Disk& disk, std::string_view query) {
    const std::vector<Found> all = find(index, query);
    std::set<std::pair<std::string, std::string>> found;
    for (const Found& one : all) {
        found.emplace(one.folder, one.name);
    }
    CHECK(found.size() == all.size());
    CHECK(found == disk.all());
}

void test_order() {
    Disk disk;
    disk.add("/Home/Pictures/photo.jpg");
    disk.add("/Home/Pictures/old/photo.jpg");
    disk.add("/Home/Pictures/Photo");
    disk.add("/Home/photography.txt");
    disk.add("/Home/My photo.jpg");
    disk.add("/Home/TelePhoto");
    disk.add("/Home/telephoto.txt");
    disk.add("/Home/_photo_");
    disk.add_folder("/Home/Holiday photos 2024");
    const Bytes bytes(write_index(disk));
    const FileIndex index = bytes.open();
    CHECK(index.label() == kLabel);

    // The same name, its start, the start of a word, and inside a word. Then
    // shorter names, then folders closer to the top.
    CHECK((find(index, "photo") == std::vector<Found>{
                                       {"Photo", "/Home/Pictures"},
                                       {"_photo_", "/Home"},
                                       {"photo.jpg", "/Home/Pictures"},
                                       {"photo.jpg", "/Home/Pictures/old"},
                                       {"photography.txt", "/Home"},
                                       {"TelePhoto", "/Home"},
                                       {"My photo.jpg", "/Home"},
                                       {"Holiday photos 2024", "/Home"},
                                       {"telephoto.txt", "/Home"},
                                   }));
    CHECK((names(find(index, "photo", 2)) == Names{"Photo", "_photo_"}));

    // Every word must be there, in any order.
    CHECK((names(find(index, "photo.jpg", 1)) == Names{"photo.jpg"}));
    CHECK((names(find(index, " JPG  my ")) == Names{"My photo.jpg"}));
    CHECK((names(find(index, "2024 hol")) == Names{"Holiday photos 2024"}));
    CHECK((names(find(index, "holiday photos 2024")) == Names{"Holiday photos 2024"}));
    CHECK(find(index, "holiday photo 2023").empty());

    // The top folder itself is not a result. Folders have no ending slash.
    CHECK(find(index, "home").empty());
    CHECK((names(find(index, "pict")) == Names{"Pictures"}));

    // Too little to search for.
    for (const char* query : {"", " ", "p", "\u00e9", " p. ", "--"}) {
        CHECK(find(index, query).empty());
    }
    CHECK(find(index, "photo", 0).empty());
    CHECK(find(FileIndex(), "photo").empty());
    CHECK(find(index, std::string(100'000, 'p')).empty());
}

void test_accents() {
    Disk disk;
    disk.add("/Home/São João.txt");              // One character for each letter.
    disk.add("/Home/Cafe\u0301 Mu\u0308nchen");  // Accents apart from the letters.
    disk.add("/Home/QuickTime\u0301Player");
    disk.add("/Home/Привет Мир");
    disk.add("/Home/日本語");
    disk.add("/Home/Ação/naïve résumé.pdf");
    disk.add("/Home/\u0301\u0301");
    disk.add("/Home/broken \xC3");
    const Bytes bytes(write_index(disk));
    const FileIndex index = bytes.open();

    CHECK((names(find(index, "sao joao")) == Names{"São João.txt"}));
    CHECK((names(find(index, "SÃO")) == Names{"São João.txt"}));
    CHECK((names(find(index, "sa\u0303o")) == Names{"São João.txt"}));
    CHECK((names(find(index, "café")) == Names{"Cafe\u0301 Mu\u0308nchen"}));
    CHECK((names(find(index, "munchen")) == Names{"Cafe\u0301 Mu\u0308nchen"}));
    CHECK((names(find(index, "player")) == Names{"QuickTime\u0301Player"}));
    CHECK((names(find(index, "привет")) == Names{"Привет Мир"}));
    CHECK((names(find(index, "本語")) == Names{"日本語"}));
    CHECK((find(index, "resume") == std::vector<Found>{{"naïve résumé.pdf", "/Home/Ação"}}));
    CHECK((names(find(index, "acao")) == Names{"Ação"}));
    CHECK((names(find(index, "broken")) == Names{"broken \xC3"}));
}

/// Compares with a slow and simple search, on names made of difficult parts.
void test_against_simple_search() {
    std::mt19937 random(1);
    const auto pick = [&](const Names& from) { return from[random() % from.size()]; };
    const Names parts = {"a",      "b",  "ab", "A",  "Ab", "é",    "e\u0301", "E", "1",
                         "9",      "-",  " ",  ".",  "_",  "@",    "[",       "{", "ж",
                         "Ж",      "日", "ß",  "ÿ",  "Þ",  "~",    "\x10",    "`", "bB",
                         "\u00A0", "ž",  "žA", "éA", "x",  "\x7F", "b"};
    const auto make = [&](std::size_t max_parts) {
        std::string text;
        for (std::size_t left = random() % max_parts + 1; left > 0; --left) {
            text += pick(parts);
        }
        return text;
    };

    Disk disk;
    Names folders = {"/Home"};
    for (int i = 0; i < 800; ++i) {
        const std::string path = pick(folders) + "/" + make(12);
        if (i % 15 == 0) {
            folders.push_back(path);
            disk.add_folder(path);
        } else {
            disk.add(path);
        }
    }
    const Bytes bytes(write_index(disk));
    const FileIndex index = bytes.open();

    using Key = std::tuple<int, std::size_t, std::ptrdiff_t>;
    const auto simple_match = [](const mll::Folded& name, const std::string& query) {
        const auto words = mll::split_words(query);
        const auto starts_word = [&](std::string_view word) {
            return std::ranges::any_of(name.word_starts, [&](std::size_t start) {
                return std::string_view(name.text).substr(start).starts_with(word);
            });
        };
        const auto is_inside = [&](std::string_view word) { return name.text.contains(word); };
        return name.text == query                        ? 0
               : name.text.starts_with(query)            ? 1
               : std::ranges::all_of(words, starts_word) ? 2
               : std::ranges::all_of(words, is_inside)   ? 3
                                                         : 4;
    };
    const auto length = [](const std::string& name) {
        const bool plain = std::ranges::none_of(name, [](char c) { return c < 0; });
        return plain ? name.size() : mll::fold(name).text.size();
    };

    int with_results = 0;
    for (int i = 0; i < 400; ++i) {
        const std::string query = make(6);
        const std::string folded = mll::fold(query).text;
        const auto letters = std::ranges::count_if(
            folded, [](char c) { return c != ' ' && (static_cast<unsigned char>(c) >> 6) != 2; });
        std::set<std::pair<std::string, std::string>> expected;
        std::vector<Key> expected_keys;
        const auto key = [&](const std::string& folder, const std::string& name) {
            return Key(simple_match(mll::fold(name), folded), length(name),
                       std::ranges::count(folder, '/'));
        };
        for (const auto& [folder, name] : disk.all()) {
            if (letters >= 2 && std::get<0>(key(folder, name)) < 4) {
                expected.emplace(folder, name);
                expected_keys.push_back(key(folder, name));
            }
        }
        std::ranges::sort(expected_keys);

        for (const std::size_t limit : {kNoLimit, std::size_t{5}}) {
            std::vector<Key> keys;
            std::set<std::pair<std::string, std::string>> found;
            for (const Found& one : find(index, query, limit)) {
                keys.push_back(key(one.folder, one.name));
                found.emplace(one.folder, one.name);
            }
            CHECK(found.size() == keys.size());
            CHECK(std::ranges::includes(expected, found));
            CHECK(keys.size() == std::min(limit, expected_keys.size()));
            CHECK(std::ranges::equal(keys, std::span(expected_keys).first(keys.size())));
        }
        with_results += expected.empty() ? 0 : 1;
    }
    CHECK(with_results > 100);
}

void test_changes() {
    Disk disk;
    disk.add("/Home/a/one.txt");
    disk.add("/Home/a/b/two.txt");
    disk.add("/Home/c/three.txt");
    const Bytes bytes(write_index(disk));
    FileIndex index = bytes.open();
    CHECK(index.has_folder("/Home") && index.has_folder("/Home/a/b"));
    CHECK(!index.has_folder("/Home/a/one.txt") && !index.has_folder("/Home/x"));
    CHECK(!index.has_folder("/Hom") && !index.has_folder("/Homes") && !index.has_folder(""));

    // Nothing new, or nothing we know.
    CHECK(index.replace("/Home/a", *disk.read("/Home/a")).empty());
    CHECK(index.replace("/Other", *disk.read("/Home/a")).empty());
    CHECK(index.changes_size() == 0);

    // A new file, then a removed folder.
    disk.add("/Home/a/four.txt");
    read_again(index, disk, "/Home/a");
    CHECK((find(index, "four") == std::vector<Found>{{"four.txt", "/Home/a"}}));
    CHECK((find(index, "two") == std::vector<Found>{{"two.txt", "/Home/a/b"}}));
    CHECK(index.changes_size() > 0);
    disk.remove("/Home/a");
    read_again(index, disk, "/Home");
    CHECK((names(find(index, "txt")) == Names{"three.txt"}));
    CHECK(!index.has_folder("/Home/a") && !index.has_folder("/Home/a/b"));

    // The same folder comes back with other things in it.
    disk.add("/Home/a/b/five.txt");
    read_again(index, disk, "/Home");
    CHECK((names(find(index, "txt")) == Names{"five.txt", "three.txt"}));

    // Another folder takes the place of one that was there.
    disk.remove("/Home/c");
    disk.add("/Home/c/six.txt");
    read_again(index, disk, "/Home");
    CHECK((names(find(index, "txt")) == Names{"six.txt", "five.txt"}));

    // Changed and unchanged folders keep the same order.
    disk.add("/Home/a/seven.txt");
    disk.add("/Home/a/b/seven.txt");
    disk.add("/Home/seven.txt");
    for (const char* folder : {"/Home/a/b", "/Home", "/Home/a"}) {
        read_again(index, disk, folder);
    }
    CHECK((find(index, "seven") == std::vector<Found>{{"seven.txt", "/Home"},
                                                      {"seven.txt", "/Home/a"},
                                                      {"seven.txt", "/Home/a/b"}}));
    const Bytes copied(copy(index, disk));
    CHECK(find(copied.open(), "seven") == find(index, "seven"));
    CHECK(copied.open().changes_size() == 0);
}

/// Changes a disk at random, again and again, and compares everything.
void test_many_changes() {
    std::mt19937 random(2);
    Disk disk({"/Home", "/Home2", "/Volumes/Big"});
    const auto pick_folder = [&] {
        const Names folders = disk.folders();
        return folders[random() % folders.size()];
    };
    const auto new_name = [&] {
        return std::to_string(random() % 12) + " name" + (random() % 9 == 0 ? "é" : "");
    };
    const auto change = [&] {
        const std::string folder = pick_folder();
        const auto kind = random() % 6;
        const bool is_top = std::ranges::find(disk.tops(), folder) != disk.tops().end();
        if (kind == 0 && !is_top) {
            disk.remove(folder);
            if (random() % 2 == 0) {
                disk.add(folder + "/" + new_name());
            }
            return Disk::split(folder).first;
        }
        std::string path = folder + "/" + new_name();
        if (kind == 1) {
            disk.remove(path);
        } else if (kind == 2) {
            disk.remove(path);
            disk.add_folder(path);
        } else if (kind == 3 && !disk.read(path)) {
            disk.remove(path);
            disk.add(path + "/" + new_name() + "/" + new_name());
        } else if (!disk.read(path)) {
            disk.add(path);
        }
        return folder;
    };
    for (int i = 0; i < 200; ++i) {
        change();
    }

    Bytes bytes(write_index(disk));
    FileIndex index = bytes.open();
    check_same(index, disk, "name");
    for (int round = 0; round < 60; ++round) {
        std::set<std::string> changed;
        for (auto left = random() % 8; left > 0; --left) {
            changed.insert(change());
        }
        for (const std::string& folder : changed) {
            read_again(index, disk, folder);
        }
        check_same(index, disk, "name");
        if (round % 7 == 6) {
            // From now on, work with a new copy.
            Bytes copied(copy(index, disk));
            index = copied.open();
            bytes = std::move(copied);
            check_same(index, disk, "name");
        }
    }
}

void test_damage() {
    Disk disk({"/Home", "/Unreadable"});
    disk.add("/Home/a/one.txt");
    disk.add("/Home/b/dois é.txt");
    disk.remove("/Unreadable");
    const std::string good = write_index(disk);
    CHECK((Bytes(good).open().unreadable_folders() == Names{"/Unreadable"}));

    for (std::size_t size = 0; size < good.size(); ++size) {
        CHECK(!FileIndex::open(Bytes(good.substr(0, size)).span()));
        CHECK(!FileIndex::open(Bytes(good.substr(good.size() - size)).span()));
    }
    for (std::size_t i = 0; i < good.size() * 8; ++i) {
        std::string bad = good;
        bad[i / 8] = static_cast<char>(bad[i / 8] ^ (1 << (i % 8)));
        CHECK(!FileIndex::open(Bytes(bad).span()));
    }
    CHECK(!FileIndex::open(Bytes(good + good).span()));
    CHECK(!FileIndex::open(Bytes(good + "12345678").span()));
    CHECK(!FileIndex::open(Bytes("12345678" + good).span()));
    CHECK(!FileIndex::open(Bytes(std::string(4096, '\0')).span()));
    CHECK(!FileIndex::open(Bytes(std::string(4096, '\xFF')).span()));
    const Bytes shifted("1" + good);
    CHECK(!FileIndex::open(shifted.span().subspan(1)));
}

void test_empty() {
    const Bytes nothing(write_index(Disk(Names{})));
    CHECK(find(nothing.open(), "aa").empty());
    CHECK(!nothing.open().has_folder("/Home"));
    Disk disk;
    const Bytes bytes(write_index(disk));
    FileIndex index = bytes.open();
    CHECK(find(index, "aa").empty());
    disk.add("/Home/aa");
    read_again(index, disk, "/Home");
    CHECK((names(find(index, "aa")) == Names{"aa"}));
    CHECK((names(find(Bytes(copy(index, disk)).open(), "aa")) == Names{"aa"}));

    // The top of the disk is written as nothing.
    Disk whole({""});
    whole.add("/Users/someone/notes.txt");
    const Bytes all(write_index(whole));
    CHECK((find(all.open(), "notes") == std::vector<Found>{{"notes.txt", "/Users/someone"}}));
    CHECK(all.open().has_folder("/Users") && all.open().has_folder(""));

    // An output that gives up.
    FileIndexWriter writer({"/Home"}, [](std::string_view) { return false; });
    while (!writer.done()) {
        writer.add_unreadable();
    }
    CHECK(!writer.finish({}));
}

}  // namespace

int main() {
    test_order();
    test_accents();
    test_against_simple_search();
    test_changes();
    test_many_changes();
    test_damage();
    test_empty();
    return 0;
}
