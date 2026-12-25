// =====================================================================
//  EspTool Pogodynka - karta SD + dziennik zdarzeń
//  (przeniesione z KolajTool v0.15, piny dla płytki ESP32-2432S028)
//
//  Karta SD (gniazdo TF na płytce, VSPI = SPI3): CS IO5, MOSI IO23, CLK IO18, MISO IO19
//  Katalog na karcie: POGODA_KATALOG_SD (substitutions: katalog_sd), np. pogodynka
//    /sd/pogodynka/dziennik.txt           - dziennik zdarzeń (dopisywany)
//    /sd/pogodynka/pomiary/RRRR-MM-DD.csv - pomiary co minutę (Excel: separator ;)
//  Ostatnie wpisy (32, z PSRAM 64) są we flashu (strony.h), więc zostają po restarcie także bez karty.
// =====================================================================
#pragma once
#include "jezyk.h"
#include "motywy.h"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "sdmmc_cmd.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "strony.h"
#include "pogoda.h"

namespace pogoda {

static const char *const TAG_D = "dziennik";
#ifndef POGODA_KATALOG_SD
#define POGODA_KATALOG_SD pogodynka
#endif
#define POGODA_TXT2(x) #x
#define POGODA_TXT(x) POGODA_TXT2(x)
#define SD_SCIEZKA "/sd/" POGODA_TXT(POGODA_KATALOG_SD)
static const char *const SD_KATALOG = SD_SCIEZKA;
static const char *const SD_POMIARY = SD_SCIEZKA "/pomiary";

// ---------------------------------------------------------------------
//  Karta SD
// ---------------------------------------------------------------------
class KartaSD {
 public:
  bool zamontuj() {
    if (card_) return true;
    if (!spi_init_) {
      spi_bus_config_t bus = {};
      bus.mosi_io_num = 23;
      bus.miso_io_num = 19;
      bus.sclk_io_num = 18;
      bus.quadwp_io_num = -1;
      bus.quadhd_io_num = -1;
      bus.max_transfer_sz = 4096;
      // ESP32 ma tylko 2 kanały DMA dla SPI - zwykle zajmuje je ekran,
      // wtedy karta pracuje bez DMA (wolniej, ale do dziennika wystarczy)
      static const spi_dma_chan_t KANALY[3] = {SPI_DMA_CH_AUTO, SPI_DMA_CH2, SPI_DMA_DISABLED};
      esp_err_t e = ESP_FAIL;
      for (spi_dma_chan_t k : KANALY) {
        bus.max_transfer_sz = (k == SPI_DMA_DISABLED) ? 0 : 4096;
        e = spi_bus_initialize(SPI3_HOST, &bus, k);
        if (e == ESP_OK || e == ESP_ERR_INVALID_STATE) {
          if (k == SPI_DMA_DISABLED) ESP_LOGI(TAG_D, "Karta SD bez DMA (kanaly DMA zajete)");
          break;
        }
      }
      if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG_D, "SPI3 init: %s", esp_err_to_name(e));
        return false;
      }
      spi_init_ = true;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI3_HOST;
    host.max_freq_khz = 20000;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.gpio_cs = GPIO_NUM_5;
    slot.host_id = SPI3_HOST;
    esp_vfs_fat_sdmmc_mount_config_t mc = {};
    mc.format_if_mount_failed = false;
    mc.max_files = 3;
    mc.allocation_unit_size = 16 * 1024;
    esp_err_t e = esp_vfs_fat_sdspi_mount("/sd", &host, &slot, &mc, &card_);
    if (e != ESP_OK) {
      card_ = nullptr;
      ESP_LOGI(TAG_D, "Brak karty SD (%s)", esp_err_to_name(e));
      return false;
    }
    mkdir(SD_KATALOG, 0775);
    mkdir(SD_POMIARY, 0775);
    struct stat st;
    if (stat(SD_KATALOG, &st) != 0)
      ESP_LOGW(TAG_D, "Nie mozna utworzyc katalogu %s: %s", SD_KATALOG, strerror(errno));
    odswiez_miejsce();
    ESP_LOGI(TAG_D, "Karta SD: %u MB, wolne %u MB", (unsigned) rozmiar_mb_, (unsigned) wolne_mb_);
    return true;
  }

