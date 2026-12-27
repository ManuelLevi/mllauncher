#include "features/files/file_index.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>

#include "core/text.hpp"
#include "features/files/name_search.hpp"

namespace mll {
namespace {

using file_index_format::Footer;
using Folder = file_index_format::Folder;

/// Change it whenever the format changes.
constexpr std::uint64_t kMagic = 0x32'78'64'6E'69'6C'6C'6D;  // "mllindx2"

/// Not covered by the checksum: the checksum itself and the magic number.
constexpr std::size_t kUnchecked = 2 * sizeof(std::uint64_t);
constexpr std::size_t kWord = sizeof(std::uint64_t);
constexpr std::size_t kWriteSize = 1U << 18U;
constexpr std::uint64_t kMaxText = std::numeric_limits<std::uint32_t>::max();

static_assert(sizeof(Folder) == 24 && sizeof(Footer) == 56);
static_assert(std::is_trivially_copyable_v<Folder> && std::is_trivially_copyable_v<Footer>);

/// `bytes` must hold whole words of eight bytes.
std::uint64_t add_to_checksum(std::uint64_t checksum, std::string_view bytes) {
    constexpr std::uint64_t kFactor = 0x9E37'79B9'7F4A'7C15;
    for (std::size_t at = 0; at + kWord <= bytes.size(); at += kWord) {
        std::uint64_t word = 0;
        std::memcpy(&word, bytes.data() + at, kWord);
        checksum = std::rotl(checksum ^ word, 29) * kFactor;
    }
    return checksum;
}

template <typename T>
std::string_view as_bytes(const T& value) {
    return {reinterpret_cast<const char*>(&value), sizeof(T)};
}

std::size_t padding(std::uint64_t text_size) { return (kWord - text_size % kWord) % kWord; }

struct Candidate {
    std::uint32_t rank;
    std::string folder;
    std::string_view name;
};

std::ptrdiff_t depth(std::string_view path) { return std::ranges::count(path, '/'); }

}  // namespace

// ----- FolderContents

void FolderContents::clear() {
    names.clear();
    folders.clear();
}

void FolderContents::add(std::string_view name) { append_name(names, name); }

void FolderContents::add_folder(std::string_view name, std::uint64_t id) {
    folders.push_back({static_cast<std::uint32_t>(names.size()), id});
    add(name);
}

std::string_view FolderContents::name(const Folder& folder) const {
    return name_at(names, folder.name);
}

// ----- FileIndexWriter

FileIndexWriter::FileIndexWriter(const std::vector<std::string>& top_folders, Output output,
                                 std::pmr::memory_resource& memory)
    : output_(std::move(output)), folders_(&memory), folder_names_(&memory), name_starts_(&memory) {
    FolderContents top;
    for (const std::string& folder : top_folders) {
        top.folders.push_back({static_cast<std::uint32_t>(top.names.size()), 1});
        top.names.append(folder).push_back('\0');
    }
    folders_.push_back({});
    name_starts_.push_back(0);
    add(top);
}

std::string FileIndexWriter::path(std::uint32_t folder) const {
    const std::string_view name = name_at(folder_names_, name_starts_[folder]);
    const std::uint32_t parent = folders_[folder].parent;
    return parent == 0 ? std::string(name) : join_path(path(parent), name);
}

std::string FileIndexWriter::next_path() {
    const std::uint32_t parent = folders_[next_].parent;
    if (parent == 0) {
        return path(static_cast<std::uint32_t>(next_));
    }
    if (parent != parent_) {
        parent_ = parent;
        parent_path_ = path(parent);
    }
    return join_path(parent_path_, name_at(folder_names_, name_starts_[next_]));
}

void FileIndexWriter::add(const FolderContents& contents) {
    if (text_size_ + contents.names.size() > kMaxText) {
        add_unreadable();
        return;
    }
    const auto start = static_cast<std::uint32_t>(text_size_);
    folders_[next_].contents = start;
    folders_[next_].first_folder = static_cast<std::uint32_t>(folders_.size());
    for (const FolderContents::Folder& folder : contents.folders) {
        folders_.push_back({.id = folder.id,
                            .name = start + folder.name,
                            .parent = static_cast<std::uint32_t>(next_),
                            .contents = 0,
                            .first_folder = 0});
        name_starts_.push_back(static_cast<std::uint32_t>(folder_names_.size()));
        folder_names_.append(contents.name(folder)).push_back('\0');
    }
    text_size_ += contents.names.size();
    write(contents.names);
    ++next_;
}

void FileIndexWriter::add_unreadable() {
    folders_[next_].id = 0;
    add({});
}

bool FileIndexWriter::finish(const FileIndexLabel& label) {
    const Footer footer = {.label = label,
                           .text_size = text_size_,
                           .folder_count = folders_.size(),
                           .checksum = 0,
                           .magic = kMagic};
    folders_.push_back({.id = 0,
                        .name = 0,
                        .parent = 0,
                        .contents = static_cast<std::uint32_t>(text_size_),
                        .first_folder = static_cast<std::uint32_t>(folders_.size())});
    write(std::string(padding(text_size_), '\0'));
    for (const Folder& folder : folders_) {
        write(as_bytes(folder));
    }
    write(as_bytes(footer).substr(0, sizeof(Footer) - kUnchecked));
    flush();
    const std::uint64_t checksum = checksum_;
    write(as_bytes(checksum));
    write(as_bytes(footer.magic));
    flush();
    return !failed_;
}

void FileIndexWriter::write(std::string_view bytes) {
    while (!bytes.empty()) {
        const std::string_view part = bytes.substr(0, kWriteSize - waiting_.size());
        waiting_.append(part);
        bytes.remove_prefix(part.size());
        if (waiting_.size() == kWriteSize) {
            flush();
        }
    }
}

void FileIndexWriter::flush() {
    checksum_ = add_to_checksum(checksum_, waiting_);
    failed_ = failed_ || !output_(waiting_);
    waiting_.clear();
}

// ----- FileIndex

std::optional<FileIndex> FileIndex::open(std::span<const char> bytes) {
    const std::string_view all(bytes.data(), bytes.size());
    const auto address = reinterpret_cast<std::uintptr_t>(bytes.data());
    if (all.size() < sizeof(Footer) || all.size() % kWord != 0 || address % alignof(Folder) != 0) {
        return std::nullopt;
    }
    FileIndex index;
    Footer& footer = index.footer_;
    std::memcpy(&footer, all.data() + all.size() - sizeof(Footer), sizeof(Footer));
    const std::size_t space = all.size() - sizeof(Footer);
    if (footer.magic != kMagic || footer.text_size > std::min<std::uint64_t>(space, kMaxText) ||
        footer.folder_count > space / sizeof(Folder)) {
        return std::nullopt;
    }
    const std::size_t folders_start = footer.text_size + padding(footer.text_size);
    if (folders_start + (footer.folder_count + 1) * sizeof(Folder) != space ||
        add_to_checksum(0, all.substr(0, all.size() - kUnchecked)) != footer.checksum) {
        return std::nullopt;
    }
    index.text_ = all.substr(0, footer.text_size);
    index.folders_ = {reinterpret_cast<const Folder*>(all.data() + folders_start),
                      footer.folder_count + 1};
    index.outdated_.resize(index.folders_.size());
    if (!index.is_sound()) {
        return std::nullopt;
    }
    return index;
}

/// The rest of the code can trust every position in the records after this.
bool FileIndex::is_sound() const {
    const Folder& top = folders_.front();
    const Folder& end = folders_.back();
    const std::size_t count = folders_.size() - 1;
    if (count == 0 || top.contents != 0 || top.first_folder != 1 || end.contents != text_.size() ||
        end.first_folder != count || (!text_.empty() && text_.back() != '\0')) {
        return false;
    }
    for (std::size_t i = 1; i <= count; ++i) {
        const Folder& folder = folders_[i];
        const Folder& previous = folders_[i - 1];
        const bool in_order =
            folder.contents >= previous.contents && folder.contents <= text_.size() &&
            folder.first_folder >= previous.first_folder && folder.first_folder <= count;
        const bool starts_well = folder.contents == 0 || text_[folder.contents - 1] == '\0';
        const bool is_folder = i == count || (folder.first_folder > i && folder.parent < i &&
                                              folder.name < text_.size());
        if (!in_order || !starts_well || !is_folder) {
            return false;
        }
    }
    return true;
}

std::string_view FileIndex::name(std::uint32_t folder) const {
    return name_at(text_, folders_[folder].name);
}

std::string FileIndex::path(std::uint32_t folder) const {
    const std::uint32_t parent = folders_[folder].parent;
    return parent == 0 ? std::string(name(folder)) : join_path(path(parent), name(folder));
}

void FileIndex::get_contents(std::uint32_t folder, FolderContents& contents) const {
    const Folder& start = folders_[folder];
    const Folder& end = folders_[folder + 1];
    contents.names = text_.substr(start.contents, end.contents - start.contents);
    contents.folders.clear();
    for (std::uint32_t i = start.first_folder; i < end.first_folder; ++i) {
        contents.folders.push_back({folders_[i].name - start.contents, folders_[i].id});
    }
}

/// The folder that holds the name at `position`.
std::uint32_t FileIndex::folder_at(std::size_t position) const {
    const auto after = std::ranges::upper_bound(folders_, position, {}, &Folder::contents);
    return static_cast<std::uint32_t>(after - folders_.begin() - 1);
}

std::optional<std::uint32_t> FileIndex::folder_in(std::optional<std::uint32_t> parent,
                                                  std::string_view name) const {
    if (!parent) {
        return std::nullopt;
    }
    for (std::uint32_t i = folders_[*parent].first_folder; i < folders_[*parent + 1].first_folder;
         ++i) {
        if (this->name(i) == name) {
            return i;
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> FileIndex::find_folder(std::string_view path) const {
    if (folders_.empty()) {
        return std::nullopt;
    }
    for (std::uint32_t top = 1; top < folders_[1].first_folder; ++top) {
        std::string_view rest = path;
        if (!take_prefix(rest, name(top)) || (!rest.empty() && rest.front() != '/')) {
            continue;
        }
        std::optional<std::uint32_t> folder = top;
        while (folder && !rest.empty()) {
            rest.remove_prefix(1);
            const std::string_view next = rest.substr(0, rest.find('/'));
            folder = folder_in(folder, next);
            rest.remove_prefix(next.size());
        }
        return folder;
    }
    return std::nullopt;
}

bool FileIndex::has_folder(const std::string& path) const {
    if (changed_.contains(path)) {
        return true;
    }
    const auto folder = find_folder(path);
    return folder && !outdated_[*folder];
}

std::vector<std::string> FileIndex::unreadable_folders() const {
    std::vector<std::string> paths;
    for (std::uint32_t i = 1; i + 1 < folders_.size(); ++i) {
        if (folders_[i].id == 0) {
            paths.push_back(path(i));
        }
    }
    return paths;
}

std::vector<std::string> FileIndex::replace(const std::string& path,
                                            const FolderContents& contents) {
    if (!has_folder(path)) {
        return {};
    }
    const auto known = changed_.find(path);
    const bool is_changed = known != changed_.end();
    const auto old = is_changed ? known->second.old : find_folder(path);
    FolderContents before(*contents.names.get_allocator().resource());
    if (is_changed) {
        before = known->second.contents;
    } else {
        get_contents(*old, before);
    }
    if (contents == before) {
        return {};
    }

    std::map<std::string_view, std::uint64_t> gone;
    for (const FolderContents::Folder& folder : before.folders) {
        gone.emplace(before.name(folder), folder.id);
    }
    std::vector<std::string_view> added;
    for (const FolderContents::Folder& folder : contents.folders) {
        const std::string_view name = contents.name(folder);
        const auto same = gone.find(name);
        if (same != gone.end() && same->second == folder.id) {
            gone.erase(same);
        } else {
            added.push_back(name);
        }
    }

    for (const auto& [name, id] : gone) {
        forget(join_path(path, name), folder_in(old, name));
    }
    std::vector<std::string> new_folders;
    for (const std::string_view name : added) {
        new_folders.push_back(join_path(path, name));
        changed_[new_folders.back()] = {.old = folder_in(old, name), .contents = {}};
    }
    if (old) {
        outdated_[*old] = true;
    }
    changed_[path] = {.old = old, .contents = contents};
    return new_folders;
}

/// Drops a folder and everything below it.
void FileIndex::forget(const std::string& path, std::optional<std::uint32_t> old) {
    if (old) {
        // The folders inside neighbours are neighbours too.
        std::uint32_t first = *old;
        std::uint32_t end = first + 1;
        while (first < end) {
            std::fill(outdated_.begin() + first, outdated_.begin() + end, true);
            first = folders_[first].first_folder;
            end = folders_[end].first_folder;
        }
    }
    changed_.erase(path);
    const std::string inside = path + "/";
    const auto first = changed_.lower_bound(inside);
    auto end = first;
    while (end != changed_.end() && end->first.starts_with(inside)) {
        ++end;
    }
    changed_.erase(first, end);
}

std::size_t FileIndex::changes_size() const {
    constexpr std::size_t kNodeSize = 160;
    std::size_t size = 0;
    for (const auto& [path, changed] : changed_) {
        size += kNodeSize + path.size() + changed.contents.names.size() +
                changed.contents.folders.size() * sizeof(FolderContents::Folder);
    }
    return size;
}

void FileIndex::copy_to(FileIndexWriter& writer) const {
    constexpr std::uint32_t kNone = 0;
    // The records of the folders, in the order in which the writer asks for them.
    std::pmr::vector<std::uint32_t> old(&writer.memory());
    old.reserve(folders_.size());
    const auto add_range = [&](std::uint32_t folder) {
        for (std::uint32_t i = folders_[folder].first_folder; i < folders_[folder + 1].first_folder;
             ++i) {
            old.push_back(i);
        }
    };
    add_range(0);
    FolderContents contents(writer.memory());
    for (std::size_t next = 0; !writer.done() && next < old.size(); ++next) {
        const std::uint32_t folder = old[next];
        if (folder != kNone && !outdated_[folder]) {
            add_range(folder);
            get_contents(folder, contents);
            writer.add(contents);
            continue;
        }
        const auto changed = changed_.find(writer.next_path());
        if (changed == changed_.end()) {
            writer.add_unreadable();
            continue;
        }
        const auto& [record, now] = changed->second;
        for (const FolderContents::Folder& inside : now.folders) {
            old.push_back(folder_in(record, now.name(inside)).value_or(kNone));
        }
        writer.add(now);
    }
}

std::vector<FileIndex::Found> FileIndex::find(std::string_view typed, std::size_t limit,
                                              const RunJobs& run_jobs) const {
    const std::optional<NameQuery> query = read_name_query(typed);
    if (!query || limit == 0) {
        return {};
    }

    std::vector<Candidate> candidates;
    if (!folders_.empty() && folders_[1].contents < text_.size()) {
        const std::size_t start = folders_[1].contents;  // The top folders are not searched.
        const auto is_current = [&](std::size_t at) { return !outdated_[folder_at(start + at)]; };
        for (const NameHit& hit :
             search_long_names(text_.substr(start), *query, limit, run_jobs, is_current)) {
            const std::size_t position = start + hit.position;
            candidates.emplace_back(hit.rank, path(folder_at(position)), name_at(text_, position));
        }
    }

    // Folders closer to the top go first, as in the finished index.
    std::vector<const std::pair<const std::string, Changed>*> changed;
    for (const auto& folder : changed_) {
        changed.push_back(&folder);
    }
    std::ranges::stable_sort(changed, {}, [](const auto* folder) { return depth(folder->first); });
    BestNameHits best(limit);
    for (std::size_t i = 0; i < changed.size(); ++i) {
        search_names(changed[i]->second.contents.names, i, *query, best);
    }
    for (const NameHit& hit : best.hits()) {
        const auto& [folder, inside] = *changed[hit.source];
        candidates.emplace_back(hit.rank, folder, name_at(inside.contents.names, hit.position));
    }

    std::ranges::sort(candidates, {}, [](const Candidate& candidate) {
        return std::tuple(candidate.rank, depth(candidate.folder),
                          std::string_view(candidate.folder), candidate.name);
    });
    std::vector<Found> found;
    for (Candidate& candidate : candidates | std::views::take(limit)) {
        found.push_back({std::string(candidate.name), std::move(candidate.folder)});
    }
    return found;
}

}  // namespace mll
