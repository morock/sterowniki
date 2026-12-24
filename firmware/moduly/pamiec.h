// =====================================================================
//  EspTool Pogodynka - miejsce na historię pomiarów w pamięci flash
//
//  Moduły wgrane od nowa mają dużą partycję NVS (448 kB). Moduły przejęte
//  przez Wi-Fi ze starych programów zachowują dawny podział pamięci, w którym
//  NVS ma tylko 20 kB - historia kilku czujników się tam nie mieści i mogłaby
//  wypchnąć ustawienia. Na takich modułach używamy nieużywanej partycji
//  "spiffs" (ok. 320 kB) jako drugiej pamięci NVS.
// =====================================================================
#pragma once
#include "esp_partition.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esphome/core/log.h"

namespace pogoda {

class PamiecHistorii {
 public:
  // true = historia jest w osobnej partycji (moduł ze starym podziałem pamięci)
  bool osobna() {
    przygotuj_();
    return etykieta_ != nullptr;
  }
  // mały NVS i żadnej innej partycji: zostawić miejsce na ustawienia
  bool ciasno() {
    przygotuj_();
    return ciasno_;
  }
  esp_err_t otworz(const char *nazwa, nvs_open_mode_t tryb, nvs_handle_t *h) {
    przygotuj_();
    return etykieta_ ? nvs_open_from_partition(etykieta_, nazwa, tryb, h) : nvs_open(nazwa, tryb, h);
  }

  // zajęte i cała pamięć w bajtach (wpis = 32 B)
  bool zajete(unsigned &ile, unsigned &z) {
    przygotuj_();
    nvs_stats_t n;
    if (nvs_get_stats(etykieta_, &n) != ESP_OK) return false;
    ile = n.used_entries * 32, z = n.total_entries * 32;
    return z > 0;
  }

 private:
  void przygotuj_() {
    if (gotowe_) return;
    gotowe_ = true;
    static const char *const TAG_P = "pamiec";
    static const uint32_t MALO = 0x10000;  // 64 kB
    const esp_partition_t *n = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, nullptr);
    if (n == nullptr || n->size >= MALO) return;
    const esp_partition_t *s = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    if (s == nullptr || s->size < MALO) {
      ciasno_ = true;
      ESP_LOGW(TAG_P, "Mala pamiec NVS (%u kB) i brak wolnej partycji - historia moze sie nie zmiescic", (unsigned) (n->size / 1024));
      return;
    }
    esp_err_t e = nvs_flash_init_partition_ptr(s);
    if (e != ESP_OK) {  // pierwszy raz: partycja nie była pamięcią NVS
      nvs_flash_erase_partition_ptr(s);
      e = nvs_flash_init_partition_ptr(s);
    }
    if (e != ESP_OK) {
      ESP_LOGW(TAG_P, "Partycja %s: %s", s->label, esp_err_to_name(e));
      return;
    }
    etykieta_ = s->label;
    ESP_LOGI(TAG_P, "NVS ma tylko %u kB - historia w partycji %s (%u kB)", (unsigned) (n->size / 1024), s->label,
             (unsigned) (s->size / 1024));
  }
  bool gotowe_ = false, ciasno_ = false;
  const char *etykieta_ = nullptr;
};
inline PamiecHistorii pamiec;

}  // namespace pogoda