  void odmontuj() {
    if (!card_) return;
    esp_vfs_fat_sdcard_unmount("/sd", card_);
    card_ = nullptr;
  }

  // Czy zamontowana karta nadal fizycznie jest w gnieździe (zapytanie CMD13).
  bool obecna() {
    if (!card_) return false;
    return sdmmc_get_status(card_) == ESP_OK;
  }

  bool zamontuj_ponownie() {
    odmontuj();
    return zamontuj();
  }

  // Wywoływane co minutę: wykrywa wyjęcie i włożenie karty.
  // Zwraca: 0 = bez zmian, 1 = karta włożona, -1 = karta wyjęta.
  int sprawdz_okresowo() {
    if (card_) {
      if (obecna()) return 0;
      ESP_LOGW(TAG_D, "Karta SD nie odpowiada - wyjeta");
      odmontuj();
      return -1;
    }
    uint32_t teraz = esphome::millis();
    if (teraz - ostatnia_proba_ < przerwa_ms_) return 0;
    ostatnia_proba_ = teraz;
    bool ok = zamontuj();
    uint32_t trwalo = esphome::millis() - teraz;
    przerwa_ms_ = trwalo > 400 ? 600000 : 55000;
    return ok ? 1 : 0;
  }

  bool ok() const { return card_ != nullptr; }
  uint32_t rozmiar_mb() const { return rozmiar_mb_; }
  uint32_t wolne_mb() const { return wolne_mb_; }

  void odswiez_miejsce() {
    if (!card_) return;
    rozmiar_mb_ = (uint32_t) (((uint64_t) card_->csd.capacity * card_->csd.sector_size) >> 20);
    FATFS *fs;
    DWORD wolne_kl = 0;
    if (f_getfree("0:", &wolne_kl, &fs) == FR_OK)
      wolne_mb_ = (uint32_t) (((uint64_t) wolne_kl * fs->csize * 512) >> 20);
  }

  // Dopisuje tekst do pliku. Po 3 kolejnych błędach uznaje, że kartę wyjęto.
  bool dopisz(const std::string &sciezka, const std::string &tekst, const char *naglowek = nullptr) {
    if (!card_) return false;
    mkdir(SD_KATALOG, 0775);
    mkdir(SD_POMIARY, 0775);
    // v0.31: pierwszy zapis po starcie potrafi się nie udać (errno 5), następny już przechodzi - druga próba od razu
    bool dobrze = false;
    int blad = 0;
    for (int proba = 0; proba < 2 && !dobrze; proba++) {
      if (proba) vTaskDelay(pdMS_TO_TICKS(50));
      const uint32_t od = esphome::millis();
      struct stat st;
      const bool jest = stat(sciezka.c_str(), &st) == 0 && st.st_size > 0;  // pusty plik też dostaje nagłówek
      const char *etap = "otwarcie";
      errno = 0;
      FILE *f = fopen(sciezka.c_str(), "a");
      dobrze = f != nullptr;
      if (f) {
        etap = "zapis";
        if (naglowek && !jest) dobrze = fputs(naglowek, f) >= 0;
        if (dobrze) dobrze = fputs(tekst.c_str(), f) >= 0;
        if (!dobrze) blad = errno;
        if (fclose(f) != 0) {
          if (dobrze) etap = "zamkniecie", blad = errno;
          dobrze = false;
        }
      } else {
        blad = errno;
      }
      if (!dobrze) {
        ESP_LOGW(TAG_D, "SD proba %d: %s, errno %d, %u B, %u ms", proba + 1, etap, blad, (unsigned) tekst.size(),
                 (unsigned) (esphome::millis() - od));
        // bez połówek wierszy, gdy część tekstu zdążyła się zapisać
        struct stat po;
        if (jest && stat(sciezka.c_str(), &po) == 0 && po.st_size > st.st_size) truncate(sciezka.c_str(), st.st_size);
      } else if (proba) {
        ESP_LOGI(TAG_D, "SD: druga proba udana");
      }
    }
    if (dobrze) {
      bledy_ = 0;
      return true;
    }
    // v0.58: na pełnej karcie system plików zgłasza "No such file or directory", co nic nie mówi
    odswiez_miejsce();
    const bool pelna = rozmiar_mb_ && !wolne_mb_;
    ostatni_blad_ = pelna ? std::string(TL("karta pelna, usun z niej pliki")) : esphome::str_sprintf("%s: %s (errno %d)", sciezka.c_str() + 4, strerror(blad), blad);
    nowy_blad_ = true;
    ESP_LOGW(TAG_D, "Blad zapisu SD: %s", ostatni_blad_.c_str());
    if (++bledy_ >= 3) {
      ESP_LOGW(TAG_D, "3 bledy zapisu z rzedu - odmontowuje karte");
      odmontuj();
      bledy_ = 0;
      if (pelna) ostatnia_proba_ = esphome::millis(), przerwa_ms_ = 600000;  // nie co minutę, bo zasypuje dziennik
    }
    return false;
  }

