// Rekuperator na OpenTherm jako moduł "Rekuperacja" w sieci modułów (UDP 45028), wersja dla ESP8266.
// Ekrany CYD pokazują bieg, przepływ i dwie temperatury, a z kluczem synchronizacji zmieniają bieg i włączają wietrzenie.
// ESP32 ma do tego pełny rek_siec.h. Sama logika bez sieci; test: narzedzia/test_opentherm_siec.cpp
#pragma once
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include "opentherm_brink.h"
#include "rek_protokol.h"

namespace ot {
using namespace rek_siec;

// wszystko, co podaje rekuperator, dla ekranu "Parametry" (CYD od 0.79)
inline RekOt pelne(const Lacze &l, uint32_t ms) {
  const Dane &d = l.d;
  auto i16 = [](float v, float razy) { return std::isnan(v) ? (int16_t) INT16_MIN : (int16_t) lroundf(v * razy); };
  auto u8 = [](int v) { return (uint8_t) (v < 0 || v > 254 ? 255 : v); };
  RekOt x{};
  x.dwor = i16(d.dwor, 10), x.dom = i16(d.dom, 10);
  x.nawiew = i16(d.nawiew, 1), x.wywiew = i16(d.wywiew, 1);
  x.cisn_naw = i16(d.cisn_naw, 1), x.cisn_wyw = i16(d.cisn_wyw, 1);
  for (int i = 0; i < 3; i++) x.u[i] = i16(d.u(i), 1);
  x.moc = u8(std::isnan(d.wydajnosc) ? -1 : (int) d.wydajnosc);
  x.zadane = l.postoj_od && minelo(ms, l.postoj_od) < Lacze::POSTOJ_MS ? 0 : l.reczny_teraz(ms) ? l.reczny : procent(l.bieg);
  x.kod = u8(d.kod), x.komunikat = u8(d.komunikat), x.mroz = u8(d.mroz), x.stan = u8(d.stan);
  x.flagi = (l.polaczony(ms) ? 1 : 0) | (l.sterowany(ms) ? 2 : 0);
  x.dobre = d.ok, x.zle = d.bledow + d.cisz;
  return x;
}

struct SiecRek {
  Lacze &l;
  explicit SiecRek(Lacze &x) : l(x) {}
  std::string nazwa, wysw = "Brink OpenTherm", opis = "Wemos przy rekuperatorze", klucz;
  std::function<void(const uint8_t *, size_t, bool)> wyslij;                                // true = do wszystkich, false = do pytającego
  std::function<void(const std::string &, const uint8_t *, size_t, uint8_t *)> hmac;        // HMAC-SHA256
  std::function<uint32_t()> losowa;
  std::function<void(const std::string &)> loguj;

  static const uint32_t WIETRZ_MS = 3600000;
  uint8_t wietrz = 0;

  // co sekundę; godz = godzina lokalna od 1970, dzien = dzień roku; bez zegara godz = 0
  void tick(uint32_t ms, uint32_t godz, int dzien) {
    if (wietrz && (l.bieg != wietrz || l.postoj(ms))) wietrz = 0;  // zmienione w HA
    if (wietrz && minelo(ms, wietrz_od_) >= WIETRZ_MS) wietrz = 0, l.ustaw(przed_), loguj_("Koniec wietrzenia");
    if (l.polaczony(ms)) bylo_ = true, ost_lacz_ = ms;
    if (!godz) return;
    if (dzien != dzien_) dzien_ = dzien, tmin_[0] = tmin_[1] = tmax_[0] = tmax_[1] = NAN;
    if (godz != godz_) {
      if (!godz_)
        for (auto &h : hist_) for (auto &v : h) v = AKW_BRAK;
      for (uint32_t g = godz_ && godz > godz_ && godz - godz_ < AKW_GODZ ? godz_ + 1 : godz - AKW_GODZ + 1; g <= godz; g++) for (auto &h : hist_) h[g % AKW_GODZ] = AKW_BRAK;
      godz_ = godz;
      for (int i = 0; i < SERII; i++) suma_[i] = 0, ile_[i] = 0;
    }
    const float t[2] = {l.d.dwor, l.d.dom};
    for (int i = 0; i < 2; i++) {
      if (!pewna_(t[i], ms)) continue;
      if (std::isnan(tmin_[i]) || t[i] < tmin_[i]) tmin_[i] = t[i];
      if (std::isnan(tmax_[i]) || t[i] > tmax_[i]) tmax_[i] = t[i];
      suma_[i] += t[i];
      hist_[i][godz % AKW_GODZ] = (int16_t) lroundf(suma_[i] / ++ile_[i] * 100);
    }
    const RekOt o = pelne(l, ms);
    for (int i = 0; i < REK_OT_ILE; i++) {
      const int16_t v = rek_ot_punkt(o, i);
      if (v == INT16_MIN || !(o.flagi & 1)) continue;
      suma_[2 + i] += v;
      hist_[2 + i][godz % AKW_GODZ] = (int16_t) lroundf(suma_[2 + i] / ++ile_[2 + i] * 10);
    }
  }

