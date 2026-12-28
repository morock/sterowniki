#pragma once
// =====================================================================
//  Własny układ kafelków obok zegara (v0.83)
//
//  Kolejność, widoczność i nazwy. Dopóki nic nie zmieniono, nie ma zapisu i ekran układa się sam, jak dotąd.
//  Ukryty czujnik dalej mierzy, zapisuje wykres i wysyła dane.
//  Nazwy czujników są w uklad.h (te same na wszystkich ekranach), tutaj tylko nazwy pozostałych kafelków.
// =====================================================================
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#ifndef KAFELKI_SAMA_LOGIKA
#include "nvs.h"
#include "pamiec.h"
#endif

namespace kolaj {

// 0-5 = własne czujniki
enum Kafel : uint8_t { KF_CIS = 6, KF_DWOR, KF_DZIS, KF_JUTRO, KF_BIEG, KF_CO2, KF_LICZ1, KF_LICZ2, KF_ILE };

class Kafle {
 public:
  static const int MIEJSC = 4;
  struct Zapis {
    uint8_t wersja = 2, ile = 0;
    uint8_t kol[KF_ILE] = {};  // numer kafelka, +128 = ukryty
    char nazwa[KF_ILE - KF_CIS][12] = {};
  } z;

  static const int STARYCH = KF_LICZ1;
  struct Zapis1 {  // v0.83
    uint8_t wersja, ile, kol[STARYCH];
    char nazwa[STARYCH - KF_CIS][12];
  };
  bool z_wersji1(const Zapis1 &s) {
    if (s.wersja != 1) return false;
    z = Zapis{};
    z.ile = s.ile > STARYCH ? 0 : s.ile;
    memcpy(z.kol, s.kol, sizeof(s.kol));
    memcpy(z.nazwa, s.nazwa, sizeof(s.nazwa));
    return napraw();
  }

  bool wlasny() const { return z.ile > 0; }
  int nr(int m) const { return z.kol[m] & 127; }
  bool widac(int m) const { return m >= 0 && m < z.ile && !(z.kol[m] & 128); }
  int gdzie(int k) const {
    for (int m = 0; m < z.ile; m++)
      if (nr(m) == k) return m;
    return -1;
  }
  int widocznych() const {
    int n = 0;
    for (int m = 0; m < z.ile; m++) n += widac(m);
    return n;
  }
  // pierwsza zmiana: zaczynamy od tego, co ekran pokazuje sam
  void zacznij(const uint8_t *teraz, int ile) {
    if (wlasny()) return;
    for (int i = 0; i < ile && i < MIEJSC; i++)
      if (teraz[i] < KF_ILE && gdzie(teraz[i]) < 0) z.kol[z.ile++] = teraz[i];
    for (int k = 0; k < KF_ILE; k++)
      if (gdzie(k) < 0) z.kol[z.ile++] = k | 128;
  }
  void automat() { z.ile = 0; }
  // false = nie ma już miejsca
  bool przelacz(int k) {
    const int m = gdzie(k);
    if (m < 0) return false;
    if (!widac(m) && widocznych() >= MIEJSC) return false;
    z.kol[m] ^= 128;
    return true;
  }
  // zamiana z najbliższym sąsiadem z listy; lista = kafelki, które widać w ustawieniach
  bool przesun(int k, int kier, bool (*na_liscie)(int)) {
    const int m = gdzie(k);
    if (m < 0) return false;
    for (int s = m + kier; s >= 0 && s < z.ile; s += kier) {
      if (na_liscie && !na_liscie(nr(s))) continue;
      std::swap(z.kol[m], z.kol[s]);
      return true;
    }
    return false;
  }
  const char *nazwa(int k) const { return k >= KF_CIS && k < KF_ILE ? z.nazwa[k - KF_CIS] : ""; }
  void nazwij(int k, const std::string &t) {
    if (k < KF_CIS || k >= KF_ILE) return;
    char *c = z.nazwa[k - KF_CIS];
    memset(c, 0, 12);
    strncpy(c, t.c_str(), 11);
  }
  // zapis z pamięci albo z karty może być uszkodzony lub ze starszej wersji
  bool napraw() {
    if (z.wersja != 2) return z = Zapis{}, false;
    for (auto &c : z.nazwa) c[11] = 0;
    if (!z.ile) return true;
    for (int k = STARYCH; z.ile >= STARYCH && k < KF_ILE; k++)  // v0.83 nie miała liczników: dochodzą na końcu, ukryte
      if (gdzie(k) < 0 && z.ile < KF_ILE) z.kol[z.ile++] = k | 128;
    uint32_t byly = 0;
    bool dobrze = z.ile == KF_ILE;
    for (int m = 0; dobrze && m < z.ile; m++) {
      dobrze = nr(m) < KF_ILE && !(byly >> nr(m) & 1);
      byly |= 1u << nr(m);
    }
    if (!dobrze || widocznych() > MIEJSC) return z.ile = 0, false;
    return true;
  }
  // kopia ustawień: "0,7,-6,..." (minus = ukryty; numery od 1, żeby zero też miało znak)
  std::string tekst() const {
    std::string t;
    char b[8];
    for (int m = 0; m < z.ile; m++) snprintf(b, sizeof(b), "%s%d", m ? "," : "", widac(m) ? nr(m) + 1 : -nr(m) - 1), t += b;
    return t;
  }
  bool z_tekstu(const char *t) {
    Zapis n = z;
    n.ile = 0;
    while (*t && n.ile < KF_ILE) {
      char *k;
      const long x = strtol(t, &k, 10);
      if (k == t || !x || labs(x) > KF_ILE) return false;
      n.kol[n.ile++] = (labs(x) - 1) | (x < 0 ? 128 : 0);
      t = *k == ',' ? k + 1 : k;
    }
    const Zapis stary = z;
    z = n;
    if (!*t && napraw()) return true;
    return z = stary, false;
  }

#ifndef KAFELKI_SAMA_LOGIKA
  void wczytaj() {
    nvs_handle_t h;
    size_t r = sizeof(z);
    Zapis1 s;
    if (pogoda::pamiec.otworz("kolaj_ekr", NVS_READONLY, &h) != ESP_OK) return;
    Zapis x;
    if (nvs_get_blob(h, "kafle", &x, &r) == ESP_OK && r == sizeof(x)) z = x, napraw();
    else if (r = sizeof(s), nvs_get_blob(h, "kafle", &s, &r) == ESP_OK && r == sizeof(s)) z_wersji1(s);
    nvs_close(h);
  }
  void zapisz() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_ekr", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "kafle", &z, sizeof(z));
    nvs_commit(h);
    nvs_close(h);
  }
#endif
};
inline Kafle kafle;

}  // namespace kolaj