  // "SD32G SDHC/SDXC, 20 MHz"
  std::string opis_karty() const {
    if (!card_) return "--";
    char nazwa[9] = {0};
    strncpy(nazwa, card_->cid.name, 8);
    const char *typ = (card_->ocr & (1UL << 30)) ? "SDHC/SDXC" : "SDSC";
    return esphome::str_sprintf("%s %s, %d MHz", nazwa, typ, card_->real_freq_khz / 1000);
  }

  bool wez_blad(std::string &tekst) {
    if (!nowy_blad_) return false;
    nowy_blad_ = false;
    tekst = ostatni_blad_;
    return true;
  }

  sdmmc_card_t *card_ = nullptr;

 private:
  uint32_t ostatnia_proba_ = 0, przerwa_ms_ = 55000;
  int bledy_ = 0;
  bool nowy_blad_ = false;
  std::string ostatni_blad_;
  bool spi_init_ = false;
  uint32_t rozmiar_mb_ = 0, wolne_mb_ = 0;
};
inline KartaSD sd;

// ---------------------------------------------------------------------
//  Dziennik zdarzeń
// ---------------------------------------------------------------------
enum Kat : uint8_t { K_INFO, K_OK, K_UWAGA, K_ALARM, K_CYKL };
static const char *const KAT_TXT[5] = {"INFO", "OK", "UWAGA", "ALARM", "CYKL"};
static const uint32_t KAT_KOLOR[5] = {0xFFFFFF, 0x9BE38F, 0xFFD166, 0xFF6B6B, 0x8FD3FF};

class Dziennik {
 public:
#ifdef CONFIG_SPIRAM
  static const int NA_EKRANIE = 64;
#else
  static const int NA_EKRANIE = 24;  // bez PSRAM: cały tekst jest naraz w RAM, starsze są na dalszych stronach
#endif
  int strona = 0;  // na ekranie: 0 = najnowsze
  int stron() { return std::max(1, (ile() + NA_EKRANIE - 1) / NA_EKRANIE); }

  void dodaj(Kat k, const std::string &t, time_t teraz) {
    if (!wpisz_(k, t.c_str(), teraz, esphome::millis(), false)) return;
    ESP_LOGI(TAG_D, "[%s] %s", KAT_TXT[k], t.c_str());
    zapisz_na_sd(teraz);
    if (strony_.pelna()) strony_.zapisz();
    else if (k == K_ALARM) strony_.zapisz_po(60000);
  }

