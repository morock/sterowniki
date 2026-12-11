// =====================================================================
//  KolajTool - kocioł na ekogroszek
//
//  Wejście podajnika (ślimaka) na IO14 (złącze P2 pin 8), np. przez moduł
//  optoizolacji 230 V: ile czasu pracował ślimak i ile razy się załączył.
//  Spalony węgiel:  czas pracy [s] x wydajność [g/s]   (metoda "czas")
//              albo liczba załączeń x gramy na załączenie (metoda "impulsy")
//
//  Wszystko trzymane w jednej strukturze KocStan, zapisywanej do flash
//  (NVS) co 5 minut, gdy coś się zmieniło, i przed restartem.
//  Dzień kalendarzowy: godziny 0-23, "noc" = godziny poza zakresem
//  dzien_od..dzien_do z ustawień.
// =====================================================================
#pragma once
#include <cmath>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>
#include "driver/gpio.h"
#include "nvs.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "lvgl.h"

namespace kolaj {

static const char *const TAG_K = "kociol";
static const int KOC_DNI = 35;      // historia dobowa
static const int KOC_ZAL = 10;      // zapamiętane załadunki
static const uint32_t KOC_MAGIC = 0x4B4F4331;  // "KOC1"
// W trybie kotła piny przekaźników biegów rekuperatora pracują jako wejścia
// (IO17/IO18 zostają wolne na magistralę I2C):
static const gpio_num_t KOC_PIN = GPIO_NUM_14;     // podajnik (P2 pin 8)
static const gpio_num_t POMPA_PIN = GPIO_NUM_9;    // pompa CO (P2 pin 7)

// Ustawia piny podajnika i pompy jako wejścia z podciąganiem - tylko w trybie kotła.
inline void wejscia_kotla_init() {
  for (gpio_num_t p : {KOC_PIN, POMPA_PIN}) {
    gpio_reset_pin(p);
    gpio_config_t io{};
    io.pin_bit_mask = 1ULL << p;
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    io.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&io);
  }
}

struct KocZaladunek {
  uint32_t ts;      // kiedy (0 = pusty wpis)
  float kg;         // ile załadowano
  float zostalo;    // ile z tego jeszcze w zasobniku (spalanie od najstarszego)
};

struct KocLicznik {
  uint32_t od;      // od kiedy liczy (0 = od zawsze)
  float kg;
  uint32_t sek;
  uint32_t imp;
};

struct KocStan {
  uint32_t magic;
  int32_t dzien;                 // numer bieżącego dnia (dni od 1970, czas lokalny)
  float godz_kg[2][24];          // [0] dziś, [1] wczoraj - kg w każdej godzinie
  float dni_kg[KOC_DNI];         // kg w dniu (indeks: nr dnia % KOC_DNI)
  float dni_noc[KOC_DNI];        // w tym w nocy
  uint32_t dni_sek[KOC_DNI];     // czas pracy podajnika w dniu
  uint32_t dni_imp[KOC_DNI];     // załączenia podajnika w dniu
  int32_t dni_nr[KOC_DNI];       // który dzień siedzi w danym miejscu
  float zasobnik_kg;             // stan zasobnika
  float popiol_wegiel_kg;        // węgiel spalony od opróżnienia popielnika
  uint32_t popiol_od;            // kiedy opróżniono popielnik
  KocZaladunek zal[KOC_ZAL];     // [0] = najnowszy
  KocLicznik licz[3];            // 0: licznik A, 1: licznik B, 2: całkowity
  uint32_t ost_start;            // ostatnie załączenie podajnika (timestamp)
  float ost_sek;                 // ile wtedy pracował
  uint8_t alarm_zas;             // zgłoszony alarm zasobnika (żeby nie powtarzać)
  uint8_t alarm_pop;             // zgłoszony alarm popielnika
  uint8_t pusty_zgloszony;
  uint8_t rez;
};

// Ustawienia - kopiowane z encji ESPHome (number/select/switch) przez skrypt koc_ustawienia
struct KocUst {
  float g_s = 10.0f;          // wydajność podajnika g/s
  float g_imp = 30.0f;        // gramy na jedno załączenie
  int metoda = 0;             // 0 czas pracy, 1 impulsy
  int dzien_od = 6, dzien_do = 22;
  int dni_prognozy = 3;
  float alarm_zas_kg = 20;
  float zasobnik_poj = 150;
  float popiel_poj = 15;
  float popiol_proc = 8;      // ile % masy węgla zostaje jako popiół
  bool odwroc = true;         // moduły optoizolacji zwykle dają stan niski przy 230 V
};

// dni od 1970-01-01 dla daty kalendarzowej (H. Hinnant, days_from_civil)
inline int32_t dni_od_1970(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t) doe - 719468;
}

inline std::string koc_kg(float kg) {
  if (std::isnan(kg)) return "--";
  if (fabsf(kg) < 10) return esphome::str_sprintf("%.2f kg", kg);
  if (fabsf(kg) < 100) return esphome::str_sprintf("%.1f kg", kg);
  return esphome::str_sprintf("%.0f kg", kg);
}

inline std::string koc_czas_pracy(uint32_t sek) {
  if (sek < 60) return esphome::str_sprintf("%u s", (unsigned) sek);
  if (sek < 3600) return esphome::str_sprintf("%u min %02u s", (unsigned) (sek / 60), (unsigned) (sek % 60));
  return esphome::str_sprintf("%u h %02u min", (unsigned) (sek / 3600), (unsigned) (sek / 60 % 60));
}

