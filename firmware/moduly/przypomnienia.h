// =====================================================================
//  Przypomnienia domowe (v0.39): śmieci, filtry rekuperatora, popiół, przegląd komina
//
//  Pyta moduł, na którym przypomnienie jest włączone; okno pojawia się na wszystkich modułach
//  (wiadomosci.h). Śmieci: wieczorem w przeddzień odbioru, bez pytania. Reszta: "Zrobione?" co ustaloną
//  liczbę dni; "Tak" liczy od nowa, a "Nie" albo brak odpowiedzi pyta znowu następnego dnia.
//  Dni są numerami od 1970 (czas lokalny). Sama logika. Test: narzedzia/test_przypomnienia.cpp
// =====================================================================
#pragma once
#include "jezyk.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace kolaj {

enum PrzypCo { PR_FILTRY, PR_POPIOL, PR_KOMIN, PR_ILE };
static const char *const PR_NAZWA[PR_ILE] = {"Filtry rekuperatora", "Popiol", "Przeglad komina"};
static const char *const PR_PYTANIE[PR_ILE] = {"Czas wymienic filtry rekuperatora. Zrobione?", "Czas wyniesc popiol. Zrobione?",
                                               "Czas na przeglad komina. Zrobione?"};
static const int PR_OPCJI = 9;
static const uint16_t PR_DNI[PR_OPCJI] = {0, 2, 3, 5, 7, 30, 90, 180, 365};
static const char *const PR_DNI_TXT[PR_OPCJI] = {"NIE", "2 dni", "3 dni", "5 dni", "tydzien", "miesiac", "3 miesiace", "pol roku", "rok"};
static const char *const PR_DZIEN[8] = {"NIE", "poniedzialek", "wtorek", "sroda", "czwartek", "piatek", "sobota", "niedziela"};

struct PrzypUst {
  uint32_t magic;
  uint8_t godz;               // o której przypominać
  uint8_t smieci, co_tyg;     // dzień odbioru 0 = wyłączone, 1 = poniedziałek; co ile tygodni (1-4)
  uint8_t co[PR_ILE];         // numer z PR_DNI
  uint8_t rez[2];
  int32_t kotwica;            // tydzień, w którym na pewno jest odbiór
  int32_t smieci_ost;         // dzień ostatniego przypomnienia
  int32_t zrobione[PR_ILE], pytane[PR_ILE];
};

class Przypomnienia {
 public:
  static const uint32_t MAGIC = 0x50525A31;  // "PRZ1"
  static const int OKNO_H = 3;               // moduł włączony później niż 3 godziny po czasie czeka do jutra
  PrzypUst u{MAGIC, 18, 0, 1, {0, 0, 0}, {0, 0}, 0, 0, {0, 0, 0}, {0, 0, 0}};
  int zmiana = 0;     // za ile sekund zapisać ustawienia
  int32_t dzis = 0;   // 0 = moduł nie zna daty

  static int tydzien_dnia(int32_t d) { return (int) (((d + 3) % 7 + 7) % 7); }  // 0 = poniedziałek
  static int32_t tydzien(int32_t d) { return (d + 3) / 7; }

  // najbliższy odbiór śmieci (także dzisiaj); 0 = wyłączone albo nieznana data
  int32_t odbior(int32_t od) const {
    if (!u.smieci || !od) return 0;
    int32_t d = od + (u.smieci - 1 - tydzien_dnia(od) + 7) % 7;
    const int co = u.co_tyg < 1 ? 1 : u.co_tyg;
    for (int i = 0; i < co; i++, d += 7)
      if (((tydzien(d) - u.kotwica) % co + co) % co == 0) return d;
    return 0;
  }
  void ustaw_dzien(int v) {
    u.smieci = v;
    u.kotwica = 0;
    przesun(0);
  }
  void ustaw_co(int v) {
    u.co_tyg = v < 1 ? 1 : v > 4 ? 4 : v;
    przesun(0);
  }
  // odbiór za n tygodni od najbliższego takiego dnia
  void przesun(int n) {
    if (u.smieci && dzis) u.kotwica = tydzien(dzis + (u.smieci - 1 - tydzien_dnia(dzis) + 7) % 7) + n;
    zmiana = 3;
  }
  int przesuniecie() const {
    const int32_t d = odbior(dzis);
    return d ? (d - dzis) / 7 : 0;
  }
  void ustaw(int i, int v) {
    if (!u.co[i] && v) u.zrobione[i] = dzis;
    u.co[i] = v;
    zmiana = 3;
  }
  void zrobione(int i) {
    u.zrobione[i] = dzis;
    zmiana = 1;
  }
  // ile dni do terminu (ujemne = po terminie)
  int za_ile(int i) const { return u.zrobione[i] + PR_DNI[u.co[i] % PR_OPCJI] - dzis; }
  std::string opis(int i) const {
    if (!u.co[i]) return TL("wylaczone");
    if (!dzis || !u.zrobione[i]) return "--";
    const int n = za_ile(i);
    char t[32];
    if (n <= 0) return n ? TL("po terminie") : TL("dzis");
    snprintf(t, sizeof(t), n == 1 ? TL("jutro") : TL("za %d dni"), n);
    return t;
  }

