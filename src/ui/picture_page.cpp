#include <Arduino.h>
#include <lvgl.h>

#include "../config.h"
#include "../hal/hal.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

// Panel gamma and voltage presets, tried live: panels differ from board to board.
namespace ui {
namespace {

constexpr uint32_t TRIAL_MS = 30000;  // an unsaved preset is undone after this

int saved = 0;
int current = 0;
uint32_t changedMs = 0;
lv_obj_t* note = nullptr;

void apply(int preset) {
  hal::setPicture(preset);
  lv_obj_invalidate(lv_screen_active());  // the panel may have been reset
}

void onPreset(lv_event_t* e) {
  current = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  changedMs = millis();
  apply(current);
  go(Page::Picture);
}

// Leaving without Save puts the saved preset back.
void leave() {
  if (current != saved) apply(saved);
  current = saved;
  go(Page::Display);
}

}  // namespace

void showPicture(bool entering) {
  if (entering) {
    config::Settings s;
    config::load(s);
    saved = current = s.picture == config::PICTURE_DEFAULT ? hal::defaultPicture() : s.picture;
  }
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, TR("Picture"), [](lv_event_t*) { leave(); });
  lv_obj_t* save = primary(theme::button(scr, W - 78, 4, 72, 30, TR("Save"), [](lv_event_t*) {
    saved = current;
    config::savePicture(saved);
    go(Page::Display);
  }));
  if (current == saved) lv_obj_add_flag(save, LV_OBJ_FLAG_HIDDEN);

  // Test strip: greys from black to white, then pure colours.
  const uint32_t strip[] = {0x000000, 0x101010, 0x202020, 0x404040, 0x808080, 0xC0C0C0, 0xFFFFFF,
                            0xFF0000, 0x00FF00, 0x0000FF};
  const int sw = (W - 16) / 10;
  for (int i = 0; i < 10; ++i) {
    lv_obj_t* c = theme::card(scr, 8 + i * sw, 40, sw, 34);
    lv_obj_set_style_radius(c, 0, 0);
    lv_obj_set_style_bg_color(c, theme::color(strip[i]), 0);
  }

  const int columns = 2, bw = (W - 8 * (columns + 1)) / columns;
  for (int i = 0; i < hal::pictureCount(); ++i) {
    lv_obj_t* b = theme::button(scr, 8 + (i % columns) * (bw + 8), 82 + (i / columns) * 44, bw, 38,
                                hal::pictureName(i), nullptr);
    lv_obj_add_event_cb(b, onPreset, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    lv_obj_set_style_border_width(b, i == current ? 2 : 0, 0);
    lv_obj_set_style_border_color(b, theme::color(theme::ACCENT), 0);
  }
  note = paragraph(scr, H - 20, TR("Pick the darkest black that keeps the greys apart"), theme::font(10),
                   theme::MUTED);
  showScreen(scr);
  every(scr, 500, [](lv_timer_t* timer) {
    if (current != saved && millis() - changedMs > TRIAL_MS) {
      lv_timer_pause(timer);
      current = saved;
      apply(saved);
      go(Page::Picture);
    }
  });
}

}  // namespace ui
