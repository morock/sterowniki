// =====================================================================
//  EspTool - wspólna część programu głównego i awaryjnego (firmware/awaryjny)
//
//  Podział pamięci 4 MB: program awaryjny ("factory", 1 MB) i jeden duży program główny ("ota_0", 2,5 MB).
//  Program główny zostawia w NVS notatkę: jaka to wersja, jak kończyły się ostatnie starty i po co wchodzi
//  w tryb awaryjny. Program awaryjny z niej, ze stanu partycji i z sumy kontrolnej ustala powód.
// =====================================================================
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace kolaj {

enum AwPowod : uint8_t {
  AW_BRAK_WPISU,   // nikt nie prosił: ustala to program awaryjny
  AW_NA_PROSBE,    // przycisk na ekranie albo w Home Assistancie
  AW_AKTUALIZACJA, // ktoś chce wgrać nowy program
  AW_USZKODZONY,   // programu nie ma albo suma kontrolna się nie zgadza
  AW_PIERWSZY,     // nowa wersja nie przetrwała pierwszej minuty
  AW_PETLA,        // kilka nieudanych startów z rzędu
  AW_PODZIAL,      // pierwsze wgranie: podział pamięci jeszcze stary, poprzedni program czeka obok
};

struct AwNota {
  static constexpr uint32_t MAGIC = 0x4157'0001;
  static constexpr int STARTOW = 8;
  uint32_t magic;
  uint8_t powod;             // AwPowod, wpisuje program główny tuż przed przejściem
  uint8_t proby;             // ile razy program awaryjny sam spróbował wrócić
  uint8_t zdrowy;            // 1 = program główny przepracował minutę od ostatniego startu
  uint8_t ile;               // zapisanych startów, najnowszy na początku
  uint8_t starty[STARTOW];   // esp_reset_reason() | 0x80, gdy poprzednia praca skończyła się przed upływem minuty
  char wersja[24];
  uint8_t ekran, obrot, dotyk;  // ustawienia ekranu programu głównego: Sterownik (0 = nie wiadomo), 0/1, tryb dotyku
};

// Co wiadomo o module, gdy startuje program awaryjny
struct AwFakty {
  bool program_ok;       // suma kontrolna programu głównego się zgadza
  bool cofniety;         // bootloader uznał pierwszy start nowej wersji za nieudany
  bool brak_pradu;       // ostatnie uruchomienie: włączenie zasilania albo spadek napięcia
  bool stary_podzial = false;  // dwa jednakowe miejsca na program
  bool na_miejscu = true;      // program awaryjny jest już pod 0x10000, gdzie zostanie po zmianie podziału
};

inline AwPowod aw_ustal(const AwNota &n, const AwFakty &f) {
  if (f.stary_podzial) return AW_PODZIAL;
  if (!f.program_ok) return AW_USZKODZONY;
  if (n.powod == AW_NA_PROSBE || n.powod == AW_AKTUALIZACJA) return (AwPowod) n.powod;
  return f.cofniety ? AW_PIERWSZY : AW_PETLA;
}
// Po ilu sekundach program awaryjny sam uruchomi program główny; 0 = czeka na człowieka.
// Po próbach nieudanych czeka coraz dłużej, a po trzech już nie próbuje.
inline uint32_t aw_powrot_za(AwPowod p, const AwNota &n, const AwFakty &f) {
  switch (p) {
    case AW_USZKODZONY: return 0;
    case AW_PODZIAL: return f.program_ok ? 15 * 60 : 0;
    case AW_NA_PROSBE: case AW_AKTUALIZACJA: return 15 * 60;
    default: break;
  }
  if (n.proby >= 3) return 0;
  if (p == AW_PIERWSZY && f.brak_pradu && n.proby == 0) return 30;  // program dobry, tylko zabrakło prądu
  return n.proby == 0 ? 120 : n.proby == 1 ? 600 : 1800;
}
inline void aw_nowy_start(AwNota &n, uint8_t powod_restartu, const char *wersja) {
  if (n.magic != AwNota::MAGIC) {
    memset(&n, 0, sizeof(n));
    n.magic = AwNota::MAGIC;
    n.zdrowy = n.obrot = n.dotyk = 1;
  }
  memmove(n.starty + 1, n.starty, AwNota::STARTOW - 1);
  n.starty[0] = (powod_restartu & 0x7F) | (n.zdrowy ? 0 : 0x80);
  if (n.ile < AwNota::STARTOW) n.ile++;
  n.zdrowy = 0;
  snprintf(n.wersja, sizeof(n.wersja), "%s", wersja);
}
// true = trzeba zapisać
inline bool aw_minuta(AwNota &n) {
  const bool zmiana = !n.zdrowy || n.proby || n.powod;
  n.zdrowy = 1;
  n.proby = n.powod = 0;
  return zmiana;
}

// Program awaryjny 1.6: zasięg i napięcie z ostatniej godziny, kolumna = średnia z minuty, ostatnia = bieżąca minuta.
// Program główny zbiera to samo i zostawia przy przejściu, więc wykres nie zaczyna się od zera. 0 = brak pomiaru.
struct AwGodzina {
  static constexpr int ILE = 60;
  static constexpr uint32_t MAGIC = 0x41574731;
  uint32_t magic = MAGIC;
  int16_t mv[ILE] = {};
  int8_t rssi[ILE] = {};
};
struct AwMinuty {
  AwGodzina g;
  void sekunda(int rssi, int mv) {
    if (++s_ > 60) {
      memmove(g.mv, g.mv + 1, sizeof(g.mv) - sizeof(g.mv[0]));
      memmove(g.rssi, g.rssi + 1, sizeof(g.rssi) - 1);
      g.mv[AwGodzina::ILE - 1] = g.rssi[AwGodzina::ILE - 1] = 0;
      s_ = 1, sr_ = sv_ = 0, ir_ = iv_ = 0;
    }
    if (rssi < 0) g.rssi[AwGodzina::ILE - 1] = (sr_ += rssi < -120 ? -120 : rssi) / ++ir_;
    if (mv > 0) g.mv[AwGodzina::ILE - 1] = (sv_ += mv) / ++iv_;
  }
  void przejmij(const AwGodzina &x) { g = x, s_ = 60; }  // następna sekunda zaczyna nową minutę

 private:
  int s_ = 0, ir_ = 0, iv_ = 0;
  int32_t sr_ = 0, sv_ = 0;
};

}  // namespace kolaj

