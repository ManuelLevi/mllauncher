#include "app/clipboard_keeper.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <utility>

#include "core/menu.hpp"
#include "platform/time_zones.hpp"

namespace mll {
namespace {

constexpr const char* kFileName = "clipboard.sqlite";
constexpr std::chrono::days kBetweenCleanings(1);

std::chrono::sys_seconds time_now() {
    return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
}

}  // namespace

ClipboardKeeper::ClipboardKeeper(std::string data_folder)
    : file_(std::move(data_folder) + kFileName) {}

ClipboardKeeper::ClipboardKeeper(std::string data_folder, const std::string& clipboard_name)
    : file_(std::move(data_folder) + kFileName), clipboard_(clipboard_name) {}

ClipboardKeeper::~ClipboardKeeper() { wait_for_cleaner(); }

void ClipboardKeeper::configure(Choice choice) {
    if (choice == choice_) {
        return;
    }
    wait_for_cleaner();
    choice_ = std::move(choice);
    if (!choice_->on) {
        clipboard_.stop_watching();
        store_.reset();
        return;
    }
    if (!store_) {
        store_.emplace(file_);
        if (!store_->is_open()) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not open the clipboard history");
        }
        clipboard_.watch(ClipboardStore::kMaxBytes, [this](std::string_view text) { keep(text); });
    }
    clean();
}

std::vector<Result> ClipboardKeeper::find(std::string_view query) {
    if (!store_ || !ClipboardStore::is_for(query)) {
        return {};
    }
    wait_for_cleaner();
    return store_->find(query, Menu::kMaxResults, time_now(), platform::zones());
}

void ClipboardKeeper::paste(std::string_view id) {
    wait_for_cleaner();
    const auto text = store_ ? store_->text(id) : std::nullopt;
    if (text) {
        clipboard_.paste(*text);
        keep(*text);
    }
}

void ClipboardKeeper::clear() {
    wait_for_cleaner();
    if (store_) {
        store_->clear();
    } else {
        ClipboardStore::delete_file(file_);
    }
}

void ClipboardKeeper::keep(std::string_view text) {
    wait_for_cleaner();
    store_->add(text, time_now());
    clean_if_due();
}

void ClipboardKeeper::clean_if_due() {
    if (store_ && time_now() >= next_cleaning_) {
        clean();
    }
}

void ClipboardKeeper::clean() {
    wait_for_cleaner();
    const auto now = time_now();
    next_cleaning_ = now + kBetweenCleanings;
    cleaner_ = std::thread([&store = *store_, choice = *choice_, now] {
        store.set_skip_words(choice.skip);
        store.delete_before(now - std::chrono::days(std::max(choice.days, 1)));
    });
}

void ClipboardKeeper::wait_for_cleaner() {
    if (cleaner_.joinable()) {
        cleaner_.join();
    }
}

}  // namespace mll
