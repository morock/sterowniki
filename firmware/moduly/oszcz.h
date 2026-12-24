// =====================================================================
//  EspTool - oszczędzanie pamięci RAM (v0.42), Ustawienia -> RAM
//
//  Każdą oszczędność da się wyłączyć w module: zapisywane są WYŁĄCZONE (bity Oszcz),
//  więc brak zapisu = ustawienie domyślne programu (RAM_WYL). Płytki z PSRAM mają
//  pamięci dość i domyślnie nie oszczędzają.
// =====================================================================
#pragma once
#include <cstdint>
#include "nvs.h"
#include "pamiec.h"

#ifndef RAM_WYL
#define RAM_WYL 0
#endif

namespace pogoda {

enum Oszcz : uint8_t { O_HISTORIA, O_KOCIOL, O_WYKRES, O_GRY, O_WWW, O_ENCJE, O_WOLNE /* 0.42: krótszy dziennik */ };

class OszczRam {
 public:
  bool ma(Oszcz co) {
    if (!wczytane_) {
      wczytane_ = true;
#ifdef CONFIG_SPIRAM
      wyl_ = 0xFF;
#else
      wyl_ = RAM_WYL;
#endif
      nvs_handle_t h;
      if (pamiec.otworz("kolaj_ram", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "wyl", &wyl_);
        nvs_close(h);
      }
    }
    return !(wyl_ >> co & 1);
  }
  void ustaw(Oszcz co, bool tak) {
    if (ma(co) == tak) return;
    wyl_ ^= 1 << co;
    nvs_handle_t h;
    if (pamiec.otworz("kolaj_ram", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "wyl", wyl_);
    nvs_commit(h);
    nvs_close(h);
  }

 private:
  bool wczytane_ = false;
  uint8_t wyl_ = 0;
};
inline OszczRam oszcz;

}  // namespace pogoda
