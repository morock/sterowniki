#pragma once
// =====================================================================
//  Wykresy z punktami co 10 minut, które przetrwają restart i wyłączenie (v0.48)
//  Zapis w pamięci modułu co godzinę oraz przed restartem i snem. Bateria z 30 dni, zasięg Wi-Fi z 7 dni.
// =====================================================================
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "nvs.h"
#include "esphome/core/log.h"
#include "pamiec.h"

namespace kolaj {

static const int WYK_PUNKTOW = 1008;  // 7 dni; tyle miał też jeden wspólny zapis z v0.48-0.51

// v0.52: każdy dzień (UTC) to osobny zapis, więc w RAM jest tylko dzisiejszy (152 albo 440 B), a nie cały wykres.
// Wykres czyta dni z pamięci dopiero po otwarciu (widok). Bez zegara trzymane są ostatnie 24 h, a po jego ustawieniu
// punkty trafiają pod właściwe godziny. Na module z małym NVS (pamiec.ciasno) zostaje tylko bieżący dzień.
class WykDni {
 public:
  static const int P = 144, DNI = 31;
  uint32_t zmian = 0;  // rośnie z każdym punktem
  WykDni(const char *klucz, bool dwa) : klucz_(klucz), dwa_(dwa) {}
  WykDni(const WykDni &) = delete;
  ~WykDni() { free(d_); }

