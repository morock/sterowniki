#pragma once
// Kiedy i przy czym wolnego RAM było najmniej (v0.41): każdy nowy dołek poniżej 45 kB trafia do logu,
// dołki z pierwszej minuty dopiero po 75 s, żeby zdążył się podłączyć ktoś, kto czyta log.
// v0.94.10: dołek poniżej 12 kB trafia też do dziennika, z numerem ekranu i liczbą połączeń (kocioł, 31.12: restart z braku RAM bez śladu, co go zajęło).
#include "esp_heap_caps.h"
#include "esphome/components/api/api_server.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace kolaj {

class RamDolek {
 public:
  void (*zapisz)(int kb, int ekran, int polaczen) = nullptr;
  void tick(int ekran, bool internet) {
    const uint32_t ms = esphome::millis();
    const int polaczen = esphome::api::global_api_server != nullptr ? (int) (esphome::api::global_api_server->active_clients().end() - esphome::api::global_api_server->active_clients().begin()) : 0;
    #ifdef RAM_OKNO  // tylko próby: najmniej w ostatnich 5 s ("najmniej od startu" liczy wtedy to samo okno)
    if (ms - okno_ >= 5000) {
      if (okno_)
        ESP_LOGI("pamiec", "Okno: najmniej %u B, teraz %u B, polaczen %d, ekran %d", (unsigned) heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                 (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), polaczen, ekran);
      if (okno_) heap_caps_monitor_local_minimum_free_size_stop();
      heap_caps_monitor_local_minimum_free_size_start();
      okno_ = ms;
    }
    #endif
    const int m = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024;
    if (m < bylo_ && m < 45) {
      Wpis &w = w_[ile_ < ILE ? ile_++ : ILE - 1];
      w = {ms / 100, (int16_t) m, (int16_t) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024), (int16_t) ekran,
           (int16_t) polaczen, internet};
    }
    if (m < bylo_ && m < 12) {
      if (!nisko_) nisko_od_ = ms;
      nisko_ = true, n_kb_ = m, n_ekran_ = ekran, n_pol_ = polaczen;
    }
    if (m < bylo_) bylo_ = m;
    if (nisko_ && ms - nisko_od_ > 5000) {  // zapis na kartę sam potrzebuje pamięci, więc po chwili
      nisko_ = false;
      if (zapisz) zapisz(n_kb_, n_ekran_, n_pol_);
    }
    if (ms < 75000 || !ile_) return;
    for (int i = 0; i < ile_; i++)
      ESP_LOGI("pamiec", "Dolek RAM: %d kB w %u,%u s, zaraz potem wolne %d kB (ekran %d, API %d, prognoza %d)", w_[i].min,
               (unsigned) (w_[i].t / 10), (unsigned) (w_[i].t % 10), w_[i].wolne, w_[i].ekran, w_[i].api, w_[i].internet);
    ile_ = 0;
  }

 private:
  static const int ILE = 8;
  struct Wpis { uint32_t t; int16_t min, wolne, ekran, api; bool internet; } w_[ILE] = {};
  int ile_ = 0, bylo_ = 999, n_kb_ = 0, n_ekran_ = 0, n_pol_ = 0;
  uint32_t nisko_od_ = 0;
  #ifdef RAM_OKNO
  uint32_t okno_ = 0;
  #endif
  bool nisko_ = false;
};
inline RamDolek ram_dolek;

}  // namespace kolaj
