// Zaślepka: jedna duża partycja NVS (nowy podział pamięci)
#pragma once
#include <cstdint>
#include "nvs.h"
struct esp_partition_t { uint32_t size; const char *label; };
enum { ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, ESP_PARTITION_SUBTYPE_DATA_SPIFFS };
inline const esp_partition_t *esp_partition_find_first(int, int, const char *) {
  static const esp_partition_t P = {0x70000, "nvs"};
  return &P;
}
inline esp_err_t nvs_flash_init_partition_ptr(const esp_partition_t *) { return ESP_OK; }
inline esp_err_t nvs_flash_erase_partition_ptr(const esp_partition_t *) { return ESP_OK; }
inline esp_err_t nvs_open_from_partition(const char *, const char *n, nvs_open_mode_t t, nvs_handle_t *h) { return nvs_open(n, t, h); }
