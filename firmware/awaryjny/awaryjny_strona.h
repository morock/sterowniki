// Prosta strona programu awaryjnego: stan i formularz z plikiem. Wysłanie obsługuje ota/web_server ("/update").
#pragma once
#include "esphome/components/web_server_base/web_server_base.h"
#include "awaryjny.h"
#include "awaryjny_wifi.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"

namespace kolaj {
class StronaAwaryjna : public AsyncWebHandler {
 public:
  bool canHandle(AsyncWebServerRequest *r) const override {
    char b[AsyncWebServerRequest::URL_BUF_SIZE];
    const auto u = r->url_to(b);
    return (r->method() == HTTP_GET && u == "/") || (r->method() == HTTP_POST && u == "/wifi");
  }
  void handleRequest(AsyncWebServerRequest *r) override {
    auto *s = r->beginResponseStream("text/html; charset=utf-8");
    if (r->method() == HTTP_POST) {
      const std::string siec = r->arg("siec"), haslo = r->arg("haslo");
      const bool ok = !siec.empty() && siec.size() <= 32 && aw_haslo_dobre(haslo);
      s->print("<!DOCTYPE html><html lang=pl><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Tryb awaryjny</title><p>");
      s->print(ok ? "Zapisane. Moduł uruchomi się ponownie i połączy z tą siecią. Postęp widać na jego ekranie."
                  : "Nazwa sieci ma do 32 znaków, a hasło od 8 do 63 (puste, gdy sieć jest bez hasła). <a href=/>Wróć</a>");
      r->send(s);
      if (ok) aw_wifi.ze_strony(siec, haslo);
      return;
    }
    s->print("<!DOCTYPE html><html lang=pl><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Tryb awaryjny</title>"
             "<style>body{font:16px sans-serif;max-width:32em;margin:1em auto;padding:0 1em}button{font:inherit;padding:.6em 1.2em}</style><h1>Tryb awaryjny</h1><h2>");
    s->print(awaryjny.tytul());
    s->print("</h2><p>");
    s->print(awaryjny.opis().c_str());
    s->print("</p><h3>Połącz z Wi-Fi</h3><form method=post action=/wifi><p><input name=siec maxlength=32 placeholder='Nazwa sieci' required>"
             "<p><input name=haslo maxlength=63 placeholder='Hasło sieci'><p><button>Połącz</button></form><h3>Albo wyślij plik</h3>");
    s->print("<form method=post action=/update enctype=multipart/form-data><p><input type=file name=update accept=.bin required>"
             "<p><button>Wyślij</button></form><p>Potrzebny jest plik firmware.ota.bin dla tego modułu. Wgrywanie trwa do 2 minut, nie odłączaj w tym czasie prądu. "
             "Ustawienia i historia zostają.");
    // v1.7: podział pamięci widać bez kabla; potrzebny przed pierwszą zmianą podziału (README.md)
    s->print("<details><summary>Pamięć</summary><pre>");
    if (awaryjny.fakty.stary_podzial) s->print(awaryjny.fakty.na_miejscu ? "STARY PODZIAL, NA MIEJSCU\n" : "STARY PODZIAL, NIE NA MIEJSCU\n");
    const esp_partition_t *ja = esp_ota_get_running_partition();
    for (auto it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr); it; it = esp_partition_next(it)) {
      const esp_partition_t *p = esp_partition_get(it);
      char w[96];
      snprintf(w, sizeof(w), "%s typ=%u/0x%02x 0x%06x +0x%06x%s\n", p->label, (unsigned) p->type, (unsigned) p->subtype,
               (unsigned) p->address, (unsigned) p->size, p == ja ? " dziala" : "");
      s->print(w);
    }
    s->print("</pre></details>");
    r->send(s);
  }
};
}  // namespace kolaj
