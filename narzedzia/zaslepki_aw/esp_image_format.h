#pragma once
struct esp_partition_pos_t { uint32_t offset, size; };
struct esp_image_metadata_t { int x; };
enum { ESP_IMAGE_VERIFY_SILENT };
extern std::vector<uint8_t> plik;
inline esp_err_t esp_image_verify(int, const esp_partition_pos_t *, esp_image_metadata_t *) { return memcmp(flash.data(), plik.data(), plik.size()) ? ESP_FAIL : ESP_OK; }
