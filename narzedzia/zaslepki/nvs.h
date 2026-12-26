// Zaślepka pamięci NVS na komputerze: przestrzeń nazw -> klucz -> bajty
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
typedef int esp_err_t;
typedef int nvs_handle_t;
enum { ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_NVS_NOT_FOUND = 0x1102 };
enum nvs_open_mode_t { NVS_READONLY, NVS_READWRITE };
inline std::map<std::string, std::map<std::string, std::string>> nvs_dane;
inline std::map<int, std::string> nvs_otwarte;
inline bool nvs_zepsute = false;             // próba: pełna pamięć flash
inline int nvs_zapisow = 0, nvs_odczytow = 0;
inline const char *esp_err_to_name(esp_err_t) { return "blad"; }
inline esp_err_t nvs_open(const char *n, nvs_open_mode_t t, nvs_handle_t *h) {
  if (t == NVS_READONLY && !nvs_dane.count(n)) return ESP_ERR_NVS_NOT_FOUND;
  static int nr = 0;
  nvs_dane[n];
  nvs_otwarte[*h = ++nr] = n;
  return ESP_OK;
}
inline void nvs_close(nvs_handle_t h) { nvs_otwarte.erase(h); }
inline esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
inline std::map<std::string, std::string> &nvs_(nvs_handle_t h) { return nvs_dane[nvs_otwarte[h]]; }
inline esp_err_t nvs_get_blob(nvs_handle_t h, const char *k, void *c, size_t *n) {
  auto &m = nvs_(h);
  if (!m.count(k)) return ESP_ERR_NVS_NOT_FOUND;
  if (c) nvs_odczytow++, memcpy(c, m[k].data(), m[k].size());
  *n = m[k].size();
  return ESP_OK;
}
inline esp_err_t nvs_set_blob(nvs_handle_t h, const char *k, const void *c, size_t n) {
  if (nvs_zepsute) return ESP_FAIL;
  nvs_zapisow++;
  nvs_(h)[k] = std::string((const char *) c, n);
  return ESP_OK;
}
inline esp_err_t nvs_get_u8(nvs_handle_t h, const char *k, uint8_t *v) {
  size_t n = 1;
  return nvs_get_blob(h, k, v, &n);
}
inline esp_err_t nvs_set_u8(nvs_handle_t h, const char *k, uint8_t v) { return nvs_set_blob(h, k, &v, 1); }
inline esp_err_t nvs_erase_key(nvs_handle_t h, const char *k) { return nvs_(h).erase(k) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND; }
inline esp_err_t nvs_erase_all(nvs_handle_t h) { return nvs_(h).clear(), ESP_OK; }

// zajętość NVS (ekran Info): w teście zawsze pusto
struct nvs_stats_t {
  size_t used_entries = 0, free_entries = 1000, available_entries = 1000, total_entries = 1000, namespace_count = 1;
};
inline esp_err_t nvs_get_stats(const char *, nvs_stats_t *s) {
  *s = nvs_stats_t{};
  return ESP_OK;
}
inline esp_err_t nvs_get_str(nvs_handle_t h, const char *k, char *v, size_t *n) { return nvs_get_blob(h, k, v, n); }
inline esp_err_t nvs_set_str(nvs_handle_t h, const char *k, const char *v) { return nvs_set_blob(h, k, v, strlen(v) + 1); }
