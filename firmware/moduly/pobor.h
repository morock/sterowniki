// =====================================================================
//  Pełny test poboru prądu (v0.54): Bateria -> Pelny test poboru
//
//  Moduł po kolei wyłącza i włącza swoje części, a INA mierzy prąd z baterii. Udział części to różnica
//  dwóch pomiarów. Na końcu moduł naprawdę zasypia na 20 s i wynik snu odczytuje po obudzeniu,
//  dlatego reszta wyników czeka w pamięci modułu. Tu jest sama logika: test narzedzia/test_pobor.cpp.
//  Wykonanie (ekran, Wi-Fi, karta...) w kociol.yaml, sen w bateria.h.
// =====================================================================
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include "jezyk.h"

namespace kolaj {

enum PoborEtap : int8_t { P_EKRAN100, P_EKRAN50, P_EKRAN10, P_CIEMNY, P_LCD, P_NADAJE, P_OSZCZEDNE, P_BEZ_WIFI, P_PROCESOR, P_KARTA, P_DIODA, P_GLOSNIK, P_BEZ_KARTY, P_LEKKI, P_GLEBOKI, P_ILE };
static const char *const POBOR_TXT[P_ILE] = {"ekran 100%", "ekran 50%", "ekran 10%", "ekran zgaszony", "wyswietlacz uspiony", "Wi-Fi wysyla", "oszczedne Wi-Fi",
                                             "bez Wi-Fi", "procesor zajety", "karta SD", "dioda", "glosnik", "karta SD wylaczona", "lekki sen", "gleboki sen"};

struct PoborWynik {  // zapis w NVS; NAN = nie zmierzone
  uint32_t magic, czas;
  float ma[P_ILE];
};

class PelnyTest {
 public:
  static const uint32_t MAGIC = 0x50424F31, ETAP = 9000, USTALA = 4000;
  static const int SEN_S = 20;
  // miernik w innym module: oba sny razem krócej niż ok. 32 s, bo przetwornica przy baterii (35r) odcina wtedy prąd i moduł nie wstaje
  static const int ZEWN_LEKKI_S = 12, ZEWN_GLEBOKI_S = 16;
  enum Koniec { TRWA, NASTEPNY, DOTYK, LADOWARKA };
  PoborWynik w{};
  int etap = -1;
  uint32_t zewn = 0;  // v0.86: prąd mierzy inny moduł; długość etapu w ms, 0 = własny miernik

  void start(uint32_t ms, uint32_t zewn_ms = 0) {
    zewn = zewn_ms;
    w.magic = MAGIC;
    w.czas = 0;
    for (float &x : w.ma) x = NAN;
    od_ = start_ = ms;
    etap = 0;
    suma_ = 0;
    ile_ = bez_ = 0;
  }
  bool trwa() const { return etap >= 0; }
  uint32_t w_etapie(uint32_t ms) const { return ms - od_; }
  int zostalo_s(uint32_t ms) const { return trwa() ? (int) ((P_LEKKI - etap) * ((zewn ? zewn : ETAP) / 1000) + (zewn ? ZEWN_LEKKI_S + ZEWN_GLEBOKI_S : 4 + SEN_S)) - (int) ((ms - od_) / 1000) : 0; }
  // co sekundę; NASTEPNY = etap właśnie się zmienił. Lekki sen mierzy wywołujący (wpisz), głęboki czeka do przebudzenia.
  Koniec tick(uint32_t ms, uint32_t bezczynny, float i, bool jest_karta) {
    if (!trwa() || etap >= P_LEKKI) return TRWA;
    if (ms - start_ > 3000 && bezczynny + 1500 < ms - start_) return etap = -1, DOTYK;
    bez_ = !zewn && (std::isnan(i) || i < 3) ? bez_ + 1 : 0;  // pojedynczy zły odczyt nie przerywa
    if (bez_ >= 3) return etap = -1, LADOWARKA;
    if (!zewn && ms - od_ >= USTALA && !bez_) suma_ += i, ile_++;
    if (ms - od_ < (zewn ? zewn : ETAP)) return TRWA;
    wpisz(ms, ile_ ? suma_ / ile_ : NAN);
    if ((etap == P_KARTA || etap == P_BEZ_KARTY) && !jest_karta) etap++;
    return NASTEPNY;
  }
  void wpisz(uint32_t ms, float ma) {
    w.ma[etap++] = ma;
    od_ = ms;
    suma_ = 0;
    ile_ = 0;
  }
  // ile bierze część: różnica dwóch pomiarów, NAN = nie wiadomo
  float czesc(int wl, int wyl) const { return w.ma[wl] - w.ma[wyl]; }

