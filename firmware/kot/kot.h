// =====================================================================
//  Sterownik kota - logika (bez ESPHome, testowana na komputerze: narzedzia/test_kot.cpp)
//
//  Trzy serwa prowadzą kropkę lasera po podłodze. Kolejność ustawiania:
//    1. Granice: każdym serwem osobno dojeżdża się do skrajnych położeń i zapisuje MIN i MAX.
//    2. Pole: kropkę prowadzi się do czterech rogów pola (po kolei dookoła) i zapisuje każdy róg.
//    3. Obrys: kropka objeżdża brzeg pola, żeby człowiek zobaczył, czy wszędzie jest bezpiecznie.
//    4. Zabawa: losowe ruchy, tylko wewnątrz pola, z ograniczonym czasem.
//  Każdy róg to komplet trzech położeń serw. Punkt pola (u, v od 0 do 1) jest mieszaniną czterech rogów,
//  więc brzeg pokazany przy obrysie jest dokładnie tym, którego kropka nie przekroczy.
//
//  Laser gaśnie: po STOP, po czasie zabawy, po minucie bez poleceń w ruchu ręcznym, bez Wi-Fi i po restarcie.
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace kot {

static const int OSI = 3, ROGI = 4;
static const float US_MIN = 600, US_MAX = 2400, US_SRODEK = 1500;  // impuls serwa w mikrosekundach
static const uint32_t BEZ_POLECEN = 60000, BEZ_SIECI = 30000, BEZ_KALIBRACJI = 300000;

struct Dane {  // zapisywane w pamięci płytki
  float gran[OSI][2];
  float rog[ROGI][OSI];
  uint8_t sa_gran;  // bity: oś * 2 + (0 = min, 1 = max)
  uint8_t sa_rogi;
};

enum Tryb : uint8_t { STOI, RECZNY, OBRYS, ZABAWA };

class Kot {
 public:
  Dane d{};
  Tryb tryb = STOI;
  bool laser = false, kalibracja = false;
  float poz[OSI] = {US_SRODEK, US_SRODEK, US_SRODEK};
  bool czynne[OSI] = {};  // serwo dostaje sygnał dopiero od pierwszego polecenia
  int szybkosc = 4;       // 1..10
  int minuty = 10;
  std::string komunikat = "Gotowy";
  bool zapisz = false;    // dane się zmieniły
  uint32_t (*los)() = nullptr;

  bool granice_ok() const { return d.sa_gran == 0x3F; }
  bool pole_ok() const { return granice_ok() && d.sa_rogi == 0x0F; }

  // dane z pamięci: uszkodzone albo spoza zakresu = brak kalibracji
  void wczytaj(const Dane &x) {
    d = x;
    bool ok = !(d.sa_gran & ~0x3F) && !(d.sa_rogi & ~0x0F);
    for (int o = 0; o < OSI; o++)
      for (int k = 0; k < 2; k++)
        if (d.sa_gran >> (o * 2 + k) & 1) ok = ok && w_zakresie_(d.gran[o][k], US_MIN, US_MAX);
    for (int o = 0; ok && o < OSI; o++)
      if ((d.sa_gran >> (o * 2) & 3) == 3) ok = d.gran[o][0] < d.gran[o][1];
    for (int r = 0; ok && r < ROGI; r++)
      if (d.sa_rogi >> r & 1)
        for (int o = 0; o < OSI; o++) ok = ok && w_zakresie_(d.rog[r][o], dol_(o), gora_(o));
    if (!ok) d = Dane{};
  }

  void ustaw_kalibracje(bool t, uint32_t ms) {
    if (t) stop("Kalibracja granic");
    else if (kalibracja) laser = false, komunikat = granice_ok() ? "Granice gotowe, teraz rogi pola" : "Brakuje granic: " + braki_();
    kalibracja = t;
    ostatnie_ = ms;
  }

  // ruch ręczny jednym serwem
  void rusz(int o, float us, uint32_t ms) {
    if (o < 0 || o >= OSI || !std::isfinite(us)) return;
    if (tryb == ZABAWA || tryb == OBRYS) stop("Ruch reczny");
    tryb = RECZNY;
    ostatnie_ = ms;
    if (!czynne[o]) {  // pierwszy sygnał: serwo samo dojedzie do zapamiętanego położenia
      czynne[o] = true;
      poz[o] = ogranicz_(o, poz[o]);
      komunikat = "Serwo " + std::to_string(o + 1) + " wlaczone";
      return;
    }
    const float cel = ogranicz_(o, poz[o] + us);
    komunikat = std::fabs(cel - poz[o] - us) > 0.5f ? "Serwo " + std::to_string(o + 1) + ": dalej nie wolno (granica)"
                                                    : "Serwo " + std::to_string(o + 1) + ": " + std::to_string((int) std::lround(cel)) + " us";
    poz[o] = cel;
  }

  // ustawienie serwa na podaną pozycję (suwak); granice obowiązują jak przy ruchu krokami
  void ustaw(int o, float us, uint32_t ms) {
    if (o < 0 || o >= OSI || !std::isfinite(us)) return;
    if (tryb == ZABAWA || tryb == OBRYS) stop("Ruch reczny");
    tryb = RECZNY;
    ostatnie_ = ms;
    czynne[o] = true;
    poz[o] = ogranicz_(o, us);
    komunikat = std::fabs(poz[o] - us) > 0.5f ? "Serwo " + std::to_string(o + 1) + ": dalej nie wolno (granica)"
                                              : "Serwo " + std::to_string(o + 1) + ": " + std::to_string((int) std::lround(poz[o])) + " us";
  }

  bool zapisz_granice(int o, int k, uint32_t ms) {
    ostatnie_ = ms;
    if (o < 0 || o >= OSI) return false;
    if (!kalibracja) return blad_("Najpierw wlacz kalibracje granic");
    if (!czynne[o]) return blad_("Najpierw rusz tym serwem");
    const int bit = o * 2 + k, drugi = o * 2 + 1 - k;
    if (d.sa_gran >> drugi & 1) {
      const float roznica = k ? poz[o] - d.gran[o][0] : d.gran[o][1] - poz[o];
      if (roznica < 20) return blad_("MIN musi byc mniejsze niz MAX");
    }
    d.gran[o][k] = poz[o];
    d.sa_gran |= 1 << bit;
    for (int r = 0; r < ROGI; r++)  // róg poza nową granicą trzeba ustawić jeszcze raz
      if (k ? d.rog[r][o] > poz[o] : d.rog[r][o] < poz[o]) d.sa_rogi &= ~(1 << r);
    zapisz = true;
    komunikat = "Serwo " + std::to_string(o + 1) + (k ? ": zapisane MAX" : ": zapisane MIN");
    return true;
  }

  bool zapisz_rog(int r, uint32_t ms) {
    ostatnie_ = ms;
    if (r < 0 || r >= ROGI) return false;
    if (kalibracja) return blad_("Najpierw wylacz kalibracje granic");
    if (!granice_ok()) return blad_("Najpierw granice: " + braki_());
    if (tryb != RECZNY) return blad_("Najpierw ustaw kropke recznie");
    for (bool c : czynne)
      if (!c) return blad_("Najpierw rusz kazdym serwem");
    for (int o = 0; o < OSI; o++) d.rog[r][o] = poz[o];
    d.sa_rogi |= 1 << r;
    zapisz = true;
    komunikat = "Zapisany punkt " + std::to_string(r + 1);
    return true;
  }

  void ustaw_laser(bool t, uint32_t ms) {
    if (!t) {
      if (tryb == ZABAWA || tryb == OBRYS) return stop("Zatrzymany");
      laser = false;
      return;
    }
    if (tryb == ZABAWA || tryb == OBRYS) return;
    tryb = RECZNY;
    ostatnie_ = ms;
    laser = true;
    komunikat = "Laser wlaczony";
  }

  bool obrysuj(uint32_t ms) { return zacznij_(OBRYS, ms); }
  bool baw_sie(uint32_t ms) { return zacznij_(ZABAWA, ms); }

  void stop(const std::string &powod) {
    tryb = STOI;
    laser = false;
    kalibracja = false;
    komunikat = powod;
  }

  // dwa naciśnięcia w 5 s, żeby nie skasować przypadkiem
  void skasuj(uint32_t ms) {
    if (!kasuj_ || ms - kasuj_ > 5000) {
      kasuj_ = ms ? ms : 1;
      komunikat = "Nacisnij jeszcze raz, zeby skasowac kalibracje";
      return;
    }
    kasuj_ = 0;
    d = Dane{};
    zapisz = true;
    stop("Kalibracja skasowana");
  }

  // co ok. 20 ms
  void krok(uint32_t ms, bool siec) {
    if (siec) siec_ = ms;
    if (tryb != STOI && ms - siec_ > BEZ_SIECI) return stop("Zatrzymany: brak Wi-Fi");
    if (kalibracja && ms - ostatnie_ > BEZ_KALIBRACJI) return stop("Kalibracja przerwana (5 min bez polecen)");
    if (tryb == RECZNY && ms - ostatnie_ > BEZ_POLECEN) {
      if (kalibracja) laser = false;  // kalibracja czeka dłużej, ale bez lasera
      else return stop("Zatrzymany (minuta bez polecen)");
    }
    if (tryb != OBRYS && tryb != ZABAWA) return;
    if (tryb == ZABAWA && ms - start_ >= (uint32_t) minuty * 60000) return stop("Koniec zabawy");
    if (ms - odc_start_ < dojazd_) return;  // serwa dojeżdżają na początek pola, laser jeszcze zgaszony
    if (dojazd_) dojazd_ = 0, laser = true, odc_start_ = ms;
    const float t = czas_ ? std::min(1.0f, (float) (ms - odc_start_) / czas_) : 1;
    const float g = tryb == OBRYS ? t : t * t * (3 - 2 * t);  // miękki start i hamowanie
    punkt(z_[0] + (do_[0] - z_[0]) * g, z_[1] + (do_[1] - z_[1]) * g, poz);
    if (ms - odc_start_ < czas_ + pauza_) return;
    if (tryb == OBRYS) {
      if (++bok_ > ROGI) return stop("Obrys zakonczony");
      odcinek_(ROGU[bok_ % ROGI], ROGU[bok_ % ROGI + ROGI], 0.25f, 300, ms);
    } else losuj_(ms);
  }

  // położenie serw dla punktu pola; u i v poza 0..1 są przycinane
  void punkt(float u, float v, float *p) const {
    u = std::clamp(u, 0.0f, 1.0f);
    v = std::clamp(v, 0.0f, 1.0f);
    for (int o = 0; o < OSI; o++) {
      const float a = d.rog[0][o] + (d.rog[1][o] - d.rog[0][o]) * u, b = d.rog[3][o] + (d.rog[2][o] - d.rog[3][o]) * u;
      p[o] = std::clamp(a + (b - a) * v, dol_(o), gora_(o));
    }
  }

  std::string opis_kalibracji() const {
    std::string s = granice_ok() ? "Granice: gotowe" : "Brakuje granic: " + braki_();
    s += ". Rogi:";
    for (int r = 0; r < ROGI; r++) s += " " + std::to_string(r + 1) + (d.sa_rogi >> r & 1 ? " jest" : " brak") + (r < ROGI - 1 ? "," : "");
    return s;
  }

 private:
  static constexpr float ROGU[ROGI * 2] = {0, 1, 1, 0, 0, 0, 1, 1};  // u i v kolejnych rogów
  uint32_t ostatnie_ = 0, siec_ = 0, start_ = 0, odc_start_ = 0, czas_ = 0, pauza_ = 0, dojazd_ = 0, kasuj_ = 0;
  float z_[2] = {}, do_[2] = {};
  int bok_ = 0;

  static bool w_zakresie_(float x, float a, float b) { return std::isfinite(x) && x >= a && x <= b; }
  float dol_(int o) const { return !kalibracja && (d.sa_gran >> (o * 2) & 1) ? d.gran[o][0] : US_MIN; }
  float gora_(int o) const { return !kalibracja && (d.sa_gran >> (o * 2 + 1) & 1) ? d.gran[o][1] : US_MAX; }
  float ogranicz_(int o, float us) const { return std::clamp(us, dol_(o), gora_(o)); }
  bool blad_(const std::string &s) {
    komunikat = s;
    return false;
  }
  std::string braki_() const {
    std::string s;
    for (int o = 0; o < OSI; o++)
      for (int k = 0; k < 2; k++)
        if (!(d.sa_gran >> (o * 2 + k) & 1)) s += (s.empty() ? "" : ", ") + std::to_string(o + 1) + (k ? " MAX" : " MIN");
    return s;
  }
  float los_(float a, float b) const { return a + (b - a) * ((los ? los() : 0) % 10001) / 10000.0f; }

  bool zacznij_(Tryb t, uint32_t ms) {
    if (!pole_ok()) return blad_(granice_ok() ? "Najpierw zapisz 4 rogi pola" : "Najpierw granice: " + braki_());
    stop(t == OBRYS ? "Obrys pola" : "Zabawa");
    tryb = t;
    start_ = odc_start_ = ostatnie_ = siec_ = ms;
    dojazd_ = 1500;
    bok_ = 0;
    czas_ = pauza_ = 0;
    z_[0] = do_[0] = z_[1] = do_[1] = t == OBRYS ? 0 : 0.5f;
    punkt(z_[0], z_[1], poz);
    for (bool &c : czynne) c = true;
    return true;
  }
  // przejazd do punktu pola; predkosc = część boku pola na sekundę
  void odcinek_(float u, float v, float predkosc, uint32_t pauza, uint32_t ms) {
    z_[0] = do_[0], z_[1] = do_[1];
    do_[0] = u, do_[1] = v;
    czas_ = std::max<uint32_t>(80, std::hypot(u - z_[0], v - z_[1]) / predkosc * 1000);
    pauza_ = pauza;
    odc_start_ = ms;
  }
  void losuj_(uint32_t ms) {
    const float tempo = 0.08f + 0.09f * std::clamp(szybkosc, 1, 10);
    const int co = (int) los_(0, 99.9f);
    auto w_polu = [](float x) { return std::clamp(x, 0.05f, 0.95f); };  // 5 % od brzegu
    if (co < 45) odcinek_(los_(0.05f, 0.95f), los_(0.05f, 0.95f), tempo * los_(0.6f, 1.2f), (uint32_t) los_(200, 1500), ms);  // spacer
    else if (co < 75) odcinek_(w_polu(do_[0] + los_(-0.15f, 0.15f)), w_polu(do_[1] + los_(-0.15f, 0.15f)), tempo, (uint32_t) los_(50, 400), ms);  // drobne kroki
    else if (co < 90) odcinek_(los_(0.05f, 0.95f), los_(0.05f, 0.95f), tempo * 2, (uint32_t) los_(500, 2000), ms);  // ucieczka
    else odcinek_(do_[0], do_[1], tempo, (uint32_t) los_(1500, 4000), ms);  // przyczajona
  }
};

inline Kot kot;

}  // namespace kot
