// =====================================================================
//  Bociek - rekuperator ESP32 (bez ekranu) jako moduł "Rekuperacja"
//  w sieci modułów EspTool 2,8" (esphome-pogpraca/synchro.h).
//
//  Moduły z ekranem widzą go na liście "Moduly", pokazują ekran rekuperacji
//  (temperatury 4 punktów, odzysk, biegi, wietrzenie, harmonogram, wykresy)
//  i sterują nim tak jak własnym modułem w roli Rekuperacja:
//    tryb Auto / bieg 1-3 / OFF, Wlacz, wietrzenie 2 / 3 na godzinę,
//    harmonogram (włączenie i 6 pozycji).
//  Polecenia są podpisane wspólnym kluczem (klucz_synchro, HMAC-SHA256) i
//  jednorazowym numerem - bez klucza moduł jest widoczny tylko do odczytu.
//
//  Struktury idą wprost z pamięci, więc muszą być bajt w bajt takie jak
//  w synchro.h / rekuperacja.h / akwarium.h (SYNC_WERSJA 3). Zmiana tam =
//  zmiana tutaj.
// =====================================================================
#pragma once
#include <cmath>
#include <cstring>
#include <ctime>
#include <functional>
#include <memory>
#include <string>
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"
#include "esp_random.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "mbedtls/md.h"
#include "ostrzezenia.h"
#include "rek_protokol.h"

namespace rek_siec {

static const char *const TAG = "rek_siec";

// ---- czujniki tego modułu (numer źródła punktu) ----
static const int ZRODEL = 10;
static const char *const ZRODLO_TXT[ZRODEL] = {"-", "DHT 1", "DHT 2", "DHT 3", "DHT 4", "DS 1", "DS 2", "DS 3", "DS 4", "BMP"};
static const char *const PUNKT_TXT[REK_OT0 + REK_OT_ILE] = {"Czerpnia", "Nawiew", "Wyciag", "Wyrzut", "Cisnienie", "Cisn. nawiewu", "Cisn. wywiewu", "Przeplyw"};
// v0.2.2: ciśnienie z BMP ma własny wykres: punkt REK_PUNKTOW, wiersz ZRODEL w historii, hPa x10 (temperatury x100)
static const int WIERSZY = ZRODEL + 1 + REK_OT_ILE;  // dalej odczyty OpenTherm (REK_OT0...), też x10
static const char *const TRYB_TXT[7] = {"Auto", "Bieg 1", "Bieg 2", "Bieg 3", "OFF", "Bieg 4", "Bieg 5"};
// tryb 5 i 6 = biegi 4 i 5 (0.6.0, tylko z OpenTherm); 4 to od początku OFF i tak musi zostać, bo zna go sieć modułów
inline int bieg_trybu(int t) { return t > TRYB_OFF ? t - 1 : t == TRYB_OFF ? 0 : t; }
inline int tryb_biegu(int b) { return b > 3 ? b + 1 : b; }
inline const char *tryb_txt(int t) { return t < 0 ? "-- wyl --" : t <= 6 ? TRYB_TXT[t] : "?"; }
inline std::string hhmm(int m) { return esphome::str_sprintf("%02d:%02d", (m / 60) % 24, m % 60); }

inline int32_t dni_od_1970(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t) doe - 719468;
}
inline int32_t godzina_lokalna(time_t t) {
  struct tm a;
  localtime_r(&t, &a);
  return dni_od_1970(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday) * 24 + a.tm_hour;
}

inline int harm_teraz(const RekUst &u, int m, int &od, int &nast, int &nast_tryb) {
  int best = -1, ost = -1, n = -1, pierw = -1;
  for (int i = 0; i < HARM_N; i++) {
    if (u.harm_tryb[i] < 0) continue;
    int g = u.harm_godz[i];
    if (g <= m && (best < 0 || g > u.harm_godz[best])) best = i;
    if (ost < 0 || g > u.harm_godz[ost]) ost = i;
    if (g > m && (n < 0 || g < u.harm_godz[n])) n = i;
    if (pierw < 0 || g < u.harm_godz[pierw]) pierw = i;
  }
  if (best < 0) best = ost;
  if (best < 0) return -1;
  if (n < 0) n = pierw;
  od = u.harm_godz[best];
  nast = u.harm_godz[n];
  nast_tryb = u.harm_tryb[n];
  return u.harm_tryb[best];
}

// Harmonogram jednym wierszem (panel WWW / HA): "06:30 1, 16:00 2, 22:00 1"; tryby A (Auto), 1-3 (z OpenTherm 1-5), OFF; "-" = pusty.
inline std::string harm_tekst(const RekUst &u) {
  std::string s;
  int byl = -1;
  for (int k = 0; k < HARM_N; k++) {  // po kolei według godzin
    int i = -1;
    for (int j = 0; j < HARM_N; j++)
      if (u.harm_tryb[j] >= 0 && u.harm_godz[j] > byl && (i < 0 || u.harm_godz[j] < u.harm_godz[i])) i = j;
    if (i < 0) break;
    byl = u.harm_godz[i];
    const int t = u.harm_tryb[i];
    s += (s.empty() ? "" : ", ") + hhmm(byl) + " " + (t == 0 ? "A" : t == TRYB_OFF ? "OFF" : std::string(1, '0' + bieg_trybu(t)));
  }
  return s.empty() ? "-" : s;
}
// false = coś niezrozumiałego, wtedy niczego nie zmienia
inline bool harm_z_tekstu(const std::string &s, RekUst &u, int biegow = 3) {
  int16_t g[HARM_N] = {};
  int8_t t[HARM_N];
  memset(t, -1, sizeof(t));
  int n = 0;
  const char *p = s.c_str();
  auto odstep = [&] { while (*p == ' ' || *p == ',' || *p == ';') p++; };
  auto liczba = [&](int &x) {
    int c = 0;
    for (x = 0; *p >= '0' && *p <= '9' && c < 2; c++) x = x * 10 + *p++ - '0';
    return c > 0;
  };
  odstep();
  if (*p == '-') p++, odstep();
  else if (!*p) return false;
  while (*p) {
    int h, m, tr;
    if (n >= HARM_N || !liczba(h) || *p++ != ':' || !liczba(m) || h > 23 || m > 59 || *p++ != ' ') return false;
    while (*p == ' ') p++;
    if (*p >= '1' && *p <= '0' + biegow) tr = tryb_biegu(*p++ - '0');
    else if (!strncasecmp(p, "off", 3)) tr = TRYB_OFF, p += 3;
    else if (!strncasecmp(p, "auto", 4)) tr = 0, p += 4;
    else if (*p == 'A' || *p == 'a') tr = 0, p++;
    else return false;
    if (*p && *p != ' ' && *p != ',' && *p != ';') return false;
    for (int i = 0; i < n; i++)
      if (g[i] == h * 60 + m) return false;
    g[n] = h * 60 + m;
    t[n++] = tr;
    odstep();
  }
  memcpy(u.harm_godz, g, sizeof(g));
  memcpy(u.harm_tryb, t, sizeof(t));
  return true;
}

