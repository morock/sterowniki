// g++ -std=c++17 -Wall -I firmware/moduly narzedzia/test_monitor.cpp -o /tmp/t && /tmp/t
#define MONITOR_SAMA_LOGIKA
#include "monitor_sieci.h"
#include <fstream>
#include <sstream>
using namespace kolaj;
static int nr = 0, zle = 0;
static bool karta = true, blad = false;
static void ma(bool ok, const char *co) { zle += !ok; printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co); }
static MonOdczyt o(int n, const char *ssid, int rssi, int auth = 3) {
  MonOdczyt x{};
  strncpy(x.ssid, ssid, 32);
  x.bssid[4] = n >> 8, x.bssid[5] = n;
  x.rssi = rssi, x.kanal = 1 + n % 13, x.auth = auth;
  return x;
}
static std::string czytaj(const std::string &p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }
static int wierszy(const std::string &t) { return std::count(t.begin(), t.end(), '\n'); }
static int ile_razy(const std::string &t, const std::string &c) { int n = 0; for (size_t p = 0; (p = t.find(c, p)) != std::string::npos; p++) n++; return n; }
int main() {
  setenv("TZ", "UTC", 1);
  system("rm -rf /tmp/mon_test && mkdir /tmp/mon_test");
  const uint32_t T = 1798270200;
  auto nowy = [](MonitorLogika &m) {
    m.katalog = "/tmp/mon_test/pogodynka/monitor";
    m.karta = [] { return karta; };
    m.dopisz = [](const std::string &p, const std::string &t, const char *n) {
      if (blad) return false;
      struct stat st;
      const bool jest = stat(p.c_str(), &st) == 0 && st.st_size;
      FILE *f = fopen(p.c_str(), "a");
      if (!f) return false;
      if (!jest) fputs(n, f);
      fputs(t.c_str(), f);
      return fclose(f) == 0;
    };
  };
  MonitorLogika m;
  nowy(m);
  m.przygotuj(T);
  ma(m.zapisz(T) && m.plik.empty(), "pusta lista: bez pliku");
  m.widac(o(1, "Dom", -70), T + 1);
  m.widac(o(1, "", -60), T + 9);
  m.widac(o(1, "", -80), T + 20);
  m.widac(o(2, "", -50, 0), T + 2);
  m.widac(o(3, "=1+1;\"x\"", -90, 200), T + 3);
  ma(m.ile == 3 && m.s[0].razy == 3 && m.s[0].naj == -60 && m.s[0].o.rssi == -80 && !strcmp(m.s[0].o.ssid, "Dom"), "ten sam nadajnik to jeden wpis, nazwa zostaje");
  ma(m.bez_hasla() == 1, "bez hasla");
  ma(!m.pora_zapisu(T + 200) && m.pora_zapisu(T + 300), "zapis co 5 minut");
  ma(m.zapisz(T + 300) && m.zapisz(T + 600), "dwa zapisy");
  std::string t = czytaj(m.plik);
  puts(t.c_str());
  ma(wierszy(t) == 4, "drugi zapis zastepuje pierwszy");
  ma(t.find("'=1+1,'x';00:00:00:00:00:03;4;inne;-90;-90;1") != std::string::npos, "nazwa nie psuje arkusza");
  ma(t.find("(ukryta);") != std::string::npos && t.find("bez hasla") != std::string::npos, "ukryta, bez hasla");
  const std::string p1 = m.plik;
  MonitorLogika d;
  nowy(d);
  d.przygotuj(T), d.widac(o(1, "a", -1), T), d.zapisz(T);
  ma(d.plik != p1 && wierszy(czytaj(p1)) == 4, "drugi monitor w tej samej minucie ma swoj plik");

  // spacer: 700 sieci, każda widziana 40 s
  MonitorLogika s;
  nowy(s);
  s.przygotuj(T + 10000);
  uint32_t c = T + 10000;
  for (int i = 0; i < 700; i++, c += 4) {
    for (int k = 0; k < 10; k++) if (i >= k) s.widac(o(1000 + i - k, ("siec" + std::to_string(i - k)).c_str(), -50 - k), c);
    if (s.pora_zapisu(c)) s.zapisz(c);
  }
  ma(s.zapisz(c), "zapis koncowy");
  t = czytaj(s.plik);
  bool raz = true;
  for (int i = 0; i < 700; i++) raz &= ile_razy(t, ";siec" + std::to_string(i) + ";") == 1;
  ma(wierszy(t) == 701 && raz && !s.pominiete && s.razem == 700, "700 sieci: kazda dokladnie raz");
  ma(s.ile <= MonitorLogika::MAKS, "lista ma granice");
  ma(ile_razy(t, "pierwszy_raz") == 1, "jeden naglowek");

  // bez karty, a potem karta wraca
  MonitorLogika b;
  nowy(b);
  karta = false;
  b.przygotuj(T + 20000);
  for (int i = 0; i < 200; i++) b.widac(o(i, "x", -50), T + 20000 + i);
  ma(b.ile == 120 && b.pominiete == 80, "bez karty: pelna lista, reszta policzona");
  ma(!b.zapisz(T + 20300) && b.ile == 120, "bez karty zapis sie nie udaje, lista zostaje");
  karta = true, blad = true;
  ma(!b.zapisz(T + 20301) && b.ile == 120, "blad zapisu: lista zostaje");
  blad = false;
  ma(b.zapisz(T + 20302) && wierszy(czytaj(b.plik)) == 121, "po wlozeniu karty wszystko zapisane");
  // karta wymieniona w trakcie
  remove(b.plik.c_str());
  ma(b.zapisz(T + 20400) && wierszy(czytaj(b.plik)) == 121, "inna karta: plik od nowa");

  // bez godziny, zegar ustawia sie w trakcie
  MonitorLogika z;
  nowy(z);
  z.przygotuj(50);
  z.widac(o(1, "a", -50), 3725);
  ma(MonitorLogika::wiersz(z.s[0]).rfind("+1:02:05;", 0) == 0, "bez godziny: czas od startu");
  ma(z.zapisz(3800) && z.plik.find("bez-daty") != std::string::npos, "plik bez daty");
  z.przesun(T - 3725);
  ma(MonitorLogika::wiersz(z.s[0]).rfind("2026-12-26 ", 0) == 0, "po ustawieniu zegara prawdziwa data");
  for (auto *x : {&m, &d, &s, &b, &z}) x->zwolnij();
  ma(!m.s && !m.zapisz(T), "po zwolnieniu nic nie robi");
  {  // odczyt zapisanego pliku (v0.63)
    MonitorLogika q;
    nowy(q);
    q.przygotuj(T + 90000);
    for (int i = 0; i < 30; i++) q.widac(o(500 + i, i ? ("S" + std::to_string(i)).c_str() : "=wzor", -90 + i, i % 5 ? 3 : 0), T + 90000 + i);
    q.zapisz(T + 90100);
    const std::string plik = q.plik;
    FILE *f = fopen(plik.c_str(), "a");
    fputs("2026-12-27 07:40:12;urwany wier", f);
    fclose(f);
    q.zwolnij();
    MonPlik p;
    MonPlik::Zapis z[8];
    ma(p.otworz(plik) && p.razem == 30 && p.ile() == 30 && p.bez_hasla == 6, "odczyt: 30 sieci, 6 bez hasla, urwany wiersz pominiety");
    ma(p.czytaj(0, z, 8) == 8 && z[0].nazwa == "S29" && z[0].naj == -61 && z[7].nazwa == "S22", "najsilniejsze pierwsze");
    ma(p.czytaj(24, z, 8) == 6 && z[5].nazwa == "=wzor" && z[5].kanal == 1 + 500 % 13 && z[5].zabezp == "bez hasla" && z[5].od.size() == 19, "ostatnia strona, nazwa bez apostrofu");
    ma(p.czytaj(30, z, 8) == 0 && !p.otworz("/tmp/mon_test/nie-ma.csv") && p.ile() == 0, "poza koncem i brak pliku");
    ma(MonPlik::data("sieci-2026-12-26-0740.csv") == "26.12.2026  07:40" && MonPlik::data("sieci-2026-12-26-0740-2.csv") == "26.12.2026  07:40 (2)" && MonPlik::data("sieci-bez-daty.csv") == "sieci-bez-daty", "nazwa pliku jako data");
  }
  puts(zle ? "SA BLEDY" : "wszystko OK");
  return zle;
}
