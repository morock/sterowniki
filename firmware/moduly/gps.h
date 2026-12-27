// =====================================================================
//  GPS (NEO-6M i podobne), v0.74: odczyt NMEA, licznik przejazdu i trasa w pliku GPX. Bez ESP i LVGL (narzedzia/test_gps.cpp).
//  Ekrany i UART: gps_ekran.h, włączenie w programie: gps.yaml.
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace gps {

struct Satelita {
  char system;  // 'P' GPS, 'L' GLONASS, 'A' Galileo, 'B' BeiDou...
  int nr, sila;  // sila: dBHz, -1 = widać go tylko w rozkładzie, bez sygnału
};

struct Dane {
  bool pozycja = false;  // z GGA
  bool ruch_ok = false;  // ostatnie RMC miało pozycję i prędkość
  uint32_t rmc = 0;      // ile było RMC (jedno na sekundę)
  int tryb = 1;  // 1 brak, 2 = 2D, 3 = 3D
  double szer = NAN, dlug = NAN;
  float wys = NAN, predk = NAN, kurs = NAN, hdop = NAN;
  int uzyte = 0;
  int rok = 0, mies = 0, dzien = 0, sek_dnia = -1;  // UTC
  std::vector<Satelita> sat, zbierane;
  uint32_t zdan = 0, zlych = 0, ubx = 0;
  uint32_t ostatnie = 0;  // ms ostatniego dobrego zdania
  uint32_t fix_po = 0;    // s od pierwszego zdania do pozycji
  uint32_t pierwsze = 0;
  float predk_max = 0;
  std::string surowe[6];  // najnowsze na końcu, tylko gdy pokaz_surowe
  bool pokaz_surowe = false;
};

// $GPGGA,...*5C: suma XOR między $ a *
inline bool suma_ok(const std::string &z) {
  const size_t g = z.rfind('*');
  if (z.size() < 9 || z[0] != '$' || g == std::string::npos || g + 3 != z.size()) return false;
  if (!isxdigit((uint8_t) z[g + 1]) || !isxdigit((uint8_t) z[g + 2])) return false;
  uint8_t s = 0;
  for (size_t i = 1; i < g; i++) s ^= (uint8_t) z[i];
  return s == strtoul(z.c_str() + g + 1, nullptr, 16);
}
inline std::vector<std::string> pola(const std::string &z) {
  std::vector<std::string> w;
  const size_t k = z.rfind('*');
  size_t a = 1;
  for (size_t i = 1; i <= k; i++)
    if (i == k || z[i] == ',') w.push_back(z.substr(a, i - a)), a = i + 1;
  return w;
}
inline float liczba(const std::string &t) { return t.empty() ? NAN : strtof(t.c_str(), nullptr); }
// ddmm.mmmm, N/S/E/W -> stopnie
inline double stopnie(const std::string &t, const std::string &strona) {
  if (t.empty() || strona.empty()) return NAN;
  const double v = strtod(t.c_str(), nullptr), d = std::floor(v / 100);
  const double w = d + (v - d * 100) / 60;
  return strona[0] == 'S' || strona[0] == 'W' ? -w : w;
}
inline int godzina(const std::string &t) {
  if (t.size() < 6) return -1;
  for (int i = 0; i < 6; i++) if (!isdigit((uint8_t) t[i])) return -1;
  const int n = atoi(t.substr(0, 6).c_str());
  return n / 10000 * 3600 + n / 100 % 100 * 60 + n % 100;
}

inline bool zdanie(Dane &d, const std::string &z, uint32_t ms) {
  if (!suma_ok(z)) {
    d.zlych++;
    return false;
  }
  d.zdan++;
  d.ostatnie = ms;
  if (d.zdan == 1) d.pierwsze = ms;
  if (d.pokaz_surowe) {
    for (int i = 0; i < 5; i++) d.surowe[i].swap(d.surowe[i + 1]);
    d.surowe[5] = z;
  }
  const auto p = pola(z);
  if (p[0].size() != 5) return true;  // zdania producenta, np. $PUBX
  const std::string typ = p[0].substr(2);
  if (typ == "GGA" && p.size() >= 10) {
    const int g = godzina(p[1]);
    if (g >= 0) d.sek_dnia = g;
    d.pozycja = atoi(p[6].c_str()) > 0 && !p[2].empty() && !p[4].empty();
    d.uzyte = atoi(p[7].c_str());
    d.hdop = d.pozycja ? liczba(p[8]) : NAN;
    d.wys = d.pozycja ? liczba(p[9]) : NAN;
    if (d.pozycja) {
      d.szer = stopnie(p[2], p[3]), d.dlug = stopnie(p[4], p[5]);
      if (!d.fix_po) d.fix_po = std::max<uint32_t>(1, (ms - d.pierwsze) / 1000);
    }
  } else if (typ == "RMC" && p.size() >= 10) {
    const int g = godzina(p[1]);
    if (g >= 0) d.sek_dnia = g;
    const bool ok = p[2] == "A";
    d.predk = ok && !p[7].empty() ? liczba(p[7]) * 1.852f : NAN;
    d.kurs = ok ? liczba(p[8]) : NAN;
    if (ok && d.predk > d.predk_max) d.predk_max = d.predk;
    d.ruch_ok = ok && !std::isnan(d.predk) && !p[3].empty() && !p[5].empty();
    if (d.ruch_ok) d.szer = stopnie(p[3], p[4]), d.dlug = stopnie(p[5], p[6]);
    d.rmc++;
    if (p[9].size() == 6) {
      const int n = atoi(p[9].c_str());
      d.dzien = n / 10000, d.mies = n / 100 % 100, d.rok = 2000 + n % 100;
    }
  } else if (typ == "GSA" && p.size() >= 3) {
    d.tryb = std::clamp(atoi(p[2].c_str()), 1, 3);
  } else if (typ == "GSV" && p.size() >= 4) {
    const int ile = atoi(p[1].c_str()), nr = atoi(p[2].c_str());
    const char s = p[0][1];
    if (nr == 1) d.zbierane.clear();
    for (size_t i = 4; i + 3 < p.size() && d.zbierane.size() < 24; i += 4)
      if (!p[i].empty()) d.zbierane.push_back({s, atoi(p[i].c_str()), p[i + 3].empty() ? -1 : atoi(p[i + 3].c_str())});
    if (nr == ile) {  // podmieniamy tylko satelity tego systemu
      auto &v = d.sat;
      v.erase(std::remove_if(v.begin(), v.end(), [s](const Satelita &x) { return x.system == s; }), v.end());
      v.insert(v.end(), d.zbierane.begin(), d.zbierane.end());
      std::stable_sort(v.begin(), v.end(), [](const Satelita &a, const Satelita &b) { return a.sila > b.sila; });
      d.zbierane.clear();
    }
  }
  return true;
}

// Bajty z UART: składa zdania NMEA, a przy okazji poznaje ramki UBX (moduły z dronów bywają w nie przestawione)
struct Skladacz {
  std::string z;
  int u = 0, dl = 0;
  uint8_t a = 0, b = 0;
  // true = przyszło całe dobre zdanie albo ramka
  bool bajt(Dane &d, uint8_t c, uint32_t ms) {
    if (ubx_(c)) return d.ubx++, d.ostatnie = ms, true;
    if (c == '$') { z = "$"; return false; }
    if (z.empty()) return false;
    if (c == '\r' || c == '\n') {
      std::string t;
      t.swap(z);
      return zdanie(d, t, ms);
    }
    if (c < 32 || c > 126 || z.size() > 100) return z.clear(), false;
    z += (char) c;
    return false;
  }
  void od_nowa() { z.clear(), u = 0; }

 private:
  bool ubx_(uint8_t c) {
    switch (u) {
      case 0: u = c == 0xB5; return false;
      case 1: u = c == 0x62 ? 2 : c == 0xB5; a = b = 0; return false;
      case 2: case 3: suma_(c); u++; return false;
      case 4: suma_(c); dl = c; u++; return false;
      case 5: suma_(c); dl |= c << 8; u = dl > 1024 ? 0 : dl ? 6 : 7; return false;
      case 6: suma_(c); if (!--dl) u = 7; return false;
      case 7: u = c == a ? 8 : 0; return false;
      default: u = 0; return c == b;
    }
  }
  void suma_(uint8_t c) { a += c, b += a; }
};

// czas polski: ostatnia niedziela marca i października, 1:00 UTC
inline time_t utc(const Dane &d) {
  if (d.sek_dnia < 0 || !d.rok || d.mies < 1 || d.mies > 12 || d.dzien < 1 || d.dzien > 31) return 0;
  const int r = d.rok - (d.mies <= 2), m = d.mies + (d.mies > 2 ? -3 : 9);
  const long era = r / 400, roe = r - era * 400, doy = (153 * m + 2) / 5 + d.dzien - 1, doe = roe * 365 + roe / 4 - roe / 100 + doy;
  time_t t = (time_t) (era * 146097L + doe - 719468L) * 86400 + d.sek_dnia;
  // starsze moduły liczą tygodnie tylko do 1024 i po latach podają datę sprzed 19,6 roku
  while (t < 1764547200) t += 1024L * 7 * 86400;  // 1.12.2025
  return t;
}
inline time_t w_polsce(time_t t) {
  struct tm x;
  gmtime_r(&t, &x);
  const int nd = x.tm_mday - x.tm_wday;  // najbliższa miniona niedziela (dzień miesiąca)
  bool lato = x.tm_mon > 2 && x.tm_mon < 9;
  if (x.tm_mon == 2 || x.tm_mon == 9) {
    const bool po = nd >= 25 && !(x.tm_wday == 0 && x.tm_hour < 1);
    lato = x.tm_mon == 2 ? po : !po;
  }
  return t + (lato ? 7200 : 3600);
}

// Odległość po powierzchni Ziemi w metrach
inline double odleglosc(double s1, double d1, double s2, double d2) {
  const double r = M_PI / 180, a = sin((s2 - s1) * r / 2), b = sin((d2 - d1) * r / 2);
  return 12742000 * asin(std::min(1.0, sqrt(a * a + cos(s1 * r) * cos(s2 * r) * b * b)));
}
inline int dzien_nr(time_t lokalny) {
  struct tm x;
  gmtime_r(&lokalny, &x);
  return (x.tm_year + 1900) * 10000 + (x.tm_mon + 1) * 100 + x.tm_mday;
}

struct Odcinek {
  double m = 0;       // metry
  uint32_t s = 0;     // sekundy w ruchu
  float max = 0;      // km/h
  uint32_t od = 0;    // początek (UTC)
  float srednia() const { return s ? (float) (m / s * 3.6) : 0; }
};
struct Liczniki {  // zapis w pamięci modułu
  static const uint32_t MAGIC = 0x47505331;
  uint32_t magic = MAGIC;
  int32_t dzien = 0;  // RRRRMMDD, do którego należy "dzis"
  Odcinek ostatni, dzis, razem;
};

struct Punkt {
  int32_t szer, dlug;  // stopnie * 1e6
  int32_t wys;         // m; -9999 = brak
  uint32_t czas;       // UTC
};

// Przejazd zaczyna się po 3 s jazdy powyżej 8 km/h, a kończy po 3 minutach postoju albo bez sygnału
class Przejazd {
 public:
  static constexpr float START = 8, RUCH = 2.5f;
  static const uint32_t POSTOJ = 180000;
  static const int BUFOR = 48;
  Liczniki l;
  bool jedzie = false;
  Punkt p[BUFOR];
  int ile = 0;
  uint32_t zgubione = 0;  // punkty, na które zabrakło karty

  static bool dobry(const Dane &d) { return d.ruch_ok && d.uzyte >= 4 && !std::isnan(d.hdop) && d.hdop <= 6; }

  // po każdym RMC; t = czas UTC z satelitów. 1 = początek przejazdu, -1 = koniec
  int krok(const Dane &d, uint32_t ms, time_t t) {
    if (!dobry(d) || !t) return tick(ms);
    const float v = d.predk;
    const uint32_t dt = ma_ ? ms - ms_ : 0;
    int wynik = 0;
    if (!jedzie) {
      if (v < START) rozped_ = 0;
      else if (!rozped_ || dt > 3000) rozped_ = ms | 1;
      else if (ms - rozped_ >= 2900) {
        jedzie = true;
        wynik = 1;
        l.ostatni = Odcinek();
        l.ostatni.od = (uint32_t) t;
        ile = 0;
        ma_punkt_ = false;
        ruch_ = ms;
        reszta_ = 0;
      }
    } else if (ma_ && dt) {
      if (v >= RUCH) ruch_ = ms;
      double m = 0;
      if (dt <= 3000) m = v >= RUCH ? v / 3.6 * dt / 1000 : 0;  // z prędkości: na postoju pozycja pływa, a licznik stoi
      else if ((m = odleglosc(szer_, dlug_, d.szer, d.dlug)) < 50) m = 0;  // tunel
      else ruch_ = ms;
      nowy_dzien(t);
      if (m > 0) {
        reszta_ += dt;
        const uint32_t s = reszta_ / 1000;
        reszta_ %= 1000;
        for (Odcinek *o : {&l.ostatni, &l.dzis, &l.razem}) o->m += m, o->s += s;
      }
      // pojedynczy skok prędkości to błąd odczytu, a nie rekord
      const float pewna = std::min(v, v_);
      for (Odcinek *o : {&l.ostatni, &l.dzis, &l.razem}) o->max = std::max(o->max, pewna);
    }
    if (jedzie) punkt_(d, v, (uint32_t) t);
    ma_ = true;
    ms_ = ms, v_ = v, szer_ = d.szer, dlug_ = d.dlug;
    return wynik ? wynik : tick(ms);
  }
  // także bez sygnału; -1 = koniec przejazdu
  int tick(uint32_t ms) {
    if (!jedzie || ms - ruch_ < POSTOJ) return 0;
    koniec();
    return -1;
  }
  void koniec() { jedzie = false, rozped_ = 0; }
  bool nowy_dzien(time_t t) {
    const int n = dzien_nr(w_polsce(t));
    if (n == l.dzien) return false;
    l.dzien = n;
    l.dzis = Odcinek();
    l.dzis.od = (uint32_t) t;
    if (!l.razem.od) l.razem.od = (uint32_t) t;
    return true;
  }
  void zeruj_razem(time_t t) { l.razem = Odcinek(), l.razem.od = (uint32_t) t; }

 private:
  // co 5 s, a na zakręcie częściej; na postoju wcale
  void punkt_(const Dane &d, float v, uint32_t t) {
    if (ma_punkt_) {
      if (v < RUCH || t == p_czas_) return;
      const double m = odleglosc(p_szer_, p_dlug_, d.szer, d.dlug);
      float k = std::isnan(d.kurs) || std::isnan(p_kurs_) ? 0 : fabsf(d.kurs - p_kurs_);
      if (k > 180) k = 360 - k;
      if (m < 5 || (t - p_czas_ < 5 && k < 15)) return;
    }
    if (ile == BUFOR) {
      memmove(p, p + 1, sizeof(Punkt) * (BUFOR - 1));
      ile--, zgubione++;
    }
    p[ile++] = {(int32_t) lround(d.szer * 1e6), (int32_t) lround(d.dlug * 1e6), std::isnan(d.wys) ? -9999 : (int32_t) lround(d.wys), t};
    ma_punkt_ = true;
    p_szer_ = d.szer, p_dlug_ = d.dlug, p_czas_ = t, p_kurs_ = d.kurs;
  }
  bool ma_ = false, ma_punkt_ = false;
  uint32_t ms_ = 0, rozped_ = 0, ruch_ = 0, reszta_ = 0, p_czas_ = 0;
  float v_ = 0, p_kurs_ = NAN;
  double szer_ = 0, dlug_ = 0, p_szer_ = 0, p_dlug_ = 0;
};

// Kierunek od pierwszego punktu do drugiego, 0 = północ, 90 = wschód
inline float namiar(double sz1, double dl1, double sz2, double dl2) {
  const double R = M_PI / 180, d = (dl2 - dl1) * R;
  const double k = atan2(sin(d) * cos(sz2 * R), cos(sz1 * R) * sin(sz2 * R) - sin(sz1 * R) * cos(sz2 * R) * cos(d)) / R;
  return (float) (k < 0 ? k + 360 : k);
}

// "Gdzie zaparkowałem" (v0.75): miejsce pierwszego postoju (5 s) po jeździe. Dalej może już być spacer z modułem w ręku,
// dlatego nie koniec przejazdu, który przychodzi dopiero po 3 minutach. Na światłach też zapisuje, następny postój to poprawi.
struct Auto {
  static const uint32_t MAGIC = 0x47505341;
  uint32_t magic = MAGIC;
  int32_t szer = 0, dlug = 0;  // stopnie * 1e6
  uint32_t czas = 0;           // UTC; 0 = nic nie zapisano
};
class Parking {
 public:
  Auto a;
  // true = nowe miejsce, trzeba zapisać w pamięci
  bool krok(const Dane &d, uint32_t ms, time_t t) {
    if (!Przejazd::dobry(d) || !t) return tick(ms);
    if (d.predk >= Przejazd::START) {
      szybko_ = szybko_ && ms - ms_ < 3000 ? szybko_ + 1 : 1;
      if (szybko_ >= 3) jechal_ = true, ostatnio_ = ms;
      stoi_ = 0;
    } else {
      szybko_ = 0;
    }
    ms_ = ms;
    if (!jechal_) return false;
    // ktoś wysiadł w biegu albo wjechał na plac bez zatrzymania: zostaje miejsce, gdzie skończyła się jazda
    if (ms - ostatnio_ > 90000) return zapisz_();
    if (d.predk >= Przejazd::RUCH) stoi_ = 0;
    else if (!stoi_) stoi_ = ms | 1;
    const bool koniec_jazdy = ms == ostatnio_ || ms - ostatnio_ < 60000;
    if (koniec_jazdy) szer_ = d.szer, dlug_ = d.dlug, czas_ = (uint32_t) t;
    return stoi_ && ms > stoi_ && ms - stoi_ >= 4900 ? zapisz_() : false;
  }
  // garaż podziemny: sygnał znika, zanim auto stanie
  bool tick(uint32_t ms) { return jechal_ && ms - ms_ > 60000 ? zapisz_() : false; }
  bool tu(const Dane &d, time_t t) {
    if (!Przejazd::dobry(d) || !t) return false;
    a.szer = (int32_t) lround(d.szer * 1e6), a.dlug = (int32_t) lround(d.dlug * 1e6), a.czas = (uint32_t) t;
    return true;
  }
  void usun() { a = Auto(); }

 private:
  bool jechal_ = false;
  int szybko_ = 0;
  uint32_t ms_ = 0, ostatnio_ = 0, stoi_ = 0, czas_ = 0;
  double szer_ = 0, dlug_ = 0;
  bool zapisz_() {
    jechal_ = false, stoi_ = 0;
    if (a.czas && odleglosc(a.szer / 1e6, a.dlug / 1e6, szer_, dlug_) < 15 && czas_ - a.czas < 600) return false;  // to samo miejsce: bez zapisu
    a.szer = (int32_t) lround(szer_ * 1e6), a.dlug = (int32_t) lround(dlug_ * 1e6), a.czas = czas_;
    return true;
  }
};

// GPX: po każdym dopisaniu plik jest cały, bo w aucie prąd znika bez uprzedzenia (nowe punkty nadpisują zakończenie)
static const char GPX_KONIEC[] = "</trkseg></trk></gpx>\n";
inline std::string gpx_nazwa(uint32_t od) {  // 2026-12-27_21-42.gpx
  const time_t t = w_polsce((time_t) od);
  struct tm x;
  gmtime_r(&t, &x);
  char b[32];
  strftime(b, sizeof(b), "%Y-%m-%d_%H-%M.gpx", &x);
  return b;
}
inline bool gpx_dopisz(const char *plik, const Punkt *p, int ile) {
  static const long K = sizeof(GPX_KONIEC) - 1;
  FILE *f = fopen(plik, "r+b");
  bool ok = true;
  if (f) {
    char b[K + 1] = {};
    ok = fseek(f, -K, SEEK_END) == 0;
    const long skad = ftell(f);
    if (ok && (fread(b, 1, K, f) != (size_t) K || memcmp(b, GPX_KONIEC, K) != 0)) ok = fseek(f, 0, SEEK_END) == 0;
    else if (ok) ok = fseek(f, skad, SEEK_SET) == 0;
  } else {
    f = fopen(plik, "wb");
    if (!f) return false;
    ok = fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<gpx version=\"1.1\" creator=\"Bociek\" xmlns=\"http://www.topografix.com/GPX/1/1\">\n<trk><trkseg>\n", f) >= 0;
  }
  for (int i = 0; i < ile && ok; i++) {
    const time_t t = p[i].czas;
    struct tm x;
    gmtime_r(&t, &x);
    char b[160], c[24], w[24] = "";
    strftime(c, sizeof(c), "%Y-%m-%dT%H:%M:%SZ", &x);
    if (p[i].wys != -9999) snprintf(w, sizeof(w), "<ele>%d</ele>", (int) p[i].wys);
    snprintf(b, sizeof(b), "<trkpt lat=\"%.6f\" lon=\"%.6f\">%s<time>%s</time></trkpt>\n", p[i].szer / 1e6, p[i].dlug / 1e6, w, c);
    ok = fputs(b, f) >= 0;
  }
  if (ok) ok = fputs(GPX_KONIEC, f) >= 0;
  return fclose(f) == 0 && ok;
}
}  // namespace gps