// ---- praca awaryjna (v0.2.0) ----
static const int AWAR_BEZ_ZMIAN = 9;
static const int AWAR_CZUJNIK_S = 300;  // tyle sekund bez pomiaru = czujnik nie działa
static const int AWAR_CZAS_S = 900;     // tyle po starcie harmonogram czeka na godzinę
static const int AWAR_PRZEK_S = 25;
struct AwarUst {
  uint32_t magic;
  uint8_t bieg;     // 0 Auto, 1-3 bieg, 9 bez zmian
  uint8_t rez;
  uint16_t znane;   // źródła, które kiedykolwiek działały (bit = numer źródła)
};
static const uint32_t AWAR_MAGIC = 0x41574131;  // "AWA1"

// v0.2.2: historia wykresów we flashu, osobno dla każdego czujnika; zapis co godzinę i przy wyłączaniu
struct HistZapis {
  uint32_t magic, godz;  // godz = ostatnia godzina w tym zapisie (od 1970, UTC)
  int32_t dzien;         // dzień min / max
  float tmin, tmax;
  int16_t t[AKW_GODZ];
};
static const uint32_t HIST_MAGIC = 0x48495331;  // "HIS1"
static const uint32_t HIST_KLUCZ = 0x52454C00;  // + numer wiersza

class Rekuperator {
 public:
  RekDane d{};
  std::string nazwa;          // nazwa sieciowa (jak u innych modułów)
  std::string wysw = "Rekuperator", opis_wysw = "przy rekuperatorze";
  std::string klucz;          // klucz_synchro; pusty = tylko odczyt
  bool aktywny = true;        // false (KC868-A16 w innym trybie pracy): nic nie liczy i nie rusza wyjść
  bool w_sieci = true;        // false (rekuTEST): moduły z ekranem go nie widzą i nie mylą z prawdziwym
  std::function<void(int)> zastosuj;  // YAML: ustaw wybór trybu (przekaźniki)
  std::string ostatnie;       // ostatnie zdarzenie (do panelu / HA)
  AwarUst aw{};
  // 0.6.0, OpenTherm: 5 biegów; YAML ustawia przed init(). Przepływy biegów 4 i 5 osobno, bo RekUst ma stały rozmiar.
  int biegow = 3;
  struct Biegi45 {
    uint32_t magic;
    int16_t m3h[2];
  } b45{0, {130, 160}};
  int m3h_biegu(int b) const { return b > 3 ? b45.m3h[b - 4] : d.u.przeplyw[b > 0 ? b - 1 : 0]; }
  int tryb_max() const { return biegow > 3 ? biegow + 1 : TRYB_OFF; }
  int bieg_teraz() const { return d.u.tryb ? bieg_trybu(d.u.tryb) : biegow > 3 ? 2 : 1; }  // Auto = zwykła praca w dzień
  uint32_t wstrzymaj_do = 0;  // test przekaźników biegów: do tej chwili (millis) bez przypominania co 10 s
  std::function<bool()> przekazniki_ok;  // YAML: przekaźniki na ekspanderze odpowiadają (puste = na GPIO)

  uint8_t domyslne[REK_PUNKTOW] = {5, 6, 1, 7};  // czujniki na nowym module: DS1 czerpnia, DS2 nawiew, DHT1 wyciąg, DS3 wyrzut

  // ---------- start ----------
  void init(int tryb_z_panelu) {
    pref_ = esphome::global_preferences->make_preference<RekUst>(0x52454B53u);  // "REKS"
    bool ok = pref_.load(&d.u) && d.u.magic == REK_MAGIC;
    if (!ok) {
      memset(&d.u, 0, sizeof(d.u));
      d.u.magic = REK_MAGIC;
      const int16_t P[3] = {70, 100, 150}, G[HARM_N] = {480, 840, 1080, 1200, 0, 0};
      const int8_t T[HARM_N] = {1, 2, 1, 4, -1, -1};
      memcpy(d.u.zrodlo, domyslne, sizeof(d.u.zrodlo));
      memcpy(d.u.przeplyw, P, sizeof(P));
      memcpy(d.u.harm_godz, G, sizeof(G));
      memcpy(d.u.harm_tryb, T, sizeof(T));
      d.u.boost_wl = 0;  // włącza użytkownik, gdy wyciąg ma czujnik wilgotności
      d.u.harm_wl = 0;
      d.u.prog_boost = 70;
      d.u.prog_obl = 1;
      d.u.tryb = tryb_z_panelu >= 0 && tryb_z_panelu <= TRYB_OFF ? tryb_z_panelu : 0;
      d.u.ost_bieg = d.u.tryb && d.u.tryb != TRYB_OFF ? d.u.tryb : 1;
      zmien();
    }
    if (biegow > 3) {
      pref45_ = esphome::global_preferences->make_preference<Biegi45>(0x52454B42u);  // "REKB"
      if (!pref45_.load(&b45) || b45.magic != REK_MAGIC) {  // pierwszy start z 5 biegami: przepływy od nowa
        b45 = {REK_MAGIC, {130, 160}};
        const int16_t P[3] = {40, 70, 100};
        memcpy(d.u.przeplyw, P, sizeof(P));
        // fabryczna lista miała postój od 20:00; nietkniętą zastępuje dzień i noc
        if (harm_tekst(d.u) == "08:00 1, 14:00 2, 18:00 1, 20:00 OFF") harm_z_tekstu("06:00 2, 22:00 1", d.u);
        else
          for (auto &x : d.u.harm_tryb)  // własna lista: te same przepływy pod nowymi numerami (70, 100, MAX)
            if (x > 0 && x < TRYB_OFF) x = x == 3 ? tryb_biegu(5) : x + 1;
        zmien();
      }
    }
    pref_aw_ = esphome::global_preferences->make_preference<AwarUst>(0x52454B41u);  // "REKA"
    if (!pref_aw_.load(&aw) || aw.magic != AWAR_MAGIC) aw = {AWAR_MAGIC, 0, 0, 0};
    d.u.przekazniki = 1;  // przekaźniki na GPIO modułu, zawsze podłączone
    d.ekspander = 1;      // brak ekspandera - nie zgłaszać "ekspander nie odpowiada"
    if (d.u.tryb > tryb_max()) d.u.tryb = 0;
    for (auto &z : d.u.zrodlo)
      if (z >= ZRODEL) z = 0;
    for (auto &p : d.p) p.t = p.h = p.tmin = p.tmax = NAN;
    d.sprawnosc = NAN;
    for (auto &r : hist_)
      for (auto &v : r) v = AKW_BRAK;
    for (int i = 0; i < WIERSZY; i++) tmin_[i] = tmax_[i] = NAN;
    wczytaj_historie_();
    nowa_sol_();
    gotowe_ = true;
    ESP_LOGI(TAG, "Start: %s, tryb %s, sterowanie z sieci %s", nazwa.c_str(), tryb_txt(d.u.tryb),
             klucz.size() >= 32 ? "TAK" : "NIE (brak klucza - tylko odczyt)");
    if (zastosuj) zastosuj(d.u.tryb);
  }

