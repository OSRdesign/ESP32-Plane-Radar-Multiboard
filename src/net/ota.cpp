#include "ota.h"
#include "../i18n/i18n.h"

#include <Update.h>
#include <WebServer.h>
#include <string.h>

#include "../hal/hal.h"
#include "../version.h"

namespace ota {
namespace {

constexpr char USER[] = "admin";

WebServer server(80);
String password;
bool running = false;
State current = State::Waiting;
size_t total = 0;
size_t matched = 0;  // characters of the board tag seen so far
bool tagFound = false;
uint32_t restartAt = 0;
void (*progress)() = nullptr;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>{{Plane Radar update}}</title><style>body{font-family:sans-serif;max-width:380px;margin:32px auto;padding:0 16px}input,button{box-sizing:border-box;width:100%;padding:10px;margin:5px 0 14px;font-size:16px}button{border:0;background:#078a42;color:white}</style></head><body><h2>{{Plane Radar update}}</h2><p>{{Choose the -update.bin file for this board. Settings are kept.}}</p><form method="post" action="/update" enctype="multipart/form-data"><input type="file" name="firmware" accept=".bin" required><button>{{Install}}</button></form></body></html>)HTML";

bool allowed() {
  if (server.authenticate(USER, password.c_str())) return true;
  server.requestAuthentication();
  return false;
}

// The tag, including its terminating zero, must appear somewhere in the image.
void findTag(const uint8_t* data, size_t size) {
  const char* tag = hal::firmwareTag();
  const size_t length = strlen(tag) + 1;
  for (size_t i = 0; i < size && !tagFound; ++i) {
    if (data[i] != static_cast<uint8_t>(tag[matched])) matched = 0;
    if (data[i] == static_cast<uint8_t>(tag[matched]) && ++matched == length) tagFound = true;
  }
}

void handleUpload() {
  if (!server.authenticate(USER, password.c_str())) return;
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    total = matched = 0;
    tagFound = false;
    current = Update.begin(UPDATE_SIZE_UNKNOWN) ? State::Receiving : State::Failed;
  } else if (upload.status == UPLOAD_FILE_WRITE && current == State::Receiving) {
    findTag(upload.buf, upload.currentSize);
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      current = State::Failed;
      Update.abort();
    }
    total += upload.currentSize;
  } else if (upload.status == UPLOAD_FILE_END && current == State::Receiving) {
    if (!tagFound) {
      current = State::WrongFile;
      Update.abort();
    } else {
      current = Update.end(true) ? State::Done : State::Failed;
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    current = State::Failed;
    Update.abort();
  }
  if (progress) progress();
}

void handleResult() {
  if (!allowed()) return;
  const bool ok = current == State::Done;
  const char* text = ok                              ? TR("Installed. The radar is restarting.")
                     : current == State::WrongFile ? TR("That file is not an update for this board.")
                                                     : TR("Update failed. The old firmware is still in place.");
  server.send(ok ? 200 : 400, "text/html", String("<meta charset=\"utf-8\"><h2>") + text + "</h2><p><a href=\"/\">" + TR("Back") + "</a></p>");
  if (ok) restartAt = millis() + 1500;
}

}  // namespace

const String& start() {
  if (running) return password;
  password = "";
  for (int i = 0; i < 6; ++i) password += static_cast<char>('0' + esp_random() % 10);
  current = State::Waiting;
  total = 0;
  restartAt = 0;
  static bool routed = false;
  if (!routed) {
    server.on("/", HTTP_GET, [] {
      if (allowed()) server.send(200, "text/html", i18n::expand(PAGE).c_str());
    });
    server.on("/update", HTTP_POST, handleResult, handleUpload);
    routed = true;
  }
  server.begin();
  running = true;
  return password;
}

void stop() {
  if (!running) return;
  server.stop();
  running = false;
}

bool active() { return running; }

void handle() {
  server.handleClient();
  if (restartAt && static_cast<int32_t>(millis() - restartAt) >= 0) ESP.restart();
}

State state() { return current; }
size_t received() { return total; }
void onProgress(void (*callback)()) { progress = callback; }

}  // namespace ota
