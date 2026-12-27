#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace mll {

/// The text typed in the search box, with a caret and a selection like in any
/// text field. Kept as single-line UTF-8. Positions count bytes and are always
/// between two characters.
class Query {
  public:
    /// The rest of a longer text is left out: each letter costs memory to draw.
    static constexpr std::size_t kMaxBytes = 1000;

    /// How far the caret goes at once.
    enum class Step { kCharacter, kWord, kAll };

    [[nodiscard]] const std::string& text() const { return text_; }
    [[nodiscard]] bool empty() const { return text_.empty(); }
    [[nodiscard]] std::size_t caret() const { return caret_; }
    [[nodiscard]] bool has_selection() const { return caret_ != anchor_; }
    [[nodiscard]] std::size_t selection_start() const;
    [[nodiscard]] std::size_t selection_end() const;
    [[nodiscard]] std::string selected_text() const;

    /// The next position to the right.
    [[nodiscard]] std::size_t after(std::size_t position) const;

    /// Puts text at the caret, in place of the selection. Line breaks and tabs become spaces.
    void insert(std::string_view utf8);
    /// These remove the selection. Without one, they remove a step from the caret.
    void erase_left(Step step);
    void erase_right(Step step);
    void clear();

    /// With `selecting`, the selection grows or shrinks; without it, it goes away.
    void move_left(Step step, bool selecting);
    void move_right(Step step, bool selecting);
    void move_to(std::size_t position, bool selecting);
    void select_word_at(std::size_t position);
    void select_all();

  private:
    [[nodiscard]] bool is_position(std::size_t position) const;
    [[nodiscard]] std::size_t left_of(std::size_t position, Step step) const;
    [[nodiscard]] std::size_t right_of(std::size_t position, Step step) const;
    void erase(std::size_t start, std::size_t end);

    std::string text_;
    std::size_t caret_ = 0;
    std::size_t anchor_ = 0;  ///< The other end of the selection.
};

}  // namespace mll