  // ---------- ustawienia z panelu WWW / Home Assistanta ----------
  void zmien() { zapis_za_ = 10; }
  void zapisz() {
    if (!zapis_za_) return;
    zapis_za_ = 0;
    // wietrzenie i boost są chwilowe: po zaniku prądu ma wrócić tryb sprzed nich, a nie bieg 3 na stałe
    RekUst k = d.u;
    if (d.wietrz) k.tryb = przed_;
    else if (d.boost) k.tryb = przed_boost_;
    pref_.save(&k);
    if (biegow > 3) pref45_.save(&b45);
    pref_aw_.save(&aw);
  }
  // co godzinę i przy wyłączaniu (YAML: on_shutdown): po restarcie i aktualizacji wykresy zostają
  void zapisz_historie() {
    if (!gotowe_ || !godz_) return;
    auto x = std::make_unique<HistZapis>();
    for (int i = 1; i < WIERSZY; i++) {
      if (!hist_nowa_[i]) continue;
      x->magic = HIST_MAGIC;
      x->godz = godz_;
      x->dzien = dzien_;
      x->tmin = tmin_[i];
      x->tmax = tmax_[i];
      memcpy(x->t, hist_[i], sizeof(x->t));
      if (esphome::global_preferences->make_preference<HistZapis>(HIST_KLUCZ + i).save(x.get())) hist_nowa_[i] = false;
    }
    esphome::global_preferences->sync();
  }
  void ustaw_zrodlo(int punkt, int z) {
    if (punkt < 0 || punkt >= REK_PUNKTOW || z < 0 || z >= ZRODEL) return;
    d.u.zrodlo[punkt] = z;
    zmien();
  }
  void ustaw_przeplyw(int bieg, float v) {
    if (bieg < 0 || bieg >= biegow) return;
    (bieg > 2 ? b45.m3h[bieg - 3] : d.u.przeplyw[bieg]) = (int16_t) lroundf(v);
    zmien();
  }
  bool ustaw_harmonogram(const std::string &s, const char *kto) {
    if (!harm_z_tekstu(s, d.u, biegow)) {
      loguj_("Harmonogram: niezrozumialy wpis, zostaje poprzedni");
      return false;
    }
    harm_ost_ = -2;
    loguj_("Harmonogram: " + harm_tekst(d.u) + " (" + kto + ")");
    zmien();
    return true;
  }
  void ustaw_awaryjny(int bieg) { aw.bieg = bieg; zmien(); }
  void ustaw_boost(bool wl) { d.u.boost_wl = wl; zmien(); }
  void ustaw_prog_boost(float v) { d.u.prog_boost = v; zmien(); }
  void ustaw_prog_obl(float v) { d.u.prog_obl = v; zmien(); }
  // zmiana wyboru trybu w panelu / HA (także echo zmiany z tego modułu)
  void z_panelu(int tryb, const char *kto) {
    if (!gotowe_ || !aktywny || tryb == d.u.tryb || tryb < 0 || tryb > tryb_max()) return;
    wykonaj(P_REK_TRYB, tryb, 0, kto);
  }

  int przeplyw() const {
    if (d.u.tryb == TRYB_OFF) return 0;
    return m3h_biegu(bieg_teraz());
  }

  // ---------- co sekundę: pomiary ze źródeł (t, h: ZRODEL wartości, NAN = brak) ----------
  void tick(const float *t, const float *h, time_t teraz, bool czas_ok) {
    if (!gotowe_ || !aktywny) return;
    teraz_ = teraz;
    bmp_t_ = t[ZRODEL - 1];  // źródło "BMP"
    czas_ok_ = czas_ok;
    if (czas_ok) historia_(t, teraz);
    for (int i = 0; i < REK_PUNKTOW; i++) {
      RekPunkt &p = d.p[i];
      int z = d.u.zrodlo[i];
      p.t = z ? t[z] : NAN;
      p.h = z ? h[z] : NAN;
      p.tmin = z ? tmin_[z] : NAN;
      p.tmax = z ? tmax_[z] : NAN;
    }
    awaria_(t);
    float tc = d.p[PR_CZERPNIA].t, tn = d.p[PR_NAWIEW].t, tw = d.p[PR_WYCIAG].t;
    d.sprawnosc = std::isnan(tc) || std::isnan(tn) || std::isnan(tw) || fabsf(tw - tc) < 3.0f ? NAN : (tn - tc) / (tw - tc) * 100.0f;

    float wy = d.p[PR_WYRZUT].t;
    bool obl = !std::isnan(wy) && wy < d.u.prog_obl + (d.obl ? 0.5f : 0.0f);
    if (obl != (bool) d.obl) {
      d.obl = obl;
      loguj_(obl ? esphome::str_sprintf("Ryzyko oblodzenia: wyrzut %.1f", wy) : std::string("Koniec ryzyka oblodzenia"));
    }
    if (d.wietrz) {
      if (d.wietrz_s > 0) d.wietrz_s--;
      if (!d.wietrz_s) koniec_wietrzenia_();
    }
    if (licznik_ % 30 == 5) {
      harmonogram_();
      boost_();
    }
    licznik_++;
    if (zapis_za_ == 1) zapisz();
    else if (zapis_za_ > 1) zapis_za_--;
  }