  // a = 2 bajty (tylko, gdy dwa), b = 1 bajt; b = 0 i a = 0 to brak punktu
  void dodaj(int16_t a, uint8_t b, time_t teraz, uint32_t ms) {
    const uint32_t nr = znany_ ? teraz / 600 : ms / 600000;
    if (znany_) {
      if (nr + 1 < ost_ && ost_ - nr < P) return;  // zegar lekko cofnięty: nie nadpisywać zapisanych punktów
      wstaw_(nr, a, b, true);
    } else {
      if (!d_ && !(d_ = nowy_())) return;
      // bez zegara: przesuwane okno, d_->dzien = numer pierwszego punktu
      while (nr >= d_->dzien + P) {
        memmove(d_->b, d_->b + 1, P - 1);
        d_->b[P - 1] = 0;
        if (dwa_) memmove(d_->a, d_->a + 1, (P - 1) * 2), d_->a[P - 1] = 0;
        d_->dzien++;
      }
      const int k = nr - d_->dzien;
      d_->b[k] = b;
      if (dwa_) d_->a[k] = a;
    }
    ost_ = nr;
    zmian++;
    #ifdef POKAZ_WWW
    if (++nowych_ >= 144) zapisz();  // emulator: tydzień punktów naraz
    #else
    if (++nowych_ >= 6) zapisz();
    #endif
  }
  bool znany() const { return znany_; }
  // zegar już ustawiony: raz przenosi punkty zebrane bez niego i dawny zapis
  void ustal(time_t teraz, uint32_t ms) {
    if (znany_ || teraz < 1600000000) return;
    znany_ = true;
    Dzien *bez = d_;
    d_ = nullptr;
    dawny_(teraz);
    if (bez) {
      const time_t start = teraz - ms / 1000;
      for (int i = 0; i < P; i++) {
        const int16_t a = dwa_ ? bez->a[i] : 0;
        if (a || bez->b[i]) wstaw_((uint32_t) std::min<int64_t>((start + (int64_t) (bez->dzien + i) * 600 + 300) / 600, teraz / 600), a, bez->b[i], false);
      }
      free(bez);
    }
    wejdz_(teraz / 86400);
    ost_ = teraz / 600;
    zmian++;
  }
  // program awaryjny nie zna godziny: wykres kończy się na najnowszym zapisie
  bool ostatni_zapis() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz(PRZESTRZEN, NVS_READONLY, &h) != ESP_OK) return false;
    Dzien *x = nowy_();
    for (int i = 0; x && i < DNI; i++) {
      char k[16];
      size_t r = rozmiar_();
      if (nvs_get_blob(h, slot_(k, i), x, &r) != ESP_OK || r != rozmiar_() || x->znak != ZNAK || (int) (x->dzien % DNI) != i) continue;
      if (d_ && d_->dzien > x->dzien) continue;
      if (!d_ && !(d_ = nowy_())) break;
      memcpy(d_, x, rozmiar_());
    }
    free(x);
    nvs_close(h);
    if (!d_) return false;
    for (int i = 0; i < P; i++)
      if (d_->b[i]) ost_ = d_->dzien * P + i;
    return znany_ = ost_ > 0;
  }
  void zapisz() {
    nowych_ = 0;
    if (!znany_ || !d_ || !brudny_ || pogoda::pamiec.ciasno()) return;
    nvs_handle_t h;
    char k[16];
    esp_err_t e = pogoda::pamiec.otworz(PRZESTRZEN, NVS_READWRITE, &h);
    if (e == ESP_OK) {
      e = nvs_set_blob(h, slot_(k, d_->dzien), d_, rozmiar_());
      if (e == ESP_OK) e = nvs_commit(h);
      nvs_close(h);
    }
    if (e == ESP_OK) brudny_ = false;
    else blad_ = true;
    if (e != ESP_OK) ESP_LOGW("wykres", "%s: zapis nieudany (%d)", klucz_, (int) e);
  }
  // Ostatnie ile * krok punktów po 10 minut; a, b mają ile miejsc, ostatnie = najnowsze. a może być nullptr.
  // Przy krok > 1 zostaje najnowszy punkt z odcinka, a najstarszy bit (znacznik) jest zbierany z całego.
  int widok(int ile, int krok, int16_t *a, uint8_t *b, uint8_t znacznik = 0) const {
    if (a) memset(a, 0, ile * 2);
    memset(b, 0, ile);
    if (!d_) return 0;
    const int64_t kon = ost_, pocz = kon - (int64_t) ile * krok + 1;
    auto daj = [&](const Dzien &d, int64_t baza) {
      for (int i = 0; i < P; i++) {
        const int64_t nr = baza + i;
        if (nr < pocz || nr > kon || (!d.b[i] && !(dwa_ && d.a[i]))) continue;
        const int k = ile - 1 - (int) ((kon - nr) / krok);
        b[k] = d.b[i] | (b[k] & znacznik);
        if (a && dwa_) a[k] = d.a[i];
      }
    };
    if (!znany_) {
      daj(*d_, d_->dzien);
    } else if (Dzien *x = nowy_()) {
      nvs_handle_t h;
      const bool ma = pogoda::pamiec.otworz(PRZESTRZEN, NVS_READONLY, &h) == ESP_OK;
      for (int64_t dz = std::max<int64_t>(0, pocz) / P; dz <= kon / P; dz++) {
        if (dz == d_->dzien) daj(*d_, dz * P);
        else if (ma && czytaj_(h, dz, *x)) daj(*x, dz * P);
      }
      if (ma) nvs_close(h);
      free(x);
    }
    int n = 0;
    for (int i = 0; i < ile; i++) {  // pojedyncza dziura to tylko nierówny odstęp między pomiarami
      if (i && i < ile - 1 && !b[i] && b[i - 1] && b[i + 1] && (!a || !a[i])) {
        b[i] = b[i - 1] & (uint8_t) ~znacznik;
        if (a) a[i] = a[i - 1];
      }
      n += b[i] != 0;
    }
    return n;
  }
  time_t czas() const { return znany_ ? (time_t) ost_ * 600 : 0; }  // najnowszego punktu

 private:
  static constexpr const char *PRZESTRZEN = "kolaj_wyk";
  static constexpr uint32_t ZNAK = 0x57594B32;  // "WYK2"
  struct Dzien {
    uint32_t znak, dzien;
    uint8_t b[P];
    int16_t a[P];  // na końcu: przy jednej wielkości nie jest ani przydzielane, ani zapisywane
  };
  size_t rozmiar_() const { return dwa_ ? sizeof(Dzien) : offsetof(Dzien, a); }
  Dzien *nowy_() const {
    auto *x = (Dzien *) calloc(1, rozmiar_());
    if (x) x->znak = ZNAK;
    return x;
  }
  const char *slot_(char *k, uint32_t dzien) const {
    snprintf(k, 16, "%s%u", klucz_, (unsigned) (dzien % DNI));
    return k;
  }
  bool czytaj_(nvs_handle_t h, uint32_t dzien, Dzien &x) const {
    char k[16];
    size_t r = rozmiar_();
    return nvs_get_blob(h, slot_(k, dzien), &x, &r) == ESP_OK && r == rozmiar_() && x.znak == ZNAK && x.dzien == dzien;
  }
  bool wejdz_(uint32_t dzien) {
    if (d_ && d_->dzien == dzien) return true;
    zapisz();
    if (!d_ && !(d_ = nowy_())) return false;
    nvs_handle_t h;
    bool jest = false;
    if (pogoda::pamiec.otworz(PRZESTRZEN, NVS_READONLY, &h) == ESP_OK) {
      jest = czytaj_(h, dzien, *d_);
      nvs_close(h);
    }
    if (!jest) {
      memset(d_, 0, rozmiar_());
      d_->znak = ZNAK;
      d_->dzien = dzien;
    }
    brudny_ = false;
    return true;
  }
  void wstaw_(uint32_t nr, int16_t a, uint8_t b, bool nadpisz) {
    if (!wejdz_(nr / P)) return;
    const int k = nr % P;
    if (!nadpisz && (d_->b[k] || (dwa_ && d_->a[k]))) return;
    d_->b[k] = b;
    if (dwa_) d_->a[k] = a;
    brudny_ = true;
  }
  // zapis z v0.48-0.51: 7 dni razem, przy dwóch wielkościach najpierw a, potem b; po przeniesieniu znika
  void dawny_(time_t teraz) {
    blad_ = false;
    struct Nagl { uint32_t magic, ile; int64_t czas; } n;
    const size_t na = dwa_ ? WYK_PUNKTOW * 2 : 0, r = sizeof(n) + na + WYK_PUNKTOW;
    nvs_handle_t h;
    if (pogoda::pamiec.ciasno() || pogoda::pamiec.otworz(PRZESTRZEN, NVS_READWRITE, &h) != ESP_OK) return;
    size_t jest = 0;
    uint8_t *m = nullptr;
    if (nvs_get_blob(h, klucz_, nullptr, &jest) == ESP_OK && jest == r && (m = (uint8_t *) malloc(r)) && nvs_get_blob(h, klucz_, m, &jest) == ESP_OK) {
      memcpy(&n, m, sizeof(n));
      if (n.magic == 0x57594B31 && n.ile == WYK_PUNKTOW && n.czas <= teraz && n.czas > 1600000000) {
        for (int i = 0; i < WYK_PUNKTOW; i++) {
          int16_t a = 0;
          if (dwa_) memcpy(&a, m + sizeof(n) + i * 2, 2);
          const uint8_t b = m[sizeof(n) + na + i];
          if (a || b) wstaw_((uint32_t) (n.czas / 600) - (WYK_PUNKTOW - 1 - i), a, b, false);
        }
        zapisz();
        ESP_LOGI("wykres", "%s: przeniesiony na dni%s", klucz_, blad_ ? ", nie wszystko sie zapisalo" : "");
      }
      if (!blad_) {
        nvs_erase_key(h, klucz_);
        nvs_commit(h);
      }
    }
    free(m);
    nvs_close(h);
  }
  const char *klucz_;
  const bool dwa_;
  Dzien *d_ = nullptr;
  uint32_t ost_ = 0;
  int nowych_ = 0;
  bool znany_ = false, brudny_ = false, blad_ = false;
};

