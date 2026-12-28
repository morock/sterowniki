// Program awaryjny: stan partycji, powrót do programu głównego, sieć i wgrywanie.
#pragma once
#include "bootloader_random.h"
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
inline void (*aw_probka)() = nullptr;    // świeży pomiar baterii podczas wgrywania (pętla programu wtedy stoi)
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
  awaryjny.kopia = ok && esp_ota_get_partition_description(p, &o) == ESP_OK && !memcmp(o.app_elf_sha256, esp_app_get_description()->app_elf_sha256, 32);
  if (awaryjny.kopia) ok = false;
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
// v1.1: nowa wersja programu awaryjnego trafia przez Wi-Fi w miejsce głównego i stąd sama przepisuje się na swoje stałe miejsce.
// Przerwana w dowolnej chwili zaczyna od nowa: do końca kopiowania startuje ta, która działa teraz.
inline bool aw_trzeba_przeniesc() { return !awaryjny.fakty.stary_podzial && !awaryjny.fakty.na_miejscu; }
inline bool aw_przenies() {
  const esp_partition_t *ja = esp_ota_get_running_partition();
  const esp_partition_t *cel = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
  if (!ja || !cel || ja == cel) return false;
  esp_ota_mark_app_valid_cancel_rollback();
  const esp_partition_pos_t m = {ja->address, ja->size};
  esp_image_metadata_t d = {};
  if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &m, &d) != ESP_OK || d.image_len > cel->size) return false;
  static uint8_t b[4096];
  awaryjny.strona = AS_WGRYWANIE;
  awaryjny.blad_wgrywania = false;
  for (uint32_t i = 0; i < d.image_len; i += sizeof(b)) {
    if (esp_partition_read(ja, i, b, sizeof(b)) != ESP_OK || esp_partition_erase_range(cel, i, sizeof(b)) != ESP_OK || esp_partition_write(cel, i, b, sizeof(b)) != ESP_OK) return false;
    esphome::App.feed_wdt();
    const int proc = (int) ((uint64_t) i * 100 / d.image_len);
    if (proc / 5 != awaryjny.procent / 5 || !i) {
      awaryjny.procent = proc;
      if (aw_przerysuj) aw_przerysuj();
    }
  }
  const esp_partition_pos_t c = {cel->address, cel->size};
  if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &c, &d) != ESP_OK || esp_ota_set_boot_partition(cel) != ESP_OK) return false;
  ESP_LOGW("awaryjny", "Program awaryjny przepisany na swoje miejsce, restart");
  esphome::App.safe_reboot();
  return true;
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
// zanim ruszy Wi-Fi, prawdziwą losowość daje tylko przetwornik ADC
inline std::string aw_losowe_haslo() {
  bootloader_random_enable();
  const uint32_t r = esp_random();
  bootloader_random_disable();
  char t[12];
  snprintf(t, sizeof(t), "%08u", (unsigned) (r % 100000000u));
  return t;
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
#ifdef USE_WIFI
  if (!awaryjny.ip.empty()) awaryjny.rssi = esphome::wifi::global_wifi_component->wifi_rssi();
#endif
  if (aw_probka) aw_probka();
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
  const bool zanik = !awaryjny.ip.empty() && ip.empty();
  awaryjny.zaniki += zanik;
  awaryjny.w_siec.dodaj(ip.empty() ? AwWykres::BRAK : awaryjny.rssi, zanik);
  if (ip != awaryjny.ip) awaryjny.ip = ip, awaryjny.brudny = true;
}
#else
inline void aw_stan_sieci() {}
#endif

}  // namespace kolaj
