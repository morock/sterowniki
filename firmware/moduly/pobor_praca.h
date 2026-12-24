// =====================================================================
//  Obciążenie na czas pełnego testu poboru (pobor.h, v0.54) i zapis wyników
// =====================================================================
#pragma once
#include "bateria.h"
#ifdef PELNY_POBOR
#include <cstdlib>
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "nvs.h"
#include "dziennik.h"
#include "pamiec.h"

namespace kolaj {

inline volatile int pobor_praca = 0;  // 0 = nic, 1 = Wi-Fi wysyła, 2 = procesor liczy
inline void pobor_wysylaj_(void *) {
  esp_netif_ip_info_t ip{};
  esp_netif_t *n = esp_netif_get_default_netif();
  uint8_t *b = (uint8_t *) calloc(1, 1400);
  const int s = lwip_socket(AF_INET, SOCK_DGRAM, 0);
  if (n && b && s >= 0 && esp_netif_get_ip_info(n, &ip) == ESP_OK) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = lwip_htons(9);  // "discard": router te dane po prostu wyrzuca
    a.sin_addr.s_addr = ip.gw.addr;
    while (pobor_praca == 1) {
      for (int k = 0; k < 4; k++) lwip_sendto(s, b, 1400, 0, (sockaddr *) &a, sizeof(a));
      vTaskDelay(pdMS_TO_TICKS(4));
    }
  }
  if (s >= 0) lwip_close(s);
  free(b);
  vTaskDelete(nullptr);
}
inline void pobor_licz_(void *) {
  volatile uint32_t x = 1;
  while (pobor_praca == 2) {
    const uint32_t od = esphome::millis();
    while (esphome::millis() - od < 100) x = x * 1103515245u + 12345u;
    vTaskDelay(pdMS_TO_TICKS(5));  // chwila dla reszty programu
  }
  vTaskDelete(nullptr);
}
inline void pobor_pracuj(int co) {
  pobor_praca = co;
  if (co == 1) xTaskCreate(pobor_wysylaj_, "pobor", 3072, nullptr, 1, nullptr);
  if (co == 2)
    for (int k = 0; k < 2; k++) xTaskCreatePinnedToCore(pobor_licz_, "pobor", 2048, nullptr, 1, nullptr, k);
}
// Karta i miernik mają wspólną linię IO23, więc zapis i pomiar idą po kolei: trzecia część sekundy zapisu, zaraz potem odczyt.
inline const char *pobor_plik() {
  static const std::string p = std::string(pogoda::SD_KATALOG) + "/pobor.tmp";
  return p.c_str();
}
inline float pobor_karta() {
  FILE *f = fopen(pobor_plik(), "w");
  if (!f) return NAN;
  char b[512] = {};
  bool ok = true;
  for (const uint32_t od = esphome::millis(); ok && esphome::millis() - od < 450;) {
    for (int k = 0; k < 16 && ok; k++) ok = fwrite(b, 1, sizeof(b), f) == sizeof(b);
    if (ftell(f) > 200000) rewind(f);
  }
  ok = fclose(f) == 0 && ok;
  return ok ? bateria.prad_teraz() : NAN;
}

inline void pobor_zapisz() {
  nvs_handle_t h;
  if (pogoda::pamiec.otworz("kolaj_pobor", NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_set_blob(h, "wynik", &pobor.w, sizeof(pobor.w)) == ESP_OK) nvs_commit(h);
  nvs_close(h);
}
inline void pobor_wczytaj() {
  nvs_handle_t h;
  PoborWynik x{};
  size_t n = sizeof(x);
  if (pogoda::pamiec.otworz("kolaj_pobor", NVS_READONLY, &h) != ESP_OK) return;
  if (nvs_get_blob(h, "wynik", &x, &n) == ESP_OK && n == sizeof(x) && x.magic == PelnyTest::MAGIC) pobor.w = x;
  nvs_close(h);
}

}  // namespace kolaj
#endif
