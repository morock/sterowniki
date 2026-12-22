// =====================================================================
//  EspTool 2,8" - dźwięk ostrzeżeń (głośnik na IO26, złącze SPEAK)
//
//  Domyślnie wyłączony i cichy. Gra, gdy pojawi się nowe ostrzeżenie w tym albo
//  innym module, i przypomina co 15 minut, dopóki trwa. W ciszy nocnej milczy;
//  jeśli ostrzeżenie trwa nadal, odezwie się po jej końcu.
// =====================================================================
#pragma once
#include <cstring>
#include <ctime>
#include <functional>
#include "nvs.h"
#include "pamiec.h"

namespace kolaj {

struct DzwUst {
  uint32_t magic;
  uint8_t wl, glosnosc, cisza, cisza_od, cisza_do, odbior;  // odbior: ekran główny w roli Odbior (0 kocioł, 1 akwarium, 2 rekuperacja, 3 własne czujniki); głośność w %, godziny ciszy nocnej
};

class Dzwieki {
 public:
  DzwUst u{};
  std::function<void(int, const char *)> graj;  // głośność, melodia RTTTL

  void init() {
    nvs_handle_t h;
    size_t rozm = sizeof(u);
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_dzw", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "ust", &u, &rozm) == ESP_OK && rozm == sizeof(u) && u.magic == MAGIC;
      nvs_close(h);
    }
    if (!ok) u = {MAGIC, 0, 10, 1, 22, 6, 0};
  }
  void zmien(bool probka = false) {  // zapis 10 s po ostatniej zmianie; probka = zagraj, żeby było słychać głośność
    zapis_za_ = 10;
    if (probka && graj) graj(u.glosnosc, "p:d=16,o=5,b=140:c,e,g");
  }

  // co sekundę; maska = które moduły ostrzegają (bit 0 = ten moduł)
  void tick(uint32_t maska, time_t teraz, bool czas_ok) {
    if (zapis_za_ && --zapis_za_ == 0) zapisz_();
    nowe_ = (nowe_ | (maska & ~bylo_)) & maska;
    bylo_ = maska;
    if (!maska) od_ = 0;
    else od_++;
    if (!u.wl || !maska || (czas_ok && cisza_(teraz))) return;
    if (!nowe_ && od_ < 900) return;
    nowe_ = 0;
    od_ = 1;
    if (graj) graj(u.glosnosc, "a:d=8,o=5,b=160:e6,c6,e6,c6,p,e6,c6,e6,c6");
  }

 private:
  static const uint32_t MAGIC = 0x445A5732;  // "DZW2"
  bool cisza_(time_t teraz) const { return cisza(teraz); }

 public:
  bool cisza(time_t teraz) const {
    if (!u.cisza || u.cisza_od == u.cisza_do) return false;
    struct tm a;
    localtime_r(&teraz, &a);
    int h = a.tm_hour;
    return u.cisza_od < u.cisza_do ? h >= u.cisza_od && h < u.cisza_do : h >= u.cisza_od || h < u.cisza_do;
  }

 private:
  void zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dzw", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "ust", &u, sizeof(u));
    nvs_commit(h);
    nvs_close(h);
  }
  uint32_t bylo_ = 0, nowe_ = 0, od_ = 0;
  int zapis_za_ = 0;
};
inline Dzwieki dzwieki;

}  // namespace kolaj
