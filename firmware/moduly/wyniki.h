#pragma once
// Wyniki gier (Menu -> Gry): punkty i rekordy domowników, ranking i "moje wyniki".
// Gracz loguje się PIN-em z paneli domowników i zostaje zalogowany do gier, aż się wyloguje (także po restarcie).
// Zalogowanie gracza nie daje dostępu do panelu ani serwisu. Tabele leżą w pamięci trwałej, w RAM są tylko na otwartym ekranie.

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace kolaj {

static const int GIER = 3, POZIOMOW = 4, GRACZY = 6;  // GRACZY = OSOB z domownicy.h
struct Wynik {
  uint32_t punkty;                // suma
  uint16_t rekord, gry, wygrane;  // Potworki: wygrane = gry bez błędu
  uint16_t czas;                  // najszybsza wygrana, 0,1 s; 0 = brak
};
struct GraczDane {
  uint32_t magic;
  Wynik w[GIER][POZIOMOW];
  uint16_t seria[GIER], seria_max[GIER];  // wygrane z rzędu
};
static const uint32_t WYN_MAGIC = 0x57594E31;  // "WYN1"

class Wyniki {
 public:
  int gracz = -1;  // -1 = gość, wyniki bez zapisu
  // podłącza domownicy.h
  const char *(*imie)(int) = nullptr;  // "" = nie ma takiej osoby
  bool (*czytaj)(int, GraczDane &) = nullptr;
  bool (*zapisz)(int, const GraczDane &) = nullptr;

  struct Koniec { int punkty = 0; bool rekord = false, najszybciej = false, zapisane = false; } ost;

  const char *kto() const { return gracz >= 0 && imie ? imie(gracz) : ""; }
  void dane(int i, GraczDane &d) const {
    if (czytaj && czytaj(i, d) && d.magic == WYN_MAGIC) return;
    memset(&d, 0, sizeof(d));
    d.magic = WYN_MAGIC;
  }
  // koniec gry: g 0-2, p = poziom 0-3, czas w 0,1 s (0 = bez rekordu czasu)
  void dodaj(int g, int p, int punkty, bool wygrana, uint32_t czas) {
    ost = {};
    ost.punkty = punkty = std::min(std::max(punkty, 0), 65535);
    if (!kto()[0] || !zapisz) return;
    GraczDane d;
    dane(gracz, d);
    Wynik &w = d.w[g][p];
    w.punkty += punkty;
    if (w.gry < 65535) w.gry++;
    if (punkty > w.rekord) {
      ost.rekord = w.rekord > 0;  // pierwszy wynik to jeszcze nie rekord
      w.rekord = punkty;
    }
    if (wygrana) {
      if (w.wygrane < 65535) w.wygrane++;
      if (d.seria[g] < 65535) d.seria[g]++;
      d.seria_max[g] = std::max(d.seria_max[g], d.seria[g]);
      if (czas) {
        czas = std::min<uint32_t>(czas, 65535);
        ost.najszybciej = w.czas && czas < w.czas;
        if (!w.czas || czas < w.czas) w.czas = czas;
      }
    } else d.seria[g] = 0;
    ost.zapisane = zapisz(gracz, d);
  }
  // suma dla gry i poziomu; -1 = wszystkie
  static Wynik suma(const GraczDane &d, int g, int p) {
    Wynik s{};
    for (int i = 0; i < GIER; i++)
      for (int k = 0; k < POZIOMOW; k++) {
        if ((g >= 0 && i != g) || (p >= 0 && k != p)) continue;
        const Wynik &w = d.w[i][k];
        s.punkty += w.punkty;
        s.rekord = std::max(s.rekord, w.rekord);
        s.gry = std::min(65535, s.gry + w.gry);
        s.wygrane = std::min(65535, s.wygrane + w.wygrane);
        if (w.czas && (!s.czas || w.czas < s.czas)) s.czas = w.czas;
      }
    return s;
  }
};
inline Wyniki wyniki;

}  // namespace kolaj
