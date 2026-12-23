#pragma once
// Wyniki gier (Menu -> Gry): punkty i rekordy domowników, ranking i "moje wyniki".
// Gracz loguje się PIN-em z paneli domowników i zostaje zalogowany do gier, aż się wyloguje (także po restarcie).
// Zalogowanie gracza nie daje dostępu do panelu ani serwisu. Tabele leżą w pamięci trwałej, w RAM są tylko na otwartym ekranie.
//
// Wspólny ranking: każdy moduł liczy tylko gry zagrane na nim i rozsyła swoje tabele (synchro.h), a pozostałe trzymają
// ich kopie. Ranking sumuje własną tabelę i kopie osób o tym samym imieniu, więc żadna gra nie liczy się dwa razy,
// a moduł, który śpi albo jest wyłączony, zostaje w rankingu z ostatnimi wynikami. Pakiety są podpisane kluczem modułów.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>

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
struct ObcyWynik {  // kopia tabeli z innego modułu
  uint32_t nr;
  char imie[16];
  GraczDane d;
};
struct SyncWynik {
  ObcyWynik o;       // puste imię = nie ma tam takiej osoby
  char modul[24];    // nadawca, pod podpisem
  uint8_t miejsce, rez[3];
  uint8_t podpis[32];
};
static const uint32_t WYN_MAGIC = 0x57594E31;  // "WYN1"

class Wyniki {
 public:
  int gracz = -1;  // -1 = gość, wyniki bez zapisu
  // podłącza domownicy.h
  const char *(*imie)(int) = nullptr;  // "" = nie ma takiej osoby
  bool (*czytaj)(int, GraczDane &) = nullptr;
  bool (*zapisz)(int, const GraczDane &) = nullptr;

  // wspólny ranking
  static const int OBCYCH = 4;         // z ilu innych modułów
  char modul[OBCYCH][24] = {};
  uint32_t nr = 0;                     // rośnie przy każdej zmianie; pakiet z niższym numerem jest stary
  uint8_t do_wyslania = 0;             // bity miejsc, synchro.h wysyła po jednym
  bool pytaj = false, nowe = false;    // poproś inne moduły o tabele; przyszły nowe dane
  bool (*czytaj_obcy)(int, int, ObcyWynik &) = nullptr;
  bool (*zapisz_obcy)(int, int, const ObcyWynik *) = nullptr;  // nullptr = usuń
  void (*zapisz_stan)() = nullptr;     // nr i lista modułów

  void zmiana(int i) {
    const time_t t = ::time(nullptr);  // po utracie pamięci numer i tak będzie wyższy niż dawny
    nr = std::max<uint32_t>(nr + 1, t > 1700000000 ? (uint32_t) t : 0);
    if (zapisz_stan) zapisz_stan();
    do_wyslania |= 1 << i;
  }
  void paczka(int i, const char *moja_nazwa, SyncWynik &x) const {
    memset(&x, 0, sizeof(x));
    x.miejsce = i;
    x.o.nr = nr;
    strncpy(x.modul, moja_nazwa, sizeof(x.modul) - 1);
    dane(i, x.o.d);
    if (imie && Wyniki::suma(x.o.d, -1, -1).gry) strncpy(x.o.imie, imie(i), sizeof(x.o.imie) - 1);
  }
  // pakiet z dobrym podpisem
  void przyjmij(SyncWynik &x) {
    x.modul[sizeof(x.modul) - 1] = x.o.imie[sizeof(x.o.imie) - 1] = 0;
    if (x.miejsce >= GRACZY || !x.modul[0] || x.o.d.magic != WYN_MAGIC || !czytaj_obcy || !zapisz_obcy) return;
    int m = 0, wolny = -1;
    for (; m < OBCYCH && strcmp(modul[m], x.modul); m++)
      if (!modul[m][0] && wolny < 0) wolny = m;
    if (m == OBCYCH) {
      if (!x.o.imie[0] || wolny < 0) return;  // nikt tam jeszcze nie grał
      strncpy(modul[m = wolny], x.modul, sizeof(modul[0]) - 1);
      if (zapisz_stan) zapisz_stan();
    }
    ObcyWynik st;
    const bool jest = czytaj_obcy(m, x.miejsce, st);
    if (!jest && !x.o.imie[0]) return;
    // bez zmian = bez zapisu do pamięci trwałej
    if (jest && (x.o.nr <= st.nr || (!strcmp(st.imie, x.o.imie) && !memcmp(&st.d, &x.o.d, sizeof(st.d))))) return;
    // usunięta osoba zostaje jako pusty wpis z numerem, żeby spóźniony pakiet jej nie przywrócił
    zapisz_obcy(m, x.miejsce, &x.o);
    nowe = true;
  }
  // tabele z innych modułów, w których ktoś ma wyniki
  void dla_obcych(const std::function<void(const char *, const GraczDane &)> &f) const {
    if (!czytaj_obcy) return;
    ObcyWynik x;
    for (int m = 0; m < OBCYCH; m++)
      for (int i = 0; modul[m][0] && i < GRACZY; i++)
        if (czytaj_obcy(m, i, x) && x.imie[0] && x.d.magic == WYN_MAGIC) f(x.imie, x.d);
  }
  int modulow() const {
    int n = 1;
    for (auto &m : modul) n += m[0] != 0;
    return n;
  }
  static bool ta_sama(const char *a, const char *b) { return strcasecmp(a, b) == 0; }  // imię bez wielkości liter
  static void dolicz(Wynik &s, const Wynik &w) {
    s.punkty += w.punkty;
    s.rekord = std::max(s.rekord, w.rekord);
    s.gry = std::min(65535, s.gry + w.gry);
    s.wygrane = std::min(65535, s.wygrane + w.wygrane);
    if (w.czas && (!s.czas || w.czas < s.czas)) s.czas = w.czas;
  }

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
    Wynik razem = w;  // rekord liczony ze wszystkich modułów
    dla_obcych([&](const char *n, const GraczDane &o) {
      if (ta_sama(n, kto())) dolicz(razem, o.w[g][p]);
    });
    if (w.gry < 65535) w.gry++;
    ost.rekord = razem.rekord && punkty > razem.rekord;  // pierwszy wynik to jeszcze nie rekord
    if (punkty > w.rekord) w.rekord = punkty;
    if (wygrana) {
      if (w.wygrane < 65535) w.wygrane++;
      if (d.seria[g] < 65535) d.seria[g]++;
      d.seria_max[g] = std::max(d.seria_max[g], d.seria[g]);
      if (czas) {
        czas = std::min<uint32_t>(czas, 65535);
        ost.najszybciej = razem.czas && czas < razem.czas;
        if (!w.czas || czas < w.czas) w.czas = czas;
      }
    } else d.seria[g] = 0;
    ost.zapisane = zapisz(gracz, d);
    if (ost.zapisane) zmiana(gracz);
  }
  // suma dla gry i poziomu; -1 = wszystkie
  static Wynik suma(const GraczDane &d, int g, int p) {
    Wynik s{};
    for (int i = 0; i < GIER; i++)
      for (int k = 0; k < POZIOMOW; k++) {
        if ((g >= 0 && i != g) || (p >= 0 && k != p)) continue;
        dolicz(s, d.w[i][k]);
      }
    return s;
  }
};
inline Wyniki wyniki;

}  // namespace kolaj
