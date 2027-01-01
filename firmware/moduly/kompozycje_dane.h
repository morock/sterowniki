#pragma once
// =====================================================================
//  Układ kompozycji (v1.0): lista kafelków z rozmiarami, sama logika bez ekranu (test: narzedzia/test_kompozycje.cpp).
//  Nie ma zapisanych miejsc: kafelki układają się po kolei w pierwsze wolne pole siatki 4 x 3,
//  więc po usunięciu, zamianie albo zmianie rozmiaru reszta sama się dosuwa.
// =====================================================================
#include <algorithm>
#include <cstdint>
#include <cstring>
#include "kafelki.h"

namespace kolaj {

// numery zostają w pamięci modułu: nowe tylko na końcu; 0..13 to kafelki z kafelki.h
enum KompTyp : uint8_t {
  KK_WODA = 32, KK_STAN, KK_ZASOBNIK, KK_WYKRES, KK_SPALINY, KK_WEGIEL, KK_KAN0, KK_KAN3 = KK_KAN0 + 3,
  KK_WILG, KK_ODZYSK, KK_PRZEPLYW, KK_POJUTRZE, KK_OPADY, KK_MODUL, KK_ILE
};
enum KompRoz : uint8_t { KR_11, KR_21, KR_22, KR_41, KR_42, KR_ILE };
static const uint8_t KR_SZER[KR_ILE] = {1, 2, 2, 4, 4}, KR_WYS[KR_ILE] = {1, 1, 2, 1, 2};

struct KompKaf {
  uint8_t typ = 0, roz = KR_21;
  uint16_t rez = 0;
  uint32_t kto = 0;  // KK_MODUL: skrót nazwy modułu (miejsce na liście modułów się zmienia)
  char nazwa[12] = {};
};
inline bool komp_typ_zna(int t) { return t < KF_ILE || (t >= KK_WODA && t < KK_ILE); }
inline bool komp_roz_ok(int typ, int roz) { return typ == KK_WYKRES ? roz == KR_41 || roz == KR_42 : roz < KR_42; }
inline uint32_t komp_skrot(const char *t) {
  uint32_t h = 2166136261u;
  for (; *t; t++) h = (h ^ (uint8_t) *t) * 16777619u;
  return h;
}

struct KompEkran {
  static const int ILE = 12;
  uint8_t wersja = 1, ile = 0;
  char nazwa[12] = {};
  KompKaf k[ILE] = {};

  // pola[i] = lewe górne pole kafelka (0..11); wolne = maska pustych pól; false = nie mieści się
  bool uloz(uint8_t *pola = nullptr, uint16_t *wolne = nullptr) const {
    uint16_t zaj = 0;
    for (int i = 0; i < ile; i++) {
      const int w = KR_SZER[k[i].roz], h = KR_WYS[k[i].roz];
      int p = 0;
      for (; p < 12; p++) {
        if (p % 4 + w > 4 || p / 4 + h > 3) continue;
        const uint16_t m = maska(p, w, h);
        if (zaj & m) continue;
        zaj |= m;
        break;
      }
      if (p == 12) return false;
      if (pola) pola[i] = p;
    }
    if (wolne) *wolne = ~zaj & 0xFFF;
    return true;
  }
  static uint16_t maska(int p, int w, int h) {
    uint16_t m = 0;
    for (int y = 0; y < h; y++) m |= ((1 << w) - 1) << (p + y * 4);
    return m;
  }
  bool dodaj(int typ, int roz, uint32_t kto = 0, const char *naz = "") {
    if (ile >= ILE || !komp_roz_ok(typ, roz)) return false;
    KompKaf &x = k[ile++] = {};
    x.typ = typ, x.roz = roz, x.kto = kto;
    strncpy(x.nazwa, naz, 11);
    if (uloz()) return true;
    k[--ile] = {};
    return false;
  }
  // największy z sensownych rozmiarów, który jeszcze wejdzie
  bool dodaj_gdzie_wejdzie(int typ, uint32_t kto = 0, const char *naz = "") {
    for (int r : {KR_41, KR_21, KR_11})
      if ((r != KR_41 || typ == KK_WYKRES) && dodaj(typ, r, kto, naz)) return true;
    return false;
  }
  bool usun(int i) {
    if (i < 0 || i >= ile) return false;
    for (ile--; i < ile; i++) k[i] = k[i + 1];
    k[ile] = {};
    // czasem po dosunięciu któryś się nie mieści (np. 4 x 1 za dwoma małymi): wtedy duże idą na początek
    if (!uloz()) std::stable_sort(k, k + ile, [](const KompKaf &a, const KompKaf &b) { return KR_SZER[a.roz] * KR_WYS[a.roz] > KR_SZER[b.roz] * KR_WYS[b.roz]; });
    return true;
  }
  bool zamien(int a, int b) {
    if (a < 0 || b < 0 || a >= ile || b >= ile || a == b) return false;
    std::swap(k[a], k[b]);
    if (uloz()) return true;
    std::swap(k[a], k[b]);
    return false;
  }
  // następny rozmiar, który się mieści
  bool rozmiar(int i) {
    if (i < 0 || i >= ile) return false;
    const int byl = k[i].roz;
    for (int n = 1; n < KR_ILE; n++) {
      k[i].roz = (byl + n) % KR_ILE;
      if (komp_roz_ok(k[i].typ, k[i].roz) && uloz()) return true;
    }
    k[i].roz = byl;
    return false;
  }
  bool ma(int typ, uint32_t kto = 0) const {
    for (int i = 0; i < ile; i++)
      if (k[i].typ == typ && k[i].kto == kto) return true;
    return false;
  }
  bool napraw() {
    bool ok = wersja == 1 && ile <= ILE;
    for (int i = 0; ok && i < ile; i++) {
      ok = komp_typ_zna(k[i].typ) && k[i].roz < KR_ILE && komp_roz_ok(k[i].typ, k[i].roz);
      k[i].nazwa[11] = 0;
    }
    nazwa[11] = 0;
    if (ok && uloz()) return true;
    *this = KompEkran{};
    return false;
  }
  bool te_same(const KompEkran &o) const { return ile == o.ile && !memcmp(k, o.k, sizeof(KompKaf) * ile); }
};
static_assert(sizeof(KompKaf) == 20, "zapis w pamieci modulu");

}  // namespace kolaj
