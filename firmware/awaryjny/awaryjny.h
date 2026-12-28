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
#include <vector>
#include "awaryjny_wspolny.h"

namespace kolaj {

enum AwStrona : uint8_t { AS_POWOD, AS_NAPRAWA, AS_DIAG, AS_SIEC, AS_TESTY, AS_KOLORY, AS_DOTYK, AS_WGRYWANIE, AS_BATERIA, AS_LISTA, AS_SIECI, AS_HASLO };
enum AwAkcja : uint8_t { AA_NIC, AA_POWOD, AA_NAPRAWA, AA_DIAG, AA_SIEC, AA_TESTY, AA_START, AA_STOP, AA_SPRAWDZ, AA_KOLORY, AA_DOTYK, AA_DZWIEK, AA_DIODA, AA_RAM, AA_FLASH, AA_JASNOSC, AA_WYJDZ,
                         AA_OKRES, AA_OKRES1, AA_OKRES2, AA_OKRES3, AA_SKANUJ, AA_POLACZENIE, AA_BATERIA, AA_POBIERZ,
                         AA_WYBIERZ, AA_DALEJ, AA_WPS, AA_WLASNA, AA_KLAWISZ, AA_KASUJ, AA_DUZE, AA_ZNAKI, AA_WROC_SIECI, AA_POLACZ };

struct AwPrzycisk {
  int16_t x, y, w, h;
  AwAkcja a;
  uint8_t nr;  // znak na klawiaturze albo wiersz listy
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

// Wykres: jeden punkt = jedna kolumna ekranu, ostatni = najnowszy
struct AwWykres {
  static constexpr int ILE = 288;
  static constexpr int16_t BRAK = INT16_MIN;
  int16_t w[ILE];
  uint8_t zanik[ILE];  // czerwona kreska: rozłączenie
  int punktow = 0;
  AwWykres() { czysc(); }
  void czysc() {
    std::fill(w, w + ILE, BRAK);
    memset(zanik, 0, sizeof(zanik));
    punktow = 0;
  }
  void dodaj(int16_t v, bool z = false) {
    memmove(w, w + 1, sizeof(w) - sizeof(w[0]));
    memmove(zanik, zanik + 1, ILE - 1);
    w[ILE - 1] = v, zanik[ILE - 1] = z;
    if (punktow < ILE) punktow++;
  }
};
struct AwBateria {
  bool jest = false;
  const char *uklad = "";
  float v = 0, ma = 0;  // ma > 0: moduł bierze prąd z baterii
  int poj = 0;          // mAh z ustawień
  std::string kanaly;   // INA3221: napięcia trzech kanałów
  int proc() const {    // z samego napięcia, więc przy ładowaniu trochę za dużo
    static const float N[12] = {3.0f, 3.3f, 3.5f, 3.6f, 3.7f, 3.75f, 3.8f, 3.87f, 3.95f, 4.05f, 4.15f, 4.2f};
    static const uint8_t P[12] = {0, 3, 10, 20, 40, 50, 58, 68, 78, 90, 98, 100};
    if (v <= N[0]) return 0;
    for (int k = 1; k < 12; k++)
      if (v <= N[k]) return (int) (P[k - 1] + (v - N[k - 1]) / (N[k] - N[k - 1]) * (P[k] - P[k - 1]));
    return 100;
  }
  bool slaba() const { return jest && v < 3.4f && ma > -20; }
  bool pusta() const { return jest && v < 3.2f && ma > -20; }
  std::string stan() const {
    if (!jest) return "nie widać miernika INA";
    char t[48];
    snprintf(t, sizeof(t), "%.2f V, ok. %d %%, %s", v, proc(), uklad);
    return t;
  }
  std::string prad() const {
    if (!jest) return "nieznany";
    char t[64];
    if (ma > 5 && poj > 0) {
      const int m = (int) (poj * proc() / 100.0f / ma * 60);
      snprintf(t, sizeof(t), m < 120 ? "praca z baterii, %.0f mA, ok. %d min" : "praca z baterii, %.0f mA, ok. %d h", ma, m < 120 ? m : m / 60);
    } else {
      snprintf(t, sizeof(t), ma > 5 ? "praca z baterii, %.0f mA" : ma < -5 ? "ładowanie, %.0f mA" : "bateria odpoczywa", ma < 0 ? -ma : ma);
    }
    return t;
  }
};
inline const char *aw_sygnal(int dbm) { return dbm >= -60 ? "bardzo dobry" : dbm >= -67 ? "dobry" : dbm >= -75 ? "średni" : "słaby"; }

struct AwFala {
  std::string nazwa;
  int kanal, dbm;
  bool haslo = true;
};
// od najsilniejszej; ta sama nazwa z kilku nadajników raz, ukryte tylko do liczenia tłoku
inline std::vector<AwFala> aw_do_wyboru(std::vector<AwFala> s) {
  std::stable_sort(s.begin(), s.end(), [](const AwFala &a, const AwFala &b) { return a.dbm > b.dbm; });
  std::vector<AwFala> w;
  for (auto &f : s)
    if (!f.nazwa.empty() && std::none_of(w.begin(), w.end(), [&](const AwFala &x) { return x.nazwa == f.nazwa; })) w.push_back(f);
  return w;
}
// jedna linia: ile sieci i rada co do kanału
inline std::string aw_opis_sieci(const std::vector<AwFala> &s, const std::string &moja) {
  if (s.empty()) return "Nie widać sieci 2,4 GHz. Router za daleko?";
  char b[96];
  int kanal = 0, dbm = -200;
  for (auto &f : s)
    if (!moja.empty() && f.nazwa == moja && f.dbm > dbm) kanal = f.kanal, dbm = f.dbm;
  auto tlok = [&](int k) {  // cudze sieci na tym kanale i sąsiednich, silniejsze liczą się bardziej
    int x = 0;
    for (auto &f : s)
      if (f.nazwa != moja && f.kanal > k - 4 && f.kanal < k + 4) x += std::max(0, f.dbm + 95);
    return x;
  };
  int naj = 1;
  for (int k : {6, 11})
    if (tlok(k) < tlok(naj)) naj = k;
  if (!kanal) snprintf(b, sizeof(b), "Sieci: %d. Dotknij swojej.", (int) s.size());
  else if (tlok(kanal) <= tlok(naj) + 25) snprintf(b, sizeof(b), "Sieci: %d. Twój kanał %d jest w porządku.", (int) s.size(), kanal);
  else snprintf(b, sizeof(b), "Sieci: %d. Kanał %d zatłoczony, lepszy %d.", (int) s.size(), kanal, naj);
  return b;
}
inline bool aw_haslo_dobre(const std::string &h) { return h.empty() || (h.size() >= 8 && h.size() <= 63); }
struct AwLacze {
  int wyslane = 0, wrocily = 0, ms = 0;  // ms = średnio
};
inline std::string aw_opis_lacza(const std::string &router, const AwLacze &r, const AwLacze &i, int dns_ms, int dbm) {
  char b[96];
  std::string t;
  auto wiersz = [&](const char *n, const AwLacze &x) {
    if (x.wrocily) snprintf(b, sizeof(b), "%s: %d z %d odpowiedzi, średnio %d ms\n", n, x.wrocily, x.wyslane, x.ms);
    else snprintf(b, sizeof(b), "%s: brak odpowiedzi\n", n);
    t += b;
  };
  t = "Router " + router + "\n";
  wiersz("Router", r);
  wiersz("Internet", i);
  if (dns_ms >= 0) snprintf(b, sizeof(b), "Nazwy stron (DNS): działa, %d ms\n\n", dns_ms);
  else snprintf(b, sizeof(b), "Nazwy stron (DNS): nie działa\n\n");
  t += b;
  if (!r.wrocily && !i.wrocily) return t + "Router nie odpowiada. Uruchom go ponownie\nalbo przestaw moduł bliżej.";
  if (r.wrocily && r.wrocily < r.wyslane - 1) return t + (dbm < -70 ? "Połączenie gubi dane, bo zasięg jest słaby.\nPrzestaw moduł bliżej routera." : "Połączenie gubi dane mimo dobrego zasięgu.\nSprawdź Sieci w okolicy i kanał routera.");
  if (!i.wrocily) return t + "Sieć w domu działa, nie działa internet.\nDo wgrania programu to nie przeszkadza.";
  if (dns_ms < 0) return t + "Internet działa, ale router nie tłumaczy\nnazw stron. Pomoże restart routera.";
  return t + "Wszystko działa.";
}

// v1.2: program główny do pobrania, z manifest.json na stronie projektu
struct AwPlik {
  std::string wersja, adres, md5;
};
inline bool aw_manifest(const std::string &j, const std::string &adres_manifestu, AwPlik &p) {
  auto pole = [&](const char *nazwa, size_t od) -> std::string {
    size_t a = j.find(std::string("\"") + nazwa + "\"", od);
    if (a == std::string::npos || (a = j.find(':', a)) == std::string::npos) return "";
    a = j.find_first_not_of(" \t\r\n", a + 1);
    if (a == std::string::npos || j[a] != '"') return "";
    const size_t b = j.find('"', a + 1);
    return b == std::string::npos ? "" : j.substr(a + 1, b - a - 1);
  };
  const size_t ota = j.find("\"ota\"");
  if (ota == std::string::npos || pole("chipFamily", 0) != "ESP32") return false;
  p.wersja = pole("version", 0), p.adres = pole("path", ota), p.md5 = pole("md5", ota);
  if (p.wersja.empty() || p.adres.empty() || p.md5.size() != 32) return false;
  if (p.adres.find("://") == std::string::npos) p.adres = adres_manifestu.substr(0, adres_manifestu.rfind('/') + 1) + p.adres;
  return true;
}

// v1.6: to samo płótno niżej o pasek zasięgu i baterii
template<typename D> struct AwNizej {
  D &d;
  int o;
  void prostokat(int x, int y, int w, int h, uint32_t c) { d.prostokat(x, y + o, w, h, c); }
  void napis(int x, int y, bool duzy, uint32_t c, const std::string &t, bool srodek) { d.napis(x, y + o, duzy, c, t, srodek); }
  int szerokosc(const std::string &t, bool duzy) { return d.szerokosc(t, duzy); }
};
class Awaryjny {
 public:
  AwBateria bat;
  AwWykres w_siec, w_bat, w_stary;  // co sekundę z 5 minut; z pamięci modułu
  int okres = 0;                    // 0 = teraz, 1 = 24 h, 2 = 7 dni, 3 = 30 dni
  AwMinuty godz;                    // zasięg i napięcie z ostatniej godziny (pasek u góry)
  std::string stary_do;             // do kiedy jest stary wykres
  int zaniki = 0;                   // rozłączenia od startu
  bool kopia = false;               // w miejscu programu głównego jest nowsza wersja awaryjnego
  std::string lista, lista_tytul;
  // v1.3: wybór sieci Wi-Fi
  std::vector<AwFala> sieci;
  std::string sieci_opis, wybrana, wpis;
  int sieci_od = 0;
  uint8_t klawiatura = 0;    // 0 = małe, 1 = duże litery, 2 = znaki
  bool zle_haslo = false;    // router odrzucił hasło
  void szukam_sieci() { strona = AS_SIECI, sieci.clear(), sieci_od = 0, sieci_opis = "Szukam sieci, kilka sekund...", brudny = true; }
  void sa_sieci(std::vector<AwFala> s) {
    sieci_opis = aw_opis_sieci(s, ip.empty() ? "" : siec);
    sieci = aw_do_wyboru(std::move(s));
    sieci_od = 0, brudny = true;
  }
  // co tu się da zrobić bez radia; zwraca akcję dla niego (połączyć) albo AA_NIC
  AwAkcja klik_sieci(AwAkcja a, int nr) {
    switch (a) {
      case AA_WYBIERZ:
        if (sieci_od + nr >= (int) sieci.size()) return AA_NIC;
        wybrana = sieci[sieci_od + nr].nazwa, wpis.clear(), klawiatura = 0;
        if (!sieci[sieci_od + nr].haslo) return AA_POLACZ;
        strona = AS_HASLO;
        break;
      case AA_WROC_SIECI: strona = AS_SIECI; break;
      case AA_DALEJ: sieci_od = sieci_od + WIERSZY < (int) sieci.size() ? sieci_od + WIERSZY : 0; break;
      case AA_KLAWISZ: if (wpis.size() < 63) wpis += (char) nr; break;
      case AA_KASUJ: if (!wpis.empty()) wpis.pop_back(); break;
      case AA_DUZE: klawiatura = klawiatura == 1 ? 0 : 1; break;
      case AA_ZNAKI: klawiatura = klawiatura == 2 ? 0 : 2; break;
      default: return AA_NIC;
    }
    brudny = true;
    return AA_NIC;
  }
  AwNota nota{};
  AwFakty fakty{};
  AwPowod powod = AW_USZKODZONY;
  AwStrona strona = AS_POWOD;
  std::string modul, ip, siec, siec_awaryjna;
  std::string moja_wersja;  // numer programu awaryjnego
  int rssi = 0;
  uint32_t prog_kb = 0, miejsce_kb = 0, nvs_uzyte = 0, nvs_razem = 0;
  std::string wynik;       // wynik ostatniego testu
  int procent = -1;        // wgrywanie
  bool ze_strony = false;  // v1.2: umie sam pobrać program główny
  std::string haslo;       // strona z formularzem: wylosowane, puste = to samo co w programie głównym
  int pob_prob = 0;        // nieudane pobrania
  uint32_t pob_za = 5;     // za ile sekund następna próba
  bool pob_reczne = false;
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
  void wstrzymaj() { za_ = 0, pob_stop_ = true, brudny = true; }
  // sam pobiera, gdy program główny o to poprosił albo gdy go nie ma
  bool chce_pobrac() const {
    if (!ze_strony || procent >= 0) return false;
    return pob_reczne || (!pob_stop_ && (powod == AW_USZKODZONY || (powod == AW_AKTUALIZACJA && pob_prob < 3)));
  }
  // aktualizację zlecił program główny i sam ocenił baterię (albo użytkownik wymusił), więc tu tylko obrona przed zgaśnięciem
  bool bez_pradu() const { return !pob_reczne && (powod == AW_AKTUALIZACJA ? bat.pusta() : bat.slaba()); }
  void pobierz_teraz() { pob_reczne = true, pob_za = 0, brudny = true; }
  // co sekundę; true = zacząć pobieranie
  bool pora_pobrac() {
    if (!chce_pobrac() || ip.empty() || bez_pradu()) return false;
    if (strona == AS_POWOD) brudny = true;
    if (pob_za) return --pob_za == 0;
    return true;
  }
  void pobrano_zle(const char *dlaczego) {
    pob_blad = dlaczego;
    pob_reczne = false;
    procent = -1;
    pob_prob++;
    pob_za = pob_prob == 1 ? 60 : pob_prob == 2 ? 300 : pob_prob < 6 ? 900 : 3600;
    if (powod == AW_AKTUALIZACJA && pob_prob >= 3 && fakty.program_ok) za_ = 15;  // stary program działa dalej i sam spróbuje później
    if (strona == AS_WGRYWANIE) strona = AS_POWOD;
    brudny = true;
  }
  void juz_najnowsza() {
    pob_blad = "Moduł ma już najnowszą wersję.";
    pob_stop_ = true, pob_reczne = false;
    za_ = 10, brudny = true;
  }
  std::string pob_blad;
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
      case AW_AKTUALIZACJA: return ze_strony ? "Aktualizacja programu" : "Czeka na nowy program";
      case AW_PODZIAL: return "Zmiana podziału pamięci";
      case AW_USZKODZONY: return kopia ? "Czeka na program główny" : "Program główny jest uszkodzony";
      case AW_PIERWSZY: return "Nowa wersja nie wystartowała";
      default: return "Program nie może się uruchomić";
    }
  }
  std::string opis() const {
    switch (powod) {
      case AW_NA_PROSBE: return "Ktoś wybrał tryb awaryjny na ekranie\nalbo w Home Assistancie.\nZ programem głównym wszystko dobrze.";
      case AW_AKTUALIZACJA: if (ze_strony) return "Moduł sam pobierze nową wersję ze strony\nprojektu. Ustawienia zostają." + blad_();
        return "Moduł jest gotowy na wgranie programu\nz komputera albo z telefonu.";
      case AW_PODZIAL: return fakty.na_miejscu ? "Program awaryjny jest na swoim miejscu.\nTeraz komputer zmieni podział pamięci\ni wgra program główny. Nie odłączaj prądu."
                                                 : "Pierwsza instalacja: komputer wgra teraz\nprogram awaryjny drugi raz, na jego\nstałe miejsce. Nie odłączaj prądu.";
      case AW_USZKODZONY: if (kopia) return "Program awaryjny jest już zaktualizowany.\nTeraz trzeba wgrać program główny.\nUstawienia i historia zostały.";
        if (ze_strony) return "Zwykle to przerwane wgrywanie. Ustawienia\nzostały, moduł sam pobierze program." + blad_();
        return "Najczęściej to przerwane wgrywanie, np. brak\nprądu. Ustawienia i historia zostały.\nTrzeba wgrać program jeszcze raz.";
      case AW_PIERWSZY:
        if (fakty.brak_pradu) return "Zabrakło prądu w pierwszej minucie po\nwgraniu wersji " + wersja() + ".\nProgram jest cały.";
        return "Wersja " + wersja() + " zawiesiła się w pierwszej\nminucie po wgraniu.";
      default: return "Kilka nieudanych startów z rzędu.\nWersja " + wersja() + ". Ostatni powód: " + (nota.ile ? aw_reset_txt(nota.starty[0]) : "nieznany") + ".";
    }
  }
  std::string plan() const {
    char t[96];
    if (chce_pobrac()) {
      if (ip.empty()) return "Plan: czekam na Wi-Fi, potem pobiorę.";
      if (bez_pradu()) return "Plan: pobiorę po podłączeniu ładowarki.";
      if (pob_za > 90) snprintf(t, sizeof(t), "Plan: pobiorę program za %u min.", (unsigned) ((pob_za + 59) / 60));
      else snprintf(t, sizeof(t), "Plan: pobiorę program za %u s.", (unsigned) pob_za);
      return t;
    }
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
    if (strona == AS_HASLO) return pasek_(d, 0, 28), haslo_(d);  // klawiatura zajmuje cały ekran, więc bez nagłówka
    d.prostokat(0, 0, 320, 18, AK_PASEK);
    d.napis(6, 1, false, AK_BIALY, "TRYB AWARYJNY", false);
    d.napis(314 - d.szerokosc(modul.substr(0, 24), false), 1, false, AK_BIALY, modul.substr(0, 24), false);
    pasek_(d, 18, 23);
    if (strona == AS_WGRYWANIE) return wgrywanie_(d);
    if (strona == AS_DOTYK) return dotyk_(d);
    AwNizej<D> n{d, NIZEJ};
    dol_ = NIZEJ;
    switch (strona) {
      case AS_NAPRAWA: naprawa_(n); break;
      case AS_DIAG: diag_(n); break;
      case AS_SIEC: siec_(n); break;
      case AS_SIECI: sieci_(n); break;
      case AS_BATERIA: bateria_(n); break;
      case AS_LISTA: n.napis(8, 34, true, AK_BIALY, lista_tytul, false), linie_(n, 60, AK_SZARY, lista, 17); break;
      case AS_TESTY: testy_(n); break;
      default: powod_(n); break;
    }
    dol_ = 0;
    static const char *const Z[5] = {"Powód", "Naprawa", "Stan", "Sieć", "Testy"};
    for (int i = 0; i < 5; i++) przycisk_(d, 4 + i * 63, 213, 60, 26, Z[i], strona == i || (i == 3 && strona == AS_SIECI) ? AK_NIEB : AK_KARTA, (AwAkcja) (AA_POWOD + i));
  }
  int trafiony_nr = 0;
  AwAkcja trafiony(int x, int y) {
    for (int i = 0; i < ile_; i++) {
      const AwPrzycisk &p = przyciski_[i];
      if (x >= p.x - 2 && x < p.x + p.w + 2 && y >= p.y - 2 && y < p.y + p.h + 2) return trafiony_nr = p.nr, p.a;
    }
    return AA_NIC;
  }

