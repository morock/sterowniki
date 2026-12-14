// EspTool - Radio: muzyka MP3 z karty SD
//
// Karta SD (gniazdo TF na płytce, SPI3): CS IO10, MOSI IO11, CLK IO12, MISO IO13.
// Dekoder ESPHome gra tylko z adresów HTTP, więc moduł ma własny mały serwer
// plików (port 8081): odtwarzacz otwiera http://127.0.0.1:8081/<plik>.
// Z tego samego adresu (IP modułu zamiast 127.0.0.1) muzyki z karty może
// słuchać inne urządzenie w domu albo Home Assistant.
#pragma once
#include <algorithm>
#include <cstring>
#include <dirent.h>
#include <functional>
#include <string>
#include <sys/stat.h>
#include <vector>
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "sdmmc_cmd.h"

namespace sdm {

static const char *const TAG = "karta_sd";
inline constexpr int MAKS_PLIKOW = 300;   // tyle plików zapamiętujemy
inline constexpr int MAKS_NA_LISCIE = 150;  // tyle przycisków na ekranie
inline constexpr int PORT = 8081;

inline sdmmc_card_t *karta = nullptr;
inline bool spi_ok = false;
inline uint32_t rozmiar_mb = 0;

inline bool zamontuj() {
  if (karta) return true;
  if (!spi_ok) {
    spi_bus_config_t bus = {};
    bus.mosi_io_num = 11;
    bus.miso_io_num = 13;
    bus.sclk_io_num = 12;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = 4096;
    esp_err_t e = spi_bus_initialize(SPI3_HOST, &bus, SDSPI_DEFAULT_DMA);
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) {
      ESP_LOGW(TAG, "SPI3: %s", esp_err_to_name(e));
      return false;
    }
    spi_ok = true;
  }
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = SPI3_HOST;
  host.max_freq_khz = 20000;
  sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot.gpio_cs = GPIO_NUM_10;
  slot.host_id = SPI3_HOST;
  esp_vfs_fat_sdmmc_mount_config_t mc = {};
  mc.format_if_mount_failed = false;
  mc.max_files = 4;
  mc.allocation_unit_size = 16 * 1024;
  esp_err_t e = esp_vfs_fat_sdspi_mount("/sd", &host, &slot, &mc, &karta);
  if (e != ESP_OK) {
    karta = nullptr;
    ESP_LOGI(TAG, "Brak karty SD (%s)", esp_err_to_name(e));
    return false;
  }
  rozmiar_mb = (uint32_t) (((uint64_t) karta->csd.capacity * karta->csd.sector_size) / (1024 * 1024));
  return true;
}

// ---------------------------------------------------------------------
// Lista plików MP3 (ścieżki względem /sd, np. "Muzyka/Dzem/01 Wehikul.mp3")
// ---------------------------------------------------------------------
inline std::vector<std::string> pliki;
inline volatile bool skan_gotowy = false;
inline volatile bool skan_trwa = false;
inline volatile uint32_t skan_wersja = 0;

inline bool to_mp3(const char *n) {
  size_t l = strlen(n);
  return l > 4 && strcasecmp(n + l - 4, ".mp3") == 0 && n[0] != '.';
}

inline void skanuj_katalog(const std::string &wzgl, int glebokosc, std::vector<std::string> &out) {
  if (glebokosc > 4 || (int) out.size() >= MAKS_PLIKOW) return;
  std::string pelna = "/sd" + (wzgl.empty() ? std::string("") : "/" + wzgl);
  DIR *d = opendir(pelna.c_str());
  if (!d) return;
  std::vector<std::string> katalogi;
  struct dirent *e;
  while ((e = readdir(d)) != nullptr && (int) out.size() < MAKS_PLIKOW) {
    if (e->d_name[0] == '.') continue;
    std::string w = wzgl.empty() ? std::string(e->d_name) : wzgl + "/" + e->d_name;
    if (e->d_type == DT_DIR) {
      if (strcasecmp(e->d_name, "System Volume Information") != 0) katalogi.push_back(w);
    } else if (to_mp3(e->d_name)) {
      out.push_back(w);
    }
  }
  closedir(d);
  std::sort(katalogi.begin(), katalogi.end());
  for (auto &k : katalogi) skanuj_katalog(k, glebokosc + 1, out);
}

