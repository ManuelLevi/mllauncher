#pragma once

#include <chrono>
#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/result.hpp"
#include "core/zone_database.hpp"

struct sqlite3;

namespace mll {

/// The texts copied in the past, in a file that only its owner can read.
/// Without a usable file it stays empty.
class ClipboardStore {
  public:
    static constexpr std::size_t kMaxBytes = 1 << 20;  ///< Longer texts are not stored.

    /// Opens `file`, or starts a new one if it is missing or damaged.
    explicit ClipboardStore(std::string file);

    /// Whether the file can be used.
    [[nodiscard]] bool is_open() const { return db_ != nullptr; }

    /// Deletes the file of a store that is not open.
    static void delete_file(const std::string& file);

    /// Texts with one of these in them are not stored, and deleted if they already are.
    /// Case and accents do not matter.
    void set_skip_words(const std::vector<std::string>& skip);

    /// Puts `text` at the top, also when it is already stored.
    void add(std::string_view text, std::chrono::sys_seconds now);

    void delete_before(std::chrono::sys_seconds time);
    void clear();

    /// Whether find() has an answer for queries like this one.
    static bool is_for(std::string_view query);

    /// Answers "clip" with the newest texts and "clip some words" with those that have all the
    /// words in them, newest first. Nothing for any other query.
    [[nodiscard]] std::vector<Result> find(std::string_view query, std::size_t limit,
                                           std::chrono::sys_seconds now,
                                           const ZoneDatabase& zones) const;

    /// The whole text of a result. `id` is the result's value.
    [[nodiscard]] std::optional<std::string> text(std::string_view id) const;

  private:
    struct Close {
        void operator()(sqlite3* db) const;
    };
    struct SkipWord {
        std::string text;                ///< Without case and accents.
        std::vector<std::string> words;  ///< The same, folded.
    };

    using Database = std::unique_ptr<sqlite3, Close>;

    /// Opens or creates a file. The error is an SQLite result code.
    static std::expected<Database, int> connect(const std::string& file);
    /// Runs `deletion` and makes sure that nothing of the deleted texts stays in the file.
    /// Returns false if it failed.
    template <typename Deletion>
    bool delete_rows(Deletion deletion);
    /// Copies everything to a new file. SQLite can leave pieces of deleted texts in the old one.
    void rewrite();
    /// Quick: false means that no skip word is in a text with these words.
    [[nodiscard]] bool may_have_skip_word(std::string_view words) const;
    [[nodiscard]] bool has_skip_word(std::string_view text) const;

    std::string file_;
    std::vector<SkipWord> skip_;
    Database db_;
};

}  // namespace mll