inline std::string koc_data(time_t t, bool z_godzina = true) {
  static const char *const DNI[7] = {"nd", "pn", "wt", "sr", "cz", "pt", "sb"};
  if (t <= 0) return "--";
  struct tm a;
  localtime_r(&t, &a);
  if (z_godzina)
    return esphome::str_sprintf("%s %02d.%02d %02d:%02d", DNI[a.tm_wday], a.tm_mday, a.tm_mon + 1, a.tm_hour, a.tm_min);
  return esphome::str_sprintf("%s %02d.%02d", DNI[a.tm_wday], a.tm_mday, a.tm_mon + 1);
}

class Kociol {
 public:
  KocStan s{};
  KocUst ust;
  bool aktywny = false;          // podajnik pracuje teraz
  bool czas_ok = false;
  time_t teraz = 0;
  bool zmiana = false;           // dla odświeżenia ekranu
  std::function<void()> odswiez; // ustawiane z YAML: odświeżenie ekranów kotła
  std::function<void(Kat, const std::string &)> log;  // wpis do dziennika
  // kalibracja: czas pracy podajnika zmierzony w trakcie (ten węgiel nie jest liczony jako spalony)
  bool kalibracja = false;
  uint32_t kal_ms = 0;
  float kal_gram = 500;
  // pola wpisywane na ekranie
  float wpis_kg = 25;
  float wpis_popiol = 2.0f;

  void init() {
    nvs_handle_t h;
    bool ok = false;
    if (nvs_open("kolaj_koc", NVS_READONLY, &h) == ESP_OK) {
      size_t rozm = sizeof(KocStan);
      ok = nvs_get_blob(h, "stan", &s, &rozm) == ESP_OK && rozm == sizeof(KocStan) && s.magic == KOC_MAGIC;
      nvs_close(h);
    }
    if (!ok) {
      memset(&s, 0, sizeof(s));
      s.magic = KOC_MAGIC;
      ESP_LOGI(TAG_K, "Nowy stan kotla");
    } else {
      ESP_LOGI(TAG_K, "Wczytano stan kotla: zasobnik %.1f kg", s.zasobnik_kg);
    }
  }

