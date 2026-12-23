#pragma once
// LCD 20x4 i 5 przycisków na jednym wejściu analogowym (KC868-A16): kalibracja przycisków,
// strony, przewijanie i opcje. Bez zależności od ESPHome - da się sprawdzić na komputerze.
//
//   lewo / prawo = strona, góra / dół = przewijanie, środek = wejdź / zmień / zatwierdź
//   środek przytrzymany 5 s = menu serwisowe
//   kalibracja: przytrzymaj 3 s przycisk DOWNLOAD na płytce albo "Kalibracja przycisków LCD" w panelu
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace lcd {

enum Klawisz : int { LEWO, PRAWO, GORA, DOL, SRODEK, NIC, SERWIS };  // SERWIS = środek przez 5 s
static const int KLAWISZY = 5;
static const char *const KLAWISZ_TXT[KLAWISZY] = {"LEWO", "PRAWO", "GORA", "DOL", "SRODEK"};
static const int SZER = 20, WIERSZY = 4;

struct KalUst {
  uint32_t magic;
  float v[KLAWISZY + 1];  // napięcie każdego przycisku, ostatnie = nic nie wciśnięte
};
static const uint32_t KAL_MAGIC = 0x4B4C5731;  // "KLW1"

inline std::string tekst(const char *f, ...) __attribute__((format(printf, 1, 2)));
inline std::string tekst(const char *f, ...) {
  char b[48];
  va_list a;
  va_start(a, f);
  vsnprintf(b, sizeof(b), f, a);
  va_end(a);
  return b;
}
// "Nazwa        wartosc" na całą szerokość
inline std::string dwa(const std::string &l, const std::string &p, int szer = SZER - 1) {
  const int odstep = szer - (int) l.size() - (int) p.size();
  return odstep > 0 ? l + std::string(odstep, ' ') + p : (l + " " + p).substr(0, szer);
}

// górny wiersz ekranu głównego: tryb, wersja programu i godzina; gdy nie mieszczą się razem,
// wersja i godzina zmieniają się co 3 sekundy
inline std::string gora(const std::string &tryb, const std::string &wersja, const std::string &godz, uint32_t ms) {
  if ((int) (tryb.size() + wersja.size() + godz.size()) + 2 <= SZER) return dwa(tryb, wersja + " " + godz, SZER);
  return dwa(tryb, ms / 3000 % 2 ? wersja : godz, SZER);
}

// pomiar na pierwszej KC868-A16 (23.12.2026): lewo, prawo, góra, dół, środek, puszczone
static const float DOMYSLNE[KLAWISZY + 1] = {0.732f, 1.405f, 2.151f, 0.142f, 2.975f, 3.191f};

class Klawiatura {
 public:
  KalUst u{};
  std::function<void(const KalUst &)> zapisz;
  std::function<void(const std::string &)> log;
  float teraz = NAN;  // ostatni odczyt

  bool skalibrowana() const { return u.magic == KAL_MAGIC; }
  bool kalibruje() const { return krok_ >= 0; }

  Klawisz rozpoznaj(float x) const {
    const float *v = skalibrowana() ? u.v : DOMYSLNE;
    int naj = NIC;
    for (int i = 0; i <= KLAWISZY; i++)
      if (fabsf(x - v[i]) < fabsf(x - v[naj])) naj = i;
    return (Klawisz) naj;
  }

  // co ok. 60 ms; zwraca przycisk w chwili wciśnięcia (góra i dół powtarzają się po przytrzymaniu)
  Klawisz probka(float x, uint32_t ms) {
    teraz = x;
    if (std::isnan(x)) return NIC;
    if (kalibruje()) {
      kalibruj_(x, ms);
      return NIC;
    }
    const Klawisz k = rozpoznaj(x);
    const bool pewny = k == poprz_;
    poprz_ = k;
    if (!pewny || (!gotowa_ && k != NIC)) return NIC;  // po starcie najpierw puszczona klawiatura
    gotowa_ = true;
    if (k != wybrany_) {
      const bool krotko = wybrany_ == SRODEK && k == NIC && !serwis_ && ms - od_ < 2000;
      wybrany_ = k;
      od_ = ms;
      serwis_ = false;
      return krotko ? SRODEK : k == SRODEK ? NIC : k;  // środek działa po puszczeniu, bo może być długi
    }
    if (k == SRODEK && !serwis_ && ms - od_ >= 5000) {
      serwis_ = true;
      return SERWIS;
    }
    if ((k == GORA || k == DOL) && ms - od_ > 700) {
      od_ = ms - 500;  // dalej co 200 ms
      return k;
    }
    return NIC;
  }

  // sekundy do menu serwisowego, 0 = środek nie jest przytrzymany
  int do_serwisu(uint32_t ms) const {
    return wybrany_ == SRODEK && !serwis_ && ms - od_ >= 1500 && ms - od_ < 5000 ? 5 - (int) ((ms - od_) / 1000) : 0;
  }

  void zacznij(uint32_t ms) {
    krok_ = 0;
    puszczony_ = false;
    n_ = 0;
    zmiana_ = ms;
    uwaga_.clear();
    if (log) log("Kalibracja: start, nic nie naciskac");
  }
  void przerwij() {
    wybrany_ = NIC;
    krok_ = -1;
    gotowa_ = false;
  }

  // ekran kalibracji: 4 wiersze
  void ekran(std::string *w) const {
    w[0] = tekst("Kalibracja  %d / %d", krok_ > KLAWISZY ? KLAWISZY : krok_, KLAWISZY);
    if (krok_ == 0) w[1] = "Nic nie naciskaj...";
    else if (krok_ > KLAWISZY) w[1] = "Gotowe, zapisane";
    else if (!puszczony_) w[1] = "Pusc przycisk";
    else w[1] = std::string("Nacisnij: ") + KLAWISZ_TXT[krok_ - 1];
    w[2] = uwaga_;
    w[3] = tekst("Napiecie %.2f V", teraz);
  }

 private:
  static constexpr float ODSTEP = 0.10f;  // tyle musi się różnić każdy przycisk od innych

  void kalibruj_(float x, uint32_t ms) {
    if (krok_ > KLAWISZY) {
      if (ms - zmiana_ > 3000) przerwij();
      return;
    }
    if (ms - zmiana_ > 45000) {
      if (log) log("Kalibracja przerwana: 45 s bez przycisku, zostaja poprzednie ustawienia");
      przerwij();
      return;
    }
    // średnia z odczytów, które stoją w miejscu
    if (n_ == 0 || fabsf(x - suma_ / n_) > 0.05f) {
      suma_ = x;
      n_ = 1;
      return;
    }
    suma_ += x;
    n_++;
    const float sr = suma_ / n_;
    if (krok_ == 0) {
      if (n_ < 20) return;
      nowe_.v[KLAWISZY] = sr;
      if (log) log(tekst("Kalibracja: puszczone = %.3f V", sr));
      puszczony_ = true;
      nastepny_(ms);
      return;
    }
    const bool wolny = fabsf(sr - nowe_.v[KLAWISZY]) < ODSTEP;
    if (!puszczony_) {
      if (wolny && n_ >= 4) puszczony_ = true, n_ = 0;
      return;
    }
    if (wolny || n_ < 6) return;
    for (int i = 0; i < krok_ - 1; i++)
      if (fabsf(sr - nowe_.v[i]) < ODSTEP) {
        uwaga_ = std::string("To juz bylo: ") + KLAWISZ_TXT[i];
        puszczony_ = false;
        n_ = 0;
        return;
      }
    nowe_.v[krok_ - 1] = sr;
    uwaga_ = tekst("%s = %.2f V", KLAWISZ_TXT[krok_ - 1], sr);
    if (log) log(tekst("Kalibracja: %s = %.3f V", KLAWISZ_TXT[krok_ - 1], sr));
    puszczony_ = false;
    nastepny_(ms);
    if (krok_ > KLAWISZY) {
      nowe_.magic = KAL_MAGIC;
      u = nowe_;
      if (zapisz) zapisz(u);
      if (log) log("Kalibracja zapisana");
    }
  }
  void nastepny_(uint32_t ms) {
    krok_++;
    n_ = 0;
    zmiana_ = ms;
  }

  KalUst nowe_{};
  std::string uwaga_;
  int krok_ = -1, n_ = 0;
  float suma_ = 0;
  bool puszczony_ = false, gotowa_ = false, serwis_ = false;
  uint32_t zmiana_ = 0, od_ = 0;
  Klawisz poprz_ = NIC, wybrany_ = NIC;
};

struct Strona {
  std::string tytul;                                 // pusty = cztery własne wiersze, bez przewijania
  std::function<std::vector<std::string>()> tresc;
  std::function<void()> srodek;                      // środek na tej stronie; brak = powrót na główną
};
struct Opcja {
  std::string nazwa;
  std::function<std::string()> wartosc;
  std::function<void(int)> zmien;                    // góra = +1, dół = -1
  std::function<void()> wykonaj;                     // zamiast zmiany: środek uruchamia
  std::function<void(bool)> koniec;                  // po zmianie: true = zatwierdzone środkiem, false = porzucone
};

class Menu {
 public:
  std::vector<Strona> strony;                        // strona 0 = główna
  std::vector<Opcja> opcje;                          // ostatnia strona
  std::vector<Opcja> serwis;                         // to samo po przytrzymaniu środka przez 5 s
  // środek na stronie głównej: wybór (np. biegu), zatwierdzany środkiem
  std::function<int()> wybor_teraz;
  std::function<std::string(int)> wybor_txt;
  std::function<void(int)> wybor_ustaw;
  int wyborow = 0;

  // podmenu (np. lista pilotów): lewo / prawo = powrot, a gdy pusty, koniec podmenu
  void otworz(const std::string &tytul, const std::vector<Opcja> &o, const std::function<void()> &powrot) {
    pod_ = o;
    pod_tytul_ = tytul;
    pod_powrot_ = powrot;
    w_pod_ = true;
    w_serwisie_ = false;
    poz_ = 0;
    stan_ = OPCJE;
  }

  int stron() const { return (int) strony.size() + 1; }
  void nastepna() {
    if (stan_ == ZMIANA) koniec_zmiany_(false);
    idz_(1);
  }

  void klawisz(Klawisz k, uint32_t ms) {
    if (k == NIC) return;
    ost_ = ms;
    if (k == SERWIS) {
      if (stan_ == ZMIANA) koniec_zmiany_(false);
      zamknij_pod_();
      w_serwisie_ = true;
      nr_ = (int) strony.size();
      poz_ = przewin_ = 0;
      stan_ = OPCJE;
      return;
    }
    const int ruch = k == GORA ? 1 : k == DOL ? -1 : 0;
    if (stan_ == WYBOR) {
      if (ruch) wybor_ = (wybor_ + ruch + wyborow) % wyborow;
      else if (k == SRODEK) wybor_ustaw(wybor_), stan_ = STRONY;
      else stan_ = STRONY;  // lewo / prawo = bez zmiany
      return;
    }
    if (stan_ == ZMIANA) {
      if (ruch) lista()[poz_].zmien(ruch);
      else koniec_zmiany_(k == SRODEK);
      return;
    }
    if (stan_ == OPCJE) {
      if (ruch) poz_ = (poz_ - ruch + (int) lista().size()) % (int) lista().size();
      else if (k == SRODEK && lista()[poz_].wykonaj) {
        const auto f = lista()[poz_].wykonaj;  // kopia: może otworzyć inne podmenu
        f();
      }
      else if (k == SRODEK) stan_ = ZMIANA;
      else if (w_pod_ && pod_powrot_) {
        const auto f = pod_powrot_;
        f();
      } else wyjdz_();
      return;
    }
    if (k == LEWO) idz_(-1);
    if (k == PRAWO) idz_(1);
    if (ruch) przewin_ -= ruch;  // granice pilnuje ekran()
    if (k == SRODEK) {
      if (nr_ == 0 && wyborow) wybor_ = wybor_teraz(), stan_ = WYBOR;
      else if (na_opcjach_()) stan_ = OPCJE;
      else if (strony[nr_].srodek) strony[nr_].srodek();
      else nr_ = przewin_ = 0;
    }
  }
  // 60 s bez przycisku: koniec wyboru i zmian (strona zostaje)
  void tick(uint32_t ms) {
    if (stan_ == STRONY || ms - ost_ <= 60000) return;
    if (stan_ == ZMIANA) koniec_zmiany_(false);
    wyjdz_();
  }

  void ekran(std::string *w) {
    for (int i = 0; i < WIERSZY; i++) w[i].clear();
    if (stan_ == WYBOR) {
      w[0] = "Wybierz (gora / dol)";
      w[1] = "  > " + wybor_txt(wybor_) + " <";
      w[2] = "srodek = zatwierdz";
      w[3] = "lewo   = bez zmiany";
      return;
    }
    if (w_pod_ || na_opcjach_()) return ekran_opcji_(w);
    const std::vector<std::string> t = strony[nr_].tresc();
    if (strony[nr_].tytul.empty()) {
      przewin_ = 0;
      for (int i = 0; i < WIERSZY && i < (int) t.size(); i++) w[i] = t[i].substr(0, SZER);
      return;
    }
    naglowek_(w, strony[nr_].tytul);
    const int maks = std::max(0, (int) t.size() - 3);
    przewin_ = std::min(std::max(przewin_, 0), maks);
    lista_(w, t, przewin_);
  }

 private:
  enum { STRONY, OPCJE, ZMIANA, WYBOR } stan_ = STRONY;
  void koniec_zmiany_(bool ok) {
    stan_ = OPCJE;
    if (lista()[poz_].koniec) lista()[poz_].koniec(ok);
  }
  std::vector<Opcja> &lista() { return w_pod_ ? pod_ : w_serwisie_ ? serwis : opcje; }
  void zamknij_pod_() {
    w_pod_ = false;
    pod_.clear();
    pod_powrot_ = nullptr;
  }
  void wyjdz_() {
    zamknij_pod_();
    stan_ = STRONY;
    if (w_serwisie_) w_serwisie_ = false, nr_ = 0;
    poz_ = 0;
  }
  bool na_opcjach_() const { return nr_ == (int) strony.size(); }
  void idz_(int o) {
    nr_ = (nr_ + o + stron()) % stron();
    przewin_ = 0;
    stan_ = STRONY;
    zamknij_pod_();
    w_serwisie_ = false;
    poz_ = 0;
  }
  void naglowek_(std::string *w, const std::string &t) { w[0] = dwa(t, tekst("%d/%d", nr_ + 1, stron()), SZER); }
  static void lista_(std::string *w, const std::vector<std::string> &t, int od) {
    for (int i = 0; i < 3 && od + i < (int) t.size(); i++) {
      std::string s = t[od + i].substr(0, SZER - 1);
      const bool wyzej = i == 0 && od > 0, nizej = i == 2 && od + 3 < (int) t.size();
      if (wyzej || nizej) {
        s.resize(SZER - 1, ' ');
        s += wyzej ? '^' : 'v';
      }
      w[i + 1] = s;
    }
  }
  void ekran_opcji_(std::string *w) {
    if (w_pod_) w[0] = stan_ == ZMIANA ? "Zmien: gora/dol" : pod_tytul_;
    else if (w_serwisie_) w[0] = stan_ == ZMIANA ? "SERWIS: gora/dol" : "SERWIS";
    else naglowek_(w, stan_ == STRONY ? "Opcje: srodek" : stan_ == ZMIANA ? "Zmien: gora/dol" : "Opcje");
    std::vector<std::string> t;
    const auto &o = lista();
    for (int i = 0; i < (int) o.size(); i++) {
      const char *znak = stan_ == STRONY || i != poz_ ? " " : stan_ == ZMIANA ? "*" : ">";
      t.push_back(dwa(znak + o[i].nazwa, o[i].wartosc ? o[i].wartosc() : ""));
    }
    lista_(w, t, stan_ == STRONY ? 0 : std::min(std::max(poz_ - 1, 0), std::max(0, (int) t.size() - 3)));
  }

  int nr_ = 0, przewin_ = 0, poz_ = 0, wybor_ = 0;
  bool w_serwisie_ = false, w_pod_ = false;
  std::vector<Opcja> pod_;
  std::string pod_tytul_;
  std::function<void()> pod_powrot_;
  uint32_t ost_ = 0;
};

inline Klawiatura klawiatura;
inline Menu menu;

}  // namespace lcd
