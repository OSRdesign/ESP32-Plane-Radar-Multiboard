# Languages

The program text is English. Every text the user can see is written `TR("English text")` (or `N_("...")` for a
constant that is translated where it is shown, or `{{English text}}` inside the two web pages). Each language is a
table of English -> translation pairs in `src/i18n/lang_<code>.cpp`. A string with no entry (or an empty one) is
shown in English, so a half-finished language never breaks anything.

The choice is made in **Settings > About > Language**, stored in NVS (`lang`, index in the language list) and applied
at boot. The first entry of the list (English) is the default, so existing boards keep English after an update.

| Language | File | Boards |
|---|---|---|
| English | `lang_en.cpp` (no table) | all |
| French | `lang_fr.cpp` | Core2, JC3248W535C |

The **CYD stays in English**: its flash and RAM are nearly used up. `LANGUAGES_ENABLED` is 0 for `BOARD_CYD`
(see `src/i18n/i18n.h`): no table is compiled in, `TR()` returns its argument and the Language button is hidden.

## Add a language

1. Copy `src/i18n/lang_fr.cpp` to `lang_xx.cpp`; rename `LANG_FR` to `LANG_XX`, set the code and the name written
   in that language.
2. Declare it and add it to the list in `src/i18n/i18n.cpp` (`extern const Language LANG_XX;` and the `LANGUAGES`
   array, inside the `#if LANGUAGES_ENABLED` blocks).
3. List what is left to translate: `python tools/check_i18n.py --skeleton xx` prints every missing entry as
   `{"English", ""},`; paste them into the table and fill in the second string.
4. `python tools/check_i18n.py` must report no missing or mismatched entries.
5. Build the four envs, flash and look at the long screens (About, phone setup, receiver, photo).

Rules for translations:

- Keep the printf placeholders (`%d %s %u %%`) and their order, and the `\n` line breaks. The checker flags a
  difference. When the target language needs another word order, reword the text so the placeholders still come in the
  same order.
- Be short: buttons are 70-160 px wide. Compare with the English length.
- The fonts cover the Latin range U+00A0-U+017F (French, Spanish, German, Portuguese, Italian, Dutch, Polish,
  Czech...). Other scripts (Greek, Cyrillic, CJK) need a new font in `src/ui/fonts/` first, and use plain ASCII
  apostrophes and quotes (the typographic ones are outside the range).
- Not translated on purpose: aircraft data (callsigns, types), airport and city names from the online lookups, the
  units symbols (`km`, `kt`, `ft`), and the log lines on the serial port.
- The lookup `tidy()` rules and the date names (`DAYS`, `MONTHS` in `clock_page.cpp`) are translated like any text.

## Adding text to the program

Write `TR("English")`, run `tools/check_i18n.py`, add the entry to every language. A constant array holds
`N_("English")` and the code shows it with `TR(name)`.