  // ---------- polecenia (sieć, panel, HA) ----------
  bool wykonaj(int co, float v, uint32_t ts, const std::string &kto) {
    int n = (int) lroundf(v);
    switch (co) {
      case P_REK_TRYB:
        if (n < 0 || n > tryb_max()) return false;
        d.boost = d.wietrz = 0;
        d.wietrz_s = 0;
        loguj_((n == 0 ? std::string(biegow > 3 ? "Auto - bieg 2" : "Auto - sterownik rekuperatora") : n == TRYB_OFF ? std::string("Rekuperator OFF")
                       : esphome::str_sprintf("Bieg %d - %d m3/h", bieg_trybu(n), m3h_biegu(bieg_trybu(n)))) + " (" + kto + ")");
        ustaw_(n);
        return true;
      case P_REK_ON:
        if (d.u.tryb != TRYB_OFF) return true;
        loguj_("Rekuperator ON (" + kto + ")");
        ustaw_(d.u.ost_bieg);
        return true;
      case P_REK_WIETRZ:
        if (n != 2 && n != 3) return false;
        if (d.wietrz == n) {
          koniec_wietrzenia_();
          return true;
        }
        if (!d.wietrz) przed_ = d.boost ? przed_boost_ : d.u.tryb;
        d.boost = 0;
        d.wietrz = n;
        d.wietrz_s = 3600;
        loguj_(esphome::str_sprintf("Wietrzenie: bieg %d na 1 h (", bieg_trybu(tryb_wietrz_(n))) + kto + ")");
        ustaw_(tryb_wietrz_(n));
        return true;
      case P_REK_HARM_WL:
        d.u.harm_wl = n ? 1 : 0;
        harm_ost_ = -2;
        loguj_(std::string("Harmonogram ") + (n ? "wlaczony (" : "wylaczony (") + kto + ")");
        zmien();
        return true;
      case P_REK_HARM: {
        int i = ts >> 16, g = ts & 0xFFFF;
        if (i >= HARM_N || g >= 1440 || n < -1 || n > tryb_max()) return false;
        d.u.harm_godz[i] = g;
        d.u.harm_tryb[i] = n;
        harm_ost_ = -2;
        loguj_(esphome::str_sprintf("Harmonogram %d: ", i + 1) + hhmm(g) + " " + tryb_txt(n) + " (" + kto + ")");
        zmien();
        return true;
      }
      // v0.27: ustawienia z modułów 2,8"
      case P_REK_ZRODLO:
        if (ts >= REK_PUNKTOW || n < 0 || n >= ZRODEL) return false;
        ustaw_zrodlo(ts, n);
        loguj_(std::string(PUNKT_TXT[ts]) + ": " + ZRODLO_TXT[n] + " (" + kto + ")");
        return true;
      case P_REK_PRZEPLYW:
        if (ts >= (uint32_t) biegow || n < (biegow > 3 ? 40 : 30) || n > (biegow > 3 ? 180 : 400)) return false;
        ustaw_przeplyw(ts, n);
        zmiana_ = true;
        return true;
      case P_REK_BOOST_WL:
        ustaw_boost(n != 0);
        loguj_(std::string("Boost ") + (n ? "wlaczony (" : "wylaczony (") + kto + ")");
        return true;
      case P_REK_PROG_BOOST:
        if (v < 50 || v > 95) return false;
        ustaw_prog_boost(v);
        zmiana_ = true;
        return true;
      case P_REK_PROG_OBL:
        if (v < -5 || v > 5) return false;
        ustaw_prog_obl(v);
        zmiana_ = true;
        return true;
      case P_REK_HIST: {  // wykres od nowa: historia i min / max dziś czujnika tego punktu
        if (ts >= REK_OT0 + REK_OT_ILE) return false;
        const int z = wiersz_(ts);
        if (z <= 0) return false;
        for (auto &x : hist_[z]) x = AKW_BRAK;
        suma_[z] = 0;
        ile_[z] = 0;
        tmin_[z] = tmax_[z] = NAN;
        hist_nowa_[z] = true;
        zapisz_historie();
        loguj_(std::string("Wykres wyczyszczony: ") + PUNKT_TXT[ts] + " (" + kto + ")");
        return true;
      }
    }
    return false;
  }
  std::function<RekOt()> ot_pelne;                       // wszystkie odczyty na ekran Parametry
  std::function<std::string()> ot_opis, ot_ostrzezenie;  // OpenTherm: dopisek do stanu i ostrzeżenie z rekuperatora
  float co2 = NAN;    // YAML: CO2 w pokoju (ppm) z Home Assistanta, tylko do pokazania na modułach
  float bmp_p = NAN;  // YAML: ciśnienie z BMP (temperatura BMP to źródło nr 9)

  bool alarm() const { return (ot_ostrzezenie && !ot_ostrzezenie().empty()) || d.obl || !d.ekspander || bez_czasu_ || zle_; }
  // najważniejsze ostrzeżenie, do 41 znaków; puste = wszystko działa
  std::string ostrzezenie() const {
    if (ot_ostrzezenie)
      if (std::string o = ot_ostrzezenie(); !o.empty()) return o;
    if (!d.ekspander) return "ekspander przekaznikow nie odpowiada";
    if (d.obl) return esphome::str_sprintf("ryzyko oblodzenia, wyrzut %.1f°", d.p[PR_WYRZUT].t);
    if (bez_czasu_) return "brak godziny, harmonogram stoi";
    int n = 0, i0 = 0;
    for (int i = REK_PUNKTOW - 1; i >= 0; i--)
      if (zle_ >> i & 1) n++, i0 = i;
    if (n > 1) return esphome::str_sprintf("nie dzialaja czujniki: %d", n);
    return n ? std::string("nie dziala czujnik: ") + PUNKT_TXT[i0] : std::string();
  }
  std::string skrot() const {
    if (alarm()) return ostrzezenie();
    std::string t = d.wietrz ? esphome::str_sprintf("wietrzenie %d", bieg_trybu(tryb_wietrz_(d.wietrz))) : std::string(tryb_txt(d.u.tryb));
    if (d.boost) t = "boost";
    if (ot_opis) t += ot_opis();
    if (!std::isnan(d.sprawnosc)) t += esphome::str_sprintf(", odzysk %.0f%%", d.sprawnosc);
    if (!std::isnan(d.p[PR_NAWIEW].t)) t += esphome::str_sprintf(", nawiew %.0f°", d.p[PR_NAWIEW].t);
    return t;
  }
  int podgladow() const {
    int n = 0;
    for (const auto &w : widzowie_) n += w.ost && esphome::millis() - w.ost < 15000;
    return n;
  }