inline void zadanie_skan(void *) {
  std::vector<std::string> nowe;
  if (zamontuj()) {
    skanuj_katalog("", 0, nowe);
    std::sort(nowe.begin(), nowe.end(), [](const std::string &a, const std::string &b) {
      return strcasecmp(a.c_str(), b.c_str()) < 0;
    });
  }
  pliki.swap(nowe);
  skan_gotowy = true;
  skan_trwa = false;
  skan_wersja++;
  ESP_LOGI(TAG, "Karta SD: %d plikow MP3", (int) pliki.size());
  vTaskDelete(nullptr);
}

// Skanowanie w tle (karta może mieć dużo plików)
inline void skanuj() {
  if (skan_trwa) return;
  skan_trwa = true;
  xTaskCreatePinnedToCore(zadanie_skan, "sd_skan", 8192, nullptr, 1, nullptr, 0);
}

// Nazwa do wyświetlenia: plik bez ".mp3", z nazwą katalogu nad nim
inline std::string nazwa(int i) {
  if (i < 0 || i >= (int) pliki.size()) return "";
  const std::string &p = pliki[i];
  size_t s = p.rfind('/');
  std::string plik = s == std::string::npos ? p : p.substr(s + 1);
  if (plik.size() > 4) plik.resize(plik.size() - 4);
  return plik;
}
inline std::string katalog(int i) {
  if (i < 0 || i >= (int) pliki.size()) return "";
  const std::string &p = pliki[i];
  size_t s = p.rfind('/');
  if (s == std::string::npos) return "";
  std::string k = p.substr(0, s);
  size_t t = k.rfind('/');
  return t == std::string::npos ? k : k.substr(t + 1);
}

// Adres pliku dla odtwarzacza (znaki spoza ASCII i spacje jako %XX)
inline std::string adres(int i, const char *host = "127.0.0.1") {
  if (i < 0 || i >= (int) pliki.size()) return "";
  static const char *HEX = "0123456789ABCDEF";
  std::string u = std::string("http://") + host + ":" + std::to_string(PORT) + "/";
  for (unsigned char c : pliki[i]) {
    if (isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') u += (char) c;
    else { u += '%'; u += HEX[c >> 4]; u += HEX[c & 15]; }
  }
  return u;
}

// ---------------------------------------------------------------------
// Serwer plików z karty (port 8081)
// ---------------------------------------------------------------------
inline httpd_handle_t serwer = nullptr;

inline std::string dekoduj_url(const char *s) {
  std::string o;
  for (size_t i = 0; s[i] && s[i] != '?'; i++) {
    if (s[i] == '%' && isxdigit((unsigned char) s[i + 1]) && isxdigit((unsigned char) s[i + 2])) {
      char h[3] = {s[i + 1], s[i + 2], 0};
      o += (char) strtol(h, nullptr, 16);
      i += 2;
    } else {
      o += s[i];
    }
  }
  return o;
}

inline esp_err_t obsluz_plik(httpd_req_t *req) {
  std::string sciezka = dekoduj_url(req->uri);
  if (sciezka.find("..") != std::string::npos || !karta) {
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "brak");
    return ESP_FAIL;
  }
  if (sciezka == "/" || sciezka.empty()) {  // lista plików (dla ciekawych)
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    for (auto &p : pliki) {
      httpd_resp_send_chunk(req, p.c_str(), p.size());
      httpd_resp_send_chunk(req, "\n", 1);
    }
    httpd_resp_send_chunk(req, nullptr, 0);
    return ESP_OK;
  }
  std::string pelna = "/sd" + sciezka;
  FILE *f = fopen(pelna.c_str(), "rb");
  if (!f) {
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "brak pliku");
    return ESP_FAIL;
  }
  httpd_resp_set_type(req, "audio/mpeg");
  char *buf = (char *) heap_caps_malloc(4096, MALLOC_CAP_DEFAULT);
  if (!buf) {
    fclose(f);
    return ESP_FAIL;
  }
  esp_err_t wynik = ESP_OK;
  size_t n;
  while ((n = fread(buf, 1, 4096, f)) > 0) {
    if (httpd_resp_send_chunk(req, buf, n) != ESP_OK) {  // słuchacz się rozłączył (np. zmiana utworu)
      wynik = ESP_FAIL;
      break;
    }
  }
  free(buf);
  fclose(f);
  if (wynik == ESP_OK) httpd_resp_send_chunk(req, nullptr, 0);
  return wynik;
}

