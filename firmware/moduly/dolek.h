#pragma once
// Kiedy i przy czym wolnego RAM było najmniej (v0.41): każdy nowy dołek poniżej 45 kB trafia do logu,
// dołki z pierwszej minuty dopiero po 75 s, żeby zdążył się podłączyć ktoś, kto czyta log.
#include "esp_heap_caps.h"
#include "esphome/components/api/api_server.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace kolaj {

class RamDolek {
 public:
  void tick(int ekran, bool internet) {
    const uint32_t ms = esphome::millis();
    const int m = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024;
    if (m < bylo_ && m < 45) {
      Wpis &w = w_[ile_ < ILE ? ile_++ : ILE - 1];
      w = {ms / 100, (int16_t) m, (int16_t) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024), (int16_t) ekran,
           (int16_t) (esphome::api::global_api_server != nullptr && esphome::api::global_api_server->is_connected()), internet};
    }
    if (m < bylo_) bylo_ = m;
    if (ms < 75000 || !ile_) return;
    for (int i = 0; i < ile_; i++)
      ESP_LOGI("pamiec", "Dolek RAM: %d kB w %u,%u s, zaraz potem wolne %d kB (ekran %d, API %d, prognoza %d)", w_[i].min,
               (unsigned) (w_[i].t / 10), (unsigned) (w_[i].t % 10), w_[i].wolne, w_[i].ekran, w_[i].api, w_[i].internet);
    ile_ = 0;
  }

 private:
  static const int ILE = 8;
  struct Wpis { uint32_t t; int16_t min, wolne, ekran, api; bool internet; } w_[ILE] = {};
  int ile_ = 0, bylo_ = 999;
};
inline RamDolek ram_dolek;

}  // namespace kolaj