  // co sekundę; najwyżej jedno okno naraz. pytanie = przyciski Tak / Nie. false = nic do pokazania
  bool sprawdz(int32_t dzien, int godzina, std::string &tekst, bool &pytanie, int &ktore) {
    dzis = dzien;
    if (!dzis) return false;
    for (int i = 0; i < PR_ILE; i++)  // włączone, zanim moduł poznał datę
      if (u.co[i] && !u.zrobione[i]) u.zrobione[i] = dzis, zmiana = 3;
    if (godzina < u.godz || godzina >= u.godz + OKNO_H) return false;
    if (u.smieci && u.smieci_ost != dzis && odbior(dzis + 1) == dzis + 1) {
      tekst = std::string(TL("Jutro (")) + TL(PR_DZIEN[u.smieci % 8]) + TL(") odbior smieci. Wystaw kosz.");
      pytanie = false;
      ktore = -1;
      return true;
    }
    for (int i = 0; i < PR_ILE; i++)
      if (u.co[i] && u.pytane[i] != dzis && za_ile(i) <= 0) {
        tekst = PR_PYTANIE[i];
        pytanie = true;
        ktore = i;
        return true;
      }
    return false;
  }
  // wiadomość przyjęta do wysłania
  void wyslane(int ktore) {
    if (ktore < 0) u.smieci_ost = dzis;
    else u.pytane[ktore] = dzis;
    zmiana = 1;
  }
  // odpowiedź na wiadomość z tego modułu
  void odpowiedz(const std::string &tekst, bool tak) {
    if (!tak) return;
    for (int i = 0; i < PR_ILE; i++)
      if (tekst == PR_PYTANIE[i]) zrobione(i);
  }
};
inline Przypomnienia przyp;

// ---------------------------------------------------------------------
//  Koszt ogrzewania: ostatnie 7 pełnych dni i 7 wcześniejszych
// ---------------------------------------------------------------------
// średnia temperatura doby na dworze z prognozy, zapisywana codziennie przez moduł kotła
struct PogodaDni {
  uint32_t magic;
  int32_t nr[16];
  int8_t t[16];
  static const uint32_t MAGIC = 0x54445731;
  void dodaj(int32_t d, float sr) {
    nr[d & 15] = d;
    t[d & 15] = (int8_t) lroundf(sr);
  }
  bool jest(int32_t d) const { return d > 0 && nr[d & 15] == d; }
};
inline PogodaDni pog_dni{};

// stopniodni: o ile stopni trzeba było ogrzać dom (do 20), razem z n dni; NAN = brak pogody z któregoś dnia
inline float stopniodni(const PogodaDni &p, int32_t od, int n) {
  float s = 0;
  for (int i = 0; i < n; i++) {
    if (!p.jest(od + i)) return NAN;
    s += p.t[(od + i) & 15] < 19 ? 20 - p.t[(od + i) & 15] : 1;
  }
  return s;
}
// kg7 / kg14 = zużycie z ostatnich 7 pełnych dni i z 7 wcześniejszych (NAN = za mało danych)
inline std::string koszt_tygodnia(float kg7, float kg14, float zl_kg, float sd7, float sd14) {
  if (std::isnan(kg7)) return "";
  char t[96];
  std::string s;
  if (std::isnan(zl_kg)) snprintf(t, sizeof(t), TL("Ostatnie 7 dni: %.0f kg"), kg7);
  else snprintf(t, sizeof(t), TL("Ostatnie 7 dni: %.0f kg = %.0f zl"), kg7, kg7 * zl_kg);
  s = t;
  if (std::isnan(kg14) || kg14 < 1) return s;
  auto zmiana = [&t](float x) {
    const int p = (int) lroundf((x - 1) * 100);
    if (!p) return std::string(TL("tyle samo"));
    snprintf(t, sizeof(t), "%d%% %s", p < 0 ? -p : p, p < 0 ? TL("mniej") : TL("wiecej"));
    return std::string(t);
  };
  s += TL("\nw porownaniu z poprzednim tygodniem: ") + zmiana(kg7 / kg14);
  if (!std::isnan(sd7) && !std::isnan(sd14) && sd7 > 0 && sd14 > 0) s += TL("\nprzy takiej samej pogodzie: ") + zmiana(kg7 / sd7 / (kg14 / sd14));
  return s;
}

// ---------------------------------------------------------------------
//  Tryb dla dzieci: co na siebie włożyć (z prognozy na dziś)
// ---------------------------------------------------------------------
inline std::string ubranie(float teraz, float mx, int kod, int opad) {
  if (std::isnan(teraz)) return "";
  const bool snieg = (kod >= 71 && kod <= 77) || kod == 85 || kod == 86;
  const bool deszcz = !snieg && ((kod >= 51 && kod <= 82) || kod >= 95 || opad >= 60);
  const float t = std::isnan(mx) ? teraz : (teraz + mx) / 2;
  std::string s = t < 0 ? TL("Zaloz czapke, szalik i rekawiczki") : t < 8 ? TL("Zaloz czapke i ciepla kurtke") : t < 15 ? TL("Zaloz kurtke") : t < 21 ? TL("Wez bluze") : TL("Cieplo, wystarczy koszulka");
  if (snieg) s += TL(". Bedzie snieg!");
  else if (deszcz) s += t < 21 ? TL(". Wez parasol") : TL(". Moze padac, wez parasol");
  return s;
}

}  // namespace kolaj