// Punkty na ekran: w RAM tylko przy otwartym wykresie (zwalnia usun_podrzedna). Przy 7 i 30 dniach co któryś.
struct WykWidok {
  static const int MAKS = 540;
  static constexpr int ILE[4] = {144, 432, 504, 540}, KROK[4] = {1, 1, 2, 8};  // 24 h, 3, 7 i 30 dni
  int ile = 0, krok = 1;
  int16_t *a = nullptr;
  uint8_t *b = nullptr;
  void wczytaj(const WykDni &w, int okres, uint8_t znacznik) {
    if (!w.zmian && !w.znany()) return zwolnij();
    if (b && z_ == &w && okres_ == okres && zmian_ == w.zmian) return;
    if (!b && !(a = (int16_t *) malloc(MAKS * 3))) return;
    b = (uint8_t *) (a + MAKS);
    z_ = &w, okres_ = okres, zmian_ = w.zmian;
    ile = ILE[okres], krok = KROK[okres];
    w.widok(ile, krok, a, b, znacznik);
  }
  void zwolnij() {
    free(a);
    a = nullptr, b = nullptr, ile = 0;
  }
  // pokaz.h: mniej niż doba danych = przykładowe dni (bateria: dzień pracy i ładowanie, sieć: słabiej wieczorem)
  bool przyklad(bool siec, int okres) {
    int n = 0;
    for (int i = 0; b && i < ile; i++) n += b[i] != 0;
    if (n >= 144 || (!b && !(a = (int16_t *) malloc(MAKS * 3)))) return false;
    b = (uint8_t *) (a + MAKS);
    z_ = nullptr, ile = ILE[okres], krok = KROK[okres];
    for (int i = 0; i < ile; i++) {
      const int d = i * krok / 2 % 72, szum = (i * 37 + i * i * 11) % 5;
      const int proc = d < 60 ? 96 - d : 36 + (d - 60) * 5;
      a[i] = siec ? 0 : 3500 + proc * 7;
      b[i] = siec ? (d > 48 && d < 66 ? 70 : 58) + szum : proc + 1;
    }
    return true;
  }

 private:
  const WykDni *z_ = nullptr;
  int okres_ = 0;
  uint32_t zmian_ = 0;
};
inline WykWidok wyk_widok;

