#include "core/query.hpp"

#include <initializer_list>
#include <string>
#include <string_view>

#include "check.hpp"

namespace {

using mll::Query;
using Step = Query::Step;

Query with_text(std::string_view text) {
    Query query;
    query.insert(text);
    return query;
}

/// The text with "[" and "]" around the selection, or "|" at the caret.
std::string show(const Query& query) {
    std::string text = query.text();
    if (!query.has_selection()) {
        return text.insert(query.caret(), "|");
    }
    CHECK(query.selected_text() ==
          text.substr(query.selection_start(), query.selection_end() - query.selection_start()));
    return text.insert(query.selection_end(), "]").insert(query.selection_start(), "[");
}

void test_typing() {
    Query query;
    CHECK(query.empty());
    query.erase_left(Step::kCharacter);
    query.erase_right(Step::kCharacter);
    CHECK(show(query) == "|");

    query.insert("São 🙂");
    query.erase_left(Step::kCharacter);
    CHECK(show(query) == "São |");
    query.insert("a\nb\tc");
    CHECK(show(query) == "São a b c|");
    query.move_to(1, false);
    query.insert("--");
    CHECK(show(query) == "S--|ão a b c");
    query.erase_right(Step::kCharacter);
    CHECK(show(query) == "S--|o a b c");
    query.clear();
    CHECK(query.empty() && show(query) == "|");
}

void test_moving() {
    Query query = with_text("open my-file.txt");
    query.move_right(Step::kCharacter, false);
    CHECK(show(query) == "open my-file.txt|");
    query.move_left(Step::kWord, false);
    CHECK(show(query) == "open my-file.|txt");
    query.move_left(Step::kWord, false);
    CHECK(show(query) == "open my-|file.txt");
    query.move_left(Step::kCharacter, false);
    CHECK(show(query) == "open my|-file.txt");
    query.move_right(Step::kWord, false);
    CHECK(show(query) == "open my-file|.txt");
    query.move_left(Step::kAll, false);
    CHECK(show(query) == "|open my-file.txt");
    query.move_left(Step::kWord, false);
    query.move_right(Step::kWord, false);
    CHECK(show(query) == "open| my-file.txt");
    query.erase_left(Step::kAll);
    CHECK(show(query) == "| my-file.txt");
    query.erase_right(Step::kWord);
    CHECK(show(query) == "|-file.txt");
    query.move_right(Step::kAll, false);
    query.erase_left(Step::kWord);
    CHECK(show(query) == "-file.|");
}

void test_selecting() {
    Query query = with_text("one two");
    query.move_left(Step::kCharacter, true);
    query.move_left(Step::kCharacter, true);
    CHECK(show(query) == "one t[wo]");
    query.move_right(Step::kCharacter, true);
    CHECK(show(query) == "one tw[o]");
    query.move_left(Step::kWord, true);
    CHECK(show(query) == "one [two]");
    // An arrow goes to that end of the selection.
    query.move_right(Step::kCharacter, false);
    CHECK(show(query) == "one two|");
    query.move_left(Step::kWord, true);
    query.move_left(Step::kCharacter, false);
    CHECK(show(query) == "one |two");

    query.move_right(Step::kAll, true);
    query.insert("");
    CHECK(show(query) == "one [two]");
    query.insert("2");
    CHECK(show(query) == "one 2|");
    query.select_all();
    CHECK(show(query) == "[one 2]");
    query.erase_left(Step::kCharacter);
    CHECK(show(query) == "|");
    query.select_all();
    CHECK(!query.has_selection());

    query = with_text("one two");
    query.move_to(3, false);
    query.move_to(5, true);
    CHECK(show(query) == "one[ t]wo");
    query.move_to(1, true);  // Past where it began.
    CHECK(show(query) == "o[ne] two");
    query.erase_right(Step::kAll);
    CHECK(show(query) == "o| two");
    query.move_to(99, false);
    CHECK(show(query) == "o two|");
}

void test_words() {
    const auto word_at = [](std::string_view text, std::size_t position) {
        Query query = with_text(text);
        query.select_word_at(position);
        return query.selected_text();
    };
    for (const std::size_t position : {0U, 2U, 3U}) {
        CHECK(word_at("one, two", position) == "one");
    }
    CHECK(word_at("one, two", 4) == ", ");
    CHECK(word_at("one, two", 5) == "two");
    CHECK(word_at("one, two", 99) == "two");
    CHECK(word_at("São João", 2) == "São");
    CHECK(word_at("", 0).empty());
}

void test_characters() {
    // What looks like one character is one step.
    for (const std::string_view character :
         {"é", "e\u0301", "🙂", "👍🏽", "👩‍👩‍👧", "❤️", "🇵🇹", "1️⃣"}) {
        Query query = with_text("a" + std::string(character) + "b");
        query.move_left(Step::kCharacter, false);
        const std::size_t end = query.caret();
        query.move_left(Step::kCharacter, false);
        CHECK(query.caret() == 1 && end == 1 + character.size());
        CHECK(query.after(1) == end);
        query.move_to(end - 1, false);
        CHECK(query.caret() == 1);
        query.erase_right(Step::kCharacter);
        CHECK(query.text() == "ab");
    }
    Query flags = with_text("🇵🇹🇩🇰🇦🇪");
    flags.erase_left(Step::kCharacter);
    CHECK(flags.text() == "🇵🇹🇩🇰");
    flags.move_left(Step::kCharacter, false);
    CHECK(flags.caret() == 8);
}

void test_long_text() {
    Query query = with_text(std::string(Query::kMaxBytes - 3, 'a'));
    query.insert("🙂");  // Four bytes: all or nothing.
    CHECK(query.text().size() == Query::kMaxBytes - 3);
    query.insert("éé");
    CHECK(query.text().size() == Query::kMaxBytes - 1 && query.text().ends_with("é"));
    query.insert("bcd");
    CHECK(query.text().size() == Query::kMaxBytes && query.text().ends_with("éb"));
    query.insert("x");
    CHECK(query.text().ends_with("éb"));
    query.select_all();
    query.insert(std::string(5000, 'c'));
    CHECK(query.text() == std::string(Query::kMaxBytes, 'c'));
}

void test_broken_text() {
    // It must never run past an end.
    for (const std::string_view broken :
         {"\x80\x80", "\xF0", "a\xE2\x80", "\xF0\x9F", "\xCC\x81", "\xFF\xFE\x80"}) {
        for (std::size_t position = 0; position <= broken.size(); ++position) {
            Query query = with_text(broken);
            query.move_to(position, false);
            query.select_word_at(position);
            query.move_right(Step::kCharacter, true);
            query.move_left(Step::kWord, true);
            query.move_right(Step::kWord, false);
            for (int i = 0; i < 4; ++i) {
                query.erase_left(Step::kCharacter);
                query.erase_right(Step::kCharacter);
            }
            CHECK(query.empty());
        }
    }
}

}  // namespace

int main() {
    test_typing();
    test_moving();
    test_selecting();
    test_words();
    test_characters();
    test_long_text();
    test_broken_text();
}
