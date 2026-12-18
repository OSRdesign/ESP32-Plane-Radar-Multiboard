Accent fonts for the Montserrat sizes the app uses (10, 12, 14, 16, 20, 24 px): Latin-1 Supplement and Latin
Extended-A (U+00A0-U+017F), so accented letters in city, operator and photographer names are drawn.
Generated from LVGL's own Montserrat-Medium.ttf (scripts/built_in_font) with lv_font_conv 1.5.3:

  lv_font_conv --font Montserrat-Medium.ttf --size <N> --bpp 4 --format lvgl --range 0xA0-0x17F \
    --lv-font-name lv_font_accents_<N> --lv-include lvgl.h -o lv_font_accents_<N>.c

theme::font() sets each one as the fallback of the matching built-in font. Montserrat is licensed under the SIL
Open Font License.