// punkt zasięgu: 7 bitów = -dBm (127 = moduł działał, ale bez sieci), najstarszy bit = rozłączenie w tych 10 minutach; 0 = brak danych
static const uint8_t ZAS_BRAK = 127, ZAS_ROZL = 128;
struct WnioskiWifi {
  int punktow = 0, bez_sieci = 0, rozlaczen = 0;  // rozlaczen: ile dziesięciominutówek z rozłączeniem
  float srednio = NAN, najslabiej = NAN, najlepiej = NAN, doba = NAN, wczesniej = NAN;
  float pora[4] = {NAN, NAN, NAN, NAN};  // noc 0-6, rano 6-12, po południu 12-18, wieczór 18-24
  int slaba_pora = -1;                   // wyraźnie słabsza od najlepszej
};
// w = punkty co 10 minut, ostatni z chwili "teraz"
inline WnioskiWifi wnioski_wifi(const uint8_t *w, time_t teraz, bool czas_ok) {
  WnioskiWifi r;
  if (!w) return r;
  float suma = 0, sp[4] = {}, sd[2] = {};
  int n = 0, np[4] = {}, nd[2] = {};
  for (int i = 0; i < WYK_PUNKTOW; i++) {
    if (!w[i]) continue;
    r.punktow++;
    r.rozlaczen += w[i] >> 7;
    const int x = w[i] & 127;
    if (x == ZAS_BRAK) {
      r.bez_sieci++;
      continue;
    }
    const float v = -x;
    suma += v;
    n++;
    r.najslabiej = std::isnan(r.najslabiej) ? v : std::min(r.najslabiej, v);
    r.najlepiej = std::isnan(r.najlepiej) ? v : std::max(r.najlepiej, v);
    const int d = i >= WYK_PUNKTOW - 144;
    sd[d] += v, nd[d]++;
    if (!czas_ok) continue;
    const time_t c = teraz - (time_t) (WYK_PUNKTOW - 1 - i) * 600;
    struct tm t;
    localtime_r(&c, &t);
    sp[t.tm_hour / 6] += v, np[t.tm_hour / 6]++;
  }
  if (n) r.srednio = suma / n;
  if (nd[1] >= 18) r.doba = sd[1] / nd[1];
  if (nd[0] >= 36) r.wczesniej = sd[0] / nd[0];
  int lepsza = -1, gorsza = -1;
  for (int k = 0; k < 4; k++) {
    if (np[k] < 12) continue;
    r.pora[k] = sp[k] / np[k];
    if (lepsza < 0 || r.pora[k] > r.pora[lepsza]) lepsza = k;
    if (gorsza < 0 || r.pora[k] < r.pora[gorsza]) gorsza = k;
  }
  if (gorsza >= 0 && r.pora[lepsza] - r.pora[gorsza] >= 5) r.slaba_pora = gorsza;
  return r;
}

class Zasieg {
 public:
  WykDni w{"wifi", false};
  static float dbm(uint8_t x) { return x && (x & 127) != ZAS_BRAK ? -(float) (x & 127) : NAN; }
  WnioskiWifi wnioski() const {
    auto *x = (uint8_t *) malloc(WYK_PUNKTOW);
    if (!x) return {};
    w.widok(WYK_PUNKTOW, 1, nullptr, x, ZAS_ROZL);
    const WnioskiWifi r = wnioski_wifi(x, w.czas(), w.znany());
    free(x);
    return r;
  }
  // co sekundę; dbm = NAN bez sieci; licz = false, gdy moduł sam wyłączył Wi-Fi
  void tick(time_t teraz, bool czas_ok, uint32_t ms, float dbm, bool licz = true) {
    const bool ma = !std::isnan(dbm) && dbm < 0;
    if (ma) suma_ -= dbm, ile_++;
    if (licz && byla_ && !ma) rozl_ = true;
    byla_ = ma;
    if (czas_ok) w.ustal(teraz, ms);
    if (punkt_ ? ms - punkt_ >= 600000 : ms > 45000) {
      punkt_ = ms | 1;
      w.dodaj(0, (ile_ ? (uint8_t) lroundf(std::min(120.0f, std::max(1.0f, suma_ / ile_))) : ZAS_BRAK) | (rozl_ ? ZAS_ROZL : 0), teraz, ms);
      suma_ = 0;
      ile_ = 0;
      rozl_ = false;
    }
  }
  void zapisz() { w.zapisz(); }

 private:
  uint32_t punkt_ = 0;
  float suma_ = 0;
  int ile_ = 0;
  bool byla_ = false, rozl_ = false;
};
inline Zasieg zasieg;

}  // namespace kolaj