  // v0.1.8: "Rozumiem"; rodzaj 0 = starszy moduł. Potwierdza się jedno ostrzeżenie, następne pokaże się od nowa.
  void rozumiem(uint8_t rodzaj, const char *kto) {
    if (!alarm()) return;
    const uint8_t teraz = kolaj::ost_rodzaj(ostrzezenie());
    if (potwierdzony_ == teraz || (rodzaj && rodzaj != teraz)) return;
    potwierdzony_ = teraz;
    ost_alarm_ = esphome::millis();
    ost_obecny_ = ost_alarm_ - 5000;  // rozgłoś od razu
    loguj_(std::string("Ostrzezenie potwierdzone (") + kto + ")");
  }

  // ---------- sieć: co 200 ms ----------
  void petla(const float *t, const float *h) {
    if (!gotowe_ || !w_sieci || !aktywny) return;
    uint32_t ms = esphome::millis();
    if (gniazdo_ < 0 && !otworz_(ms)) return;
    odbierz_(ms, t, h);
    if (ms - ost_obecny_ >= 5000) {
      ost_obecny_ = ms;
      SyncObecny o{};
      o.rola = M_REKUPERACJA;
      std::string s = skrot();
      if (o.alarm = alarm(); o.alarm) {
        if (potwierdzony_ == kolaj::ost_rodzaj(s)) {
          ost_alarm_ = ms;
          o.alarm |= kolaj::OST_WIDZIANE;
        }
      }
      if (potwierdzony_ && ms - ost_alarm_ > kolaj::OST_PAMIEC_MS) potwierdzony_ = 0;
      strncpy(o.opis, s.c_str(), sizeof(o.opis) - 1);
      while (strlen(o.opis) && ((uint8_t) o.opis[strlen(o.opis) - 1]) == 0xC2) o.opis[strlen(o.opis) - 1] = 0;
      wyslij_(S_OBECNY, &o, sizeof(o), wszyscy_());
      if (++nr_obecny_ % 2) {
        SyncNazwa x{};
        x.prognoza = -1;
        strncpy(x.nazwa, wysw.c_str(), sizeof(x.nazwa) - 1);
        strncpy(x.opis, opis_wysw.c_str(), sizeof(x.opis) - 1);
        wyslij_(S_NAZWA, &x, sizeof(x), wszyscy_());
        SyncEkran e{};
        strncpy(e.co, "Rekuperacja", sizeof(e.co) - 1);
        for (int i = 1; i < ZRODEL && e.czujnikow < CZUJNIKI; i++) e.czujnikow += !std::isnan(t[i]);
        wyslij_(S_EKRAN, &e, sizeof(e), wszyscy_());
      }
    }
    // podgląd z otwartym ekranem pyta co 2 s; zmiana stanu - od razu do wszystkich
    if (zmiana_) {
      zmiana_ = false;
      for (auto &w : widzowie_)
        if (w.ost && ms - w.ost < 15000) wyslij_rek_(w.adres);
    }
  }

 private:
  struct Widz {
    sockaddr_in adres;
    uint32_t ost;
  };
  static const int WIDZOW = 8;
  static const int BUF = 1200;

