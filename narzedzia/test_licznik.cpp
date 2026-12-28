// g++ -std=c++17 -Wall -I firmware/moduly -o /tmp/t narzedzia/test_licznik.cpp && /tmp/t
#include "licznik.h"
using namespace kolaj;
static int zle = 0, ile = 0;
#define T(w, o) do { ile++; if (!(w)) zle++, printf("BLAD %d: %s\n", __LINE__, o); } while (0)
static bool ok(double a, double b, double p = 0.01) { return std::fabs(a - b) <= std::fabs(b) * p + 1e-9; }

struct Proba {
  Licznik l;
  LicZbocza z;
  int64_t t = 1000000;
  Proba(int p) { l.ustaw_profil(p, 1), z.min_us = LIC_FILTR[l.u.filtr], z.zbocze(false, t), l.tick(z.odczyt(t), 1, t); }
  // sekundy z impulsami: okres i długość w us; reszta przechodzi na następną sekundę
  int64_t nast = 0, kon = 0;
  void jedz(int sek, int64_t okres, int64_t dl) {
    if (!nast) nast = t + 1000;
    for (int s = 0; s < sek; s++) {
      const int64_t do_ = t + 1000000;
      while (true) {
        if (kon) {
          if (kon > do_) break;
          z.zbocze(false, kon), kon = 0;
        }
        if (!okres || nast > do_) break;
        z.zbocze(true, nast), kon = nast + dl, nast += okres;
      }
      t = do_;
      l.tick(z.odczyt(t), 1, t);
    }
    if (!okres) nast = 0;
  }
};