  void zapisz(bool wymus = false) {
    if (!brudne_ && !wymus) return;
    nvs_handle_t h;
    if (nvs_open("kolaj_koc", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "stan", &s, sizeof(s));
    nvs_commit(h);
    nvs_close(h);
    brudne_ = false;
    ESP_LOGD(TAG_K, "Zapisano stan kotla");
  }

  // ---- wejście podajnika: wołane co ~17 ms ----
  // Moduł optoizolacji na 230 V AC potrafi dawać impulsy 100 Hz, więc
  // "pracuje" = stan aktywny widziany przez >= 60 ms i bez przerwy dłuższej niż 150 ms.
  void probka(uint32_t ms) {
    bool raw = gpio_get_level(KOC_PIN) != 0;
    bool akt = raw != ust.odwroc;
    if (akt) {
      if (kand_od_ == 0) kand_od_ = ms ? ms : 1;
      ost_akt_ = ms;
      if (!aktywny && ms - kand_od_ >= 60) start_(kand_od_);
    } else if (ms - ost_akt_ > 150) {
      kand_od_ = 0;
      if (aktywny) stop_(ost_akt_);
    }
  }

  // ---- co sekundę ----
  void tick(time_t t, bool t_ok, uint32_t ms) {
    teraz = t;
    czas_ok = t_ok;
    if (t_ok) {
      nowy_dzien_();
      if (zalegle_kg_ > 0 || zalegle_sek_ > 0) {  // spalone przed synchronizacją zegara
        do_godzin_(zalegle_kg_, zalegle_sek_, zalegle_imp_);
        zalegle_kg_ = 0;
        zalegle_sek_ = 0;
        zalegle_imp_ = 0;
      }
    }
    // długa praca: co 30 s dopisujemy kawałek, żeby na ekranie było widać na bieżąco
    if (aktywny && ms - seg_od_ >= 30000) {
      uint32_t d = ms - seg_od_;
      seg_od_ = ms;
      dodaj_czas_(d);
    }
    alarmy_();
    if (++licz_zapis_ >= 300) {  // 5 min
      licz_zapis_ = 0;
      zapisz();
    }
  }

  // ---- zapytania ----
  int32_t dzis() const { return s.dzien; }
  float kg_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s.dni_nr[i] == d ? s.dni_kg[i] : 0.0f;
  }
  float noc_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s.dni_nr[i] == d ? s.dni_noc[i] : 0.0f;
  }
  bool jest_dzien(int32_t d) const { return s.dni_nr[((d % KOC_DNI) + KOC_DNI) % KOC_DNI] == d && d != 0; }
  uint32_t sek_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s.dni_nr[i] == d ? s.dni_sek[i] : 0;
  }
  uint32_t imp_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s.dni_nr[i] == d ? s.dni_imp[i] : 0;
  }
  float dzis_kg() const { return kg_dnia(s.dzien) + zalegle_kg_; }
  float dzis_noc() const { return noc_dnia(s.dzien); }
  float wczoraj_kg() const { return kg_dnia(s.dzien - 1); }
  float suma_dni(int n) const {  // ostatnie n dni łącznie z dzisiejszym
    float x = 0;
    for (int i = 0; i < n; i++) x += kg_dnia(s.dzien - i);
    return x;
  }
  float miesiac_kg() const {
    if (!czas_ok) return NAN;
    struct tm a;
    localtime_r(&teraz, &a);
    return suma_dni(a.tm_mday);
  }
  // kg spalone w ostatniej pełnej godzinie i w bieżącej
  float godzina_kg(int ile_wstecz) const {
    if (!czas_ok) return 0;
    struct tm a;
    localtime_r(&teraz, &a);
    int h = a.tm_hour - ile_wstecz;
    return h >= 0 ? s.godz_kg[0][h] : s.godz_kg[1][h + 24];
  }
  // średnie dobowe spalanie: z ostatnich N pełnych dni z danymi,
  // a gdy ich brak - z dzisiejszego dnia przeliczone na dobę (po min. 3 h)
  float srednia() const {
    float x = 0;
    int n = 0;
    for (int i = 1; i <= KOC_DNI - 1 && n < ust.dni_prognozy; i++) {
      if (!jest_dzien(s.dzien - i)) continue;
      x += kg_dnia(s.dzien - i);
      n++;
    }
    if (n > 0) return x / n;
    if (!czas_ok) return NAN;
    struct tm a;
    localtime_r(&teraz, &a);
    float godz = a.tm_hour + a.tm_min / 60.0f;
    if (godz < 3 || dzis_kg() <= 0) return NAN;
    return dzis_kg() / godz * 24.0f;
  }
  int dni_sredniej() const {
    int n = 0;
    for (int i = 1; i <= KOC_DNI - 1 && n < ust.dni_prognozy; i++)
      if (jest_dzien(s.dzien - i)) n++;
    return n;
  }
  float dni_do_konca() const {
    float sr = srednia();
    if (std::isnan(sr) || sr <= 0.05f) return NAN;
    return std::max(0.0f, s.zasobnik_kg) / sr;
  }
  time_t nastepny_zaladunek() const {
    float d = dni_do_konca();
    if (std::isnan(d) || !czas_ok) return 0;
    return teraz + (time_t) (d * 86400.0f);
  }
  float popiol_kg() const { return s.popiol_wegiel_kg * ust.popiol_proc / 100.0f; }
  uint32_t dzis_sek() const { return sek_dnia(s.dzien); }
  uint32_t dzis_imp() const { return imp_dnia(s.dzien); }

  // ---- akcje ----
  void zaladuj(float kg) {
    if (kg <= 0 || kg > 2000) return;
    for (int i = KOC_ZAL - 1; i > 0; i--) s.zal[i] = s.zal[i - 1];
    s.zal[0].ts = czas_ok ? (uint32_t) teraz : 0;
    s.zal[0].kg = kg;
    s.zal[0].zostalo = kg;
    s.zasobnik_kg = std::max(0.0f, s.zasobnik_kg) + kg;
    s.pusty_zgloszony = 0;
    zmien_();
    zapisz(true);
    loguj_(K_OK, "Zaladunek " + koc_kg(kg) + " - w zasobniku " + koc_kg(s.zasobnik_kg));
  }

  // korekta: wpisany faktyczny stan zasobnika
  void ustaw_stan(float kg) {
    if (kg < 0) return;
    float suma = 0;
    for (auto &z : s.zal) suma += z.zostalo;
    zuzyj_z_zaladunkow_(suma - kg);
    s.zasobnik_kg = kg;
    s.pusty_zgloszony = 0;
    zmien_();
    zapisz(true);
    loguj_(K_INFO, "Korekta stanu zasobnika: " + koc_kg(kg));
  }

  void usun_zaladunek(int i) {
    if (i < 0 || i >= KOC_ZAL || s.zal[i].kg <= 0) return;
    KocZaladunek z = s.zal[i];
    s.zasobnik_kg = std::max(0.0f, s.zasobnik_kg - z.zostalo);
    for (int j = i; j < KOC_ZAL - 1; j++) s.zal[j] = s.zal[j + 1];
    memset(&s.zal[KOC_ZAL - 1], 0, sizeof(KocZaladunek));
    zmien_();
    zapisz(true);
    loguj_(K_UWAGA, "Usunieto zaladunek " + (z.ts ? koc_data(z.ts) : std::string("")) + " " + koc_kg(z.kg) +
                        " (zostalo " + koc_kg(z.zostalo) + ")");
  }

  // zważony popiół -> wyliczamy % popiołu z węgla spalonego od ostatniego opróżnienia
  // zwraca nowy % albo NAN, gdy za mało danych
  float popiol_zwazony(float kg) {
    float wynik = NAN;
    if (s.popiol_wegiel_kg >= 5 && kg > 0) {
      wynik = std::min(40.0f, std::max(0.5f, kg / s.popiol_wegiel_kg * 100.0f));
      loguj_(K_OK, esphome::str_sprintf("Popiol zwazony: %.1f kg z %.0f kg wegla = %.1f%%", kg, s.popiol_wegiel_kg, wynik));
    } else {
      loguj_(K_INFO, esphome::str_sprintf("Popiol zwazony: %.1f kg (za malo wegla od oproznienia, %% bez zmian)", kg));
    }
    s.popiol_wegiel_kg = 0;
    s.popiol_od = czas_ok ? (uint32_t) teraz : 0;
    s.alarm_pop = 0;
    zmien_();
    zapisz(true);
    return wynik;
  }

  void popiol_oprozniony() {
    loguj_(K_INFO, "Popielnik oprozniony (szacowano " + koc_kg(popiol_kg()) + ")");
    s.popiol_wegiel_kg = 0;
    s.popiol_od = czas_ok ? (uint32_t) teraz : 0;
    s.alarm_pop = 0;
    zmien_();
    zapisz(true);
  }

  void reset_licznika(int i) {
    if (i < 0 || i > 2) return;
    static const char *const N[3] = {"A", "B", "calkowity"};
    loguj_(K_INFO, std::string("Reset licznika ") + N[i] + " (bylo " + koc_kg(s.licz[i].kg) + ")");
    s.licz[i].od = czas_ok ? (uint32_t) teraz : 0;
    s.licz[i].kg = 0;
    s.licz[i].sek = 0;
    s.licz[i].imp = 0;
    zmien_();
    zapisz(true);
  }

  // kasuje statystyki spalania (dni, godziny) - zasobnik, załadunki i liczniki zostają
  void reset_statystyk() {
    memset(s.godz_kg, 0, sizeof(s.godz_kg));
    memset(s.dni_kg, 0, sizeof(s.dni_kg));
    memset(s.dni_noc, 0, sizeof(s.dni_noc));
    memset(s.dni_sek, 0, sizeof(s.dni_sek));
    memset(s.dni_imp, 0, sizeof(s.dni_imp));
    memset(s.dni_nr, 0, sizeof(s.dni_nr));
    s.dzien = 0;
    if (czas_ok) nowy_dzien_();
    zmien_();
    zapisz(true);
    loguj_(K_UWAGA, "Statystyki spalania wyzerowane");
  }

  void kal_start() {
    kalibracja = true;
    kal_ms = 0;
    loguj_(K_INFO, "Kalibracja podajnika: start (wegiel nie jest liczony)");
    zmien_();
  }
  void kal_stop() {
    if (aktywny) {  // domknij trwający kawałek
      uint32_t ms = esphome::millis();
      kal_ms += ms - seg_od_;
      seg_od_ = ms;
    }
    kalibracja = false;
    zmien_();
  }
  uint32_t kal_ms_teraz() const { return kal_ms + ((kalibracja && aktywny) ? esphome::millis() - seg_od_ : 0); }
  // zwraca nową wydajność g/s albo NAN
  float kal_wynik() const {
    uint32_t ms = kal_ms_teraz();
    if (ms < 5000 || kal_gram <= 0) return NAN;
    return kal_gram / (ms / 1000.0f);
  }

 private:
  bool brudne_ = false;
  int licz_zapis_ = 0;
  uint32_t kand_od_ = 0, ost_akt_ = 0, seg_od_ = 0, start_ms_ = 0;
  float zalegle_kg_ = 0;
  uint32_t zalegle_sek_ = 0, zalegle_imp_ = 0;
  float sek_ulamek_ = 0;

  void zmien_() {
    brudne_ = true;
    zmiana = true;
  }
  void loguj_(Kat k, const std::string &t) {
    ESP_LOGI(TAG_K, "%s", t.c_str());
    if (log) log(k, t);
  }

  void start_(uint32_t od_ms) {
    aktywny = true;
    start_ms_ = od_ms;
    seg_od_ = od_ms;
    s.ost_start = czas_ok ? (uint32_t) teraz : 0;
    zmiana = true;
    if (kalibracja) return;
    float kg = ust.metoda == 1 ? ust.g_imp / 1000.0f : 0.0f;
    dodaj_(kg, 0, 1);
  }

  void stop_(uint32_t do_ms) {
    aktywny = false;
    uint32_t d = do_ms > seg_od_ ? do_ms - seg_od_ : 0;
    s.ost_sek = (do_ms - start_ms_) / 1000.0f;
    dodaj_czas_(d);
    zmiana = true;
  }

  void dodaj_czas_(uint32_t ms) {
    if (kalibracja) {
      kal_ms += ms;
      return;
    }
    float sek = ms / 1000.0f + sek_ulamek_;
    uint32_t cale = (uint32_t) sek;
    sek_ulamek_ = sek - cale;
    float kg = ust.metoda == 0 ? (ms / 1000.0f) * ust.g_s / 1000.0f : 0.0f;
    dodaj_(kg, cale, 0);
  }

  void dodaj_(float kg, uint32_t sek, uint32_t imp) {
    if (czas_ok) {
      nowy_dzien_();
      do_godzin_(kg, sek, imp);
    } else {
      zalegle_kg_ += kg;
      zalegle_sek_ += sek;
      zalegle_imp_ += imp;
    }
    if (kg > 0) {
      s.zasobnik_kg -= kg;
      if (s.zasobnik_kg < 0) {
        s.zasobnik_kg = 0;
        if (!s.pusty_zgloszony) {
          s.pusty_zgloszony = 1;
          loguj_(K_UWAGA, "Zasobnik pusty wg obliczen - wpisz zaladunek albo popraw wydajnosc podajnika");
        }
      }
      zuzyj_z_zaladunkow_(kg);
      s.popiol_wegiel_kg += kg;
    }
    for (auto &l : s.licz) {
      l.kg += kg;
      l.sek += sek;
      l.imp += imp;
    }
    zmien_();
  }

  void do_godzin_(float kg, uint32_t sek, uint32_t imp) {
    struct tm a;
    localtime_r(&teraz, &a);
    int i = ((s.dzien % KOC_DNI) + KOC_DNI) % KOC_DNI;
    s.godz_kg[0][a.tm_hour] += kg;
    s.dni_kg[i] += kg;
    bool dzien = ust.dzien_od <= ust.dzien_do ? (a.tm_hour >= ust.dzien_od && a.tm_hour < ust.dzien_do)
                                              : (a.tm_hour >= ust.dzien_od || a.tm_hour < ust.dzien_do);
    if (!dzien) s.dni_noc[i] += kg;
    s.dni_sek[i] += sek;
    s.dni_imp[i] += imp;
  }

  // spalanie zabiera węgiel z najstarszego załadunku, który jeszcze coś ma
  void zuzyj_z_zaladunkow_(float kg) {
    for (int i = KOC_ZAL - 1; i >= 0 && kg > 0; i--) {
      KocZaladunek &z = s.zal[i];
      if (z.kg <= 0 || z.zostalo <= 0) continue;
      float w = std::min(kg, z.zostalo);
      z.zostalo -= w;
      kg -= w;
    }
  }

  void nowy_dzien_() {
    struct tm a;
    localtime_r(&teraz, &a);
    int32_t d = dni_od_1970(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday);
    if (d == s.dzien) return;
    int32_t stary = s.dzien;
    if (stary != 0 && jest_dzien(stary)) {
      loguj_(K_CYKL, esphome::str_sprintf("Kociol %s: spalono %s (noc %s), podajnik %s, %u zalaczen",
                                          koc_data(teraz - 86400, false).c_str(), koc_kg(kg_dnia(stary)).c_str(),
                                          koc_kg(noc_dnia(stary)).c_str(), koc_czas_pracy(sek_dnia(stary)).c_str(),
                                          (unsigned) imp_dnia(stary)));
      zapisz_csv_(stary);
    }
    if (d == stary + 1)
      memcpy(s.godz_kg[1], s.godz_kg[0], sizeof(s.godz_kg[0]));
    else
      memset(s.godz_kg[1], 0, sizeof(s.godz_kg[1]));
    memset(s.godz_kg[0], 0, sizeof(s.godz_kg[0]));
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    s.dni_nr[i] = d;
    s.dni_kg[i] = 0;
    s.dni_noc[i] = 0;
    s.dni_sek[i] = 0;
    s.dni_imp[i] = 0;
    s.dzien = d;
    zmien_();
  }

  void zapisz_csv_(int32_t d) {
    if (!sd.ok()) return;
    time_t wczoraj = teraz - 86400;
    struct tm a;
    localtime_r(&wczoraj, &a);
    char data[16];
    strftime(data, sizeof(data), "%Y-%m-%d", &a);
    std::string w = esphome::str_sprintf("%.2f;%.2f;%u;%u;%.1f\n", kg_dnia(d), noc_dnia(d), (unsigned) sek_dnia(d),
                                         (unsigned) imp_dnia(d), s.zasobnik_kg);
    for (char &c : w)
      if (c == '.') c = ',';  // Excel PL: przecinek dziesiętny
    w = std::string(data) + ";" + w;
    sd.dopisz("/sd/rekuperator/kociol.csv", w, "data;spalono kg;w nocy kg;podajnik s;zalaczen;zasobnik kg\n");
  }

  void alarmy_() {
    bool zas = s.zasobnik_kg < ust.alarm_zas_kg;
    if (zas && !s.alarm_zas && ust.alarm_zas_kg > 0) {
      s.alarm_zas = 1;
      loguj_(K_ALARM, "Malo wegla w zasobniku: " + koc_kg(s.zasobnik_kg));
      brudne_ = true;
    } else if (!zas && s.alarm_zas) {
      s.alarm_zas = 0;
      brudne_ = true;
    }
    bool pop = popiol_kg() >= ust.popiel_poj;
    if (pop && !s.alarm_pop) {
      s.alarm_pop = 1;
      loguj_(K_ALARM, "Popielnik pelny (szacunek " + koc_kg(popiol_kg()) + ") - czas oproznic");
      brudne_ = true;
    }
  }
};

