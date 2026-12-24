#pragma once
// Dziennik bez karty SD i ekranu: wpisy idą do logu, ostatnie zostają w pamięci (KC868-A16).
// Te same nazwy co firmware/moduly/dziennik.h, żeby kociol.h i akwarium.h działały bez zmian.
#include <cstdint>
#include <ctime>
#include <string>
#include "esphome/core/log.h"
#include "pogoda.h"

namespace pogoda {

static const char *const SD_KATALOG = "";
struct KartaSD {
  bool ok() const { return false; }
  bool dopisz(const std::string &, const std::string &, const char * = nullptr) { return false; }
};
inline KartaSD sd;

enum Kat : uint8_t { K_INFO, K_OK, K_UWAGA, K_ALARM, K_CYKL };

struct Wpis {
  time_t ts = 0;
  Kat kat = K_INFO;
  std::string t;
};
static const int WPISOW = 12;
inline Wpis wpisy[WPISOW];  // [0] = najnowszy
inline void loguj(Kat k, const std::string &t, time_t teraz) {
  if (k >= K_UWAGA && k != K_CYKL) ESP_LOGW("dziennik", "%s", t.c_str());
  else ESP_LOGI("dziennik", "%s", t.c_str());
  for (int i = WPISOW - 1; i > 0; i--) wpisy[i] = wpisy[i - 1];
  wpisy[0] = {teraz, k, t};
}

}  // namespace pogoda