  // przyciski modułów znają wietrzenie 2 i 3; przy 5 biegach to 3 (100 m3/h) i 4 (130 m3/h)
  int tryb_wietrz_(int n) const { return biegow > 3 ? tryb_biegu(n + 1) : n; }
  int tryb_boost_() const { return biegow > 3 ? tryb_biegu(4) : 3; }
  void loguj_(const std::string &t) {
    ESP_LOGI(TAG, "%s", t.c_str());
    ostatnie = t;
    zmiana_ = true;
  }
  void ustaw_(int tryb) {
    d.u.tryb = tryb;
    if (tryb != TRYB_OFF && !d.wietrz && !d.boost) d.u.ost_bieg = tryb;
    zmien();
    zmiana_ = true;
    if (zastosuj) zastosuj(tryb);
  }
  int minuta_() const {
    struct tm a;
    localtime_r(&teraz_, &a);
    return a.tm_hour * 60 + a.tm_min;
  }
  void koniec_wietrzenia_() {
    if (!d.wietrz) return;
    d.wietrz = 0;
    d.wietrz_s = 0;
    int cel = przed_, od, n, nt;
    if (d.u.harm_wl && czas_ok_) {
      int m = harm_teraz(d.u, minuta_(), od, n, nt);
      if (m >= 0) cel = harm_ost_ = m;
    }
    loguj_(std::string("Koniec wietrzenia - ") + tryb_txt(cel));
    ustaw_(cel);
  }
  void harmonogram_() {
    if (!d.u.harm_wl || !czas_ok_) return;
    int od = 0, n, nt, m = harm_teraz(d.u, minuta_(), od, n, nt);
    if (m < 0 || m == harm_ost_) return;
    harm_ost_ = m;
    loguj_("Harmonogram " + hhmm(od) + ": " + tryb_txt(m));
    if (d.wietrz) return;
    if (d.boost && m != TRYB_OFF) {
      przed_boost_ = m;
      return;
    }
    d.boost = 0;
    ustaw_(m);
  }
  // co sekundę: czego brakuje i co wtedy zrobić. Sterowanie działa na miejscu, więc sam brak Wi-Fi
  // niczego nie zmienia; bez sieci od startu brakuje tylko godziny do harmonogramu.
  void awaria_(const float *t) {
    if (przekazniki_ok) {
      przek_s_ = przekazniki_ok() ? 0 : przek_s_ + 1;
      const bool dobre = przek_s_ < AWAR_PRZEK_S;
      if (dobre != (bool) d.ekspander) {
        d.ekspander = dobre;
        loguj_(dobre ? "Przekazniki znowu odpowiadaja" : "Przekazniki nie odpowiadaja");
      }
    }
    for (int i = 0; i < REK_PUNKTOW; i++) {
      const int z = d.u.zrodlo[i];
      if (z != brak_z_[i]) brak_z_[i] = z, brak_s_[i] = 0;
      if (z && !std::isnan(t[z]) && !(aw.znane >> z & 1)) {
        aw.znane |= 1 << z;
        zmien();
      }
      // czujnik, który nigdy nie działał, nie jest awarią: po prostu go nie podłączono
      if (!z || !std::isnan(t[z]) || !(aw.znane >> z & 1)) brak_s_[i] = 0;
      else if (brak_s_[i] < AWAR_CZUJNIK_S) brak_s_[i]++;
      const bool zly = brak_s_[i] >= AWAR_CZUJNIK_S;
      if (zly == (bool) (zle_ >> i & 1)) continue;
      zle_ ^= 1 << i;
      loguj_(std::string(zly ? "Nie dziala czujnik: " : "Koniec awarii czujnika: ") + PUNKT_TXT[i] + (z ? std::string(" (") + ZRODLO_TXT[z] + ")" : ""));
    }
    if (!d.u.harm_wl || czas_ok_) {
      if (bez_czasu_) loguj_("Praca awaryjna: koniec");
      bez_czasu_ = false;
      czekam_s_ = 0;
    } else if (!bez_czasu_ && ++czekam_s_ >= AWAR_CZAS_S) {
      bez_czasu_ = true;
      harm_ost_ = -2;  // gdy wróci godzina, harmonogram ustawi swój tryb od nowa
      const bool zmiana = aw.bieg != AWAR_BEZ_ZMIAN && !d.wietrz;
      loguj_(std::string("Brak godziny, praca awaryjna: ") + (zmiana ? tryb_txt(aw.bieg) : "bez zmian"));
      if (zmiana) {
        d.boost = 0;
        ustaw_(aw.bieg);  // jeden raz: późniejsza zmiana ręczna zostaje
      }
    }
  }
  void boost_() {
    if (!d.u.boost_wl) {
      if (d.boost) {
        d.boost = 0;
        ustaw_(przed_boost_);
      }
      return;
    }
    float h = d.p[PR_WYCIAG].h;
    if (d.boost && std::isnan(h)) {  // bez pomiaru wilgotności bieg 3 zostałby na stałe
      if (++boost_brak_ * 30 < AWAR_CZUJNIK_S) return;
      d.boost = 0;
      loguj_(std::string("Koniec boost, brak pomiaru wilgotnosci - ") + tryb_txt(przed_boost_));
      ustaw_(przed_boost_);
      return;
    }
    boost_brak_ = 0;
    if (std::isnan(h) || d.u.tryb == TRYB_OFF || d.wietrz) return;
    if (!d.boost) {
      if (h < d.u.prog_boost || m3h_biegu(bieg_teraz()) >= m3h_biegu(bieg_trybu(tryb_boost_()))) return;
      przed_boost_ = d.u.tryb;
      d.boost = 1;
      boost_n_ = 0;
      loguj_(esphome::str_sprintf("Boost: wilgotnosc %.0f%% - bieg %d", h, bieg_trybu(tryb_boost_())));
      ustaw_(tryb_boost_());
    } else if (h >= d.u.prog_boost - 5) {
      boost_n_ = 0;
    } else if (++boost_n_ >= 10) {
      d.boost = 0;
      loguj_(std::string("Koniec boost - ") + tryb_txt(przed_boost_));
      ustaw_(przed_boost_);
    }
  }

  // wiersz historii dla punktu; 0 = punkt bez czujnika
  int wiersz_(int punkt) const {
    if (punkt >= REK_PUNKTOW) return ZRODEL + punkt - REK_PUNKTOW;
    const int z = d.u.zrodlo[punkt];
    return z > 0 && z < ZRODEL ? z : 0;
  }
  // zapisy mogą się różnić godziną (czujnik odłączony): starszy dostaje przerwę do najnowszej godziny
  void wczytaj_historie_() {
    auto x = std::make_unique<HistZapis>();
    uint32_t g[WIERSZY] = {};
    int ile = 0;
    for (int i = 1; i < WIERSZY; i++) {
      if (!esphome::global_preferences->make_preference<HistZapis>(HIST_KLUCZ + i).load(x.get()) || x->magic != HIST_MAGIC || !x->godz) continue;
      memcpy(hist_[i], x->t, sizeof(x->t));
      g[i] = x->godz;
      if (x->godz >= godz_) godz_ = x->godz, dzien_ = x->dzien;
      tmin_[i] = x->tmin;
      tmax_[i] = x->tmax;
      ile++;
    }
    for (int i = 1; i < WIERSZY; i++) {
      if (!g[i] || g[i] == godz_) continue;
      przerwa_(i, g[i], godz_);
      tmin_[i] = tmax_[i] = NAN;  // nie wiadomo, czy z tego samego dnia
    }
    if (ile) ESP_LOGI(TAG, "Wczytano wykresy z pamieci: %d", ile);
  }
  void przerwa_(int wiersz, uint32_t od, uint32_t g) {  // godziny po "od" do g włącznie: brak danych
    for (uint32_t x = od + 1; x <= g && x <= od + AKW_GODZ; x++) hist_[wiersz][x % AKW_GODZ] = AKW_BRAK;
  }