inline Kociol koc;

// ---------------------------------------------------------------------
//  Ekrany kotła - wskaźniki na widgety (ustawiane w on_boot)
// ---------------------------------------------------------------------
struct KocUI {
  // strona główna
  lv_obj_t *pod_stan = nullptr, *pod_info = nullptr, *dzis = nullptr, *dzis_info = nullptr;
  lv_obj_t *zas = nullptr, *zas_info = nullptr, *zas_bar = nullptr;
  lv_obj_t *pop = nullptr, *pop_info = nullptr, *pop_bar = nullptr;
  lv_obj_t *pod_kafel = nullptr;
  // zasyp
  lv_obj_t *z_stan = nullptr, *z_info = nullptr, *z_bar = nullptr, *z_wpis = nullptr;
  lv_obj_t *z_pop = nullptr, *z_pop_info = nullptr, *z_pop_wpis = nullptr;
  // spalanie
  lv_obj_t *s_dzis = nullptr, *s_info = nullptr, *s_dni = nullptr, *s_wykres_box = nullptr, *s_wykres_opis = nullptr;
  lv_obj_t *chart = nullptr;
  lv_chart_series_t *ser = nullptr;
  // liczniki
  lv_obj_t *l_lista = nullptr, *l_licz[3] = {nullptr, nullptr, nullptr};
  lv_obj_t *l_kal_stan = nullptr, *l_kal_gram = nullptr, *l_kal_btn = nullptr, *l_kal_btn_lbl = nullptr;
  lv_obj_t *zal_wiersz[KOC_ZAL] = {}, *zal_lbl[KOC_ZAL] = {};
  lv_obj_t *zal_brak = nullptr;
};
inline KocUI kui;

