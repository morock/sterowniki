// =====================================================================
//  Bociek - płytki z czujnikami w sieci modułów z ekranem (2,8" / 4,3" / 7")
//
//  Moduł co 5 s ogłasza swoją nazwę i pomiary, więc jest na liście "Moduly"
//  i można pokazać jego czujniki na każdym ekranie. Słucha też ostrzeżeń
//  innych modułów: ekranik albo dioda je pokazuje, a przycisk "Rozumiem"
//  ucisza je wszędzie (ostrzezenia.h - kopia z firmware/moduly).
//  Niczym nie steruje, więc nie potrzebuje klucza.
//
//  Struktury idą wprost z pamięci: muszą być bajt w bajt takie jak
//  w firmware/moduly/synchro.h (SYNC_WERSJA 3). Zmiana tam = zmiana tutaj.
//  Test samej logiki: narzedzia/test_siec.cpp
// =====================================================================
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "ostrzezenia.h"

namespace siec {

static const uint16_t PORT = 45028;
static const uint32_t MAGIC = 0x4B4F4332;  // "KOC2"
static const uint8_t WERSJA = 3;
static const int16_t BRAK = INT16_MIN;
static const int CZUJNIKI = 6;   // tyle mieści pakiet
static const int ZRODEL = 8;     // tyle może mieć płytka; wysyłane są pierwsze podłączone
enum Typ : uint8_t { S_OBECNY = 21, S_NAZWA = 26, S_CHCE_CZ = 27, S_CZUJNIKI = 28, S_EKRAN = 29, S_ROZUMIEM = 30, S_WIADOMOSC = 32 };
static const uint8_t M_ODBIOR = 1, M_ROL = 4;

struct Naglowek {
  uint32_t magic;
  uint8_t wersja, typ;
  uint16_t dlugosc;
  char nazwa[24];
};
struct Obecny {
  uint8_t rola, alarm;
  char opis[42];
};
struct Nazwa {
  char nazwa[20], opis[32];
  int16_t prognoza;
  uint8_t rez[10];
};
struct Czujnik {
  char n[12];
  int16_t t, h, tmin, tmax;
};
struct Czujniki {
  Czujnik c[CZUJNIKI];
  int8_t glowny;
  uint8_t rez[3];
  int32_t ost;
  int16_t hist[24];
};
struct Ekran {
  uint8_t czujnikow, rez[3];
  char co[20];
};
static_assert(sizeof(Naglowek) == 32 && sizeof(Obecny) == 44 && sizeof(Nazwa) == 64, "protokol");
static_assert(sizeof(Czujniki) == 176 && sizeof(Ekran) == 24, "protokol");

static const char *const CZ_TXT[ZRODEL] = {"DHT 1", "DHT 2", "DS 1", "DS 2", "DS 3", "DS 4", "BMP/BME", "SHT/AHT"};

inline bool srodek_znaku(char c) { return ((uint8_t) c & 0xC0) == 0x80; }
// kopia do pola w pakiecie, bez ucinania w środku znaku UTF-8
inline void wstaw(char *cel, size_t ile, const std::string &t) {
  size_t n = t.size() < ile ? t.size() : ile - 1;
  while (n && n < t.size() && srodek_znaku(t[n])) n--;
  memset(cel, 0, ile);
  memcpy(cel, t.data(), n);
}
// czcionki modułów z ekranem nie mają polskich liter
inline std::string bez_ogonkow(const std::string &t) {
  static const char *const Z[] = {"ą", "a", "ć", "c", "ę", "e", "ł", "l", "ń", "n", "ó", "o", "ś", "s", "ź", "z", "ż", "z",
                                  "Ą", "A", "Ć", "C", "Ę", "E", "Ł", "L", "Ń", "N", "Ó", "O", "Ś", "S", "Ź", "Z", "Ż", "Z"};
  std::string w = t;
  for (size_t i = 0; i < sizeof(Z) / sizeof(Z[0]); i += 2)
    for (size_t p; (p = w.find(Z[i])) != std::string::npos;) w.replace(p, strlen(Z[i]), Z[i + 1]);
  return w;
}
// tekst na linie po najwyżej n znaków, łamane na spacjach
inline std::vector<std::string> zawin(const std::string &t, size_t n) {
  std::vector<std::string> w;
  std::string linia;
  size_t znakow = 0, spacja = std::string::npos;
  auto dodaj = [&]() {
    if (!linia.empty()) w.push_back(linia);
    linia.clear();
    znakow = 0;
    spacja = std::string::npos;
  };
  for (size_t i = 0; i < t.size(); i++) {
    if (t[i] == '\n') {
      dodaj();
      continue;
    }
    if (!srodek_znaku(t[i])) {
      if (znakow == n) {
        std::string reszta;
        if (t[i] != ' ' && spacja != std::string::npos) {
          reszta = linia.substr(spacja + 1);
          linia.resize(spacja);
        }
        dodaj();
        linia = reszta;
        for (char c : linia) znakow += !srodek_znaku(c);
      }
      if (t[i] == ' ') {
        if (linia.empty()) continue;
        spacja = linia.size();
      }
      znakow++;
    }
    linia += t[i];
  }
  dodaj();
  return w;
}
inline int32_t dni_od_1970(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  return era * 146097 + (int32_t) (yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}

struct Modul {
  std::string nazwa, wysw, opis;
  uint8_t rola = 0, alarm = 0;
  uint32_t ost = 0;
  const std::string &tytul() const { return wysw.empty() ? nazwa : wysw; }
};

// ---------------------------------------------------------------------
//  Logika bez sieci: pakiety wchodzą przez przyjmij(), wychodzą przez wyslij_()
// ---------------------------------------------------------------------
class Logika {
 public:
#ifdef USE_ESP8266
  static const size_t MODULOW = 16;  // mało pamięci; ostrzeżenie i tak zawsze znajdzie miejsce
#else
  static const size_t MODULOW = 24;
#endif
  std::string nazwa, wysw, opis_wysw;
  std::vector<Modul> moduly;
  kolaj::Ostrzezenia ostrz;
  float i2c_t[2] = {NAN, NAN}, i2c_h[2] = {NAN, NAN};  // i2c_czujniki.yaml: BMP/BME, SHT/AHT
  std::function<void(const uint8_t *, int, const char *)> wiadomosc;  // S_WIADOMOSC (wiadomosci.h), gdy płytka ma ekran
  void wiadomosc_wyslij(const void *w, size_t ile) { wszystkim_(S_WIADOMOSC, w, ile); }

  bool alarm() const { return !ostrz.tekst.empty(); }
  void rozumiem() {
    ostrz.kliknieto();
    potwierdz_();
  }
  bool obecny(const Modul &m, uint32_t ms) const { return ms - m.ost < 20000; }

  // co sekundę: 6 pomiarów DHT i DS (NAN = brak) i numer godziny czasu lokalnego (0 = zegar nieustawiony)
  void tick(const float *t, const float *h, int32_t godzina, uint32_t ms) {
    if (godzina && godzina / 24 != dzien_) {
      dzien_ = godzina / 24;
      for (int i = 0; i < ZRODEL; i++) tmin_[i] = tmax_[i] = NAN;
    }
    int gl = -1;
    for (int i = 0; i < ZRODEL; i++) {
      const float v = t_[i] = i < 6 ? t[i] : i2c_t[i - 6];
      h_[i] = i < 6 ? h[i] : i2c_h[i - 6];
      if (std::isnan(v)) continue;
      if (gl < 0) gl = i;
      if (std::isnan(tmin_[i]) || v < tmin_[i]) tmin_[i] = v;
      if (std::isnan(tmax_[i]) || v > tmax_[i]) tmax_[i] = v;
    }
    if (godzina) historia_(gl, godzina);
    for (size_t i = 0; i < moduly.size();)
      if (!obecny(moduly[i], ms)) moduly.erase(moduly.begin() + i);
      else i++;
    ostrz.poczatek(ms);
    for (const auto &m : moduly)
      if (m.alarm) ostrz.dodaj(m.nazwa, m.tytul(), m.opis, 1, m.alarm);
    ostrz.koniec();
    potwierdz_();
  }

  std::string opis() const {
    std::string s;
    for (float x : t_)
      if (!std::isnan(x)) {
        char b[12];
        snprintf(b, sizeof(b), "%.1f°", x);
        s += (s.empty() ? "" : "  ") + std::string(b);
      }
    return s.empty() ? "brak czujnikow" : s;
  }
  void czujniki(Czujniki &x) const {
    auto k = [](float v) { return std::isnan(v) ? BRAK : (int16_t) lroundf(v * 10); };
    memset(&x, 0, sizeof(x));
    for (auto &c : x.c) c.t = c.h = c.tmin = c.tmax = BRAK;
    for (auto &v : x.hist) v = BRAK;
    x.glowny = -1;
    int n = 0;
    for (int i = 0; i < ZRODEL && n < CZUJNIKI; i++) {
      if (std::isnan(t_[i])) continue;
      Czujnik &c = x.c[n];
      wstaw(c.n, sizeof(c.n), CZ_TXT[i]);
      c.t = k(t_[i]);
      c.h = k(h_[i]);
      c.tmin = k(tmin_[i]);
      c.tmax = k(tmax_[i]);
      if (x.glowny < 0) x.glowny = n;
      n++;
    }
    if (x.glowny < 0 || !godz_) return;
    x.ost = godz_;
    for (int i = 0; i < 24; i++) x.hist[i] = hist_[(godz_ - 23 + i) % 24];
  }

  // pakiet z sieci; true = pytanie o czujniki, odpowiedzieć nadawcy
  bool przyjmij(const uint8_t *b, int n, uint32_t ms) {
    Naglowek hd;
    if (n < (int) sizeof(hd)) return false;
    memcpy(&hd, b, sizeof(hd));
    hd.nazwa[sizeof(hd.nazwa) - 1] = 0;
    const int ile = n - (int) sizeof(hd);
    b += sizeof(hd);
    if (hd.magic != MAGIC || hd.wersja != WERSJA || hd.dlugosc != ile || !hd.nazwa[0] || nazwa == hd.nazwa) return false;
    if (hd.typ == S_CHCE_CZ) return ile == 1;
    if (hd.typ == S_OBECNY && ile == (int) sizeof(Obecny)) {
      Obecny o;
      memcpy(&o, b, sizeof(o));
      o.opis[sizeof(o.opis) - 1] = 0;
      if (o.rola >= M_ROL) return false;
      Modul *m = znajdz_(hd.nazwa);
      if (!m) {
        if (moduly.size() < MODULOW) {
          moduly.emplace_back();
          m = &moduly.back();
        } else {  // lista pełna: ostrzegający moduł zajmuje miejsce spokojnego
          if (!o.alarm) return false;
          for (auto &x : moduly)
            if (!x.alarm) m = &x;
          if (!m) return false;
          *m = Modul{};
        }
        m->nazwa = hd.nazwa;
      }
      m->rola = o.rola;
      m->alarm = o.alarm;
      m->opis = o.opis;
      m->ost = ms;
    } else if (hd.typ == S_NAZWA && ile == (int) sizeof(Nazwa)) {
      Nazwa x;
      memcpy(&x, b, sizeof(x));
      x.nazwa[sizeof(x.nazwa) - 1] = 0;
      if (Modul *m = znajdz_(hd.nazwa)) m->wysw = x.nazwa;
    } else if (hd.typ == S_ROZUMIEM && ile == 24) {
      char k[24];
      memcpy(k, b, sizeof(k));
      const uint8_t rodzaj = (uint8_t) k[23];
      k[23] = 0;
      ostrz.przyjmij(k, rodzaj);
    } else if (hd.typ == S_WIADOMOSC && wiadomosc) {
      wiadomosc(b, ile, hd.nazwa);
    }
    return false;
  }

 protected:
  virtual void wszystkim_(Typ typ, const void *dane, size_t ile) = 0;
  void ogloszenie_() {
    Obecny o{};
    o.rola = M_ODBIOR;
    wstaw(o.opis, sizeof(o.opis), opis());
    wszystkim_(S_OBECNY, &o, sizeof(o));
    if (++nr_ % 2 == 0) return;
    Nazwa x{};
    x.prognoza = -1;
    wstaw(x.nazwa, sizeof(x.nazwa), bez_ogonkow(wysw));
    wstaw(x.opis, sizeof(x.opis), bez_ogonkow(opis_wysw));
    wszystkim_(S_NAZWA, &x, sizeof(x));
    Ekran e{};
    wstaw(e.co, sizeof(e.co), "Czujniki");
    for (float v : t_) e.czujnikow += !std::isnan(v) && e.czujnikow < CZUJNIKI;
    wszystkim_(S_EKRAN, &e, sizeof(e));
  }

 private:
  Modul *znajdz_(const char *n) {
    for (auto &m : moduly)
      if (m.nazwa == n) return &m;
    return nullptr;
  }
  void potwierdz_() {
    ostrz.do_wyslania([this](const std::string &kto, uint8_t rodzaj) {
      char k[24];
      wstaw(k, sizeof(k), kto);
      k[23] = (char) rodzaj;
      wszystkim_(S_ROZUMIEM, k, sizeof(k));
    });
  }
  // średnie godzinowe głównego (pierwszego) czujnika, 24 h; zmiana czujnika = od nowa
  void historia_(int gl, int32_t g) {
    if (gl != gl_ || !godz_ || g < godz_ || g - godz_ >= 24) {
      for (auto &v : hist_) v = BRAK;
      gl_ = gl;
      godz_ = g;
      suma_ = 0;
      ile_ = 0;
    }
    while (godz_ < g) {
      hist_[++godz_ % 24] = BRAK;
      suma_ = 0;
      ile_ = 0;
    }
    if (gl < 0) return;
    suma_ += t_[gl];
    ile_++;
    hist_[g % 24] = (int16_t) lroundf(suma_ / ile_ * 10);
  }
  float t_[ZRODEL] = {NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN}, h_[ZRODEL] = {NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN};
  float tmin_[ZRODEL] = {NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN}, tmax_[ZRODEL] = {NAN, NAN, NAN, NAN, NAN, NAN, NAN, NAN};
  int16_t hist_[24];
  float suma_ = 0;
  uint32_t ile_ = 0, nr_ = 0;
  int32_t godz_ = 0, dzien_ = -1;
  int gl_ = -2;
};

}  // namespace siec

#ifndef SIEC_TEST
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#ifdef USE_ESP8266
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include "lwip/sockets.h"
#endif

namespace siec {

class Siec : public Logika {
 public:
  // co 200 ms, tylko przy połączonym Wi-Fi
  void petla() {
    const uint32_t ms = (esphome::millis)();  // nawias: na ESP8266 millis() to makro ESPHome
    if (nazwa.empty() || !otworz_(ms)) return;
    odbierz_(ms);
    if (ms - ost_ >= 5000) {
      ost_ = ms;
      ogloszenie_();
    }
  }

