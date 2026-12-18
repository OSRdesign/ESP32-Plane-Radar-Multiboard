#include "i18n.h"

#include <stdlib.h>
#include <string.h>

namespace i18n {

extern const Language LANG_EN;
#if LANGUAGES_ENABLED
extern const Language LANG_FR;
#endif

namespace {

// First one is the default. Boards with too little room can list only English (see LANGUAGES_ENABLED).
#if LANGUAGES_ENABLED
const Language* const LANGUAGES[] = {&LANG_EN, &LANG_FR};
#else
const Language* const LANGUAGES[] = {&LANG_EN};
#endif
constexpr int LANGUAGE_COUNT = sizeof(LANGUAGES) / sizeof(LANGUAGES[0]);

constexpr size_t MAX_ENTRIES = 600;
const Entry* sorted[MAX_ENTRIES];  // the current language's entries ordered by English text
size_t sortedCount = 0;
int active = 0;

int compare(const void* a, const void* b) {
  return strcmp((*static_cast<const Entry* const*>(a))->en, (*static_cast<const Entry* const*>(b))->en);
}

}  // namespace

int count() { return LANGUAGE_COUNT; }

const Language& language(int index) { return *LANGUAGES[index >= 0 && index < LANGUAGE_COUNT ? index : 0]; }

int current() { return active; }

bool set(int index) {
  if (index < 0 || index >= LANGUAGE_COUNT) return false;
  active = index;
  const Language& lang = *LANGUAGES[index];
  sortedCount = lang.count < MAX_ENTRIES ? lang.count : MAX_ENTRIES;
  for (size_t i = 0; i < sortedCount; ++i) sorted[i] = &lang.entries[i];
  qsort(sorted, sortedCount, sizeof(sorted[0]), compare);
  return true;
}

const char* tr(const char* english) {
  if (!sortedCount || !english) return english;
  const Entry key = {english, nullptr};
  const Entry* keyPtr = &key;
  const Entry* const* found =
      static_cast<const Entry* const*>(bsearch(&keyPtr, sorted, sortedCount, sizeof(sorted[0]), compare));
  return found && (*found)->text && (*found)->text[0] ? (*found)->text : english;
}

std::string expand(const char* html) {
  std::string out;
  for (const char* p = html; *p;) {
    if (p[0] == '{' && p[1] == '{') {
      const char* end = strstr(p + 2, "}}");
      if (end) {
        const std::string key(p + 2, end);
        out += tr(key.c_str());
        p = end + 2;
        continue;
      }
    }
    out += *p++;
  }
  return out;
}

}  // namespace i18n