  // Po synchronizacji zegara: uzupełnia czas wpisów sprzed synchronizacji.
  void ustal_czas(time_t teraz) {
    if (teraz < 1600000000) return;
    strony_.ustal_czas(teraz - (time_t) (esphome::millis() / 1000));
    zmiana_++;
    zapisz_na_sd(teraz);
  }

  // po jednej stronie (8 wpisów) naraz: wszystkie zaległe w jednym napisie zabierały na chwilę ok. 10 kB RAM
  void zapisz_na_sd(time_t) {
    if (!sd.ok()) return;
    strony_.na_karte([](Strony::Strona &s) {
      std::string linie;
      for (uint32_t i = 0; i < s.ile; i++) {
        const Wpis &w = s.w[i];
        if (!Strony::na_sd_gotowy(w)) continue;
        if (linie.empty()) linie.reserve(Strony::WPISOW * 112);  // data 20 + kategoria 7 + tekst 80
        char t[24];
        struct tm a;
        localtime_r(&w.czas, &a);
        strftime(t, sizeof(t), "%Y-%m-%d %H:%M:%S", &a);
        linie += t;
        linie += ';';
        linie += KAT_TXT[w.kat % 5];
        linie += ';';
        linie += w.tekst;
        linie += '\n';
      }
      // za zapisane uznajemy dopiero po udanym zapisie; nieudany powtarza się sam
      if (linie.empty() || !sd.dopisz(std::string(SD_KATALOG) + "/dziennik.txt", linie)) return false;
      for (uint32_t i = 0; i < s.ile; i++)
        if (Strony::na_sd_gotowy(s.w[i])) s.w[i].na_sd = true;
      return !Strony::bez_czasu(s);
    });
  }

  template<typename F> void kazdy(F f) {  // od najnowszych; v0.51: pakiet.h
    strony_.od_najnowszych([&](const Wpis &w, bool) { return f(w), true; });
  }
  void zapisz() { strony_.zapisz(); }              // przed restartem
  void co_minute() { strony_.zapisz_po(3600000); }

  // Pierwszy start z v0.43: ostatnie wpisy z karty, bo we flashu nie ma jeszcze żadnych.
  void wczytaj_z_sd() {
    if (!sd.ok() || !strony_.biezaca() || strony_.zastane()) return;
    std::string sciezka = std::string(SD_KATALOG) + "/dziennik.txt";
    FILE *f = fopen(sciezka.c_str(), "r");
    if (!f) return;
    static const long KONIEC = 2000;  // ok. 30 wpisów
    fseek(f, 0, SEEK_END);
    long dl = ftell(f);
    fseek(f, dl > KONIEC ? dl - KONIEC : 0, SEEK_SET);
    char linia[140];
    if (dl > KONIEC) fgets(linia, sizeof(linia), f);  // pomiń uciętą linię
    while (fgets(linia, sizeof(linia), f)) {
      struct tm a = {};
      int k = 0;
      char kat[8] = {0};
      if (sscanf(linia, "%d-%d-%d %d:%d:%d;%7[^;];%n", &a.tm_year, &a.tm_mon, &a.tm_mday, &a.tm_hour, &a.tm_min,
                 &a.tm_sec, kat, &k) < 7 || k == 0)
        continue;
      a.tm_year -= 1900;
      a.tm_mon -= 1;
      a.tm_isdst = -1;
      Kat ka = K_INFO;
      for (int i = 0; i < 5; i++)
        if (strcmp(kat, KAT_TXT[i]) == 0) ka = (Kat) i;
      if (char *nl = strchr(linia + k, '\n')) *nl = 0;
      wpisz_(ka, linia + k, z_lokalnego(a), 0, true);
    }
    fclose(f);
  }