inline void koc_ustaw_bar(lv_obj_t *bar, float proc, uint32_t kolor) {
  if (!bar) return;
  int v = std::isnan(proc) ? 0 : (int) lroundf(std::min(100.0f, std::max(0.0f, proc)));
  lv_bar_set_value(bar, v, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(bar, lv_color_hex(kolor), LV_PART_INDICATOR);
}

inline void koc_usun_cb(lv_event_t *e) {
  int i = (int) (intptr_t) lv_event_get_user_data(e);
  koc.usun_zaladunek(i);
  if (koc.odswiez) koc.odswiez();
}

// lista załadunków na ekranie Liczniki (10 wierszy, nieużywane ukryte)
inline void koc_utworz_liste(lv_obj_t *rodzic) {
  if (kui.zal_wiersz[0]) return;
  kui.l_lista = rodzic;
  kui.zal_brak = lv_label_create(rodzic);
  lv_label_set_text(kui.zal_brak, "Brak zapisanych zaladunkow");
  lv_obj_set_style_text_color(kui.zal_brak, lv_color_hex(0x8A949E), 0);
  for (int i = 0; i < KOC_ZAL; i++) {
    lv_obj_t *r = lv_obj_create(rodzic);
    lv_obj_set_width(r, lv_pct(100));
    lv_obj_set_height(r, 48);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x263140), 0);
    lv_obj_set_style_radius(r, 8, 0);
    lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_style_pad_left(r, 8, 0);
    lv_obj_set_style_pad_right(r, 4, 0);
    lv_obj_set_style_pad_ver(r, 0, 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *l = lv_label_create(r);
    lv_obj_set_width(l, 10);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(l, lv_color_hex(0xE0E6EC), 0);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
    lv_obj_t *b = lv_button_create(r);
    lv_obj_set_size(b, 64, 38);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x7A2E2E), 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_t *bl = lv_label_create(b);
    lv_label_set_text(bl, "Usun");
    lv_obj_set_style_text_font(bl, &lv_font_montserrat_12, 0);
    lv_obj_center(bl);
    lv_obj_add_event_cb(b, koc_usun_cb, LV_EVENT_LONG_PRESSED, (void *) (intptr_t) i);
    kui.zal_wiersz[i] = r;
    kui.zal_lbl[i] = l;
    lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
  }
}

