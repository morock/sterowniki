// Program awaryjny: stan partycji, powrót do programu głównego, sieć i wgrywanie.
#pragma once
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_image_format.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "awaryjny.h"

namespace kolaj {

inline void (*aw_przerysuj)() = nullptr;  // ustawia je warstwa sprzętu
inline bool aw_wgrano = false;

// miejsce programu głównego; przy starym podziale jest to po prostu drugie miejsce
inline const esp_partition_t *aw_glowny() { return esp_ota_get_next_update_partition(nullptr); }

// suma kontrolna całego programu głównego (ok. 1 s)
inline bool aw_sprawdz_program() {
  const esp_partition_t *p = aw_glowny();
  if (!p) return false;
  const esp_partition_pos_t m = {p->address, p->size};
  esp_image_metadata_t d = {};
  bool ok = esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &m, &d) == ESP_OK;
  esp_app_desc_t o;  // druga kopia programu awaryjnego to nie program główny
  if (ok && esp_ota_get_partition_description(p, &o) == ESP_OK && !memcmp(o.app_elf_sha256, esp_app_get_description()->app_elf_sha256, 32)) ok = false;
  awaryjny.miejsce_kb = p->size / 1024;
  awaryjny.prog_kb = ok ? d.image_len / 1024 : 0;
  return awaryjny.fakty.program_ok = ok;
}
inline void aw_zbierz_fakty() {
  aw_czytaj(awaryjny.nota);
  aw_sprawdz_program();
  esp_ota_img_states_t s = ESP_OTA_IMG_UNDEFINED;
  if (const esp_partition_t *p = aw_glowny()) esp_ota_get_state_partition(p, &s);
  awaryjny.fakty.cofniety = s == ESP_OTA_IMG_ABORTED || s == ESP_OTA_IMG_INVALID;
  const esp_reset_reason_t r = esp_reset_reason();
  awaryjny.fakty.stary_podzial = !aw_partycja(true);
  awaryjny.fakty.na_miejscu = esp_ota_get_running_partition()->address == 0x10000;
  if (awaryjny.fakty.stary_podzial) ESP_LOGW("awaryjny", "STARY PODZIAL, %s", awaryjny.fakty.na_miejscu ? "NA MIEJSCU: mozna wyslac tablice partycji" : "NIE NA MIEJSCU: wgraj program awaryjny jeszcze raz");
  awaryjny.fakty.brak_pradu = r == ESP_RST_POWERON || r == ESP_RST_BROWNOUT;
  nvs_stats_t n;
  if (nvs_get_stats(nullptr, &n) == ESP_OK) awaryjny.nvs_uzyte = n.used_entries, awaryjny.nvs_razem = n.total_entries;
  awaryjny.ustal();
}
inline void aw_uruchom_glowny(bool samo) {
  const esp_partition_t *p = aw_glowny();
  if (!p || esp_ota_set_boot_partition(p) != ESP_OK) {
    aw_sprawdz_program();
    awaryjny.ustal();
    return;
  }
  AwNota &n = awaryjny.nota;
  n.powod = 0;
  if (samo && (awaryjny.powod == AW_PIERWSZY || awaryjny.powod == AW_PETLA) && n.proby < 250) n.proby++;
  if (!samo) n.proby = 0;
  aw_zapisz(n);
  ESP_LOGW("awaryjny", "Uruchamiam program glowny");
  esphome::App.safe_reboot();
}
inline void aw_wgrywanie(int proc) {
  if (proc < 0) {
    awaryjny.procent = -1;
    awaryjny.blad_wgrywania = true;
    aw_sprawdz_program();
    awaryjny.ustal();
  } else {
    if (proc && awaryjny.strona == AS_WGRYWANIE && proc / 2 == awaryjny.procent / 2) return;
    awaryjny.blad_wgrywania = false;
    awaryjny.procent = proc;
  }
  if (proc == 100) {  // nowy program: bez śladu po poprzednich kłopotach
    awaryjny.nota.powod = awaryjny.nota.proby = 0;
    aw_zapisz(awaryjny.nota);
  }
  awaryjny.strona = AS_WGRYWANIE;
  awaryjny.brudny = true;
  if (aw_przerysuj) aw_przerysuj();  // pętla programu stoi przez całe wgrywanie
}
// wzory w całej wolnej pamięci, kawałek po kawałku; niczego trwałego nie zmienia
inline std::string aw_test_ram() {
  size_t razem = 0;
  bool ok = true;
  void *k[24] = {};
  for (auto &b : k) {
    const size_t ile = 8192;
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 40000 || !(b = heap_caps_malloc(ile, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT))) break;
    auto *p = (volatile uint32_t *) b;
    for (uint32_t wzor : {0x55555555u, 0xAAAAAAAAu}) {
      for (size_t i = 0; i < ile / 4; i++) p[i] = wzor ^ i;
      for (size_t i = 0; i < ile / 4; i++) ok &= p[i] == (wzor ^ i);
    }
    razem += ile;
  }
  for (auto *b : k) heap_caps_free(b);
  return std::string(ok ? "RAM dobry" : "RAM: BŁĄD") + ", sprawdzone " + std::to_string(razem / 1024) + " kB.";
}
// odczyt: suma kontrolna obu programów
inline std::string aw_test_flash() {
  const esp_partition_t *p = esp_ota_get_running_partition();
  bool ja = false;
  if (p) {
    const esp_partition_pos_t m = {p->address, p->size};
    esp_image_metadata_t d = {};
    ja = esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &m, &d) == ESP_OK;
  }
  const bool on = aw_sprawdz_program();
  return std::string("Program awaryjny: ") + (ja ? "cały" : "USZKODZONY") + "\nProgram główny: " + (on ? "cały" : "USZKODZONY");
}
#ifdef USE_WIFI
inline void aw_stan_sieci() {
  auto *w = esphome::wifi::global_wifi_component;
  std::string ip;
  if (w->is_connected()) {
    char b[esphome::network::IP_ADDRESS_BUFFER_SIZE];
    ip = w->get_ip_addresses()[0].str_to(b);
    char s[esphome::wifi::SSID_BUFFER_SIZE];
    awaryjny.siec = w->wifi_ssid_to(s);
    awaryjny.rssi = w->wifi_rssi();
  }
  if (ip != awaryjny.ip) awaryjny.ip = ip, awaryjny.brudny = true;
}
#else
inline void aw_stan_sieci() {}
#endif

}  // namespace kolaj