  // średnie godzinowe (temperatury x100, ciśnienie x10) przez 7 dni i min / max dziś
  void historia_(const float *t, time_t teraz) {
    const uint32_t g = teraz / 3600;
    struct tm a;
    localtime_r(&teraz, &a);
    if (a.tm_yday != dzien_) {
      dzien_ = a.tm_yday;
      for (int i = 0; i < WIERSZY; i++) tmin_[i] = tmax_[i] = NAN;
    }
    if (g != godz_) {
      if (g > godz_) zapisz_historie();  // pełna godzina
      if (godz_ && g > godz_)
        for (int i = 0; i < WIERSZY; i++) przerwa_(i, godz_, g);
      godz_ = g;
      for (int i = 0; i < WIERSZY; i++) suma_[i] = 0, ile_[i] = 0;
    }
    const RekOt o = ot_pelne ? ot_pelne() : RekOt{};
    const bool ot_ok = ot_pelne && o.flagi & 1;
    for (int i = 1; i < WIERSZY; i++) {
      const int16_t p = i > ZRODEL && ot_ok ? rek_ot_punkt(o, i - ZRODEL - 1) : INT16_MIN;
      const float v = i < ZRODEL ? t[i] : i == ZRODEL ? bmp_p : p == INT16_MIN ? NAN : p;
      if (std::isnan(v) || (i == ZRODEL && (v < 300 || v > 1200))) continue;
      if (std::isnan(tmin_[i]) || v < tmin_[i]) tmin_[i] = v;
      if (std::isnan(tmax_[i]) || v > tmax_[i]) tmax_[i] = v;
      if (licznik_ % 10) continue;  // próbka co 10 s
      suma_[i] += v;
      ile_[i]++;
      hist_[i][g % AKW_GODZ] = (int16_t) lroundf(suma_[i] / ile_[i] * (i < ZRODEL ? 100 : 10));
      hist_nowa_[i] = true;
    }
  }
  void historia_wykresu_(int punkt, AkwHist &x) const {
    x.ost = godzina_lokalna(teraz_);
    x.czujnik = punkt;
    const int z = wiersz_(punkt);
    const uint32_t ge = teraz_ / 3600;
    for (int i = 0; i < AKW_GODZ; i++) {
      uint32_t g = ge - (AKW_GODZ - 1 - i);
      x.t[i] = z && godz_ && g <= godz_ && g + AKW_GODZ > godz_ ? hist_[z][g % AKW_GODZ] : AKW_BRAK;
    }
  }

