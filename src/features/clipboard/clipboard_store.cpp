#include "features/clipboard/clipboard_store.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <system_error>
#include <utility>

#include "core/fold.hpp"
#include "core/text.hpp"
#include "core/utf8.hpp"
#include "features/clipboard/clip_text.hpp"

namespace mll {
namespace {

using std::chrono::days;
using std::chrono::floor;
using std::chrono::minutes;
using std::chrono::sys_seconds;

/// `time` is in milliseconds and unique, so it also gives the order. `words` are the different
/// words of a text, folded: much shorter to search than a long text. The texts have their own
/// table so that a search does not have to read past them.
constexpr const char* kSetUp = R"(
    PRAGMA page_size = 16384;
    PRAGMA cache_size = -256;
    PRAGMA cache_spill = 16;
    PRAGMA temp_store = MEMORY;
    PRAGMA journal_mode = DELETE;
    PRAGMA secure_delete = ON;
    PRAGMA recursive_triggers = ON;
    CREATE TABLE IF NOT EXISTS clips (time INTEGER PRIMARY KEY, id INTEGER UNIQUE, words TEXT);
    CREATE TABLE IF NOT EXISTS texts (time INTEGER PRIMARY KEY, text TEXT);
    CREATE TRIGGER IF NOT EXISTS delete_text AFTER DELETE ON clips BEGIN
        DELETE FROM texts WHERE time = old.time;
    END;
)";

/// One SQL command. Goes through its rows with next().
class Command {
  public:
    Command(sqlite3* db, std::string_view sql) {
        sqlite3_stmt* statement = nullptr;
        if (db != nullptr) {
            prepared_ = sqlite3_prepare_v2(db, sql.data(), static_cast<int>(sql.size()), &statement,
                                           nullptr);
        }
        statement_.reset(statement);
    }

    Command& with(std::int64_t value) {
        sqlite3_bind_int64(statement_.get(), ++bound_, value);
        return *this;
    }
    /// `value` must outlive the command.
    Command& with(std::string_view value) {
        sqlite3_bind_text(statement_.get(), ++bound_, value.data(), static_cast<int>(value.size()),
                          nullptr);
        return *this;
    }

    /// Goes to the next row. False after the last one.
    bool next() { return statement_ && sqlite3_step(statement_.get()) == SQLITE_ROW; }

    /// For commands without rows. Returns an SQLite result code.
    int run() {
        if (!statement_) {
            return prepared_;
        }
        const int code = sqlite3_step(statement_.get());
        return code == SQLITE_ROW || code == SQLITE_DONE ? SQLITE_OK : code;
    }

    [[nodiscard]] std::int64_t number(int column) const {
        return sqlite3_column_int64(statement_.get(), column);
    }
    /// Valid until next().
    [[nodiscard]] std::string_view text(int column) const {
        const auto* bytes = static_cast<const char*>(sqlite3_column_blob(statement_.get(), column));
        const int size = sqlite3_column_bytes(statement_.get(), column);
        return bytes ? std::string_view(bytes, static_cast<std::size_t>(size)) : std::string_view();
    }

  private:
    struct Finalize {
        void operator()(sqlite3_stmt* statement) const { sqlite3_finalize(statement); }
    };
    std::unique_ptr<sqlite3_stmt, Finalize> statement_;
    int prepared_ = SQLITE_MISUSE;
    int bound_ = 0;
};

bool is_damaged(int code) { return code == SQLITE_CORRUPT || code == SQLITE_NOTADB; }

/// A number that the file keeps for us: a hash of the skip words it was cleaned for.
std::int64_t cleaned_for(sqlite3* db) {
    Command version(db, "PRAGMA user_version");
    return version.next() ? version.number(0) : 0;
}

void set_cleaned_for(sqlite3* db, std::int64_t version) {
    Command(db, std::format("PRAGMA user_version = {}", version)).run();
}

/// Makes several changes as one: all of them happen, or none.
template <typename Changes>
int change(sqlite3* db, Changes changes) {
    if (db == nullptr) {
        return SQLITE_MISUSE;
    }
    Command(db, "BEGIN").run();
    int code = changes();
    if (code == SQLITE_OK) {
        code = Command(db, "COMMIT").run();
    }
    if (sqlite3_get_autocommit(db) == 0) {
        Command(db, "ROLLBACK").run();
    }
    return code;
}

std::int64_t to_milliseconds(sys_seconds time) {
    return std::chrono::milliseconds(time.time_since_epoch()).count();
}

sys_seconds to_time(std::int64_t milliseconds) {
    return sys_seconds(floor<std::chrono::seconds>(std::chrono::milliseconds(milliseconds)));
}

/// The same text always gets the same id (the FNV-1a hash).
std::int64_t make_id(std::string_view text) {
    std::uint64_t hash = 0xCBF29CE484222325U;
    for (const char c : text) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001B3U;
    }
    return static_cast<std::int64_t>(hash);
}

}  // namespace

