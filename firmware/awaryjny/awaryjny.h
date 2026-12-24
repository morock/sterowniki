// =====================================================================
//  EspTool - program awaryjny: logika i ekran (320x240, bez LVGL)
//
//  Uruchamia się, gdy program główny nie działa albo gdy ktoś o to poprosi. Mówi dlaczego, co zrobi sam
//  i jak wgrać program; ma diagnostykę i testy płytki. Rysuje sam (plotno.h),
//  bez LVGL, żeby zmieścić się w 1 MB. Tę część, bez sprzętu, sprawdza narzedzia/test_awaryjny.cpp.
// =====================================================================
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include "awaryjny_wspolny.h"

namespace kolaj {

enum AwStrona : uint8_t { AS_POWOD, AS_NAPRAWA, AS_DIAG, AS_TESTY, AS_KOLORY, AS_DOTYK, AS_WGRYWANIE };
enum AwAkcja : uint8_t { AA_NIC, AA_POWOD, AA_NAPRAWA, AA_DIAG, AA_TESTY, AA_START, AA_STOP, AA_SPRAWDZ, AA_KOLORY, AA_DOTYK, AA_DZWIEK, AA_DIODA, AA_RAM, AA_FLASH, AA_JASNOSC, AA_WYJDZ };

struct AwPrzycisk {
  int16_t x, y, w, h;
  AwAkcja a;
};

static const uint32_t AK_TLO = 0x0F1419, AK_KARTA = 0x1B2530, AK_PASEK = 0xB23A1E, AK_BIALY = 0xFFFFFF, AK_SZARY = 0xB8C4CE, AK_ZOLTY = 0xFFD166,
                      AK_NIEB = 0x1E88E5, AK_ZIEL = 0x2E9E4F, AK_CZERW = 0xE05A47;

inline const char *aw_reset_txt(uint8_t r) {  // esp_reset_reason_t
  switch (r & 0x7F) {
    case 1: return "zasilanie";
    case 3: return "restart";
    case 4: return "błąd programu";
    case 5: case 6: case 7: return "zawieszenie";
    case 8: return "po śnie";
    case 9: return "mało prądu";
    default: return "inny";
  }
}

class Awaryjny {
 public:
  AwNota nota{};
  AwFakty fakty{};
  AwPowod powod = AW_USZKODZONY;
  AwStrona strona = AS_POWOD;
  std::string modul, ip, siec, siec_awaryjna;
  int rssi = 0;
  uint32_t prog_kb = 0, miejsce_kb = 0, nvs_uzyte = 0, nvs_razem = 0;
  std::string wynik;       // wynik ostatniego testu
  int procent = -1;        // wgrywanie
  bool blad_wgrywania = false;
  bool brudny = true;      // trzeba przerysować
  int dx = -1, dy = -1;    // ostatnie dotknięcie (test dotyku)
  uint8_t kolor = 0;

  void ustal() {
    powod = aw_ustal(nota, fakty);
    za_ = aw_powrot_za(powod, nota, fakty);
    brudny = true;
  }
  uint32_t za() const { return za_; }
  void nie_spiesz(uint32_t s = 15 * 60) {  // ktoś jest przy module
    if (za_ && za_ < s) za_ = s, brudny = true;
  }
  void wstrzymaj() { za_ = 0, brudny = true; }
  // co sekundę; true = czas uruchomić program główny
  bool sekunda() {
    if (procent >= 0 || !za_) return false;
    if (strona == AS_POWOD) brudny = true;
    return --za_ == 0 && fakty.program_ok;
  }

