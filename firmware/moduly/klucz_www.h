// Klucz synchronizacji do skopiowania w przeglądarce (v0.81).
// Klucz podpisuje polecenia między modułami (rekuperator, kocioł), więc strona pokazuje go tylko przez 2 minuty
// po dotknięciu przycisku na ekranie modułu: kto jest tylko w sieci Wi-Fi, sam go nie odsłoni. Obowiązuje też hasło strony WWW.
// Osobna strona zamiast pola, bo wartość pola trafiłaby do historii w Home Assistancie. Klucza nie logować.
#pragma once
#include "rekuperacja.h"
#ifdef Z_REK_OT
#include <atomic>
#include <cstring>
#include <string>
#include "esphome/components/web_server_base/web_server_base.h"
#include "ekrany.h"
#include "klucz_strona.h"
#include "panel_www.h"
#include "synchro.h"

namespace kolaj {

class KluczWww : public esphome::web_server_idf::AsyncWebHandler {
 public:
  static const uint32_t CZAS_MS = 120000;
  void start() {
    auto *b = esphome::web_server_base::global_web_server_base;
    if (b) b->add_handler(this);
  }
  // Ustawienia -> Siec i pogoda
  void buduj(lv_obj_t *l, const std::string &ip) {
    if (sync_modul.klucz.size() < 32) {
      u_opis(l, (std::string(TL("Klucz synchronizacji: brak, modul tylko odczytuje. Skopiuj klucz z innego modulu i wklej go na stronie ")) + ip).c_str(), 0xFFD166);
      return;
    }
    u_przycisk_szer(l, "Pokaz klucz synchronizacji na stronie", LV_EVENT_CLICKED, A_KLUCZ, otwarty_(esphome::millis()) ? 0x1E88E5 : 0);
    if (otwarty_(esphome::millis())) u_opis(l, (std::string(TL("Przez 2 minuty otworz w przegladarce: ")) + ip + "/klucz").c_str(), 0xFFD166);
    else u_opis(l, "Potrzebny drugiemu modulowi do sterowania rekuperatorem i kotlem. To haslo: nie wysylaj go nikomu.");
  }
  void klik(uint32_t ms) {
    if (sync_modul.klucz.size() < 32 || sync_modul.klucz.size() >= sizeof(kopia_)) return;
    panel_www.na_chwile();
    // strona czyta w innym zadaniu: najpierw gotowa kopia, potem zgoda
    od_ = 0;
    strcpy(kopia_, sync_modul.klucz.c_str());
    od_ = ms ? ms : 1;
  }
  bool canHandle(esphome::web_server_idf::AsyncWebServerRequest *r) const override {
    char b[esphome::web_server_idf::AsyncWebServerRequest::URL_BUF_SIZE];
    return r->method() == HTTP_GET && r->url_to(b) == "/klucz";
  }
  void handleRequest(esphome::web_server_idf::AsyncWebServerRequest *r) override {
    auto *o = r->beginResponse(200, "text/html", klucz_strona(otwarty_(esphome::millis()) ? kopia_ : nullptr));
    o->addHeader("Cache-Control", "no-store");
    r->send(o);
  }

 private:
  char kopia_[129] = "";
  std::atomic<uint32_t> od_{0};
  bool otwarty_(uint32_t ms) const {
    const uint32_t o = od_;
    return o && ms - o < CZAS_MS;
  }
};
inline KluczWww klucz_www;

}  // namespace kolaj
#endif
