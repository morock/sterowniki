#pragma once
// =====================================================================
//  Wykresy z punktami co 10 minut, które przetrwają restart i wyłączenie (v0.48)
//  Zapis w pamięci modułu co godzinę oraz przed restartem i snem. Zasięg Wi-Fi z 7 dni.
// =====================================================================
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "nvs.h"
#include "esphome/core/log.h"
#include "pamiec.h"

namespace kolaj {

static const int WYK_PUNKTOW = 1008;
struct NaglTrwaly {
  uint32_t magic, ile;
  int64_t czas;  // ostatni punkt
};
static const uint32_t MAGIC_TRWALY = 0x57594B31;  // "WYK1"

// starsze punkty wskakują w puste miejsca, przesunięte o czas, jaki minął
template<typename T> int wyk_polacz(T *cel, const T *stare, int64_t o) {
  int ile = 0;
  for (int i = 0; i < WYK_PUNKTOW; i++)
    if (i >= o && stare[i] && !cel[i - o]) cel[i - o] = stare[i], ile++;
  return ile;
}
inline int64_t wyk_przesuniecie(int64_t teraz, int64_t zapis) { return (teraz - zapis + 300) / 600; }

// a = 2-bajtowe (może być nullptr), b = 1-bajtowe
inline bool wyk_zapisz(const char *klucz, time_t czas, const int16_t *a, const uint8_t *b) {
  if (czas < 1600000000 || !b || pogoda::pamiec.ciasno()) return false;
  const size_t na = a ? WYK_PUNKTOW * 2 : 0, r = sizeof(NaglTrwaly) + na + WYK_PUNKTOW;
  uint8_t *m = (uint8_t *) malloc(r);
  if (!m) return false;
  const NaglTrwaly n = {MAGIC_TRWALY, WYK_PUNKTOW, (int64_t) czas};
  memcpy(m, &n, sizeof(n));
  if (a) memcpy(m + sizeof(n), a, na);
  memcpy(m + sizeof(n) + na, b, WYK_PUNKTOW);
  nvs_handle_t h;
  esp_err_t e = pogoda::pamiec.otworz("kolaj_wyk", NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_blob(h, klucz, m, r);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
  }
  free(m);
  if (e != ESP_OK) ESP_LOGW("wykres", "%s: zapis nieudany (%d)", klucz, (int) e);
  return e == ESP_OK;
}
// czas = czas najnowszego punktu w pamięci; wynik = ile punktów wróciło
inline int wyk_wczytaj(const char *klucz, time_t czas, int16_t *a, uint8_t *b) {
  const size_t na = a ? WYK_PUNKTOW * 2 : 0, r = sizeof(NaglTrwaly) + na + WYK_PUNKTOW;
  nvs_handle_t h;
  if (!b || pogoda::pamiec.otworz("kolaj_wyk", NVS_READONLY, &h) != ESP_OK) return 0;
  uint8_t *m = (uint8_t *) malloc(r);
  size_t jest = r;
  int ile = 0;
  if (m && nvs_get_blob(h, klucz, m, &jest) == ESP_OK && jest == r) {
    NaglTrwaly n;
    memcpy(&n, m, sizeof(n));
    if (n.magic == MAGIC_TRWALY && n.ile == WYK_PUNKTOW && czas >= n.czas) {
      const int64_t o = wyk_przesuniecie(czas, n.czas);
      if (a) wyk_polacz(a, (const int16_t *) (m + sizeof(n)), o);
      ile = wyk_polacz(b, m + sizeof(n) + na, o);
    }
  }
  free(m);
  nvs_close(h);
  ESP_LOGI("wykres", "%s: %d punktow z pamieci", klucz, ile);
  return ile;
}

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
  uint8_t *w = nullptr;  // ostatni = najnowszy
  uint32_t punktow = 0;
  bool jest(int i) const { return w && w[i] && (w[i] & 127) != ZAS_BRAK; }
  float dbm(int i) const { return jest(i) ? -(float) (w[i] & 127) : NAN; }
  bool rozlaczenie(int i) const { return w && w[i] >> 7; }
  WnioskiWifi wnioski() const { return wnioski_wifi(w, czas_, czas_ > 1600000000); }
  // co sekundę; dbm = NAN bez sieci; licz = false, gdy moduł sam wyłączył Wi-Fi
  void tick(time_t teraz, bool czas_ok, uint32_t ms, float dbm, bool licz = true) {
    const bool ma = !std::isnan(dbm) && dbm < 0;
    if (ma) suma_ -= dbm, ile_++;
    if (licz && byla_ && !ma) rozl_ = true;
    byla_ = ma;
    if (punkt_ ? ms - punkt_ >= 600000 : ms > 45000) {
      if (!w) w = (uint8_t *) calloc(WYK_PUNKTOW, 1);
      if (!w) return;
      punkt_ = ms | 1;
      memmove(w, w + 1, WYK_PUNKTOW - 1);
      w[WYK_PUNKTOW - 1] = (ile_ ? (uint8_t) lroundf(std::min(120.0f, std::max(1.0f, suma_ / ile_))) : ZAS_BRAK) | (rozl_ ? ZAS_ROZL : 0);
      suma_ = 0;
      ile_ = 0;
      rozl_ = false;
      punktow++;
      czas_ = czas_ok ? teraz : 0;
      if (++od_zapisu_ >= 6) zapisz();
    }
    if (czas_ok && w && !czas_) czas_ = teraz - (ms - punkt_) / 1000;
    if (czas_ok && w && !wczytany_) {
      wczytany_ = true;
      if (wyk_wczytaj("wifi", czas_, nullptr, w)) punktow++;
    }
  }
  void zapisz() {
    if (wczytany_ && wyk_zapisz("wifi", czas_, nullptr, w)) od_zapisu_ = 0;
  }

 private:
  uint32_t punkt_ = 0;
  time_t czas_ = 0;
  float suma_ = 0;
  int ile_ = 0, od_zapisu_ = 0;
  bool wczytany_ = false, byla_ = false, rozl_ = false;
};
inline Zasieg zasieg;

}  // namespace kolaj