int main() {
  {  // Webasto: 1,944 imp/s x 0,03 ml = 0,21 l/h
    Proba p(LP_WEBASTO);
    p.l.u.przel = 0.03f;
    p.jedz(3600, 514286, 40000);
    T(ok(p.l.s.razem, 210), "Webasto 210 ml w godzine");
    T(ok(p.l.na_s * 3600, 210, 0.03), "Webasto tempo");
    T(ok(p.l.s.praca, 3600), "czas pracy");
    T(lic_tempo(LJ_LITRY, 210 / 3600.0) == "0.21 l/h", "napis tempa");
    p.jedz(10, 0, 0);
    T(p.l.na_s == 0 && p.l.s.praca < 3606, "po wylaczeniu tempo 0 i czas stoi");
  }
  {  // wtrysk: 4 x 250 ml/min, 3 ms (0,7 ms zwloki), 25 Hz -> 0,0575 x 4,1667 x 4 = 0,958 ml/s
    Proba p(LP_POJAZD);
    p.jedz(100, 40000, 3000);
    T(ok(p.l.s.razem, 95.83, 0.012), "wtrysk z odjeta zwloka");
    p.l.dodaj_droge(1000);
    T(ok(p.l.na_100(), 9.58, 0.012), "l/100 km");
    p.l.u.zwloka = 4000;
    const double r = p.l.s.razem;
    p.jedz(10, 40000, 3000);
    T(p.l.s.razem == r, "impuls krotszy od zwloki nic nie odejmuje");
  }
  {  // czas: dlugi sygnal liczy sie na biezaco, a nie dopiero po zakonczeniu
    Proba p(LP_KOCIOL);
    p.z.przerwa_us = 150000;
    p.z.zbocze(true, p.t + 1);
    for (int i = 0; i < 10; i++) p.t += 1000000, p.l.tick(p.z.odczyt(p.t), 1, p.t);
    T(ok(p.l.s.razem, 50), "podajnik 10 s x 5 g/s");
    p.z.zbocze(false, p.t + 1), p.t += 1000000, p.l.tick(p.z.odczyt(p.t), 1, p.t);
    T(p.l.s.imp == 1 && ok(p.l.s.razem, 50), "po zakonczeniu to samo");
  }
  {  // modul AC: 100 Hz migania to jeden sygnal
    LicZbocza z;
    z.min_us = 50000, z.przerwa_us = 150000;
    z.zbocze(false, 0);
    for (int i = 0; i < 300; i++) z.zbocze(true, 1000 + i * 10000), z.zbocze(false, 6000 + i * 10000);
    T(z.odczyt(3000000).imp == 0 && z.odczyt(3000000).akt, "AC trwa");
    const auto o = z.odczyt(4000000);
    T(o.imp == 1 && ok(o.us, 2995000), "AC jeden impuls");
  }
  {  // drgania styku i zaklocenia
    LicZbocza z;
    z.min_us = 20000;
    z.zbocze(false, 0);
    int64_t t = 1000;
    for (int i = 0; i < 5; i++) z.zbocze(true, t), z.zbocze(false, t + 300), t += 1000;
    z.zbocze(true, t), z.zbocze(false, t + 80000), t += 81000;
    for (int i = 0; i < 5; i++) z.zbocze(true, t), z.zbocze(false, t + 300), t += 1000;
    T(z.odczyt(t).imp == 1 && z.odczyt(t).zakl == 10, "drgania styku: jeden impuls");
    z.zbocze(false, t + 5), z.zbocze(false, t + 9);
    T(z.odczyt(t + 10).imp == 1, "powtorzone zbocze nic nie psuje");
  }
  {  // stan zastany przy starcie
    LicZbocza z;
    z.zbocze(true, 1000), z.zbocze(false, 900000);
    T(z.odczyt(1000000).imp == 0 && z.odczyt(1000000).us == 899000, "zastany sygnal: czas tak, impuls nie");
  }
  {  // gazomierz: 10 l co 60 s
    Proba p(LP_GAZ);
    p.jedz(600, 60000000, 500000);
    T(ok(p.l.na_s * 3600, 600, 0.03), "gaz 0,6 m3/h z odstepu");
    p.jedz(100, 0, 0);
    T(p.l.na_s > 0 && p.l.na_s * 3600 < 400, "bez impulsu tempo spada");
    p.jedz(300, 0, 0);
    T(p.l.na_s == 0, "i w koncu zero");
  }
  {  // generator: godziny x l/h i obroty
    Proba p(LP_GENERATOR);
    p.jedz(3600, 20000, 5000);
    T(ok(p.l.s.razem, 1000) && ok(p.l.obroty, 3000, 0.02), "generator 1 l/h, 3000 obr/min");
  }
  {  // kalibracja miarka
    Proba p(LP_WEBASTO);
    T(std::isnan(p.l.kal_wynik(100)), "bez impulsow brak wyniku");
    p.l.kal_start();
    p.jedz(1660, 500000, 40000);
    T(p.l.kal_imp >= 3319 && ok(p.l.kal_il, 92.96), "licznik pokazal 93 ml");
    const float n = p.l.kal_wynik(100);
    T(ok(n, 0.0301, 0.002) && !p.l.kal_malo(), "nowy przelicznik");
    p.l.przelicznik(n);
    T(p.l.u.skal && !p.l.kal_wl && ok(p.l.u.poprz, 0.028), "zapisany z powrotem do starego");
    p.l.cofnij();
    T(ok(p.l.u.przel, 0.028), "cofniety");
  }
  {  // tankowanie do pelna, dolewka, tankowanie do pelna
    Licznik l;
    l.ustaw_profil(LP_POJAZD, 1);
    l.u.zbiornik = 60000;
    l.tankuj(0, true);
    T(std::isnan(l.prop) && l.s.zostalo == 60000, "pierwsze tankowanie bez propozycji");
    l.dolicz(20000, 0), l.tankuj(10000, false), l.dolicz(18000, 0);
    T(ok(l.s.zostalo, 32000), "zostalo po dolewce");
    l.dodaj_droge(500000);
    T(ok(l.na_100(), 7.6), "38 l na 500 km");
    const float bylo = l.u.przel;
    l.tankuj(31800, true);
    T(ok(l.prop, bylo * 1.1) && ok(l.prop_proc, 10), "propozycja +10 %");
    T(l.s.od_pelna == 0 && l.s.dolane == 0 && l.s.zostalo == 60000, "nowy okres");
    l.dolicz(500, 0), l.tankuj(600, true);
    T(std::isnan(l.prop), "za maly odcinek");
    l.dolicz(30000, 0), l.tankuj(0, true);
    T(std::isnan(l.prop), "bez podanych litrow brak propozycji");
    l.dolicz(10000, 0), l.tankuj(45000, true);
    T(std::isnan(l.prop), "czterokrotna roznica to pomylka");
  }
  {  // dni
    Licznik l;
    l.ustaw_profil(LP_WODA, 1);
    T(!l.nowy_dzien(100), "pierwszy dzien");
    l.dolicz(120, 0);
    T(l.nowy_dzien(101) && l.s.dni[1] == 120 && l.s.dni[0] == 0, "przesuniecie");
    l.dolicz(80, 0);
    T(!l.nowy_dzien(100) && l.s.dni[0] == 80, "zegar cofniety");
    l.nowy_dzien(104);
    T(l.s.dni[3] == 80 && l.s.dni[4] == 120 && l.z_dni(7) == 200, "trzy dni przerwy");
    l.nowy_dzien(200);
    T(l.z_dni(31) == 0 && l.s.razem == 200, "dluga przerwa");
    l.u.cena = 12;
    T(ok(l.koszt(500), 6), "koszt za m3");
  }
  {  // reczny
    Licznik l;
    l.ustaw_profil(LP_RECZNY, 1);
    l.reczny(1), l.reczny(1), l.reczny(-1), l.reczny(-1), l.reczny(-1);
    T(l.s.razem == 0 && l.s.imp == 0, "+1 / -1 nie schodzi ponizej zera");
  }
  {  // napisy, zapis
    T(lic_ile(LJ_LITRY, 93) == "93 ml" && lic_ile(LJ_LITRY, 640) == "0.64 l" && lic_ile(LJ_DROGA, 0.35) == "350 mm" && lic_ile(LJ_DROGA, 12.44) == "12.4 m" && lic_ile(LJ_DROGA, 3210) == "3.21 km", "napisy ilosci");
    T(lic_ile(LJ_M3, 1234) == "1.23 m3" && lic_ile(LJ_SZT, 3) == "3 szt" && lic_ile(LJ_GODZ, 5400) == "1.5 h" && lic_ile(LJ_LITRY, 0) == "0 ml", "napisy ilosci 2");
    Licznik a, b;
    a.ustaw_profil(LP_POJAZD, 1), a.u.wtryski = 6, a.u.zbiornik = 70000, a.u.cena = 6.49f;
    T(b.z_tekstu(a.tekst().c_str()) && b.u.wtryski == 6 && ok(b.u.przel, a.u.przel, 1e-5) && b.u.zbiornik == 70000, "kopia tekstem");
    T(!b.z_tekstu("1,2,3") && b.u.wtryski == 6 && !b.z_tekstu("99,0,0,0,0,0,0,4,3,1,0,700,1,1,0,0,0") && b.u.wtryski == 6, "zly tekst nic nie zmienia");
    b.u.przel = NAN;
    T(!b.napraw() && !b.wl(), "uszkodzony zapis wylacza licznik");
    T(sizeof(LicUst) == 40 && sizeof(LicStan) == 208, "rozmiar zapisu (zmiana = nowa wersja)");
  }
  if (zle) printf("%d z %d zle\n", zle, ile);
  else printf("Wszystko OK (%d)\n", ile);
  return zle != 0;
}
