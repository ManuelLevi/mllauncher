#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory_resource>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "features/files/name_search.hpp"

namespace mll {

/// The names of the things directly inside one folder.
struct FolderContents {
    /// A folder whose inside is in the index too.
    struct Folder {
        std::uint32_t name;  ///< Where its name starts in `names`.
        std::uint64_t id;    ///< Tells it from another folder that takes its place later.
        bool operator==(const Folder&) const = default;
    };

    /// Made with append_name().
    std::pmr::string names;
    std::pmr::vector<Folder> folders;

    FolderContents() = default;
    explicit FolderContents(std::pmr::memory_resource& memory) : names(&memory), folders(&memory) {}

    void clear();
    void add(std::string_view name);
    void add_folder(std::string_view name, std::uint64_t id);
    [[nodiscard]] std::string_view name(const Folder& folder) const;

    bool operator==(const FolderContents&) const = default;
};

/// What an index is about. Kept for whoever reads it.
struct FileIndexLabel {
    std::uint64_t rules;        ///< Tells which folders are in it, and why.
    std::uint64_t history;      ///< Tells whose changes `last_change` counts.
    std::uint64_t last_change;  ///< Everything up to this change is in it.
    bool operator==(const FileIndexLabel&) const = default;
};

/// How the index looks on the disk: all names, then one record for each folder,
/// then what the index is about. The folders closer to the top come first.
namespace file_index_format {

struct Folder {
    std::uint64_t id;            ///< Zero if it could not be read.
    std::uint32_t name;          ///< Where its name starts in the text.
    std::uint32_t parent;        ///< The record of the folder it is in.
    std::uint32_t contents;      ///< Where its contents start. They end where the next ones start.
    std::uint32_t first_folder;  ///< The first folder in it. The others follow.
};

struct Footer {
    FileIndexLabel label;
    std::uint64_t text_size;
    std::uint64_t folder_count;
    std::uint64_t checksum;
    std::uint64_t magic;
};

}  // namespace file_index_format

/// Writes a new index from start to end, so that it never has to be in memory.
/// Until done(), read the folder next_path() and add() what is in it.
class FileIndexWriter {
  public:
    /// Takes the next bytes of the index. Returns false to give up.
    using Output = std::function<bool(std::string_view bytes)>;

    /// `top_folders` are full paths. While it writes, it needs some megabytes
    /// of `memory` for the folders.
    FileIndexWriter(const std::vector<std::string>& top_folders, Output output,
                    std::pmr::memory_resource& memory = *std::pmr::get_default_resource());

    [[nodiscard]] bool done() const { return failed_ || next_ == folders_.size(); }
    [[nodiscard]] std::string next_path();
    [[nodiscard]] std::pmr::memory_resource& memory() const {
        return *folders_.get_allocator().resource();
    }
    void add(const FolderContents& contents);
    /// Instead of add(), for a folder that cannot be read.
    void add_unreadable();

    /// Returns false if the output gave up.
    bool finish(const FileIndexLabel& label);

  private:
    void write(std::string_view bytes);
    void flush();
    std::string path(std::uint32_t folder) const;

    Output output_;
    std::pmr::vector<file_index_format::Folder> folders_;
    std::pmr::string folder_names_;
    std::pmr::vector<std::uint32_t> name_starts_;  ///< In `folder_names_`, for each folder.
    std::size_t next_ = 0;
    std::uint32_t parent_ = 0;  ///< The folder that `parent_path_` is about.
    std::string parent_path_;
    std::string waiting_;  ///< Not given to `output_` yet.
    std::uint64_t text_size_ = 0;
    std::uint64_t checksum_ = 0;
    bool failed_ = false;
};

/// Finds files and folders by name. Case, accents and punctuation do not matter.
/// Most of it is a finished index that somebody else holds in memory; what
/// changed since then is kept apart.
class FileIndex {
  public:
    struct Found {
        std::string name;
        std::string folder;
        bool operator==(const Found&) const = default;
    };

    /// Holds nothing.
    FileIndex() = default;

    /// `bytes` must stay the same and outlive the index. Nothing if they are
    /// not a complete and undamaged index.
    static std::optional<FileIndex> open(std::span<const char> bytes);

    [[nodiscard]] const FileIndexLabel& label() const { return footer_.label; }

    /// Best matches first, at most `limit`. Nothing for less than two letters.
    [[nodiscard]] std::vector<Found> find(std::string_view query, std::size_t limit,
                                          const RunJobs& run_jobs) const;

    /// Whether the inside of this folder is in the index.
    [[nodiscard]] bool has_folder(const std::string& path) const;
    [[nodiscard]] std::vector<std::string> unreadable_folders() const;

    /// Takes the new contents of a folder that the index has. Returns the
    /// folders in it that are new: read those next, they are still empty here.
    std::vector<std::string> replace(const std::string& path, const FolderContents& contents);

    /// About how much memory the changes take, in bytes.
    [[nodiscard]] std::size_t changes_size() const;

    /// Writes everything, with the changes, into a new index.
    /// `writer` must have the same top folders.
    void copy_to(FileIndexWriter& writer) const;

  private:
    using Folder = file_index_format::Folder;

    struct Changed {
        std::optional<std::uint32_t> old;  ///< Its record in the finished index, if any.
        FolderContents contents;
    };

    [[nodiscard]] bool is_sound() const;
    [[nodiscard]] std::string_view name(std::uint32_t folder) const;
    [[nodiscard]] std::string path(std::uint32_t folder) const;
    void get_contents(std::uint32_t folder, FolderContents& contents) const;
    [[nodiscard]] std::uint32_t folder_at(std::size_t position) const;
    [[nodiscard]] std::optional<std::uint32_t> folder_in(std::optional<std::uint32_t> parent,
                                                         std::string_view name) const;
    [[nodiscard]] std::optional<std::uint32_t> find_folder(std::string_view path) const;
    void forget(const std::string& path, std::optional<std::uint32_t> old);

    // The finished index.
    std::string_view text_;
    std::span<const Folder> folders_;  ///< The first one holds the top folders; one extra ends it.
    file_index_format::Footer footer_ = {};

    // The changes.
    std::vector<bool> outdated_;  ///< For each folder: its contents are changed or gone.
    std::map<std::string, Changed> changed_;
};

}  // namespace mll
