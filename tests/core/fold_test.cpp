#include "core/fold.hpp"

#include <vector>

#include "check.hpp"

using mll::fold;

int main() {
    // Case, accents (in both ways Unicode can store them) and punctuation.
    CHECK(fold("São-Paulo").text == "sao paulo");
    CHECK(fold("Sa\u0303o").text == "sao");
    CHECK(fold("  Notes (old)  ").text == "notes old");
    CHECK(fold("ÇÉÑÖÜÝß×÷").text == "cenouysx/");
    CHECK(fold("ĀĆĎĒĜĤĨĴĶĹŃŌŒŔŚŢŨŴŶŹſ").text == "acdeghijklnoorstuwyzs");
    CHECK(fold("ąčđěģħıĳĵĸłŋőœřšŧųŵŸžſ").text == "acdeghiijklnoorstuwyzs");
    CHECK(fold("Привет Ёж Ωmega").text == "привет ёж ωmega");
    CHECK(fold("日本語 🙂").text == "日本語 🙂");

    // Words start after a space and at a capital inside a name.
    CHECK((fold("QuickTime Player").word_starts == std::vector<std::size_t>{0, 5, 10}));
    CHECK((fold("VLC").word_starts == std::vector<std::size_t>{0}));

    // Nothing to search for.
    CHECK(fold("").text.empty());
    CHECK(fold(" .,- ").text.empty());

    // Broken text is kept harmless.
    CHECK(fold("a\xC3").text == "a\uFFFD");
    CHECK(fold("\xF0\x9F"
               "b")
              .text ==
          "\uFFFD\uFFFD"
          "b");
    return 0;
}