  std::string ostrzezenie(uint32_t ms) const {
    if (bylo_ && minelo(ms, ost_lacz_) > 60000) return "rekuperator nie odpowiada";
    if (l.d.kod > 0 && !*opor(l.d)) return "usterka rekuperatora, kod " + std::to_string(l.d.kod);
    if (l.d.stan >= 0 && l.d.stan & 0x20) return "brudny filtr rekuperatora";
    return "";
  }
  std::string skrot(uint32_t ms) const {
    std::string s = ostrzezenie(ms);
    if (!s.empty()) return s;
    if (!l.polaczony(ms)) return "lacze z rekuperatorem";
    s = l.postoj(ms) ? std::string("postoj") : (wietrz ? "wietrzenie " : "bieg ") + std::to_string(l.bieg);
    if (!std::isnan(l.d.nawiew)) s += liczba(", %.0f m3/h", l.d.nawiew);
    if (*opor(l.d)) s += std::string(", ") + opor(l.d);
    else if (!std::isnan(l.d.cisn_naw) && !std::isnan(l.d.cisn_wyw)) s += liczba(", %.0f", l.d.cisn_naw) + liczba("/%.0f Pa", l.d.cisn_wyw);
    return s;
  }

  // co 5 s do wszystkich
  void oglos(uint32_t ms) {
    SyncObecny o{};
    o.rola = M_REKUPERACJA;
    o.alarm = !ostrzezenie(ms).empty();
    kopiuj_(o.opis, skrot(ms));
    pakiet_(S_OBECNY, &o, sizeof o, true);
    if (++nr_ % 2 == 0) return;
    SyncNazwa n{};
    n.prognoza = -1;
    kopiuj_(n.nazwa, wysw), kopiuj_(n.opis, opis);
    pakiet_(S_NAZWA, &n, sizeof n, true);
    SyncEkran e{};
    kopiuj_(e.co, "Rekuperacja");
    e.czujnikow = !std::isnan(l.d.dwor) + !std::isnan(l.d.dom);
    pakiet_(S_EKRAN, &e, sizeof e, true);
  }

  void odbierz(const uint8_t *b, size_t n, uint32_t ms) {
    SyncNaglowek h;
    if (n < sizeof h) return;
    memcpy(&h, b, sizeof h);
    h.nazwa[sizeof h.nazwa - 1] = 0;
    const size_t ile = n - sizeof h;
    b += sizeof h;
    if (h.magic != SYNC_MAGIC || h.wersja != SYNC_WERSJA || h.dlugosc != ile || nazwa == h.nazwa) return;
    if (h.typ == S_CHCE && ile == 1) {
      dane(ms);
      const int p = (int8_t) b[0];
      if (p >= 0 && p < REK_OT0 + REK_OT_ILE && godz_) wykres_(p);
    } else if (h.typ == S_CHCE_CZ && ile == 1) czujniki_(ms);
    else if (h.typ == S_POLECENIE && ile == sizeof(SyncPolecenie)) polecenie_(b, h.nazwa, ms);
  }