  std::string wersja() const { return nota.wersja[0] ? nota.wersja : "?"; }
  const char *tytul() const {
    switch (powod) {
      case AW_NA_PROSBE: return "Włączony na prośbę";
      case AW_AKTUALIZACJA: return "Czeka na nowy program";
      case AW_PODZIAL: return "Zmiana podziału pamięci";
      case AW_USZKODZONY: return "Program główny jest uszkodzony";
      case AW_PIERWSZY: return "Nowa wersja nie wystartowała";
      default: return "Program nie może się uruchomić";
    }
  }
  std::string opis() const {
    switch (powod) {
      case AW_NA_PROSBE: return "Ktoś wybrał tryb awaryjny na ekranie\nalbo w Home Assistancie.\nZ programem głównym wszystko dobrze.";
      case AW_AKTUALIZACJA: return "Moduł jest gotowy na wgranie programu\nz komputera albo z telefonu.";
      case AW_PODZIAL: return fakty.na_miejscu ? "Program awaryjny jest na swoim miejscu.\nTeraz komputer zmieni podział pamięci\ni wgra program główny. Nie odłączaj prądu."
                                                 : "Pierwsza instalacja: komputer wgra teraz\nprogram awaryjny drugi raz, na jego\nstałe miejsce. Nie odłączaj prądu.";
      case AW_USZKODZONY: return "Najczęściej to przerwane wgrywanie, np. brak\nprądu. Ustawienia i historia zostały.\nTrzeba wgrać program jeszcze raz.";
      case AW_PIERWSZY:
        if (fakty.brak_pradu) return "Zabrakło prądu w pierwszej minucie po\nwgraniu wersji " + wersja() + ".\nProgram jest cały.";
        return "Wersja " + wersja() + " zawiesiła się w pierwszej\nminucie po wgraniu.";
      default: return "Kilka nieudanych startów z rzędu.\nWersja " + wersja() + ". Ostatni powód: " + (nota.ile ? aw_reset_txt(nota.starty[0]) : "nieznany") + ".";
    }
  }
  std::string plan() const {
    char t[96];
    if (powod == AW_PODZIAL && !fakty.program_ok) return "Plan: czekam na komputer.";
    if (!fakty.program_ok) return "Plan: czekam na wgranie, zobacz Naprawa.";
    if (!za_) return "Plan: czekam na Twoją decyzję.";
    if (za_ < 120) snprintf(t, sizeof(t), "Plan: za %u s uruchomię program główny.", (unsigned) za_);
    else snprintf(t, sizeof(t), "Plan: za %u min uruchomię program główny.", (unsigned) ((za_ + 59) / 60));
    return t;
  }
  std::string starty() const {
    std::string t;
    for (int i = 0; i < nota.ile && i < 2; i++) t += std::string(i ? ", " : "") + aw_reset_txt(nota.starty[i]) + (nota.starty[i] & 0x80 ? "!" : "");
    return t.empty() ? "brak zapisu" : t;
  }

  // ---- ekran: D ma prostokat(x, y, w, h, kolor) i napis(x, y, duzy, kolor, tekst, srodek), czyli Plotno ----
  template<typename D> void rysuj(D &d) {
    ile_ = 0;
    if (strona == AS_KOLORY) {
      static const uint32_t K[6] = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF, 0x000000, 0x808080};
      static const char *const N[6] = {"czerwony", "zielony", "niebieski", "biały", "czarny", "szary"};
      d.prostokat(0, 0, 320, 240, K[kolor % 6]);
      d.napis(160, 110, true, kolor % 6 == 1 || kolor % 6 == 3 ? 0x000000 : 0xFFFFFF, N[kolor % 6], true);
      d.napis(160, 210, false, kolor % 6 == 1 || kolor % 6 == 3 ? 0x000000 : 0xFFFFFF, "Dotknij: następny kolor", true);
      dodaj_(0, 0, 320, 240, AA_KOLORY);
      return;
    }
    d.prostokat(0, 0, 320, 240, AK_TLO);
    d.prostokat(0, 0, 320, 28, AK_PASEK);
    d.napis(8, 3, true, AK_BIALY, "TRYB AWARYJNY", false);
    d.napis(312 - d.szerokosc(modul.substr(0, 16), false), 6, false, AK_BIALY, modul.substr(0, 16), false);
    if (strona == AS_WGRYWANIE) return wgrywanie_(d);
    if (strona == AS_DOTYK) return dotyk_(d);
    switch (strona) {
      case AS_NAPRAWA: naprawa_(d); break;
      case AS_DIAG: diag_(d); break;
      case AS_TESTY: testy_(d); break;
      default: powod_(d); break;
    }
    static const char *const Z[4] = {"Powód", "Naprawa", "Stan", "Testy"};
    for (int i = 0; i < 4; i++) przycisk_(d, 4 + i * 79, 204, 75, 32, Z[i], strona == i ? AK_NIEB : AK_KARTA, (AwAkcja) (AA_POWOD + i));
  }
  AwAkcja trafiony(int x, int y) const {
    for (int i = 0; i < ile_; i++) {
      const AwPrzycisk &p = przyciski_[i];
      if (x >= p.x - 2 && x < p.x + p.w + 2 && y >= p.y - 2 && y < p.y + p.h + 2) return p.a;
    }
    return AA_NIC;
  }