void ClipboardStore::Close::operator()(sqlite3* db) const { sqlite3_close(db); }

ClipboardStore::ClipboardStore(std::string file) : file_(std::move(file)) {
    std::expected<Database, int> db = connect(file_);
    if (db) {
        db_ = *std::move(db);
    } else if (is_damaged(db.error())) {
        clear();
    }
}

std::expected<ClipboardStore::Database, int> ClipboardStore::connect(const std::string& file) {
    // The file is private before any text is in it. SQLite gives its journal the same mode.
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        std::ofstream{file};
    }
    using std::filesystem::perms;
    std::filesystem::permissions(file, perms::owner_read | perms::owner_write, error);
    if (error) {
        return std::unexpected(SQLITE_CANTOPEN);
    }
    sqlite3* opened = nullptr;
    int code = sqlite3_open_v2(file.c_str(), &opened, SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOMUTEX,
                               nullptr);
    Database db(opened);
    if (code == SQLITE_OK) {
        code = sqlite3_exec(db.get(), kSetUp, nullptr, nullptr, nullptr);
    }
    if (code == SQLITE_OK) {
        code = Command(db.get(), "SELECT id, words, text FROM clips JOIN texts USING (time)").run();
    }
    if (code == SQLITE_ERROR) {
        code = SQLITE_CORRUPT;  // The tables are not ours.
    }
    if (code == SQLITE_OK) {
        Command check(db.get(), "PRAGMA quick_check(1)");
        code = check.next() && check.text(0) == "ok" ? SQLITE_OK : SQLITE_CORRUPT;
    }
    if (code != SQLITE_OK) {
        return std::unexpected(code);
    }
    return db;
}

void ClipboardStore::delete_file(const std::string& file) {
    std::error_code ignored;
    for (const std::string_view ending : {"", "-journal", ".new", ".new-journal"}) {
        std::filesystem::remove(std::string(file).append(ending), ignored);
    }
}

void ClipboardStore::clear() {
    db_.reset();
    delete_file(file_);
    db_ = connect(file_).value_or(nullptr);
}

void ClipboardStore::rewrite() {
    const std::int64_t version = cleaned_for(db_.get());
    const std::string new_file = file_ + ".new";
    delete_file(new_file);
    {
        const std::expected<Database, int> db = connect(new_file);
        const auto copy = [&] {
            return sqlite3_exec(db->get(),
                                "PRAGMA old.cache_size = -256;"
                                "INSERT INTO clips SELECT * FROM old.clips;"
                                "INSERT INTO texts SELECT * FROM old.texts;",
                                nullptr, nullptr, nullptr);
        };
        if (!db || Command(db->get(), "ATTACH ? AS old").with(file_).run() != SQLITE_OK ||
            change(db->get(), copy) != SQLITE_OK) {
            delete_file(new_file);
            return;
        }
    }
    db_.reset();
    std::error_code ignored;
    std::filesystem::rename(new_file, file_, ignored);
    delete_file(new_file);
    db_ = connect(file_).value_or(nullptr);
    set_cleaned_for(db_.get(), version);
}

void ClipboardStore::set_skip_words(const std::vector<std::string>& skip) {
    skip_.clear();
    for (const std::string& entry : skip) {
        const std::string plain = without_case(entry);
        const std::string folded = fold(entry).text;
        if (const std::string_view text = trim(plain); !text.empty()) {
            const std::vector<std::string_view> words = split_words(folded);
            skip_.push_back({std::string(text), {words.begin(), words.end()}});
        }
    }

    std::string list;
    for (const SkipWord& entry : skip_) {
        list.append(entry.text).push_back('\n');
    }
    const auto version = static_cast<std::int32_t>(make_id(list));
    if (cleaned_for(db_.get()) == version) {
        return;
    }

    std::vector<std::int64_t> found;
    for (Command all(db_.get(), "SELECT time, words FROM clips"); all.next();) {
        if (!may_have_skip_word(all.text(1))) {
            continue;
        }
        const std::int64_t time = all.number(0);
        Command one(db_.get(), "SELECT text FROM texts WHERE time = ?");
        if (one.with(time).next() && has_skip_word(one.text(0))) {
            found.push_back(time);
        }
    }
    const bool deleted = delete_rows([&] {
        int code = SQLITE_OK;
        for (std::size_t i = 0; i < found.size() && code == SQLITE_OK; ++i) {
            code = Command(db_.get(), "DELETE FROM clips WHERE time = ?").with(found[i]).run();
        }
        return code;
    });
    if (deleted) {
        set_cleaned_for(db_.get(), version);
    }
}