  void dane(uint32_t ms) {
    if (!sol_[0] && !sol_[1]) nowa_sol_();
    RekDane x{};
    for (auto &p : x.p) p.t = p.h = p.tmin = p.tmax = NAN;
    x.p[PR_CZERPNIA] = {l.d.dwor, NAN, tmin_[0], tmax_[0]};
    x.p[PR_WYCIAG] = {l.d.dom, NAN, tmin_[1], tmax_[1]};
    x.u.magic = REK_MAGIC;
    x.u.zrodlo[PR_CZERPNIA] = 1, x.u.zrodlo[PR_WYCIAG] = 3;  // u modułów z ekranem: numer punktu + 1
    static const int16_t FABR[3] = {70, 100, 150};
    for (int i = 0; i < 3; i++) x.u.przeplyw[i] = std::isnan(l.d.u(i)) ? FABR[i] : (int16_t) l.d.u(i);
    const bool stoi = l.postoj(ms);
    if (!stoi && l.d.nawiew > 0) x.u.przeplyw[l.bieg - 1] = (int16_t) lroundf(l.d.nawiew);  // przepływ zmierzony zamiast ustawionego
    x.u.prog_boost = 70, x.u.prog_obl = 1;
    for (auto &t : x.u.harm_tryb) t = -1;
    x.u.przekazniki = x.ekspander = 1;
    x.u.tryb = stoi ? TRYB_OFF : l.bieg;
    x.u.ost_bieg = l.bieg;
    x.sprawnosc = NAN;
    x.wietrz = wietrz;
    x.wietrz_s = wietrz ? (WIETRZ_MS - (minelo(ms, wietrz_od_))) / 1000 : 0;
    x.sol[0] = sol_[0], x.sol[1] = sol_[1], x.ost_polecenie = ost_pol_, x.ost_wynik = ost_wynik_;
    pakiet_(S_REK, &x, sizeof x, false);
    RekDod y{};
    y.bmp_t = y.bmp_p = NAN;
    y.zrodel = 3;
    y.zr[PR_CZERPNIA] = 1, y.zr[PR_WYCIAG] = 2;
    kopiuj_(y.nazwy[0], "-"), kopiuj_(y.nazwy[1], "Z dworu"), kopiuj_(y.nazwy[2], "Z domu");
    pakiet_(S_REKX, &y, sizeof y, false);
    const RekOt o = pelne(l, ms);
    pakiet_(S_REKOT, &o, sizeof o, false);
  }

  // bez harmonogramu, boost i wyboru źródeł: te polecenia są odrzucane
  bool wykonaj(int co, float v, uint32_t ms, const std::string &kto) {
    const int n = std::isnan(v) ? -1 : (int) lroundf(v);
    if (co == P_REK_TRYB && n >= 0 && n <= TRYB_OFF) {
      wietrz = 0;
      if (n == TRYB_OFF) l.stoj(true, ms);
      else l.ustaw(n ? n : 1);  // Auto = bieg 1
    } else if (co == P_REK_ON) l.stoj(false, ms);
    else if (co == P_REK_WIETRZ && (n == 2 || n == 3)) {
      if (wietrz == n) wietrz = 0, l.ustaw(przed_);  // drugi raz = koniec
      else {
        if (!wietrz) przed_ = l.bieg;
        wietrz = n, wietrz_od_ = ms, l.ustaw(n);
      }
    } else return false;
    loguj_((l.postoj(ms) ? std::string("Postoj (") : (wietrz ? "Wietrzenie " : "Bieg ") + std::to_string(l.bieg) + " (") + kto + ")");
    return true;
  }

 private:
  static bool pewna_(float t, uint32_t ms) { return !std::isnan(t) && t > -45 && t < 60 && ms > 60000; }
  void loguj_(const std::string &t) { if (loguj) loguj(t); }
  template<size_t N> static void kopiuj_(char (&d)[N], const std::string &s) { strncpy(d, s.c_str(), N - 1); }
  void nowa_sol_() { sol_[0] = losowa(), sol_[1] = losowa() | 1; }
  void pakiet_(SyncTyp typ, const void *d, size_t ile, bool wszyscy) {
    uint8_t b[sizeof(SyncNaglowek) + sizeof(AkwHist)];
    static_assert(sizeof(AkwHist) >= sizeof(RekDane) && sizeof(AkwHist) >= sizeof(SyncCzujniki), "bufor");
    SyncNaglowek n{};
    n.magic = SYNC_MAGIC, n.wersja = SYNC_WERSJA, n.typ = typ, n.dlugosc = ile;
    kopiuj_(n.nazwa, nazwa);
    memcpy(b, &n, sizeof n);
    memcpy(b + sizeof n, d, ile);
    wyslij(b, sizeof n + ile, wszyscy);
  }
  void polecenie_(const uint8_t *b, const char *kto, uint32_t ms) {
    SyncPolecenie p;
    memcpy(&p, b, sizeof p);
    if (!p.id || klucz.size() < 32) return;
    uint8_t s[32], rozne = 0;
    hmac(klucz, b, offsetof(SyncPolecenie, podpis), s);
    for (int i = 0; i < 32; i++) rozne |= s[i] ^ p.podpis[i];
    if (rozne) return loguj_("Odrzucone polecenie ze zlym podpisem");
    if (p.id == ost_pol_ || p.sol[0] != sol_[0] || p.sol[1] != sol_[1]) return;
    ost_pol_ = p.id;
    nowa_sol_();
    ost_wynik_ = wykonaj(p.co, p.wartosc, ms, kto);
    dane(ms);
  }
  void wykres_(int punkt) {
    AkwHist x;
    x.ost = godz_, x.czujnik = punkt;
    const int k = punkt == PR_CZERPNIA ? 0 : punkt == PR_WYCIAG ? 1 : punkt >= REK_OT0 ? 2 + punkt - REK_OT0 : -1;
    for (int i = 0; i < AKW_GODZ; i++) x.t[i] = k < 0 ? AKW_BRAK : hist_[k][(godz_ - (AKW_GODZ - 1 - i)) % AKW_GODZ];
    pakiet_(S_HIST, &x, sizeof x, false);
  }
  void czujniki_(uint32_t ms) {
    const auto k = [](float v) { return std::isnan(v) ? SYNC_BRAK : (int16_t) lroundf(v * 10); };
    SyncCzujniki x{};
    for (auto &c : x.c) c.t = c.h = c.tmin = c.tmax = SYNC_BRAK;
    for (auto &v : x.hist) v = SYNC_BRAK;
    const float t[2] = {l.d.dwor, l.d.dom};
    int n = 0, pierwszy = 0;
    for (int i = 0; i < 2; i++) {
      if (std::isnan(t[i])) continue;
      if (!n) pierwszy = i;
      kopiuj_(x.c[n].n, i ? "Z domu" : "Z dworu");
      x.c[n].t = k(t[i]), x.c[n].tmin = k(tmin_[i]), x.c[n].tmax = k(tmax_[i]);
      n++;
    }
    x.glowny = n ? 0 : -1;
    if (n && godz_) {
      x.ost = godz_;
      for (int i = 0; i < 24; i++) {
        const int16_t v = hist_[pierwszy][(godz_ - 23 + i) % AKW_GODZ];
        x.hist[i] = v == AKW_BRAK ? SYNC_BRAK : v / 10;
      }
    }
    pakiet_(S_CZUJNIKI, &x, sizeof x, false);
  }

