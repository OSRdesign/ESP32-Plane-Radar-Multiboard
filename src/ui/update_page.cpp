#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>

#include "../hal/hal.h"
#include "../net/ota.h"
#include "../version.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

namespace ui {
namespace {

lv_obj_t* status = nullptr;

void showStatus() {
  if (!status) return;
  const unsigned kb = static_cast<unsigned>(ota::received() / 1024);
  switch (ota::state()) {
    case ota::State::Waiting: lv_label_set_text(status, TR("Waiting for the file...")); break;
    case ota::State::Receiving: lv_label_set_text_fmt(status, TR("Receiving: %u KB"), kb); break;
    case ota::State::Done: lv_label_set_text(status, TR("Installed. Restarting...")); break;
    case ota::State::WrongFile: lv_label_set_text(status, TR("Not a file for this board")); break;
    default: lv_label_set_text(status, TR("Update failed")); break;
  }
}

// Redraws every 64 KB or so: the upload would crawl if every packet did.
void onProgress() {
  static size_t drawn = 0;
  const bool receiving = ota::state() == ota::State::Receiving;
  if (receiving && ota::received() > drawn && ota::received() - drawn < 65536) return;
  drawn = ota::received();
  showStatus();
  lv_refr_now(nullptr);
}

}  // namespace

void showUpdate() {
  lv_obj_t* scr = newScreen();
  const int H = hal::height();
  header(scr, TR("Update"), [](lv_event_t*) { go(Page::About); });
  status = nullptr;
  if (WiFi.status() != WL_CONNECTED) {
    paragraph(scr, H / 2 - 10, TR("Connect to Wi-Fi first."), theme::font(14), theme::TEXT);
    showScreen(scr);
    return;
  }
  const String& key = ota::start();
  paragraph(scr, 46, TR("In a browser on this network, open"), theme::font(12), theme::MUTED);
  paragraph(scr, 66, ("http://" + WiFi.localIP().toString()).c_str(), theme::font(20), theme::TEXT);
  paragraph(scr, 100, TR("User  admin     Password"), theme::font(12), theme::MUTED);
  paragraph(scr, 118, key.c_str(), theme::font(24), theme::ACCENT);
  status = paragraph(scr, 160, "", theme::font(12), theme::AMBER);
  paragraph(scr, H - 22, (String(TR("Installed version")) + " " + FIRMWARE_VERSION).c_str(), theme::font(10),
            theme::MUTED);
  ota::onProgress(onProgress);
  showStatus();
  lv_obj_add_event_cb(scr, [](lv_event_t*) { status = nullptr; }, LV_EVENT_DELETE, nullptr);
  showScreen(scr);
}

}  // namespace ui