 private:
  uint32_t za_ = 0;
  bool pob_stop_ = false;
  std::string blad_() const { return pob_blad.empty() ? "" : "\n" + pob_blad; }
  static constexpr int WIERSZY = 5, PRZYCISKOW = 48;
  AwPrzycisk przyciski_[PRZYCISKOW];
  int ile_ = 0;
  static constexpr int NIZEJ = 12;
  int dol_ = 0;  // przesunięcie przycisków razem z treścią (AwNizej)
  // v1.6: zasięg i bateria na każdym ekranie; wykresy 60 kolumn = ostatnia godzina
  template<typename D, typename T> void maly_(D &d, int x, int y, int h, const T *w, int lo, int hi, uint32_t (*kolor)(int)) {
    d.prostokat(x, y, AwGodzina::ILE, h, 0x0B0F13);
    for (int i = 0; i < AwGodzina::ILE; i++) {
      if (!w[i]) continue;
      const int s = 2 + (std::max(lo, std::min(hi, (int) w[i])) - lo) * (h - 2) / (hi - lo);
      d.prostokat(x + i, y + h - s, 1, s, kolor(w[i]));
    }
  }
  template<typename D> void pasek_(D &d, int y, int h) {
    static const auto FALA = [](int v) -> uint32_t { return v >= -67 ? 0x60C060 : v >= -75 ? 0xFFD166 : 0xFF7A59; };
    char t[40];
    const int n = y + h / 2 - 8;
    d.prostokat(0, y, 320, h, 0x24303C);
    if (ip.empty()) snprintf(t, sizeof(t), "brak Wi-Fi");
    else snprintf(t, sizeof(t), "%d dBm", rssi);
    d.napis(4, n, false, ip.empty() ? AK_ZOLTY : AK_BIALY, t, false);
    maly_(d, 74, y + 2, h - 4, godz.g.rssi, -95, -40, FALA);
    if (!bat.jest) return d.napis(140, n, false, AK_SZARY, "bez miernika baterii", false);
    // na plusie = ładowanie
    const float ma = bat.ma < 0 ? -bat.ma : bat.ma;
    snprintf(t, sizeof(t), ma < 1000 ? "%.2fV %d%% %s%.0fmA" : "%.2fV %d%% %s%.1fA", bat.v, bat.proc(), bat.ma < -5 ? "+" : "", ma < 1000 ? ma : ma / 1000);
    d.napis(138, n, false, bat.slaba() ? 0xFF8A70 : bat.ma < -5 ? 0x7FD69A : AK_BIALY, t, false);
    int lo = 32767, hi = 0;
    for (int16_t v : godz.g.mv)
      if (v) lo = std::min(lo, (int) v), hi = std::max(hi, (int) v);
    if (lo > hi) lo = 3000, hi = 4200;
    if (hi - lo < 100) lo = (lo + hi) / 2 - 50, hi = lo + 100;  // bez udawania dużych zmian
    maly_(d, 258, y + 2, h - 4, godz.g.mv, lo, hi, [](int v) -> uint32_t { return v >= 3700 ? 0x60C060 : v >= 3500 ? 0xFFD166 : 0xFF7A59; });
  }
  void dodaj_(int x, int y, int w, int h, AwAkcja a, int nr = 0) {
    if (a != AA_NIC && ile_ < PRZYCISKOW) przyciski_[ile_++] = {(int16_t) x, (int16_t) (y + dol_), (int16_t) w, (int16_t) h, a, (uint8_t) nr};
  }
  template<typename D> void przycisk_(D &d, int x, int y, int w, int h, const char *t, uint32_t kolor, AwAkcja a, int nr = 0) {
    d.prostokat(x, y, w, h, kolor);
    d.napis(x + w / 2, y + h / 2 - 7, false, a == AA_NIC ? 0x70808C : AK_BIALY, t, true);
    dodaj_(x, y, w, h, a, nr);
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
    if (!fakty.program_ok && ze_strony && ip.empty()) return przycisk_(d, 4, 148, 312, 44, "Połącz z Wi-Fi", AK_ZIEL, AA_SKANUJ);
    przycisk_(d, 4, 148, za_ ? 200 : 312, 44, "Uruchom program główny", fakty.program_ok ? AK_ZIEL : AK_KARTA, fakty.program_ok ? AA_START : AA_NIC);
    if (za_) przycisk_(d, 210, 148, 106, 44, "Wstrzymaj", AK_KARTA, AA_STOP);
  }
  template<typename D> void naprawa_(D &d) {
    d.napis(8, 34, true, AK_BIALY, "Jak wgrać program", false);
    int y = 60;
    if (ze_strony) {
      przycisk_(d, 4, 58, 312, 32, ip.empty() ? "1. Pobierz ze strony: brak Wi-Fi" : "1. Pobierz program ze strony", ip.empty() ? AK_KARTA : AK_ZIEL, ip.empty() ? AA_NIC : AA_POBIERZ);
      d.napis(8, 96, false, AK_ZOLTY, ip.empty() ? "2. Telefonem: sieć " + siec_awaryjna + ", http://192.168.4.1" : "2. Albo plik .bin: http://" + ip, false);
      y = linie_(d, 113, AK_SZARY, "Login admin, hasło " + haslo + ".", 20);
    } else if (!ip.empty()) {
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
    if (bat.slaba()) d.napis(8, y, false, AK_CZERW, "3. Bateria słaba: najpierw podłącz ładowarkę!", false);
    else d.napis(8, y, false, AK_ZOLTY, "3. Nie odłączaj prądu przez ok. 2 minuty.", false);
    linie_(d, y + 17, AK_SZARY, "Ustawienia zostają. Gdy się nie uda, ten ekran\nwróci i można spróbować od nowa.", 17);
  }
  template<typename D> void diag_(D &d) {
    char t[80];
    int y = 31;
    auto w = [&](const char *n, const std::string &v, uint32_t k) {
      d.napis(8, y, false, AK_SZARY, n, false);
      d.napis(112, y, false, k, v, false);
      y += 16;
    };
    snprintf(t, sizeof(t), "%s, wersja %s", fakty.program_ok ? "cały" : "USZKODZONY", wersja().c_str());
    w("Program", t, fakty.program_ok ? 0x7FD69A : AK_CZERW);
    w("Awaryjny", "wersja " + moja_wersja, AK_BIALY);
    snprintf(t, sizeof(t), "%u z %u kB", (unsigned) prog_kb, (unsigned) miejsce_kb);
    w("Miejsce", t, AK_BIALY);
    w("Starty", starty(), AK_BIALY);
    w("Bateria", bat.stan(), !bat.jest ? AK_SZARY : bat.slaba() ? AK_CZERW : AK_BIALY);
    w("Prąd", bat.prad(), bat.jest ? AK_BIALY : AK_SZARY);
    snprintf(t, sizeof(t), "%u kB wolne", (unsigned) ram_kb);
    w("RAM", t, AK_BIALY);
    snprintf(t, sizeof(t), "zajęte %u %% z 448 kB", nvs_razem ? (unsigned) (nvs_uzyte * 100 / nvs_razem) : 0u);
    w("EEPROM", t, AK_BIALY);
    przycisk_(d, 4, 164, 154, 32, wynik.empty() ? "Sprawdź program" : wynik.c_str(), AK_KARTA, AA_SPRAWDZ);
    przycisk_(d, 162, 164, 154, 32, "Wykres baterii", AK_KARTA, AA_BATERIA);
  }
  // wykres 288 x 62 punkty i przyciski okresu pod nim
  template<typename D> void wykres_(D &d, const AwWykres &w, int lo, int hi, bool volty, uint32_t (*kolor)(int)) {
    static const int X = 30, Y = 68, H = 62;
    char t[16];
    d.prostokat(X, Y, AwWykres::ILE, H + 1, 0x141B22);
    for (int i = 0; i <= 2; i++) {
      const int y = Y + H - H * i / 2, v = lo + (hi - lo) * i / 2;
      d.prostokat(X, y, AwWykres::ILE, 1, 0x2C3642);
      if (volty) snprintf(t, sizeof(t), "%.1f", v / 1000.0f);
      else snprintf(t, sizeof(t), "%d", v);
      d.napis(2, y - (i == 2 ? 3 : 8), false, 0x8A949E, t, false);
    }
    int bylo = -1, jest = 0;
    for (int i = 0; i < AwWykres::ILE; i++) {
      if (w.zanik[i]) d.prostokat(X + i, Y + H - 12, 1, 12, 0xFF5050);
      if (w.w[i] == AwWykres::BRAK) {
        bylo = -1;
        continue;
      }
      const int y = Y + H - 2 - (std::max(lo, std::min(hi, (int) w.w[i])) - lo) * (H - 2) / (hi - lo);
      const int a = bylo < 0 ? y : std::min(y, bylo), b = bylo < 0 ? y : std::max(y, bylo);
      d.prostokat(X + i, a, 1, b - a + 2, kolor(w.w[i]));
      bylo = y;
      jest++;
    }
    if (!jest) d.napis(X + AwWykres::ILE / 2, Y + 24, false, 0x8A949E, okres ? "Moduł nie ma jeszcze takiego zapisu" : volty && !bat.jest ? "Brak pomiaru" : "Zbieram dane...", true);
    static const char *const O[4] = {"5 minut", "24 h", "7 dni", "30 dni"};
    for (int i = 0; i < 4; i++) przycisk_(d, 4 + i * 79, 136, 75, 26, O[i], okres == i ? AK_NIEB : AK_KARTA, (AwAkcja) (AA_OKRES + i));
  }
  template<typename D> void siec_(D &d) {
    char t[96];
    if (ip.empty()) {
      d.napis(8, 32, false, AK_ZOLTY, "Brak połączenia z Wi-Fi", false);
      d.napis(8, 49, false, AK_SZARY, zle_haslo ? "Router odrzuca hasło. Wpisz je jeszcze raz." : "Własna sieć modułu: " + siec_awaryjna, false);
    } else {
      snprintf(t, sizeof(t), "%s: %d dBm, %s", siec.substr(0, 18).c_str(), rssi, aw_sygnal(rssi));
      d.napis(8, 32, false, AK_BIALY, t, false);
      snprintf(t, sizeof(t), "Adres %s, zaniki: %d", ip.c_str(), zaniki);
      d.napis(8, 49, false, AK_SZARY, okres && !stary_do.empty() ? "Zapis programu głównego do " + stary_do : t, false);
    }
    wykres_(d, okres ? w_stary : w_siec, -100, -30, false, [](int v) -> uint32_t { return v >= -67 ? 0x60C060 : v >= -75 ? 0xFFD166 : 0xFF7A59; });
    przycisk_(d, 4, 167, 154, 32, ip.empty() ? "Połącz z Wi-Fi" : "Sieci w okolicy", ip.empty() ? AK_ZIEL : AK_KARTA, AA_SKANUJ);
    przycisk_(d, 162, 167, 154, 32, "Test połączenia", AK_KARTA, AA_POLACZENIE);
  }
  // v1.3: sieci do wyboru
  template<typename D> void sieci_(D &d) {
    d.napis(8, 32, false, AK_BIALY, sieci_opis, false);
    char t[40];
    for (int i = 0; i < WIERSZY && sieci_od + i < (int) sieci.size(); i++) {
      const AwFala &f = sieci[sieci_od + i];
      const int y = 51 + i * 23;
      const bool moja = !ip.empty() && f.nazwa == siec;
      d.prostokat(4, y, 312, 21, moja ? 0x1F4A33 : AK_KARTA);
      d.napis(10, y + 3, false, AK_BIALY, f.nazwa.substr(0, 20), false);
      snprintf(t, sizeof(t), "%s%d dBm, k. %d", f.haslo ? "" : "bez hasła, ", f.dbm, f.kanal);
      d.napis(310 - d.szerokosc(t, false), y + 3, false, f.dbm >= -67 ? 0x7FD69A : f.dbm >= -75 ? AK_ZOLTY : AK_CZERW, t, false);
      dodaj_(4, y, 312, 21, AA_WYBIERZ, i);
    }
    const bool wiecej = (int) sieci.size() > WIERSZY;
    przycisk_(d, 4, 168, 76, 32, "Odśwież", AK_KARTA, AA_SKANUJ);
    przycisk_(d, 84, 168, 60, 32, "Dalej", AK_KARTA, wiecej ? AA_DALEJ : AA_NIC);
    przycisk_(d, 148, 168, 56, 32, "WPS", AK_KARTA, AA_WPS);
    przycisk_(d, 208, 168, 108, 32, "Własna sieć", AK_KARTA, AA_WLASNA);
  }
  template<typename D> void haslo_(D &d) {
    static const char *const K[3][4] = {{"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"},
                                        {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
                                        {"`~", "!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/?"}};
    d.napis(8, 30, false, AK_SZARY, "Hasło do: " + wybrana.substr(0, 24), false);
    d.prostokat(4, 48, 312, 21, AK_KARTA);
    size_t od = 0;  // widać koniec długiego hasła
    while (d.szerokosc(wpis.substr(od), false) > 292) od++;
    d.napis(10, 51, false, AK_ZOLTY, wpis.substr(od) + "|", false);
    char t[2] = {};
    for (int r = 0; r < 4; r++) {
      const int n = strlen(K[klawiatura][r]);
      for (int i = 0; i < n; i++) {
        t[0] = K[klawiatura][r][i];
        przycisk_(d, 160 - n * 16 + i * 32 + 1, 73 + r * 33, 30, 31, t, AK_KARTA, AA_KLAWISZ, t[0]);
      }
    }
    const int y = 205;
    przycisk_(d, 2, y, 46, 33, "Wróć", AK_NIEB, AA_WROC_SIECI);
    przycisk_(d, 52, y, 46, 33, klawiatura == 1 ? "abc" : "ABC", klawiatura == 1 ? AK_NIEB : AK_KARTA, AA_DUZE);
    przycisk_(d, 102, y, 42, 33, klawiatura == 2 ? "abc" : "#+=", klawiatura == 2 ? AK_NIEB : AK_KARTA, AA_ZNAKI);
    przycisk_(d, 148, y, 46, 33, "spacja", AK_KARTA, AA_KLAWISZ, ' ');
    przycisk_(d, 198, y, 46, 33, "Kasuj", AK_KARTA, AA_KASUJ);
    const bool ok = !wpis.empty() && aw_haslo_dobre(wpis);
    przycisk_(d, 248, y, 70, 33, "Połącz", ok ? AK_ZIEL : AK_KARTA, ok ? AA_POLACZ : AA_NIC);
  }
  template<typename D> void bateria_(D &d) {
    d.napis(8, 32, false, bat.slaba() ? AK_CZERW : AK_BIALY, "Bateria: " + bat.stan(), false);
    d.napis(8, 49, false, AK_SZARY, okres && !stary_do.empty() ? "Zapis programu głównego do " + stary_do : bat.jest ? "Teraz: " + bat.prad() : "Bez miernika moduł nie zna napięcia.", false);
    const AwWykres &w = okres ? w_stary : w_bat;
    int lo = 32767, hi = 0;
    for (int16_t v : w.w)
      if (v != AwWykres::BRAK) lo = std::min(lo, (int) v), hi = std::max(hi, (int) v);
    if (lo > hi) lo = 3000, hi = 4200;
    lo = (lo - 20) / 100 * 100, hi = (hi + 119) / 100 * 100;
    if (hi - lo < 200) hi = lo + 200;
    wykres_(d, w, lo, hi, true, [](int v) -> uint32_t { return v >= 3700 ? 0x60C060 : v >= 3500 ? 0xFFD166 : 0xFF7A59; });
    d.napis(8, 174, false, AK_SZARY, bat.kanaly, false);
  }
  template<typename D> void testy_(D &d) {
    static const struct { const char *t; AwAkcja a; } T[8] = {{"Kolory", AA_KOLORY}, {"Dotyk", AA_DOTYK}, {"Dźwięk", AA_DZWIEK}, {"Dioda", AA_DIODA},
                                                             {"RAM", AA_RAM}, {"Pamięć flash", AA_FLASH}, {"Jasność", AA_JASNOSC}, {"", AA_NIC}};
    for (int i = 0; i < 7; i++) przycisk_(d, 4 + (i % 3) * 105, 36 + (i / 3) * 42, 101, 36, T[i].t, AK_KARTA, T[i].a);
    linie_(d, 164, AK_ZOLTY, wynik.empty() ? "Testy nie zmieniają ustawień." : wynik);
  }
  template<typename D> void dotyk_(D &d) {
    d.napis(8, 46, false, AK_SZARY, "Dotykaj: krzyżyk ma być pod palcem.", false);
    if (dx >= 0) {
      d.prostokat(dx - 12, dy, 25, 1, AK_ZOLTY);
      d.prostokat(dx, dy - 12, 1, 25, AK_ZOLTY);
      char t[32];
      snprintf(t, sizeof(t), "%d, %d", dx, dy);
      d.napis(8, 66, false, AK_BIALY, t, false);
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
