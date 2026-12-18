#include <Arduino.h>

#ifndef BOARD_CYD  // the CYD has no PSRAM for photos; its firmware is too small to carry this page
#include <lvgl.h>
#include <string.h>

#include "../hal/hal.h"
#include "../net/lookup.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

// Photo of the selected aircraft (Planespotters.net). Their terms: credit the photographer next to the picture
// and give the viewer an obvious way to open the original, so there is a labelled button that shows a QR code
// of the photo page link (used unchanged).
namespace ui {
namespace {

lv_obj_t* status = nullptr;
lv_obj_t* picture = nullptr;
lv_obj_t* credit = nullptr;
lv_obj_t* openButton = nullptr;
lv_obj_t* overlay = nullptr;
bool shown = false;
int areaY = 40, areaH = 100, areaW = 300;  // where the picture goes

void refresh(lv_timer_t*) {
  const lookup::Result r = lookup::get();
  const lv_image_dsc_t* img = lookup::image();
  if (img && r.image == lookup::Part::Found) {
    if (!shown) {
      lv_image_set_src(picture, img);
      lv_obj_set_pos(picture, (hal::width() - img->header.w) / 2, areaY + (areaH - img->header.h) / 2);
      lv_obj_remove_flag(picture, LV_OBJ_FLAG_HIDDEN);
      lv_obj_remove_flag(credit, LV_OBJ_FLAG_HIDDEN);
      lv_obj_remove_flag(openButton, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(status, LV_OBJ_FLAG_HIDDEN);
      lv_label_set_text_fmt(credit, TR("Photo: %s\nPlanespotters.net"), r.photographer);
      shown = true;
    }
    return;
  }
  const char* text = TR("Loading photo...");
  if (r.photoInfo == lookup::Part::None) text = TR("No photo for this aircraft");
  else if (r.photoInfo == lookup::Part::Failed || r.image == lookup::Part::Failed) text = TR("Could not load the photo");
  lv_label_set_text(status, text);
  if (r.photoInfo == lookup::Part::Found && r.image == lookup::Part::Idle) lookup::loadImage(areaW, areaH);
}

void showCode(lv_event_t*) {
  const lookup::Result r = lookup::get();
  if (!r.link[0] || overlay) return;
  const int W = hal::width(), H = hal::height();
  overlay = lv_obj_create(lv_screen_active());
  lv_obj_remove_style_all(overlay);
  lv_obj_set_size(overlay, W, H);
  lv_obj_set_style_bg_color(overlay, theme::color(theme::BG), 0);
  lv_obj_set_style_bg_opa(overlay, LV_OPA_COVER, 0);
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(
      overlay,
      [](lv_event_t*) {
        lv_obj_delete_async(overlay);
        overlay = nullptr;
      },
      LV_EVENT_CLICKED, nullptr);

  const int line = theme::lineHeight(theme::font(12));
  const bool land = W > H;
  const int size = land ? H - 24 : (W - 24 < H - 4 * line - 40 ? W - 24 : H - 4 * line - 40);
  lv_obj_t* qr = lv_qrcode_create(overlay);
  lv_qrcode_set_size(qr, size);
  lv_qrcode_set_dark_color(qr, lv_color_black());
  lv_qrcode_set_light_color(qr, lv_color_white());
  lv_qrcode_update(qr, r.link, strlen(r.link));
  lv_obj_set_style_border_color(qr, lv_color_white(), 0);
  lv_obj_set_style_border_width(qr, 6, 0);
  const int box = size + 12;
  lv_obj_set_pos(qr, land ? 8 : (W - box) / 2, land ? (H - box) / 2 : 8);

  const int tx = land ? 8 + box + 12 : 12, ty = land ? H / 2 - 2 * line : 8 + box + 10;
  lv_obj_t* text = theme::label(overlay, tx, ty, TR("Scan to open the photo\nat full size on\nPlanespotters.net\n\nTap to close"), theme::font(12),
                                theme::TEXT);
  lv_obj_set_width(text, W - tx - 8);
}

void leave(lv_event_t*) { go(Page::Detail); }

}  // namespace

void showPhoto() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, TR("Photo"), leave);
  shown = false;
  overlay = nullptr;
  lv_obj_add_event_cb(scr, [](lv_event_t*) { lookup::release(); }, LV_EVENT_DELETE, nullptr);

  // Bottom bar: credit and the QR button, side by side on wide screens and stacked on narrow ones.
  const int lh = theme::lineHeight(theme::font(10));
  const bool wide = W >= 440;
  const int btnH = 36, btnW = wide ? 170 : W - 12;
  const int barH = wide ? btnH + 8 : btnH + 2 * lh + 12;
  const int barY = H - barH;
  areaY = 40;
  areaW = W - 8;
  areaH = barY - areaY - 4;

  status = theme::label(scr, 12, areaY + areaH / 2 - 8, TR("Loading photo..."), theme::font(12), theme::MUTED);
  picture = lv_image_create(scr);
  lv_obj_add_flag(picture, LV_OBJ_FLAG_HIDDEN);

  const int creditW = wide ? W - btnW - 28 : W - 12;
  const int creditY = wide ? barY + (barH - 2 * lh) / 2 : barY + 2;
  credit = theme::label(scr, 8, creditY, "", theme::font(10), theme::MUTED);
  lv_obj_set_width(credit, creditW);
  lv_label_set_long_mode(credit, LV_LABEL_LONG_DOT);
  lv_obj_set_height(credit, 2 * lh);
  lv_obj_add_flag(credit, LV_OBJ_FLAG_HIDDEN);

  openButton = theme::button(scr, wide ? W - btnW - 6 : 6, wide ? barY + (barH - btnH) / 2 : H - btnH - 4, btnW, btnH,
                             TR("Full size (QR code)"), showCode);
  lv_label_set_long_mode(lv_obj_get_child(openButton, 0), LV_LABEL_LONG_DOT);  // never wider than the button
  lv_obj_set_width(lv_obj_get_child(openButton, 0), btnW - 12);
  lv_obj_set_style_text_align(lv_obj_get_child(openButton, 0), LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(lv_obj_get_child(openButton, 0));
  lv_obj_add_flag(openButton, LV_OBJ_FLAG_HIDDEN);

  showScreen(scr);
  refresh(nullptr);
  every(scr, 500, refresh);
}

}  // namespace ui

#else
#include "screens.h"
namespace ui {
void showPhoto() { go(Page::Detail); }
}  // namespace ui
#endif
