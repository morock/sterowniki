#pragma once
// Wspólni domownicy (v0.41): osoba dodana albo zmieniona na jednym module pojawia się na wszystkich z tym samym
// kluczem synchronizacji: imię, PIN (tylko skrót), uprawnienie "serwis" i 9 przycisków. Tu jest sama logika,
// zapis w domownicy.h, pakiety w synchro.h. Test: narzedzia/test_osoby.cpp
//
//  - osoba ma stały numer id (ze skrótu imienia, żeby ta sama osoba dodana dawniej na dwóch modułach była jedna)
//    i numer zmiany nr; wygrywa nowsza zmiana. Usunięcie to też zmiana, pamiętana osobno, żeby moduł,
//    który wtedy spał, nie przywrócił skasowanej osoby;
//  - co minutę moduł rozsyła skrót swojej listy. Kto ma inną, wysyła osoby, a moduły, które mają już to samo, milczą;
//  - pakiety są podpisane i zaszyfrowane kluczem modułów: skrót czterocyfrowego PIN-u łatwo byłoby odgadnąć.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <strings.h>
#include <ctime>
#include <memory>

namespace kolaj {

static const int OSOB = 6, PRZYCISKOW = 9;
struct Domownik {
  char imie[16];  // puste = wolne miejsce
  uint8_t sol[4], skrot[8];
  uint8_t ma_pin, serwis, rez[2];
};
struct DomPrzycisk {
  char napis[20], encja[44];  // np. "light.salon", "script.dobranoc", "ekran:harmonogram"
};
struct OsobaDane {
  Domownik o;
  DomPrzycisk p[PRZYCISKOW];
};
struct OsobaPaczka {
  uint32_t id, nr;
  uint8_t usunieta, rez[3];
  OsobaDane d;
};
struct SyncOsoba {
  uint8_t iv[16];
  char modul[24];
  OsobaPaczka t;  // zaszyfrowane
  uint8_t podpis[32];
};
struct SyncOsoby {
  uint32_t skrot;
  char modul[24];
  uint8_t podpis[32];
};

class Osoby {
 public:
  static const int USUNIETYCH = 8;
  static const uint32_t MAGIC = 0x4F534F31;  // "OSO1"
  static const uint16_t WSZYSTKO = (1 << (OSOB + USUNIETYCH)) - 1;
  struct Wpis { uint32_t id, nr, tr; };   // tr = skrót treści
  struct Usunieta { uint32_t id, nr; };
  struct Stan {
    uint32_t magic;
    Wpis o[OSOB];
    Usunieta u[USUNIETYCH];
  } s{};
  bool wspolne = false;       // włącza domownicy.h; bez ekranu moduł nie bierze w tym udziału
  uint16_t do_wyslania = 0;   // bity: osoby, dalej usunięte
  uint32_t wyslij_od = 0;     // millis, od kiedy wysyłać; 0 = od razu
  bool pora(uint32_t ms) const { return do_wyslania && (!wyslij_od || (int32_t) (ms - wyslij_od) >= 0); }
  bool oglos = false;         // rozesłać skrót listy od razu
  bool pelno = false;         // ktoś nie zmieścił się na tym module
  bool nowe = false;          // przyszły zmiany: odświeżyć otwarty ekran
  bool (*czytaj)(int, OsobaDane &) = nullptr;         // false = wolne miejsce
  bool (*wstaw)(int, const OsobaDane *) = nullptr;    // nullptr = usuń
  void (*zapisz_stan)() = nullptr;
  uint32_t (*zegar)() = [] { const time_t t = ::time(nullptr); return t > 1700000000 ? (uint32_t) t : 0u; };
  uint32_t (*los)() = nullptr;

  static uint32_t mieszaj(uint32_t h, const void *p, size_t n) {
    for (auto *x = (const uint8_t *) p; n--; x++) h = (h ^ *x) * 16777619u;
    return h;
  }
  static uint32_t id_imienia(const char *imie) {
    uint32_t h = 2166136261u;
    for (; *imie; imie++) {
      const char c = *imie >= 'A' && *imie <= 'Z' ? *imie + 32 : *imie;
      h = mieszaj(h, &c, 1);
    }
    return h ? h : 1;
  }

