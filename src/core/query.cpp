#include "core/query.hpp"

#include <algorithm>
#include <array>

#include "core/text.hpp"
#include "core/utf8.hpp"

namespace mll {
namespace {

bool is_control(char c) { return (c >= 0 && c < ' ') || c == '\x7F'; }

/// The code of the character that starts at `position`.
char32_t code_at(std::string_view text, std::size_t position) {
    return first_character(text.substr(position)).code;
}

constexpr char32_t kJoiner = 0x200D;  ///< Makes one picture of two emoji.

bool is_flag_letter(char32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; }

/// Whether it changes the character before it: accents, skin tones and the like.
bool is_mark(char32_t c) {
    constexpr std::array<CharacterRange, 6> kMarks = {{{0x0300, 0x036F},
                                                       {kJoiner, kJoiner},
                                                       {0x20D0, 0x20FF},
                                                       {0xFE00, 0xFE0F},
                                                       {0x1F3FB, 0x1F3FF},
                                                       {0xE0020, 0xE007F}}};
    return is_in(kMarks, c);
}

std::size_t previous_code_at(std::string_view text, std::size_t position) {
    do {
        --position;
    } while (position > 0 && is_inside_character(text[position]));
    return position;
}

}  // namespace

std::size_t Query::selection_start() const { return std::min(caret_, anchor_); }
std::size_t Query::selection_end() const { return std::max(caret_, anchor_); }

std::string Query::selected_text() const {
    return text_.substr(selection_start(), selection_end() - selection_start());
}

std::size_t Query::after(std::size_t position) const {
    return right_of(position, Step::kCharacter);
}

void Query::insert(std::string_view utf8) {
    if (utf8.empty()) {
        return;
    }
    erase(selection_start(), selection_end());
    std::size_t room = std::min(kMaxBytes - text_.size(), utf8.size());
    while (room > 0 && room < utf8.size() && is_inside_character(utf8[room])) {
        --room;
    }
    std::string line(utf8.substr(0, room));
    std::ranges::replace_if(line, is_control, ' ');
    text_.insert(caret_, line);
    move_to(caret_ + line.size(), false);
}

void Query::erase_left(Step step) {
    erase(has_selection() ? selection_start() : left_of(caret_, step), selection_end());
}

void Query::erase_right(Step step) {
    erase(selection_start(), has_selection() ? selection_end() : right_of(caret_, step));
}

void Query::clear() { erase(0, text_.size()); }

void Query::move_left(Step step, bool selecting) {
    const bool ends_selection = has_selection() && !selecting && step == Step::kCharacter;
    move_to(ends_selection ? selection_start() : left_of(caret_, step), selecting);
}

void Query::move_right(Step step, bool selecting) {
    const bool ends_selection = has_selection() && !selecting && step == Step::kCharacter;
    move_to(ends_selection ? selection_end() : right_of(caret_, step), selecting);
}

void Query::move_to(std::size_t position, bool selecting) {
    caret_ = std::min(position, text_.size());
    while (!is_position(caret_)) {
        --caret_;
    }
    if (!selecting) {
        anchor_ = caret_;
    }
}

void Query::select_word_at(std::size_t position) {
    std::size_t start = std::min(position, text_.size());
    std::size_t end = start;
    // Between two words, what is there counts as one: the space, or the punctuation.
    const bool in_word = (end < text_.size() && is_in_word(text_[end])) ||
                         (start > 0 && is_in_word(text_[start - 1]));
    while (start > 0 && is_in_word(text_[start - 1]) == in_word) {
        --start;
    }
    while (end < text_.size() && is_in_word(text_[end]) == in_word) {
        ++end;
    }
    move_to(start, false);
    move_to(end, true);
}

void Query::select_all() {
    move_to(0, false);
    move_to(text_.size(), true);
}

bool Query::is_position(std::size_t position) const {
    if (position == 0 || position >= text_.size()) {
        return true;
    }
    if (is_inside_character(text_[position])) {
        return false;
    }
    const char32_t next = code_at(text_, position);
    std::size_t before = previous_code_at(text_, position);
    if (is_mark(next) || code_at(text_, before) == kJoiner) {
        return false;
    }
    // Two of these letters make a flag, so there is only a place after every second one.
    std::size_t flag_letters = 0;
    while (is_flag_letter(next) && is_flag_letter(code_at(text_, before))) {
        ++flag_letters;
        if (before == 0) {
            break;
        }
        before = previous_code_at(text_, before);
    }
    return flag_letters % 2 == 0;
}

std::size_t Query::left_of(std::size_t position, Step step) const {
    if (position == 0 || step == Step::kAll) {
        return 0;
    }
    if (step == Step::kCharacter) {
        do {
            --position;
        } while (!is_position(position));
        return position;
    }
    while (position > 0 && !is_in_word(text_[position - 1])) {
        --position;
    }
    while (position > 0 && is_in_word(text_[position - 1])) {
        --position;
    }
    return position;
}

std::size_t Query::right_of(std::size_t position, Step step) const {
    if (position >= text_.size() || step == Step::kAll) {
        return text_.size();
    }
    if (step == Step::kCharacter) {
        do {
            ++position;
        } while (!is_position(position));
        return position;
    }
    while (position < text_.size() && !is_in_word(text_[position])) {
        ++position;
    }
    while (position < text_.size() && is_in_word(text_[position])) {
        ++position;
    }
    return position;
}

void Query::erase(std::size_t start, std::size_t end) {
    text_.erase(start, end - start);
    move_to(start, false);
}

}  // namespace mll
