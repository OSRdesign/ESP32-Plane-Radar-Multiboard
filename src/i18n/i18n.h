#pragma once
#include <stddef.h>
#include <string>

// Translations. The program text is English and every user-visible string is written TR("English text").
// Each language is a table of English -> translation pairs (src/i18n/lang_xx.cpp); a string without an entry is
// shown in English. To add a language: write lang_xx.cpp, declare it and add it to LANGUAGES in i18n.cpp, then
// run tools/check_i18n.py. See docs/LANGUAGES.md.
// The CYD stays in English: its flash and RAM are nearly used up. Its build has no translation tables, TR() returns the
// English text and the Language button is hidden. Define LANGUAGES_ENABLED to 1 to override.
#ifndef LANGUAGES_ENABLED
#ifdef BOARD_CYD
#define LANGUAGES_ENABLED 0
#else
#define LANGUAGES_ENABLED 1
#endif
#endif

namespace i18n {

struct Entry {
  const char* en;    // the English text, exactly as written in TR("...") (printf placeholders included)
  const char* text;  // the translation, with the same placeholders in the same order
};

struct Language {
  const char* code;  // "en", "fr"
  const char* name;  // in that language: "English", "Francais"
  const Entry* entries;
  size_t count;
};

int count();
const Language& language(int index);
int current();
bool set(int index);  // false when there is no such language

// The translation of an English text in the current language, or the text itself.
const char* tr(const char* english);

// Copies html with every {{English text}} replaced by its translation (web pages served by the board).
std::string expand(const char* html);

}  // namespace i18n

// TR("English") translates now. N_("English") only marks a constant for translation: pass it to TR() where it is shown.
#define TR(text) i18n::tr(text)
#define N_(text) text