  // po wczytaniu stanu z pamięci; osoby sprzed v0.41 dostają numery, pełniejszy wpis jest ważniejszy
  void start() {
    bool zmiana = s.magic != MAGIC;
    if (zmiana) s = {}, s.magic = MAGIC;
    auto d = std::make_unique<OsobaDane>();
    for (int i = 0; i < OSOB && czytaj; i++) {
      const bool jest = czytaj(i, *d);
      if (!jest) {
        if (s.o[i].id) s.o[i] = {}, zmiana = true;
        continue;
      }
      if (s.o[i].id) continue;
      uint32_t nr = 1 + (d->o.ma_pin ? 20 : 0);
      for (auto &p : d->p) nr += p.napis[0] || p.encja[0];
      s.o[i] = {nowe_id_(d->o.imie), nr, tresc_(*d)};
      zmiana = true;
    }
    if (zmiana && zapisz_stan) zapisz_stan();
    oglos = true;
  }
  uint32_t id(int i) const { return i >= 0 && i < OSOB ? s.o[i].id : 0; }

  // osoba na miejscu i zmieniona albo usunięta na tym module (dane są już zapisane)
  void zmiana(int i) {
    if (i < 0 || i >= OSOB || !czytaj) return;
    auto d = std::make_unique<OsobaDane>();
    Wpis &w = s.o[i];
    if (!czytaj(i, *d)) {
      if (!w.id) return;
      const int k = zapamietaj_usuniecie_(w.id, nowy_nr_(w.nr));
      w = {};
      if (k >= 0) do_wyslania |= 1 << (OSOB + k);
      do_wyslania &= ~(1 << i);
    } else {
      if (!w.id) {
        w.id = nowe_id_(d->o.imie);
        w.nr = 0;
      }
      const int k = usunieta_(w.id);
      w.nr = nowy_nr_(k >= 0 ? std::max(w.nr, s.u[k].nr) : w.nr);
      if (k >= 0) s.u[k] = {}, do_wyslania &= ~(1 << (OSOB + k));
      w.tr = tresc_(*d);
      do_wyslania |= 1 << i;
    }
    wyslij_od = 0;
    oglos = true;
    if (zapisz_stan) zapisz_stan();
  }

  // skrót listy, niezależny od kolejności miejsc
  uint32_t skrot() const {
    uint32_t h = 0;
    for (auto &w : s.o)
      if (w.id) h += mieszaj(2166136261u, &w, sizeof(w));
    for (auto &x : s.u)
      if (x.id) h += mieszaj(84696351u, &x, sizeof(x));
    return h;
  }
  // skrót z innego modułu: inna lista = wyślij swoją, z losowym opóźnieniem
  void slysze(uint32_t obcy, uint32_t ms) {
    const uint32_t moj = skrot();
    if (!wspolne || obcy == moj) return;
    if (odp_ && (ms - odp_ < 5000 || (obcy == odp_obcy_ && moj == odp_moj_ && ms - odp_ < 600000))) return;
    odp_ = ms ? ms : 1;
    odp_obcy_ = obcy;
    odp_moj_ = moj;
    do_wyslania = WSZYSTKO;
    wyslij_od = (ms + (los ? los() % 3000 : 0)) | 1;
  }
  // k = bit z do_wyslania; false = puste miejsce
  bool paczka(int k, OsobaPaczka &x) const {
    memset((void *) &x, 0, sizeof(x));
    if (k < OSOB) {
      if (!s.o[k].id || !czytaj || !czytaj(k, x.d)) return false;
      x.id = s.o[k].id;
      x.nr = s.o[k].nr;
      return true;
    }
    const Usunieta &u = s.u[k - OSOB];
    x.id = u.id;
    x.nr = u.nr;
    x.usunieta = 1;
    return u.id != 0;
  }
  // rozszyfrowany pakiet z dobrym podpisem; true = coś się zmieniło
  bool przyjmij(OsobaPaczka &x) {
    if (!wspolne || !x.id || !wstaw) return false;
    x.d.o.imie[sizeof(x.d.o.imie) - 1] = 0;
    for (auto &p : x.d.p) p.napis[sizeof(p.napis) - 1] = p.encja[sizeof(p.encja) - 1] = 0;
    int i = miejsce_(x.id);
    const int u = usunieta_(x.id);
    if (x.usunieta) {
      if (u >= 0 && s.u[u].nr == x.nr) do_wyslania &= ~(1 << (OSOB + u));  // ktoś już to rozesłał
      if ((u >= 0 && s.u[u].nr >= x.nr) || (i >= 0 && s.o[i].nr > x.nr)) return false;
      const int k = zapamietaj_usuniecie_(x.id, x.nr);
      if (k < 0 && i < 0) return false;  // starsze niż wszystkie pamiętane
      if (i >= 0) usun_(i);
      return koniec_();
    }
    if (!x.d.o.imie[0] || (u >= 0 && s.u[u].nr >= x.nr)) return false;
    const Wpis nowy = {x.id, x.nr, tresc_(x.d)};
    if (i >= 0) {
      if (nowy.nr == s.o[i].nr && nowy.tr == s.o[i].tr) do_wyslania &= ~(1 << i);
      if (!nowszy_(nowy, s.o[i])) return false;
    }
    // to samo imię pod innym numerem: zostaje nowszy wpis, na każdym module ten sam
    for (int j = 0; j < OSOB; j++) {
      if (j == i || !s.o[j].id || !ma_imie_(j, x.d.o.imie)) continue;
      if (!nowszy_(nowy, s.o[j])) {
        const int k = zapamietaj_usuniecie_(x.id, x.nr);
        if (k >= 0) do_wyslania |= 1 << (OSOB + k);
        if (i >= 0) usun_(i);
        return koniec_();
      }
      const int k = zapamietaj_usuniecie_(s.o[j].id, s.o[j].nr);
      if (k >= 0) do_wyslania |= 1 << (OSOB + k);
      if (i >= 0) usun_(j);
      else i = j;  // na tym samym miejscu, więc wyniki gier zostają
      break;
    }
    for (int j = 0; i < 0 && j < OSOB; j++)
      if (!s.o[j].id) i = j;
    if (i < 0) {
      pelno = true;
      return false;
    }
    if (!wstaw(i, &x.d)) return false;  // pamięć trwała odmówiła: spróbuje przy następnym skrócie
    const int k = usunieta_(x.id);
    if (k >= 0) s.u[k] = {}, do_wyslania &= ~(1 << (OSOB + k));
    s.o[i] = nowy;
    do_wyslania &= ~(1 << i);
    return koniec_();
  }