void ClipboardStore::delete_before(sys_seconds time) {
    delete_rows([&] {
        return Command(db_.get(), "DELETE FROM clips WHERE time < ?")
            .with(to_milliseconds(time))
            .run();
    });
}

template <typename Deletion>
bool ClipboardStore::delete_rows(Deletion deletion) {
    if (!db_) {
        return false;
    }
    const int before = sqlite3_total_changes(db_.get());
    const int code = change(db_.get(), deletion);
    if (is_damaged(code)) {
        clear();
    } else if (sqlite3_total_changes(db_.get()) != before) {
        rewrite();
    }
    return code == SQLITE_OK;
}

bool ClipboardStore::may_have_skip_word(std::string_view words) const {
    return std::ranges::any_of(
        skip_, [&](const SkipWord& skip) { return has_all_words(words, skip.words); });
}

bool ClipboardStore::has_skip_word(std::string_view text) const {
    const std::string plain = without_case(text);
    return std::ranges::any_of(skip_,
                               [&](const SkipWord& skip) { return has_word(plain, skip.text); });
}

void ClipboardStore::add(std::string_view text, sys_seconds now) {
    if (text.size() > kMaxBytes) {
        return;
    }
    const std::string words = different_words(text);
    if (!has_visible(text) || (may_have_skip_word(words) && has_skip_word(text))) {
        return;
    }
    const auto insert = [&] {
        return change(db_.get(), [&] {
            // REPLACE deletes the older copy of the same text.
            const int code = Command(db_.get(),
                                     "INSERT OR REPLACE INTO clips VALUES ("
                                     "max(?, (SELECT ifnull(max(time), 0) + 1 FROM clips)), ?, ?)")
                                 .with(to_milliseconds(now))
                                 .with(make_id(text))
                                 .with(words)
                                 .run();
            return code != SQLITE_OK
                       ? code
                       : Command(db_.get(),
                                 "INSERT INTO texts VALUES ((SELECT max(time) FROM clips), ?)")
                             .with(text)
                             .run();
        });
    };
    if (is_damaged(insert())) {
        clear();
        insert();
    }
}

bool ClipboardStore::is_for(std::string_view query) {
    const std::string folded = fold(query).text;
    const std::string_view first = std::string_view(folded).substr(0, folded.find(' '));
    return first == "clip" || first == "clipboard";
}

std::vector<Result> ClipboardStore::find(std::string_view query, std::size_t limit, sys_seconds now,
                                         const ZoneDatabase& zones) const {
    std::vector<Result> results;
    if (!is_for(query)) {
        return results;
    }
    const std::string folded = fold(query).text;
    std::vector<std::string_view> words = split_words(folded);
    words.erase(words.begin());

    const std::string zone = zones.local();
    Command all(db_.get(), "SELECT time, id, words FROM clips ORDER BY time DESC");
    while (results.size() < limit && all.next()) {
        if (!has_all_words(all.text(2), words)) {
            continue;
        }
        const std::int64_t time = all.number(0);
        Command one(db_.get(), "SELECT text FROM texts WHERE time = ?");
        if (one.with(time).next()) {
            results.push_back({.title = make_title(one.text(0), words.empty() ? "" : words.front()),
                               .detail = describe_time(to_time(time), now, zone, zones),
                               .action = Result::Action::kPasteClip,
                               .value = std::to_string(all.number(1))});
        }
    }
    return results;
}

std::optional<std::string> ClipboardStore::text(std::string_view id) const {
    std::int64_t number = 0;
    const char* end = id.data() + id.size();
    if (std::from_chars(id.data(), end, number).ptr != end) {
        return std::nullopt;
    }
    Command one(db_.get(), "SELECT text FROM clips JOIN texts USING (time) WHERE id = ?");
    return one.with(number).next() ? std::optional(std::string(one.text(0))) : std::nullopt;
}

}  // namespace mll