 protected:
  void wszystkim_(Typ typ, const void *dane, size_t ile) override {
#ifdef USE_ESP8266
    wyslij_(typ, dane, ile, IPAddress(255, 255, 255, 255), PORT);
#else
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(PORT);
    a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    wyslij_(typ, dane, ile, a);
#endif
  }

 private:
  size_t zloz_(Typ typ, const void *dane, size_t ile) {
    if (sizeof(Naglowek) + ile > sizeof(buf_)) return 0;
    Naglowek n{};
    n.magic = MAGIC;
    n.wersja = WERSJA;
    n.typ = typ;
    n.dlugosc = ile;
    wstaw(n.nazwa, sizeof(n.nazwa), nazwa);
    memcpy(buf_, &n, sizeof(n));
    memcpy(buf_ + sizeof(n), dane, ile);
    return sizeof(n) + ile;
  }
#ifdef USE_ESP8266
  bool otworz_(uint32_t) {
    if (!otwarte_) otwarte_ = udp_.begin(PORT);
    return otwarte_;
  }
  void wyslij_(Typ typ, const void *dane, size_t ile, IPAddress ip, uint16_t port) {
    const size_t n = otwarte_ ? zloz_(typ, dane, ile) : 0;
    if (!n || !udp_.beginPacket(ip, port)) return;
    udp_.write(buf_, n);
    udp_.endPacket();
  }
  void odbierz_(uint32_t ms) {
    for (int i = 0; i < 6; i++) {
      const int n = udp_.parsePacket();
      if (n <= 0) return;
      if (n > (int) sizeof(buf_)) continue;  // dane pieca - nie dla nas
      if (!przyjmij(buf_, udp_.read(buf_, sizeof(buf_)), ms)) continue;
      Czujniki x;
      czujniki(x);
      wyslij_(S_CZUJNIKI, &x, sizeof(x), udp_.remoteIP(), udp_.remotePort());
    }
  }
  WiFiUDP udp_;
  bool otwarte_ = false;
#else
  bool otworz_(uint32_t ms) {
    if (gniazdo_ >= 0) return true;
    if (proba_ && ms - proba_ < 5000) return false;
    proba_ = ms ? ms : 1;
    const int s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s < 0) return false;
    int tak = 1;
    ::setsockopt(s, SOL_SOCKET, SO_BROADCAST, &tak, sizeof(tak));
    ::fcntl(s, F_SETFL, ::fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(PORT);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(s, (sockaddr *) &a, sizeof(a)) != 0) {
      ::close(s);
      return false;
    }
    gniazdo_ = s;
    ESP_LOGI("siec", "Siec modulow: port UDP %u", PORT);
    return true;
  }
  void wyslij_(Typ typ, const void *dane, size_t ile, const sockaddr_in &a) {
    const size_t n = gniazdo_ >= 0 ? zloz_(typ, dane, ile) : 0;
    if (n) ::sendto(gniazdo_, buf_, n, 0, (const sockaddr *) &a, sizeof(a));
  }
  void odbierz_(uint32_t ms) {
    for (int i = 0; i < 6; i++) {
      sockaddr_in a = {};
      socklen_t dl = sizeof(a);
      const int n = ::recvfrom(gniazdo_, buf_, sizeof(buf_), 0, (sockaddr *) &a, &dl);
      if (n < 0) return;
      if (!przyjmij(buf_, n, ms)) continue;
      Czujniki x;
      czujniki(x);
      wyslij_(S_CZUJNIKI, &x, sizeof(x), a);
    }
  }
  int gniazdo_ = -1;
  uint32_t proba_ = 0;
#endif
  uint32_t ost_ = 0;
  uint8_t buf_[256];
};
inline Siec moduly;

}  // namespace siec
#endif