 private:
  bool koniec_() {
    nowe = true;
    if (zapisz_stan) zapisz_stan();
    return true;
  }
  void usun_(int i) {
    wstaw(i, nullptr);
    s.o[i] = {};
    do_wyslania &= ~(1 << i);
  }
  bool ma_imie_(int i, const char *imie) const {
    auto d = std::make_unique<OsobaDane>();
    return czytaj(i, *d) && strcasecmp(d->o.imie, imie) == 0;
  }
  static bool nowszy_(const Wpis &a, const Wpis &b) {
    if (a.nr != b.nr) return a.nr > b.nr;
    if (a.tr != b.tr) return a.tr > b.tr;
    return a.id > b.id;
  }
  uint32_t nowy_nr_(uint32_t bylo) const { return std::max<uint32_t>(bylo + 1, zegar ? zegar() : 0); }
  uint32_t nowe_id_(const char *imie) const {
    uint32_t x = id_imienia(imie);
    while (!x || miejsce_(x) >= 0) x = los ? los() : x + 1;
    return x;
  }
  static uint32_t tresc_(const OsobaDane &d) { return mieszaj(2166136261u, &d, sizeof(d)); }
  int miejsce_(uint32_t id) const {
    for (int i = 0; i < OSOB; i++)
      if (s.o[i].id == id) return i;
    return -1;
  }
  int usunieta_(uint32_t id) const {
    for (int i = 0; i < USUNIETYCH; i++)
      if (s.u[i].id == id) return i;
    return -1;
  }
  int zapamietaj_usuniecie_(uint32_t id, uint32_t nr) {
    int k = usunieta_(id);
    if (k < 0) {
      k = 0;
      for (int i = 1; i < USUNIETYCH; i++)  // wolne miejsce albo najstarsze
        if (s.u[k].id && (!s.u[i].id || s.u[i].nr < s.u[k].nr)) k = i;
      if (s.u[k].id && s.u[k].nr >= nr) return -1;
    }
    s.u[k] = {id, nr};
    return k;
  }
  uint32_t odp_ = 0, odp_obcy_ = 0, odp_moj_ = 0;
};
inline Osoby osoby;

}  // namespace kolaj