#ifdef ESP_PLATFORM
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "nvs.h"
#include "esphome/core/application.h"

namespace kolaj {
inline bool aw_czytaj(AwNota &n) {
  nvs_handle_t h;
  size_t r = sizeof(n);
  bool ok = false;
  if (nvs_open("kolaj_awar", NVS_READONLY, &h) == ESP_OK) {
    ok = nvs_get_blob(h, "nota", &n, &r) == ESP_OK && r == sizeof(n) && n.magic == AwNota::MAGIC;
    nvs_close(h);
  }
  if (!ok) memset(&n, 0, sizeof(n)), n.obrot = n.dotyk = 1;
  n.wersja[sizeof(n.wersja) - 1] = 0;
  if (n.ile > AwNota::STARTOW) n.ile = 0;
  return ok;
}
inline bool aw_zapisz(AwNota &n) {
  n.magic = AwNota::MAGIC;
  nvs_handle_t h;
  if (nvs_open("kolaj_awar", NVS_READWRITE, &h) != ESP_OK) return false;
  const bool ok = nvs_set_blob(h, "nota", &n, sizeof(n)) == ESP_OK && nvs_commit(h) == ESP_OK;
  nvs_close(h);
  return ok;
}
inline const esp_partition_t *aw_partycja(bool awaryjna) {
  return esp_partition_find_first(ESP_PARTITION_TYPE_APP, awaryjna ? ESP_PARTITION_SUBTYPE_APP_FACTORY : ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
}
// początek sumy SHA-256 z nagłówka programu awaryjnego; pusty = nie ma go albo jest niecały
inline std::string aw_suma() {
  esp_app_desc_t d;
  const esp_partition_t *p = aw_partycja(true);
  if (!p || esp_ota_get_partition_description(p, &d) != ESP_OK) return "";
  char t[17];
  for (int i = 0; i < 8; i++) snprintf(t + 2 * i, 3, "%02x", d.app_elf_sha256[i]);
  return t;
}
// v0.66: numer wersji programu awaryjnego (nagłówek programu zna tylko wersję ESPHome). Zapisuje go sam awaryjny przy starcie
// i program główny, gdy strona potwierdzi sumę. Razem z sumą, więc po wgraniu innego programu stary numer nie zostaje.
inline void aw_wersja_zapisz(const std::string &wersja) {
  const std::string s = aw_suma() + " " + wersja;
  nvs_handle_t h;
  if (s[0] == ' ' || nvs_open("kolaj_awar", NVS_READWRITE, &h) != ESP_OK) return;
  char b[40] = "";
  size_t n = sizeof(b);
  if ((nvs_get_str(h, "wersja", b, &n) != ESP_OK || s != b) && s.size() < sizeof(b) && nvs_set_str(h, "wersja", s.c_str()) == ESP_OK) nvs_commit(h);
  nvs_close(h);
}
inline std::string aw_wersja() {
  const std::string s = aw_suma();
  if (s.empty()) return "brak";
  nvs_handle_t h;
  char b[40] = "";
  size_t n = sizeof(b);
  if (nvs_open("kolaj_awar", NVS_READONLY, &h) == ESP_OK) {
    if (nvs_get_str(h, "wersja", b, &n) != ESP_OK) b[0] = 0;
    nvs_close(h);
  }
  return strncmp(b, s.c_str(), 16) == 0 && b[16] == ' ' ? std::string("v") + (b + 17) : std::string("nieznany");  // jest, ale jeszcze nie startował i ma inną sumę niż na stronie
}
// ostatnia godzina dla paska programu awaryjnego: zapisana przy przejściu, przeczytana raz (po awarii byłaby nieaktualna)
inline void aw_godzina_zapisz(const AwGodzina &g) {
  nvs_handle_t h;
  if (nvs_open("kolaj_awar", NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_set_blob(h, "godzina", &g, sizeof(g)) == ESP_OK) nvs_commit(h);
  nvs_close(h);
}
inline bool aw_godzina_wez(AwGodzina &g) {
  nvs_handle_t h;
  size_t r = sizeof(g);
  if (nvs_open("kolaj_awar", NVS_READWRITE, &h) != ESP_OK) return false;
  AwGodzina x;
  const bool ok = nvs_get_blob(h, "godzina", &x, &r) == ESP_OK && r == sizeof(x) && x.magic == AwGodzina::MAGIC;
  if (ok) g = x;
  if (nvs_erase_key(h, "godzina") == ESP_OK) nvs_commit(h);
  nvs_close(h);
  return ok;
}
// ---- program główny ----
inline AwMinuty aw_minuty;
inline AwNota aw_nota{};
inline bool aw_nota_nowy_ekran = false;
// false = nie ma programu awaryjnego (zwykły podział pamięci albo pusta partycja)
inline bool aw_przejdz(AwPowod powod) {
  const esp_partition_t *p = aw_partycja(true);
  esp_app_desc_t d;
  if (!p || esp_ota_get_partition_description(p, &d) != ESP_OK) return false;
  aw_nota.powod = powod;
  aw_nota.zdrowy = 1;
  aw_zapisz(aw_nota);
  if (esp_ota_set_boot_partition(p) != ESP_OK) {
    aw_nota.powod = 0;
    aw_zapisz(aw_nota);
    return false;
  }
  aw_godzina_zapisz(aw_minuty.g);
  esphome::App.safe_reboot();
  return true;
}
}  // namespace kolaj
#endif
