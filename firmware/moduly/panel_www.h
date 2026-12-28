// Panel WWW na żądanie (v0.42): serwer strony zajmuje stos i gniazda także wtedy, gdy nikt jej nie ogląda.
// Home Assistant i aktualizacje przez Wi-Fi działają bez niego. Portal sieci awaryjnej włącza serwer sam
// (web_server_base liczy, kto go używa).
#pragma once
#include <algorithm>
#include <cstring>
#include <string>
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "oszcz.h"

namespace kolaj {

class PanelWww {
 public:
  static const uint32_t CZAS_MS = 15 * 60000u;
  bool dziala() const { return dziala_; }
  // po starcie albo zmianie ustawienia: na stałe albo wyłączony
  void wedlug_ustawien() {
    na_czas_ = false;
    wlacz_(!pogoda::oszcz.ma(pogoda::O_WWW));
  }
  void przelacz() {  // przycisk na ekranie
    if (!pogoda::oszcz.ma(pogoda::O_WWW)) return;
    na_czas_ = !dziala_;
    od_ = esphome::millis();
    wlacz_(na_czas_);
  }
  void na_chwile() {  // klucz_www.h: strona ma działać, nawet gdy jest wyłączona dla oszczędności
    if (dziala_ && !na_czas_) return;
    na_czas_ = true;
    od_ = esphome::millis();
    wlacz_(true);
  }
  void tick() {
    if (na_czas_ && esphome::millis() - od_ >= CZAS_MS) wedlug_ustawien();
  }
  std::string opis(const std::string &ip) const {
    if (!dziala_) return "Strona WWW: wylaczona";
    if (!na_czas_) return "WWW: " + ip;
    return "WWW: " + ip + esphome::str_sprintf(", %u min", (unsigned) ((CZAS_MS - std::min(CZAS_MS, esphome::millis() - od_)) / 60000 + 1));
  }

 private:
  bool dziala_ = true, na_czas_ = false;  // web_server uruchamia go sam przy starcie
  uint32_t od_ = 0;
  void wlacz_(bool tak) {
    auto *b = esphome::web_server_base::global_web_server_base;
    if (tak == dziala_ || !b) return;
    dziala_ = tak;
    if (tak) b->init();
    else b->deinit();
    ESP_LOGI("www", "Panel WWW %s", tak ? "wlaczony" : "wylaczony");
  }
};
inline PanelWww panel_www;

// pozycja Home Assistanta potrzebna tylko w module kotła (ukrywana gdzie indziej, Ustawienia -> RAM)
inline bool nazwa_kotla(const char *n, bool rekuperacja) {
  static const char *const P[] = {"Kocioł ", "Piec ", "Pompa CO ", "Zasilanie pieca", "Podajnik ", "Temperatura wody (", "Temperatura powrotu",
                                  "Temperatura spalin", "Temperatura piwnicy", "Czujnik wody (", "Czujnik powrotu (", "Czujnik spalin (", "Czujnik piwnicy ("};
  for (const char *p : P)
    if (strncmp(n, p, strlen(p)) == 0) return true;
  return !rekuperacja && strncmp(n, "Ekspander", 9) == 0;  // rekuperacja używa go do przekaźników
}

}  // namespace kolaj