  // Tekst na ekran: najnowsze na górze, kolorowane (#RRGGBB tekst#).
  // Długi wpis dzielony jest tutaj, a kolor zaczyna się w każdym wierszu od nowa: gdy wiersz
  // łamie sam LVGL, gubi znacznik koloru i psuje wszystkie następne wpisy.
  std::string na_ekran(time_t teraz, bool czas_ok, int max_wpisow, const lv_font_t *czcionka, int szer) {
    std::string s;
    strona = std::max(0, std::min(strona, stron() - 1));
    int pomin = strona * NA_EKRANIE;
    max_wpisow = std::min({max_wpisow, (int) NA_EKRANIE, ile() - pomin});
    if (max_wpisow <= 0) return TL("Brak wpisow");
    s.reserve(max_wpisow * 64);
    time_t start = czas_ok ? teraz - (time_t) (esphome::millis() / 1000) : 0;
    int n = 0;
    strony_.od_najnowszych([&](const Wpis &w, bool z_teraz) {
      if (pomin-- > 0) return true;
      time_t c = w.czas ? w.czas : (czas_ok && z_teraz ? start + w.ms / 1000 : 0);
      char t[20];
      if (c == Strony::NIEZNANY || (!c && !z_teraz)) {
        strcpy(t, "--.-- --:--");
      } else if (c) {
        struct tm a;
        localtime_r(&c, &a);
        strftime(t, sizeof(t), "%d.%m %H:%M", &a);
      } else {
        snprintf(t, sizeof(t), "+%us", (unsigned) (w.ms / 1000));
      }
      if (!s.empty()) s += "\n";
      const std::string kolor = esphome::str_sprintf("#%06X ", (unsigned) kol(KAT_KOLOR[w.kat % 5]));
      s += esphome::str_sprintf("#%06X %s#  ", (unsigned) kol(0x8A949E), t) + kolor;
      polam_(s, bez_ogonkow(w.tekst), kolor, czcionka, szer, szer - szer_(czcionka, std::string(t) + "  "));
      return ++n < max_wpisow;
    });
    return s;
  }

  uint32_t zmiana() const { return zmiana_; }
  int ile() { return strony_.ile(); }

 private:
  static int szer_(const lv_font_t *f, const std::string &t) {
    int x = 0;
    for (size_t i = 0; i < t.size(); i++) x += znak_(f, t, i);
    return x;
  }
  // szerokość znaku; dalsze bajty znaku UTF-8 (np. stopnia) liczone jako 0
  static int znak_(const lv_font_t *f, const std::string &t, size_t i) {
    const uint8_t c = t[i];
    if (c >= 0x80 && c < 0xC0) return 0;
    uint32_t litera = c;
    if (c >= 0xC0 && i + 1 < t.size()) litera = (c & 0x1F) << 6 | (t[i + 1] & 0x3F);
    return lv_font_get_glyph_width(f, litera, 0);
  }
  // Dopisuje tekst podzielony na wiersze (najchętniej na spacji) i zamyka kolor w każdym z nich.
  static void polam_(std::string &s, const std::string &t, const std::string &kolor, const lv_font_t *f, int szer, int zostalo) {
    size_t od = 0;
    for (;;) {
      size_t i = od, spacja = 0;
      int x = 0;
      for (; i < t.size(); i++) {
        x += znak_(f, t, i);
        if (x > zostalo && i > od) break;
        if (t[i] == ' ' && i > od) spacja = i;
      }
      if (i >= t.size()) {
        s.append(t, od, std::string::npos);
        s += "#";
        return;
      }
      size_t kon = spacja ? spacja : i;
      while (!spacja && kon > od + 1 && ((uint8_t) t[kon] & 0xC0) == 0x80) kon--;  // nie w środku znaku UTF-8
      s.append(t, od, kon - od);
      s += "#\n" + kolor;
      od = spacja ? kon + 1 : kon;
      zostalo = szer;
    }
  }
  bool wpisz_(Kat k, const char *t, time_t czas, uint32_t ms, bool na_sd) {
    Wpis *w = strony_.nowy();
    if (!w) return false;
    w->czas = czas;
    w->ms = ms;
    w->kat = k;
    w->na_sd = na_sd;
    strncpy(w->tekst, t, sizeof(w->tekst) - 1);
    for (char *c = w->tekst; *c; c++)
      if (*c == '#' || *c == '\n' || *c == ';') *c = ' ';  // znaki specjalne ekranu / CSV
    zmiana_++;
    return true;
  }
  Strony strony_;
  uint32_t zmiana_ = 0;
};
inline Dziennik dziennik;