inline void uruchom_serwer() {
  if (serwer) return;
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = PORT;
  cfg.ctrl_port = 32790;
  cfg.max_open_sockets = 3;
  cfg.stack_size = 6144;
  cfg.lru_purge_enable = true;
  cfg.uri_match_fn = httpd_uri_match_wildcard;
  cfg.core_id = 0;
  if (httpd_start(&serwer, &cfg) != ESP_OK) {
    serwer = nullptr;
    ESP_LOGW(TAG, "Serwer plikow nie wystartowal");
    return;
  }
  static httpd_uri_t u = {};
  u.uri = "/*";
  u.method = HTTP_GET;
  u.handler = obsluz_plik;
  httpd_register_uri_handler(serwer, &u);
  ESP_LOGI(TAG, "Serwer plikow z karty SD na porcie %d", PORT);
}

// ---------------------------------------------------------------------
// Lista plików na ekranie
// ---------------------------------------------------------------------
inline std::function<void(int)> wybrano;
inline const lv_font_t *czcionka = &lv_font_montserrat_16;
inline const lv_font_t *czcionka_mala = &lv_font_montserrat_14;
inline lv_obj_t *wiersze[MAKS_NA_LISCIE] = {};

inline void klik_cb(lv_event_t *e) {
  int i = (int) (intptr_t) lv_event_get_user_data(e);
  if (wybrano) wybrano(i);
}

inline void utworz_liste(lv_obj_t *lista) {
  lv_obj_clean(lista);
  for (auto &w : wiersze) w = nullptr;
  int ile = std::min((int) pliki.size(), MAKS_NA_LISCIE);
  if (ile == 0) {
    lv_obj_t *l = lv_label_create(lista);
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_label_set_text(l, karta ? "Na karcie nie ma plików MP3.\nWgraj je na kartę (mogą być w katalogach) i naciśnij Odśwież."
                               : "Brak karty SD.\nWłóż kartę z plikami MP3 i naciśnij Odśwież.");
    lv_obj_set_style_text_font(l, czcionka_mala, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0x8A949E), 0);
    return;
  }
  std::string ost_kat = "\x01";
  for (int i = 0; i < ile; i++) {
    std::string k = katalog(i);
    if (k != ost_kat) {
      ost_kat = k;
      lv_obj_t *h = lv_label_create(lista);
      lv_label_set_text(h, k.empty() ? "(główny katalog)" : k.c_str());
      lv_obj_set_style_text_font(h, czcionka_mala, 0);
      lv_obj_set_style_text_color(h, lv_color_hex(0x8AB4F8), 0);
      lv_obj_set_style_pad_top(h, 4, 0);
    }
    lv_obj_t *b = lv_button_create(lista);
    lv_obj_set_width(b, lv_pct(100));
    lv_obj_set_height(b, 40);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_hor(b, 10, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1E2630), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2C3846), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, lv_color_hex(0x4FC3F7), 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_label_set_text(l, nazwa(i).c_str());
    lv_obj_set_style_text_font(l, czcionka, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_add_event_cb(b, klik_cb, LV_EVENT_CLICKED, (void *) (intptr_t) i);
    wiersze[i] = b;
  }
  if ((int) pliki.size() > MAKS_NA_LISCIE) {
    lv_obj_t *l = lv_label_create(lista);
    lv_label_set_text_fmt(l, "... i %d kolejnych (grają po kolei)", (int) pliki.size() - MAKS_NA_LISCIE);
    lv_obj_set_style_text_font(l, czcionka_mala, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0x8A949E), 0);
  }
}

inline void zaznacz(int akt, bool przewin) {
  for (int i = 0; i < MAKS_NA_LISCIE; i++)
    if (wiersze[i]) lv_obj_set_style_border_width(wiersze[i], i == akt ? 2 : 0, 0);
  if (przewin && akt >= 0 && akt < MAKS_NA_LISCIE && wiersze[akt]) lv_obj_scroll_to_view(wiersze[akt], LV_ANIM_OFF);
}

// Następny utwór: po kolei albo losowo (bez powtórzenia bieżącego)
inline int nastepny(int akt, int krok, bool losowo) {
  int n = (int) pliki.size();
  if (n == 0) return -1;
  if (losowo && n > 1) {
    int r;
    do r = (int) (esp_random() % n); while (r == akt);
    return r;
  }
  return ((akt + krok) % n + n) % n;
}

}  // namespace sdm