  // każda linia: część, ile mA dokłada i co to właściwie było
  std::string opis(float mah, std::string (*czas)(int)) const {
    if (w.magic != MAGIC || !w.czas) return "";
    std::string t = TL("CALY MODUL, czas na pelnej baterii");
    auto linia = [&](const char *n, float x, const char *co) {
      if (std::isnan(x)) return false;
      char b[24];
      snprintf(b, sizeof(b), fabsf(x) < 20 ? ": %.1f mA" : ": %.0f mA", x);
      t += std::string("\n") + TL(n) + b;
      if (co) t += std::string("\n   ") + TL(co);
      return true;
    };
    static const int CALE[] = {P_EKRAN100, P_EKRAN10, P_CIEMNY, P_BEZ_WIFI, P_LEKKI, P_GLEBOKI};
    for (int k : CALE)
      if (linia(k == P_BEZ_WIFI ? "bez ekranu i Wi-Fi" : POBOR_TXT[k], w.ma[k], nullptr) && mah > 0 && w.ma[k] > 0.3f) t += ", " + czas((int) (mah / w.ma[k] * 60));
    t += std::string("\n\n") + TL("CZESCI, ile dokladaja");
    linia("podswietlenie 100%", czesc(P_EKRAN100, P_CIEMNY), "diody za ekranem, pelna jasnosc");
    linia("podswietlenie 50%", czesc(P_EKRAN50, P_CIEMNY), nullptr);
    linia("podswietlenie 10%", czesc(P_EKRAN10, P_CIEMNY), nullptr);
    linia("sterownik ekranu", czesc(P_CIEMNY, P_LCD), "sam obraz, bez podswietlenia");
    linia("Wi-Fi, gdy wysyla", czesc(P_NADAJE, P_BEZ_WIFI), "dane bez przerwy, najgorszy przypadek");
    linia("Wi-Fi zwykle", czesc(P_LCD, P_BEZ_WIFI), "polaczone, prawie nic nie wysyla");
    linia("Wi-Fi oszczedne", czesc(P_OSZCZEDNE, P_BEZ_WIFI), "odzywa sie rzadziej");
    linia("procesor i program", czesc(P_BEZ_WIFI, P_LEKKI), "zwykla praca, bez ekranu i Wi-Fi");
    linia("procesor zajety w pelni", czesc(P_PROCESOR, P_BEZ_WIFI), "tyle dochodzi, gdy licza oba rdzenie");
    linia("karta SD, gdy zapisuje", czesc(P_KARTA, P_BEZ_WIFI), nullptr);
    linia("karta SD bez zapisu", czesc(P_BEZ_WIFI, P_BEZ_KARTY), "roznica po odlaczeniu karty w programie, zasilanie zostaje");
    linia("dioda RGB", czesc(P_DIODA, P_BEZ_WIFI), "wszystkie trzy kolory naraz");
    linia("glosnik, gdy gra", czesc(P_GLOSNIK, P_BEZ_WIFI), "wzmacniacz z cicha melodia");
    linia("reszta plytki", w.ma[P_GLEBOKI], "zostaje w glebokim snie, tylko razem: stabilizator 3,3 V, USB CH340, wzmacniacz, uklad dotyku, INA z dioda, karta SD");
    return t;
  }

 private:
  uint32_t od_ = 0, start_ = 0;
  float suma_ = 0;
  int ile_ = 0, bez_ = 0;
};
inline PelnyTest pobor;

}  // namespace kolaj
