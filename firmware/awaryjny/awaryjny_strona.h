// Prosta strona programu awaryjnego: stan i formularz z plikiem. Wysłanie obsługuje ota/web_server ("/update").
#pragma once
#include "esphome/components/web_server_base/web_server_base.h"
#include "awaryjny.h"

namespace kolaj {
class StronaAwaryjna : public AsyncWebHandler {
 public:
  bool canHandle(AsyncWebServerRequest *r) const override {
    char b[AsyncWebServerRequest::URL_BUF_SIZE];
    return r->method() == HTTP_GET && r->url_to(b) == "/";
  }
  void handleRequest(AsyncWebServerRequest *r) override {
    auto *s = r->beginResponseStream("text/html; charset=utf-8");
    s->print("<!DOCTYPE html><html lang=pl><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Tryb awaryjny</title>"
             "<style>body{font:16px sans-serif;max-width:32em;margin:1em auto;padding:0 1em}button{font:inherit;padding:.6em 1.2em}</style><h1>Tryb awaryjny</h1><h2>");
    s->print(awaryjny.tytul());
    s->print("</h2><p>");
    s->print(awaryjny.opis().c_str());
    s->print("</p><form method=post action=/update enctype=multipart/form-data><p><input type=file name=update accept=.bin required>"
             "<p><button>Wyślij</button></form><p>Potrzebny jest plik firmware.ota.bin dla tego modułu. Wgrywanie trwa do 2 minut, nie odłączaj w tym czasie prądu. "
             "Ustawienia i historia zostają.");
    r->send(s);
  }
};
}  // namespace kolaj
