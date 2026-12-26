// Zaślepki do test_awaryjny_nowy.cpp: pamięć flash jak prawdziwa (zapis tylko zeruje bity, kasowanie po 4 kB)
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include "../zaslepki/nvs.h"
struct esp_partition_t { uint32_t address, size; };
enum { ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, ESP_PARTITION_SUBTYPE_APP_OTA_0 };
struct esp_app_desc_t { uint8_t app_elf_sha256[32]; };
inline std::vector<uint8_t> flash(0x100000, 0xFF);
inline const esp_partition_t FACTORY = {0x10000, 0x100000};
inline const esp_partition_t *esp_partition_find_first(int, int, const char *) { return &FACTORY; }
inline esp_err_t esp_partition_erase_range(const esp_partition_t *, size_t od, size_t n) {
  if (od % 4096 || n % 4096 || od + n > flash.size()) return ESP_FAIL;
  memset(&flash[od], 0xFF, n);
  return ESP_OK;
}
inline esp_err_t esp_partition_write(const esp_partition_t *, size_t od, const void *b, size_t n) {
  if (od + n > flash.size()) return ESP_FAIL;
  for (size_t i = 0; i < n; i++) flash[od + i] &= ((const uint8_t *) b)[i];
  return ESP_OK;
}
inline esp_err_t esp_ota_get_partition_description(const esp_partition_t *, esp_app_desc_t *d) {
  if (flash[0] != 0xE9) return ESP_FAIL;
  memcpy(d->app_elf_sha256, &flash[176], 32);
  return ESP_OK;
}
inline esp_err_t esp_ota_set_boot_partition(const esp_partition_t *) { return ESP_OK; }