  // ---- sieć ----
  static sockaddr_in wszyscy_() {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(SYNC_PORT);
    a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    return a;
  }
  static std::string ip_(const sockaddr_in &a) {
    char t[16] = "";
    inet_ntoa_r(a.sin_addr, t, sizeof(t));
    return t;
  }
  bool otworz_(uint32_t ms) {
    if (ost_proba_ && ms - ost_proba_ < 5000) return false;
    ost_proba_ = ms ? ms : 1;
    int s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s < 0) return false;
    int tak = 1;
    ::setsockopt(s, SOL_SOCKET, SO_BROADCAST, &tak, sizeof(tak));
    ::fcntl(s, F_SETFL, ::fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(SYNC_PORT);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(s, (sockaddr *) &a, sizeof(a)) != 0) {
      ::close(s);
      return false;
    }
    gniazdo_ = s;
    ESP_LOGI(TAG, "Modul Rekuperacja w sieci modulow, port UDP %u", SYNC_PORT);
    return true;
  }
  void wyslij_(SyncTyp typ, const void *dane, size_t ile, const sockaddr_in &dokad) {
    if (sizeof(SyncNaglowek) + ile > (size_t) BUF) return;
    SyncNaglowek n{};
    n.magic = SYNC_MAGIC;
    n.wersja = SYNC_WERSJA;
    n.typ = typ;
    n.dlugosc = ile;
    strncpy(n.nazwa, nazwa.c_str(), sizeof(n.nazwa) - 1);
    memcpy(buf_, &n, sizeof(n));
    if (dane != buf_ + sizeof(n)) memcpy(buf_ + sizeof(n), dane, ile);
    ::sendto(gniazdo_, buf_, sizeof(n) + ile, 0, (const sockaddr *) &dokad, sizeof(dokad));
  }
  void wyslij_rek_(const sockaddr_in &a) {
    RekDane x = d;
    x.sol[0] = sol_[0];
    x.sol[1] = sol_[1];
    x.ost_polecenie = ost_pol_;
    x.ost_wynik = ost_wynik_;
    // u modułów z ekranem zrodlo 1..6 = punkt ma czujnik; numer źródła jest tylko tutaj
    for (int i = 0; i < REK_PUNKTOW; i++) x.u.zrodlo[i] = d.u.zrodlo[i] ? i + 1 : 0;
    // biegi 4 i 5: starsze moduły widzą bieg 3 (inaczej pokazałyby OFF), nowe (od 0.80) czytają prawdziwy tryb z ost_bieg
    x.u.ost_bieg = d.u.tryb > TRYB_OFF ? d.u.tryb : 0;
    if (d.u.tryb > TRYB_OFF) x.u.tryb = 3;
    wyslij_(S_REK, &x, sizeof(x), a);
    // v0.27: dodatki - BMP i prawdziwe numery źródeł z nazwami (do ustawień na modułach 2,8")
    RekDod y{};
    y.bmp_t = bmp_t_;
    y.bmp_p = bmp_p;
    y.zrodel = ZRODEL;
    const uint16_t c = co2 > 0 && co2 < 20000 ? (uint16_t) lroundf(co2) : 0;  // NAN = 0
    y.co2[0] = c & 255, y.co2[1] = c >> 8;
    for (int i = 0; i < REK_PUNKTOW; i++) y.zr[i] = d.u.zrodlo[i];
    for (int i = 0; i < ZRODEL && i < REK_ZRODEL_MAX; i++) strncpy(y.nazwy[i], ZRODLO_TXT[i], sizeof(y.nazwy[i]) - 1);
    wyslij_(S_REKX, &y, sizeof(y), a);
    if (ot_pelne) {
      RekOt o = ot_pelne();
      if (biegow > 3) o.rez2[0] = b45.m3h[0], o.rez2[1] = b45.m3h[1];
      wyslij_(S_REKOT, &o, sizeof(o), a);
    }
  }
  void widz_(const sockaddr_in &a, uint32_t ms) {
    Widz *w = nullptr, *wolny = nullptr;
    for (auto &p : widzowie_) {
      if (p.ost && p.adres.sin_addr.s_addr == a.sin_addr.s_addr) w = &p;
      if (!wolny && (!p.ost || ms - p.ost > 15000)) wolny = &p;
    }
    if (!w && wolny) {
      w = wolny;
      ESP_LOGI(TAG, "Podglad rekuperacji: %s", ip_(a).c_str());
    }
    if (!w) return;
    w->adres = a;
    w->ost = ms ? ms : 1;
  }
  void nowa_sol_() {
    sol_[0] = esp_random();
    sol_[1] = esp_random();
  }
  bool podpisz_(const SyncPolecenie &p, uint8_t *podpis) const {
    const mbedtls_md_info_t *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    return md && klucz.size() >= 32 &&
           mbedtls_md_hmac(md, (const uint8_t *) klucz.data(), klucz.size(), (const uint8_t *) &p, offsetof(SyncPolecenie, podpis),
                           podpis) == 0;
  }
  void polecenie_(const SyncNaglowek &n, const sockaddr_in &a) {
    SyncPolecenie p;
    memcpy(&p, buf_ + sizeof(SyncNaglowek), sizeof(p));
    uint8_t podpis[32];
    if (!p.id) return;
    if (!podpisz_(p, podpis)) {
      ESP_LOGW(TAG, "Polecenie od %s odrzucone: brak klucza_synchro w tym module", n.nazwa);
      return;
    }
    uint8_t rozne = 0;
    for (int i = 0; i < 32; i++) rozne |= podpis[i] ^ p.podpis[i];
    if (rozne) {
      ESP_LOGW(TAG, "Odrzucone polecenie ze zlym podpisem (%s)", ip_(a).c_str());
      return;
    }
    if (p.id == ost_pol_ || p.sol[0] != sol_[0] || p.sol[1] != sol_[1]) return;
    ost_pol_ = p.id;
    nowa_sol_();
    ost_wynik_ = !std::isnan(p.wartosc) && p.co >= P_REK_TRYB && p.co < P_REK_KONIEC && wykonaj(p.co, p.wartosc, p.ts, n.nazwa) ? 1 : 0;
    wyslij_rek_(a);
  }
  void czujniki_(SyncCzujniki &x, const float *t, const float *h) const {
    auto k = [](float v) { return std::isnan(v) ? SYNC_BRAK : (int16_t) lroundf(v * 10); };
    for (auto &c : x.c) c.t = c.h = c.tmin = c.tmax = SYNC_BRAK;
    for (auto &v : x.hist) v = SYNC_BRAK;
    x.glowny = -1;
    int n = 0, zr_glowny = 0;
    for (int z = 1; z < ZRODEL && n < CZUJNIKI; z++) {
      if (std::isnan(t[z])) continue;
      auto &c = x.c[n];
      strncpy(c.n, ZRODLO_TXT[z], sizeof(c.n) - 1);
      c.t = k(t[z]);
      c.h = k(h[z]);
      c.tmin = k(tmin_[z]);
      c.tmax = k(tmax_[z]);
      if (x.glowny < 0) x.glowny = n, zr_glowny = z;
      n++;
    }
    if (x.glowny < 0 || !czas_ok_) return;
    x.ost = godzina_lokalna(teraz_);
    const uint32_t ge = teraz_ / 3600;
    for (int i = 0; i < 24; i++) {
      uint32_t g = ge - 23 + i;
      int16_t v = godz_ && g <= godz_ && g + AKW_GODZ > godz_ ? hist_[zr_glowny][g % AKW_GODZ] : AKW_BRAK;
      x.hist[i] = v == AKW_BRAK ? SYNC_BRAK : (int16_t) (v / 10);
    }
  }
  void odbierz_(uint32_t ms, const float *t, const float *h) {
    for (int i = 0; i < 6; i++) {
      sockaddr_in a = {};
      socklen_t dl = sizeof(a);
      int n = ::recvfrom(gniazdo_, buf_, BUF, 0, (sockaddr *) &a, &dl);
      if (n < (int) sizeof(SyncNaglowek)) return;
      SyncNaglowek hd;
      memcpy(&hd, buf_, sizeof(hd));
      hd.nazwa[sizeof(hd.nazwa) - 1] = 0;
      int ile = n - (int) sizeof(hd);
      if (hd.magic != SYNC_MAGIC || hd.dlugosc != ile || hd.wersja != SYNC_WERSJA || nazwa == hd.nazwa) continue;
      if (hd.typ == S_CHCE && ile == 1) {
        const int cz = (int8_t) buf_[sizeof(SyncNaglowek)];
        widz_(a, ms);
        wyslij_rek_(a);
        if (cz < 0 || cz >= REK_OT0 + REK_OT_ILE || !czas_ok_) continue;
        static_assert(sizeof(SyncNaglowek) % 4 == 0, "wyrownanie");
        AkwHist &x = *(AkwHist *) (buf_ + sizeof(SyncNaglowek));
        historia_wykresu_(cz, x);
        wyslij_(S_HIST, &x, sizeof(x), a);
      } else if (hd.typ == S_POLECENIE && ile == (int) sizeof(SyncPolecenie)) {
        polecenie_(hd, a);
      } else if (hd.typ == S_ROZUMIEM && ile == 24) {
        char k[24];
        memcpy(k, buf_ + sizeof(SyncNaglowek), sizeof(k));
        const uint8_t rodzaj = (uint8_t) k[23];
        k[23] = 0;
        if (nazwa == k) rozumiem(rodzaj, hd.nazwa);
      } else if (hd.typ == S_CHCE_CZ && ile == 1) {
        SyncCzujniki x{};
        czujniki_(x, t, h);
        wyslij_(S_CZUJNIKI, &x, sizeof(x), a);
      }
    }
  }

  esphome::ESPPreferenceObject pref_;
  esphome::ESPPreferenceObject pref45_;
  bool gotowe_ = false, czas_ok_ = false, zmiana_ = false, bez_czasu_ = false;
  esphome::ESPPreferenceObject pref_aw_;
  uint8_t potwierdzony_ = 0, zle_ = 0;  // rodzaj potwierdzonego ostrzeżenia; punkty bez czujnika (bity)
  int przek_s_ = 0, czekam_s_ = 0, boost_brak_ = 0, brak_s_[REK_PUNKTOW] = {}, brak_z_[REK_PUNKTOW] = {};
  float bmp_t_ = NAN;
  time_t teraz_ = 0;
  uint32_t licznik_ = 0;
  int zapis_za_ = 0, harm_ost_ = -2, przed_ = 0, przed_boost_ = 0, boost_n_ = 0;
  int16_t hist_[WIERSZY][AKW_GODZ];
  bool hist_nowa_[WIERSZY] = {};  // zmiany, których nie ma jeszcze we flashu
  float suma_[WIERSZY] = {}, tmin_[WIERSZY], tmax_[WIERSZY];
  uint16_t ile_[WIERSZY] = {};
  uint32_t godz_ = 0;
  int dzien_ = -1;
  int gniazdo_ = -1;
  uint32_t ost_proba_ = 0, ost_obecny_ = 0, nr_obecny_ = 0, ost_alarm_ = 0;
  uint32_t sol_[2] = {}, ost_pol_ = 0, ost_wynik_ = 0;
  Widz widzowie_[WIDZOW] = {};
  alignas(4) uint8_t buf_[BUF];
};

inline Rekuperator rek;

}  // namespace rek_siec