// wykres słupkowy: kg w każdej z ostatnich 24 godzin
inline void koc_utworz_wykres(lv_obj_t *rodzic) {
  if (kui.chart) return;
  kui.s_wykres_box = rodzic;
  lv_obj_t *c = lv_chart_create(rodzic);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(c, 0, 0);
  lv_obj_set_style_pad_all(c, 4, 0);
  lv_obj_set_style_pad_column(c, 2, 0);
  lv_obj_set_style_line_color(c, lv_color_hex(0x2C3642), LV_PART_MAIN);
  lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_chart_set_type(c, LV_CHART_TYPE_BAR);
  lv_chart_set_div_line_count(c, 4, 0);
  lv_chart_set_point_count(c, 24);
  kui.ser = lv_chart_add_series(c, lv_color_hex(0xFF9F43), LV_CHART_AXIS_PRIMARY_Y);
  kui.chart = c;
}

inline void koc_odswiez_ui(int ekran) {
  Kociol &k = koc;
  k.zmiana = false;
  auto txt = [](lv_obj_t *o, const std::string &t) {
    if (o) lv_label_set_text(o, t.c_str());
  };
  auto kolor = [](lv_obj_t *o, uint32_t c) {
    if (o) lv_obj_set_style_text_color(o, lv_color_hex(c), 0);
  };
  float zas = k.s.zasobnik_kg;
  float zas_proc = k.ust.zasobnik_poj > 0 ? zas / k.ust.zasobnik_poj * 100.0f : NAN;
  uint32_t zas_kol = zas < k.ust.alarm_zas_kg ? 0xFF5050 : zas_proc < 35 ? 0xFFB74D : 0x60C060;
  float dni = k.dni_do_konca();
  time_t nast = k.nastepny_zaladunek();
  std::string prognoza = std::isnan(dni) ? std::string("prognoza: brak danych")
                                         : esphome::str_sprintf("na %.1f dnia, do ", dni) + koc_data(nast);
  float pop = k.popiol_kg();
  float pop_proc = k.ust.popiel_poj > 0 ? pop / k.ust.popiel_poj * 100.0f : NAN;
  uint32_t pop_kol = pop_proc >= 100 ? 0xFF5050 : pop_proc >= 75 ? 0xFFB74D : 0x9AA5B1;

  if (ekran == 0) {
    txt(kui.pod_stan, k.kalibracja ? "KALIBRACJA" : k.aktywny ? "PRACUJE" : "stoi");
    kolor(kui.pod_stan, k.kalibracja ? 0x8FD3FF : k.aktywny ? 0xFF9F43 : 0x9AA5B1);
    if (kui.pod_kafel)
      lv_obj_set_style_border_width(kui.pod_kafel, k.aktywny ? 2 : 0, 0);
    std::string pi = esphome::str_sprintf("dzis %s, %u zal.", koc_czas_pracy(k.dzis_sek()).c_str(), (unsigned) k.dzis_imp());
    if (k.s.ost_start) pi += "\nost. " + koc_data(k.s.ost_start).substr(9) + esphome::str_sprintf(" (%.0f s)", k.s.ost_sek);
    txt(kui.pod_info, pi);
    txt(kui.dzis, koc_kg(k.dzis_kg()));
    txt(kui.dzis_info, "noc " + koc_kg(k.dzis_noc()) + "\nost. godz. " + koc_kg(k.godzina_kg(0) + k.godzina_kg(1)));
    txt(kui.zas, koc_kg(zas));
    kolor(kui.zas, zas_kol == 0x60C060 ? 0xFFFFFF : zas_kol);
    txt(kui.zas_info, prognoza);
    koc_ustaw_bar(kui.zas_bar, zas_proc, zas_kol);
    txt(kui.pop, koc_kg(pop));
    kolor(kui.pop, pop_proc >= 100 ? 0xFF5050 : 0xFFFFFF);
    txt(kui.pop_info, esphome::str_sprintf("z %.0f kg (%.0f%%)", k.ust.popiel_poj, std::isnan(pop_proc) ? 0 : pop_proc));
    koc_ustaw_bar(kui.pop_bar, pop_proc, pop_kol);
  }

  if (ekran == 6) {  // zasyp
    txt(kui.z_stan, koc_kg(zas) + esphome::str_sprintf("  z %.0f kg", k.ust.zasobnik_poj));
    kolor(kui.z_stan, zas_kol == 0x60C060 ? 0xFFFFFF : zas_kol);
    float sr = k.srednia();
    std::string zi = prognoza + "\n";
    zi += std::isnan(sr) ? std::string("srednio: brak danych")
                         : "srednio " + koc_kg(sr) + "/dobe" +
                               (k.dni_sredniej() ? esphome::str_sprintf(" (z %d dni)", k.dni_sredniej()) : std::string(" (z dzis)"));
    if (k.s.zal[0].kg > 0) zi += "\nost. zaladunek " + koc_data(k.s.zal[0].ts) + "  " + koc_kg(k.s.zal[0].kg);
    txt(kui.z_info, zi);
    koc_ustaw_bar(kui.z_bar, zas_proc, zas_kol);
    txt(kui.z_wpis, esphome::str_sprintf("%.0f kg", k.wpis_kg));
    txt(kui.z_pop, koc_kg(pop) + esphome::str_sprintf("  z %.0f kg", k.ust.popiel_poj));
    kolor(kui.z_pop, pop_proc >= 100 ? 0xFF5050 : 0xFFFFFF);
    txt(kui.z_pop_info, esphome::str_sprintf("wegiel od oproznienia %.0f kg, popiol %.1f%%", k.s.popiol_wegiel_kg,
                                             k.ust.popiol_proc) +
                            (k.s.popiol_od ? "\noprozniony " + koc_data(k.s.popiol_od) : std::string("")));
    txt(kui.z_pop_wpis, esphome::str_sprintf("%.1f kg", k.wpis_popiol));
  }

  if (ekran == 7) {  // spalanie
    txt(kui.s_dzis, "Dzis " + koc_kg(k.dzis_kg()));
    float sr = k.srednia();
    std::string i;
    i += "w dzien " + koc_kg(k.dzis_kg() - k.dzis_noc()) + "   w nocy " + koc_kg(k.dzis_noc()) + "\n";
    i += "podajnik " + koc_czas_pracy(k.dzis_sek()) + esphome::str_sprintf(", %u zalaczen\n", (unsigned) k.dzis_imp());
    i += "ostatnia godzina " + koc_kg(k.godzina_kg(1)) + ", biezaca " + koc_kg(k.godzina_kg(0)) + "\n";
    i += "wczoraj " + koc_kg(k.wczoraj_kg()) + "  (noc " + koc_kg(k.noc_dnia(k.dzis() - 1)) + ")\n";
    float t7 = k.suma_dni(7);
    i += "7 dni " + koc_kg(t7) + "  (" + koc_kg(t7 / 7) + "/dobe)\n";
    i += "30 dni " + koc_kg(k.suma_dni(30)) + "\n";
    i += "ten miesiac " + koc_kg(k.miesiac_kg()) + "\n";
    i += std::isnan(sr) ? std::string("srednia: brak danych\n")
                        : "srednia " + koc_kg(sr) + "/dobe" + esphome::str_sprintf(" (z %d dni)\n", k.dni_sredniej());
    i += "od poczatku liczenia " + koc_kg(k.s.licz[2].kg);
    txt(kui.s_info, i);
    std::string d;
    for (int n = 1; n <= 10; n++) {
      int32_t dz = k.dzis() - n;
      if (!k.jest_dzien(dz)) continue;
      time_t ts = k.teraz - (time_t) n * 86400;
      d += koc_data(ts, false) + "   " + koc_kg(k.kg_dnia(dz)) + "   noc " + koc_kg(k.noc_dnia(dz)) + "   " +
           koc_czas_pracy(k.sek_dnia(dz)) + "\n";
    }
    if (d.empty()) d = "Brak pelnych dni - historia pojawi sie po polnocy";
    else d.pop_back();
    txt(kui.s_dni, d);
    if (kui.chart && kui.ser) {
      float mx = 0.05f;
      float v[24];
      for (int j = 0; j < 24; j++) {
        v[j] = k.godzina_kg(23 - j);
        mx = std::max(mx, v[j]);
      }
      int32_t gora = (int32_t) ceilf(mx * 100.0f / 5.0f) * 5;
      lv_chart_set_axis_range(kui.chart, LV_CHART_AXIS_PRIMARY_Y, 0, gora);
      for (int j = 0; j < 24; j++) lv_chart_set_series_value_by_id(kui.chart, kui.ser, j, (int32_t) lroundf(v[j] * 100.0f));
      lv_chart_refresh(kui.chart);
      txt(kui.s_wykres_opis, esphome::str_sprintf("Ostatnie 24 h, kg na godzine (max %.2f kg)", mx));
    }
  }

  if (ekran == 8) {  // liczniki
    int ile = 0;
    for (int j = 0; j < KOC_ZAL; j++) {
      const KocZaladunek &z = k.s.zal[j];
      if (!kui.zal_wiersz[j]) continue;
      if (z.kg <= 0) {
        lv_obj_add_flag(kui.zal_wiersz[j], LV_OBJ_FLAG_HIDDEN);
        continue;
      }
      ile++;
      lv_obj_remove_flag(kui.zal_wiersz[j], LV_OBJ_FLAG_HIDDEN);
      std::string t = (z.ts ? koc_data(z.ts) : std::string("bez daty")) + "   " + koc_kg(z.kg) + "\n";
      if (z.zostalo <= 0.05f) t += "spalony w calosci";
      else t += "spalono " + koc_kg(z.kg - z.zostalo) + ", zostalo " + koc_kg(z.zostalo);
      txt(kui.zal_lbl[j], t);
      kolor(kui.zal_lbl[j], z.zostalo <= 0.05f ? 0x8A949E : 0xE0E6EC);
    }
    if (kui.zal_brak) {
      if (ile) lv_obj_add_flag(kui.zal_brak, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_remove_flag(kui.zal_brak, LV_OBJ_FLAG_HIDDEN);
    }
    for (int j = 0; j < 3; j++) {
      const KocLicznik &l = k.s.licz[j];
      std::string t = koc_kg(l.kg) + "   " + koc_czas_pracy(l.sek) + esphome::str_sprintf("   %u zal.", (unsigned) l.imp);
      t += "\nod " + (l.od ? koc_data(l.od) : std::string("poczatku"));
      txt(kui.l_licz[j], t);
    }
    uint32_t ms = k.kal_ms_teraz();
    float w = k.kal_wynik();
    std::string ks = k.kalibracja ? (k.aktywny ? "POMIAR - podajnik pracuje" : "POMIAR - czekam na podajnik")
                                  : (ms ? "Pomiar zatrzymany" : "Gotowe do pomiaru");
    ks += esphome::str_sprintf("\nczas pracy %.1f s", ms / 1000.0f);
    if (!std::isnan(w)) ks += esphome::str_sprintf("  ->  %.2f g/s", w);
    ks += esphome::str_sprintf("\nteraz w ustawieniach: %.2f g/s", k.ust.g_s);
    txt(kui.l_kal_stan, ks);
    kolor(kui.l_kal_stan, k.kalibracja ? 0x8FD3FF : 0xE0E6EC);
    txt(kui.l_kal_gram, esphome::str_sprintf("%.0f g", k.kal_gram));
    txt(kui.l_kal_btn_lbl, k.kalibracja ? "Stop" : "Start");
    if (kui.l_kal_btn)
      lv_obj_set_style_bg_color(kui.l_kal_btn, lv_color_hex(k.kalibracja ? 0xB23A3A : 0x2E7D32), 0);
  }
}


// =====================================================================
//  Pompa CO - licznik pracy (wejście IO9, np. moduł optoizolacji 230 V
//  równolegle do zasilania pompy). Czas pracy i liczba załączeń: dziś,
//  wczoraj i od początku. Zapis w NVS (osobny klucz - stan kotła bez zmian)
//  co 5 min, gdy coś się zmieniło, i przed restartem.
// =====================================================================
struct PompaStan {
  uint32_t magic;
  int32_t dzien;            // dni od 1970 dla liczników "dziś"
  uint32_t sek_dzis, zal_dzis;
  uint32_t sek_wczoraj, zal_wczoraj;
  uint32_t sek_razem, zal_razem;
};
static const uint32_t POMPA_MAGIC = 0x504F4D31;  // "POM1"

class Pompa {
 public:
  PompaStan s{};
  bool aktywny = false;
  bool odwroc = true;          // moduły optoizolacji zwykle dają stan niski przy 230 V
  std::function<void(Kat, const std::string &)> log;

  void init() {
    nvs_handle_t h;
    bool ok = false;
    if (nvs_open("kolaj_pomp", NVS_READONLY, &h) == ESP_OK) {
      size_t rozm = sizeof(s);
      ok = nvs_get_blob(h, "stan", &s, &rozm) == ESP_OK && rozm == sizeof(s) && s.magic == POMPA_MAGIC;
      nvs_close(h);
    }
    if (!ok) {
      memset(&s, 0, sizeof(s));
      s.magic = POMPA_MAGIC;
    }
  }

  void zapisz(bool wymus = false) {
    if (!brudne_ && !wymus) return;
    nvs_handle_t h;
    if (nvs_open("kolaj_pomp", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "stan", &s, sizeof(s));
    nvs_commit(h);
    nvs_close(h);
    brudne_ = false;
  }

  // co ~17 ms (tylko w trybie kotła): "pracuje" = stan aktywny >= 60 ms bez przerwy > 150 ms
  void probka(uint32_t ms) {
    bool akt = (gpio_get_level(POMPA_PIN) != 0) != odwroc;
    if (akt) {
      if (kand_od_ == 0) kand_od_ = ms ? ms : 1;
      ost_akt_ = ms;
      if (!aktywny && ms - kand_od_ >= 60) {
        aktywny = true;
        s.zal_dzis++;
        s.zal_razem++;
        brudne_ = true;
        zmiana = true;
      }
    } else if (ms - ost_akt_ > 150) {
      kand_od_ = 0;
      if (aktywny) {
        aktywny = false;
        zmiana = true;
      }
    }
  }

  // co sekundę
  void tick(time_t t, bool t_ok) {
    if (t_ok) {
      struct tm a;
      localtime_r(&t, &a);
      int32_t d = dni_od_1970(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday);
      if (d != s.dzien) {
        if (s.dzien != 0) {
          if (log && (s.sek_dzis || s.zal_dzis))
            log(K_CYKL, esphome::str_sprintf("Pompa CO wczoraj: %s, %u zalaczen", koc_czas_pracy(s.sek_dzis).c_str(),
                                             (unsigned) s.zal_dzis));
          bool kolejny = d == s.dzien + 1;
          s.sek_wczoraj = kolejny ? s.sek_dzis : 0;
          s.zal_wczoraj = kolejny ? s.zal_dzis : 0;
        }
        s.dzien = d;
        s.sek_dzis = 0;
        s.zal_dzis = 0;
        brudne_ = true;
        zmiana = true;
      }
    }
    if (aktywny) {
      s.sek_dzis++;
      s.sek_razem++;
      brudne_ = true;
    }
    if (++licz_zapis_ >= 300) {
      licz_zapis_ = 0;
      zapisz();
    }
  }

  void zeruj_razem() {
    s.sek_razem = 0;
    s.zal_razem = 0;
    brudne_ = true;
    zapisz(true);
  }

  // "pracuje / stoi" + krótki opis do kafelka
  std::string opis() const {
    return std::string(aktywny ? "PRACUJE" : "stoi") + "   dzis " + koc_czas_pracy(s.sek_dzis) +
           esphome::str_sprintf(", %u zal.", (unsigned) s.zal_dzis);
  }

  bool zmiana = false;

 private:
  bool brudne_ = false;
  uint32_t kand_od_ = 0, ost_akt_ = 0;
  int licz_zapis_ = 0;
};
inline Pompa pompa;

// Rola czujnika DS18B20: lista wyboru "DS1".."DS4" / "brak" -> indeks 0..3 albo -1
template<typename S> inline int ds_nr(S *sel) {
  for (int i = 0; i < 4; i++)
    if (sel->current_option() == std::string("DS") + char('1' + i)) return i;
  return -1;
}

}  // namespace kolaj