inline void loguj(Kat k, const std::string &t, time_t teraz) { dziennik.dodaj(k, t, teraz); }

// Liczniki pominiętych błędnych odczytów DHT (zerowane co godzinę)
inline int bledy_dht[2] = {0, 0};
// to samo dla DS18B20
inline int bledy_ds[4] = {0, 0, 0, 0};
// Odczyt DS18B20 do przyjęcia? Po włączeniu zasilania albo zakłóceniu czujnik podaje
// 85,0 stopni - to nie jest pomiar, chyba że wcześniej było już blisko tej wartości.
inline bool ds_dobry(int i, float x) {
  static float ost[4] = {NAN, NAN, NAN, NAN};
  if (std::isnan(x) || (x == 85.0f && !(ost[i] > 75.0f))) {
    bledy_ds[i]++;
    return false;
  }
  ost[i] = x;
  return true;
}

// "Home Assistant polaczony" albo "Podglad z komputera 192.168.1.13: start"
inline std::string opis_klienta(const std::string &info, const std::string &adres, bool polaczony) {
  if (info.find("Home Assistant") != std::string::npos)
    return polaczony ? TL("Home Assistant polaczony") : TL("Home Assistant rozlaczony");
  return TL("Podglad z komputera ") + adres + (polaczony ? ": start" : TL(": koniec"));
}

// Wiersz pomiarów do CSV (przecinek dziesiętny dla polskiego Excela)
//   czas; [temperatura; wilgotność; punkt rosy] dla każdego DHT; temperatury DS1..DS4; światło
//   uzyte - które z 6 czujników zapisywać; gdy zestaw się zmieni, dopisywany jest nowy nagłówek
inline void zapisz_pomiar(time_t teraz, const float *t, const float *h, const bool *uzyte, bool ds, float swiatlo) {
  if (!sd.ok() || teraz < 1600000000) return;
  struct tm a;
  localtime_r(&teraz, &a);
  char plik[64], czas[24];
  strftime(plik, sizeof(plik), SD_SCIEZKA "/pomiary/%Y-%m-%d.csv", &a);
  strftime(czas, sizeof(czas), "%Y-%m-%d %H:%M", &a);
  auto f = [](float v, const char *fmt) { return std::isnan(v) ? std::string("") : esphome::str_sprintf(fmt, v); };
  std::string l = czas, naglowek = "czas";
  for (int i = 0; i < DS_PIERWSZY; i++) {
    if (!uzyte[i]) continue;
    std::string n = NAZWY[i];
    naglowek += ";" + n + "_t;" + n + "_h;" + n + "_rosa";
    l += ";" + f(t[i], "%.1f") + ";" + f(h[i], "%.0f") + ";" + f(punkt_rosy(t[i], h[i]), "%.1f");
  }
  for (int i = DS_PIERWSZY; ds && i < CZUJNIKI; i++) {
    naglowek += std::string(";") + NAZWY[i] + "_t";
    l += ";" + f(t[i], "%.2f");
  }
  naglowek += ";swiatlo_V\n";
  l += ";" + f(swiatlo, "%.2f") + "\n";
  for (size_t i = 16; i < l.size(); i++)
    if (l[i] == '.') l[i] = ',';
  static std::string poprzedni;
  struct stat st;
  if (!poprzedni.empty() && poprzedni != naglowek && stat(plik, &st) == 0) l = naglowek + l;
  poprzedni = naglowek;
  sd.dopisz(plik, l, naglowek.c_str());
}

}  // namespace pogoda
