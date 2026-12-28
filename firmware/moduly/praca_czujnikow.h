#pragma once
// =====================================================================
//  Praca czujników (v0.83): raport z ostatnich 24 h
//
//  Liczy, ile odczytów się udało, przerwy, dziwne skoki i wartość, która stoi w miejscu.
//  Dostaje tylko udane odczyty (dobry), a braki widzi po czasie - tak samo dla DHT22, DS18B20 i BMP280,
//  także gdy moduł przestał już pytać zgubiony czujnik.
//  RAM: 576 B na działający czujnik, nic przed pierwszym odczytem. Punkty giną przy restarcie; w pamięci
//  zostaje tylko lista znanych czujników, żeby po restarcie było widać ten, który już się nie odezwał.
// =====================================================================
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace kolaj {

struct PracaPunkt {  // 20 minut
  int16_t w;         // ostatnia wartość x10
  uint16_t najdl;    // najdłuższa przerwa trwająca w tym czasie, s
  uint8_t dobre, czas;  // udane odczyty i czas pracy w odcinkach po 10 s
  uint8_t ile;       // przerwy (4 bity) i skoki (4 bity)
  uint8_t skok;      // największy skok x2
};
struct PracaWynik {
  int proc = -1;  // udane odczyty w %, -1 = jeszcze za krótko
  int przerwy = 0, najdl = 0, skoki = 0;
  float skok = 0;
  bool milczy = false, stoi = false;
  uint32_t bez = 0, bez_zmian = 0;  // sekundy od ostatniego odczytu i od ostatniej zmiany wartości
  bool byl = false;                 // odezwał się od startu modułu
};

class PracaCzujnikow {
 public:
  static const int N = 7, CIS = 6, P = 72, KROK = 1200;  // czujniki 0-5 i ciśnienie; 72 x 20 min
  static const int CISZA = 60, MILCZY = 150, STOI = 6 * 3600, DOBA = P * KROK;
  static const int16_t BRAK = INT16_MIN;
  enum Ocena { OK, SPRAWDZ, MILCZY_OD };

  uint8_t znane = 0;                          // bit na czujnik; zapisywane
  void (*zapisz)(uint8_t znane) = nullptr;    // po zmianie listy

  // udany odczyt, przed korektą użytkownika
  void dobry(int i, float x) {
    if (i < 0 || i >= N || std::isnan(x)) return;
    Tor &t = t_[i];
    if (!t.p) {
      if (!(t.p = (PracaPunkt *) malloc(P * sizeof(PracaPunkt)))) return;
      for (int k = 0; k < P; k++) t.p[k] = pusty_();
    }
    if (!(znane >> i & 1)) {
      znane |= 1 << i;
      if (zapisz) zapisz(znane);
    }
    PracaPunkt &b = t.p[s_ / KROK % P];
    if (!t.byl || x != t.x) t.zmiana = s_;
    if (t.byl && s_ - t.ost <= CISZA) {
      const float d = fabsf(x - t.x), prog = i == CIS ? 2.0f : 3.0f;
      if (d > prog) {
        // jeden zły odczyt daje dwa skoki, tam i z powrotem: liczy się raz
        if (t.po_skoku && fabsf(x - t.przed) <= prog) t.po_skoku = false;
        else {
          if (b.ile >> 4 < 15) b.ile += 16;
          b.skok = std::max<int>(b.skok, std::min(255.0f, d * 2));
          t.po_skoku = true, t.przed = t.x;
        }
      } else t.po_skoku = false;
    } else t.po_skoku = false;
    t.byl = true, t.przerwa = false, t.x = x, t.ost = s_;
    b.w = (int16_t) lroundf(x * 10);
    if (b.dobre < 255) b.dobre++;
  }
  // wilgotność z tego samego czujnika: zmiana też znaczy, że nie zamarzł
  void wilg(int i, float h) {
    if (i < 0 || i >= N || std::isnan(h) || h == t_[i].h) return;
    t_[i].h = h, t_[i].zmiana = s_;
  }
  // co sekundę
  void tick(uint32_t ms) {
    if (!ms_) ms_ = ms - 1000;
    uint32_t d = (ms - ms_) / 1000;
    if (!d) return;
    ms_ += d * 1000;
    const bool postoj = d > 20;  // moduł spał albo długo coś wgrywał: to nie wina czujnika
    while (d) {
      const uint32_t k = std::min<uint32_t>(d, KROK - s_ % KROK);
      s_ += k, d -= k;
      if (s_ % KROK == 0)
        for (auto &t : t_)
          if (t.p) t.p[s_ / KROK % P] = pusty_();
      if (postoj)
        for (auto &t : t_) t.ost += k;
    }
    if (postoj || s_ / 10 == dzies_) return;
    dzies_ = s_ / 10;
    for (int i = 0; i < N; i++) {
      Tor &t = t_[i];
      const uint32_t cisza = s_ - (t.byl ? t.ost : 0);
      if (cisza >= DOBA && znane >> i & 1) {  // doba bez odczytu: odłączony na dobre
        zapomnij_(i);
        if (zapisz) zapisz(znane);
        continue;
      }
      if (!t.byl) continue;
      PracaPunkt &b = t.p[s_ / KROK % P];
      if (b.czas < 255) b.czas++;
      if (cisza < CISZA) continue;
      if (!t.przerwa) {
        t.przerwa = true;
        if ((b.ile & 15) < 15) b.ile++;
      }
      b.najdl = std::max<uint32_t>(b.najdl, std::min<uint32_t>(cisza, 65535));
    }
  }
  void zeruj() {
    for (int i = 0; i < N; i++) zapomnij_(i);
    s_ = dzies_ = 0;
    if (zapisz) zapisz(0);
  }
  // czy jest o czym mówić; po restarcie czujnik ma 5 minut na odezwanie się
  bool jest(int i) const { return i >= 0 && i < N && (t_[i].byl || (znane >> i & 1 && s_ >= 300)); }
  uint32_t trwa() const { return s_; }  // sekund liczenia (raport obejmuje najwyżej dobę)

  PracaWynik wynik(int i) const {
    PracaWynik w;
    if (!jest(i)) return w;
    const Tor &t = t_[i];
    w.byl = t.byl;
    w.bez = s_ - (t.byl ? t.ost : 0);
    w.milczy = w.bez >= MILCZY;
    if (!t.byl) return w;
    w.bez_zmian = s_ - t.zmiana;
    w.stoi = !w.milczy && w.bez_zmian >= STOI;
    uint32_t dobre = 0, czas = 0;
    for (int k = 0; k < P; k++) {
      const PracaPunkt &b = t.p[k];
      dobre += b.dobre, czas += b.czas;
      w.przerwy += b.ile & 15, w.skoki += b.ile >> 4;
      w.najdl = std::max<int>(w.najdl, b.najdl), w.skok = std::max(w.skok, b.skok / 2.0f);
    }
    if (czas >= 30) w.proc = std::min<uint32_t>(100, (dobre * (i == CIS ? 3 : 1) * 100 + czas / 2) / czas);  // ciśnienie co 30 s
    return w;
  }
  // pojedyncze pominięte odczyty DHT22 są zwyczajne, dlatego mała strata to jeszcze nie kłopot
  static Ocena ocena(const PracaWynik &w) {
    if (w.milczy) return MILCZY_OD;
    return w.stoi || (w.proc >= 0 && w.proc < 90) || w.przerwy >= 2 || w.najdl >= 300 || w.skoki >= 2 ? SPRAWDZ : OK;
  }
  void razem(int &ile, int &sprawdz, int &milczy) const {
    ile = sprawdz = milczy = 0;
    for (int i = 0; i < N; i++) {
      if (!jest(i)) continue;
      ile++;
      const Ocena o = ocena(wynik(i));
      sprawdz += o == SPRAWDZ, milczy += o == MILCZY_OD;
    }
  }
  // wykres: k = 0 (najstarszy) .. P - 1 (teraz)
  float punkt(int i, int k) const { const PracaPunkt *b = b_(i, k); return b && b->w != BRAK ? b->w / 10.0f : NAN; }
  bool dziura(int i, int k) const { const PracaPunkt *b = b_(i, k); return b && b->najdl; }
  bool stal(int i, int k) const {  // ten odcinek należy do czasu, w którym wartość stoi
    const uint32_t bz = s_ - t_[i].zmiana;
    return bz >= STOI && (uint32_t) (P - 1 - k) * KROK < bz && b_(i, k) && b_(i, k)->dobre;
  }

  #ifdef POKAZ_WWW
  // emulator: zmyślona doba (jeden dobry, jeden z przerwami, jeden milczy, jeden stoi)
  void udawaj(uint32_t ms) {
    if (s_ > 3600) return;
    for (uint32_t k = 0; k < 8700; k++) {
      tick(ms_ + 10000);
      const float g = sinf(k / 1400.0f);
      dobry(0, 21.6f + 0.1f * lroundf(6 * g));
      if (!(k > 5200 && k < 5275) && !(k > 6100 && k < 6112) && k % 14) dobry(1, k == 4000 ? 11.0f : 2.4f + 0.1f * lroundf(25 * sinf(k / 2000.0f)));
      if (k < 7400) dobry(2, 12.5f + 0.0625f * lroundf(8 * g));
      dobry(3, k < 5500 ? 34.0f + 0.0625f * lroundf(30 * g) : 32.0f);
      if (k % 3 == 0) dobry(CIS, 1003.7f + 0.1f * lroundf(30 * g));
    }
    ms_ = ms;
  }
  #endif

 private:
  struct Tor {
    PracaPunkt *p = nullptr;
    float x = NAN, h = NAN, przed = NAN;
    uint32_t ost = 0, zmiana = 0;
    bool byl = false, przerwa = false, po_skoku = false;
  };
  static PracaPunkt pusty_() { return {BRAK, 0, 0, 0, 0, 0}; }
  const PracaPunkt *b_(int i, int k) const {
    if (i < 0 || i >= N || !t_[i].p || k < 0 || k >= P) return nullptr;
    const uint32_t teraz = s_ / KROK, wstecz = P - 1 - k;
    return wstecz > teraz ? nullptr : &t_[i].p[(teraz - wstecz) % P];
  }
  void zapomnij_(int i) {
    free(t_[i].p);
    t_[i] = Tor{};
    znane &= ~(1 << i);
  }
  Tor t_[N];
  uint32_t s_ = 0, ms_ = 0, dzies_ = 0;
};
inline PracaCzujnikow praca;

}  // namespace kolaj