  static const int SERII = 2 + REK_OT_ILE;  // z dworu, z domu (x100), potem punkty REK_OT0... (x10); ginie po restarcie
  uint32_t wietrz_od_ = 0, ost_lacz_ = 0, godz_ = 0, nr_ = 0, sol_[2] = {}, ost_pol_ = 0, ost_wynik_ = 0, ile_[SERII] = {};
  int przed_ = 1, dzien_ = -1;
  bool bylo_ = false;
  float tmin_[2] = {NAN, NAN}, tmax_[2] = {NAN, NAN}, suma_[SERII] = {};
  int16_t hist_[SERII][AKW_GODZ];
};
}  // namespace ot

#if defined(USE_ESP8266) || defined(USE_ESP32)
namespace ot {
inline SiecRek siec{lacze};  // na ESP32 tylko opis i ostrzeżenia, sieć ma rek_siec.h
}
#endif

#ifdef USE_ESP8266
#include <WiFiUdp.h>
#include <bearssl/bearssl_hmac.h>
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
namespace ot {
inline WiFiUDP udp;
inline bool udp_otwarte = false;
inline void siec_start(const std::string &nazwa, const std::string &klucz) {
  siec.nazwa = nazwa, siec.klucz = klucz;
  siec.losowa = [] { return esphome::random_uint32(); };
  siec.loguj = [](const std::string &t) { ESP_LOGI("ot", "%s", t.c_str()); };
  siec.hmac = [](const std::string &k, const uint8_t *d, size_t n, uint8_t *s) {
    br_hmac_key_context kc;
    br_hmac_context c;
    br_hmac_key_init(&kc, &br_sha256_vtable, k.data(), k.size());
    br_hmac_init(&c, &kc, 0);
    br_hmac_update(&c, d, n);
    br_hmac_out(&c, s);
  };
  siec.wyslij = [](const uint8_t *b, size_t n, bool wszyscy) {
    const IPAddress a = wszyscy ? IPAddress(255, 255, 255, 255) : udp.remoteIP();
    if (udp.beginPacket(a, wszyscy ? SYNC_PORT : udp.remotePort())) udp.write(b, n), udp.endPacket();
  };
}
// w interval 50 ms, tylko z połączonym Wi-Fi
inline void siec_petla(uint32_t ms) {
  static uint32_t ost = 0;
  if (!udp_otwarte && !(udp_otwarte = udp.begin(SYNC_PORT))) return;
  uint8_t b[sizeof(SyncNaglowek) + sizeof(SyncPolecenie)];
  for (int i = 0; i < 6; i++) {
    const int n = udp.parsePacket();
    if (n <= 0) break;
    if (n <= (int) sizeof b && udp.read(b, sizeof b) == n) siec.odbierz(b, n, ms);
  }
  if (ms - ost >= 5000) ost = ms, siec.oglos(ms);
}
}  // namespace ot
#endif