 private:
  uint32_t za_ = 0;
  AwPrzycisk przyciski_[12];
  int ile_ = 0;
  void dodaj_(int x, int y, int w, int h, AwAkcja a) {
    if (a != AA_NIC && ile_ < 12) przyciski_[ile_++] = {(int16_t) x, (int16_t) y, (int16_t) w, (int16_t) h, a};
  }
  template<typename D> void przycisk_(D &d, int x, int y, int w, int h, const char *t, uint32_t kolor, AwAkcja a) {
    d.prostokat(x, y, w, h, kolor);
    d.napis(x + w / 2, y + h / 2 - 7, false, a == AA_NIC ? 0x70808C : AK_BIALY, t, true);
    dodaj_(x, y, w, h, a);
  }
  template<typename D> int linie_(D &d, int y, uint32_t kolor, const std::string &t, int co = 18) {
    size_t a = 0;
    while (a <= t.size()) {
      size_t b = t.find('\n', a);
      if (b == std::string::npos) b = t.size();
      d.napis(8, y, false, kolor, t.substr(a, b - a), false);
      y += co;
      a = b + 1;
    }
    return y;
  }
  template<typename D> void powod_(D &d) {
    d.napis(8, 34, true, powod == AW_NA_PROSBE || powod == AW_AKTUALIZACJA ? AK_BIALY : AK_ZOLTY, tytul(), false);
    linie_(d, 62, AK_SZARY, opis());
    d.napis(8, 122, false, 0x8FD3FF, plan(), false);
    przycisk_(d, 4, 148, za_ ? 200 : 312, 44, "Uruchom program główny", fakty.program_ok ? AK_ZIEL : AK_KARTA, fakty.program_ok ? AA_START : AA_NIC);
    if (za_) przycisk_(d, 210, 148, 106, 44, "Wstrzymaj", AK_KARTA, AA_STOP);
  }
  template<typename D> void naprawa_(D &d) {
    d.napis(8, 34, true, AK_BIALY, "Jak wgrać program", false);
    int y = 60;
    if (!ip.empty()) {
      d.napis(8, y, false, AK_ZOLTY, "1. Przeglądarka: http://" + ip, false);
      y = linie_(d, y + 17, AK_SZARY, "Login admin, hasło strony modułu, plik .bin.", 20);
      d.napis(8, y, false, AK_ZOLTY, "2. Albo z komputera przez ESPHome,", false);
      y = linie_(d, y + 17, AK_SZARY, "na ten sam adres i z tym samym hasłem.", 20);
    } else {
      d.napis(8, y, false, AK_ZOLTY, "1. Połącz telefon z siecią " + siec_awaryjna + ".", false);
      y = linie_(d, y + 17, AK_SZARY, "Potem login admin i hasło strony modułu.", 20);
      d.napis(8, y, false, AK_ZOLTY, "2. Otwórz http://192.168.4.1", false);
      y = linie_(d, y + 17, AK_SZARY, "Wybierz plik .bin i naciśnij Wyślij.", 20);
    }
    d.napis(8, y, false, AK_ZOLTY, "3. Nie odłączaj prądu przez ok. 2 minuty.", false);
    linie_(d, y + 17, AK_SZARY, "Ustawienia zostają. Gdy się nie uda, ten ekran\nwróci i można spróbować od nowa.", 17);
  }
  template<typename D> void diag_(D &d) {
    char t[80];
    int y = 34;
    auto w = [&](const char *n, const std::string &v, uint32_t k) {
      d.napis(8, y, false, AK_SZARY, n, false);
      d.napis(112, y, false, k, v, false);
      y += 18;
    };
    snprintf(t, sizeof(t), "%s, wersja %s", fakty.program_ok ? "cały" : "USZKODZONY", wersja().c_str());
    w("Program", t, fakty.program_ok ? 0x7FD69A : AK_CZERW);
    snprintf(t, sizeof(t), "%u z %u kB", (unsigned) prog_kb, (unsigned) miejsce_kb);
    w("Miejsce", t, AK_BIALY);
    w("Starty", starty(), AK_BIALY);
    if (!ip.empty()) snprintf(t, sizeof(t), "%s, %d dBm", siec.substr(0, 20).c_str(), rssi);
    else snprintf(t, sizeof(t), "brak połączenia");
    w("Wi-Fi", t, ip.empty() ? AK_ZOLTY : AK_BIALY);
    w("Adres", ip.empty() ? "192.168.4.1 (sieć " + siec_awaryjna + ")" : ip, AK_BIALY);
    snprintf(t, sizeof(t), "%u kB wolne", (unsigned) ram_kb);
    w("RAM", t, AK_BIALY);
    snprintf(t, sizeof(t), "zajęte %u %% z 448 kB", nvs_razem ? (unsigned) (nvs_uzyte * 100 / nvs_razem) : 0u);
    w("EEPROM", t, AK_BIALY);
    przycisk_(d, 4, 164, 312, 32, wynik.empty() ? "Sprawdź program jeszcze raz" : wynik.c_str(), AK_KARTA, AA_SPRAWDZ);
  }
  template<typename D> void testy_(D &d) {
    static const struct { const char *t; AwAkcja a; } T[8] = {{"Kolory", AA_KOLORY}, {"Dotyk", AA_DOTYK}, {"Dźwięk", AA_DZWIEK}, {"Dioda", AA_DIODA},
                                                             {"RAM", AA_RAM}, {"Pamięć flash", AA_FLASH}, {"Jasność", AA_JASNOSC}, {"", AA_NIC}};
    for (int i = 0; i < 7; i++) przycisk_(d, 4 + (i % 3) * 105, 36 + (i / 3) * 42, 101, 36, T[i].t, AK_KARTA, T[i].a);
    linie_(d, 164, AK_ZOLTY, wynik.empty() ? "Testy nie zmieniają ustawień." : wynik);
  }
  template<typename D> void dotyk_(D &d) {
    d.napis(8, 34, false, AK_SZARY, "Dotykaj: krzyżyk ma być pod palcem.", false);
    if (dx >= 0) {
      d.prostokat(dx - 12, dy, 25, 1, AK_ZOLTY);
      d.prostokat(dx, dy - 12, 1, 25, AK_ZOLTY);
      char t[32];
      snprintf(t, sizeof(t), "%d, %d", dx, dy);
      d.napis(8, 54, false, AK_BIALY, t, false);
    }
    przycisk_(d, 100, 204, 120, 32, "Koniec", AK_NIEB, AA_WYJDZ);
  }
  template<typename D> void wgrywanie_(D &d) {
    char t[24];
    if (blad_wgrywania) {
      d.napis(160, 70, true, AK_CZERW, "Wgrywanie nie udało się", true);
      d.napis(160, 104, false, AK_SZARY, "Nic straconego, można spróbować jeszcze raz.", true);
      przycisk_(d, 100, 150, 120, 36, "Dalej", AK_NIEB, AA_NAPRAWA);
      return;
    }
    d.napis(160, 60, true, AK_ZOLTY, "Wgrywam program", true);
    d.napis(160, 90, false, AK_BIALY, "Nie odłączaj prądu", true);
    d.prostokat(30, 124, 260, 18, AK_KARTA);
    d.prostokat(30, 124, 260 * std::max(0, std::min(100, procent)) / 100, 18, AK_ZIEL);
    snprintf(t, sizeof(t), "%d %%", std::max(0, procent));
    d.napis(160, 152, false, AK_BIALY, t, true);
  }

 public:
  uint32_t ram_kb = 0;
};
inline Awaryjny awaryjny;

}  // namespace kolaj
