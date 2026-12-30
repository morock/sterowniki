// g++ -std=c++17 -w -DBEZ_EKRANU=1 -I narzedzia/zaslepki -I firmware/czujniki/bez_ekranu -I firmware/moduly -o /tmp/t narzedzia/test_miernik.cpp && /tmp/t
#include "licznik.h"
#include "miernik.h"
using namespace kolaj;
static int zle = 0, ile = 0;
#define T(w, o) do { ile++; if (!(w)) zle++, printf("BLAD %d: %s\n", __LINE__, o); } while (0)
static bool ok(double a, double b, double p = 0.01) { return std::fabs(a - b) <= std::fabs(b) * p + 1e-9; }

int main() {
  {  // 1 h po 360 mA przy 4 V
    TestMiernika t;
    T(t.start(0, 3600, false, 7), "start");
    uint32_t s = 0;
    for (; t.trwa && s < 4000; s++) t.tick(s * 1000, 0, 360, 4, -1);
    T(s == 3600 && !t.trwa && t.jest(), "koniec po godzinie, wynik zostaje");
    T(ok(t.mah, 360, 0.001) && ok(t.wh, 1.44, 0.001), "360 mAh i 1,44 Wh");
    T(t.krok == 16 && t.punktow() == 225, "wykres: 225 punktow po 16 s");
    bool rowno = true;
    for (int i = 0; i < t.punktow(); i++) rowno &= ok(t.d->p[i].sr, 360, 1e-5) && t.d->p[i].mn == 360;
    T(rowno && t.etapow == 1, "rowny prad: jeden etap, rowny wykres");
    T(t.d->e[0].p.n == 3600, "wszystkie probki w etapie");
  }
  {  // laczenie punktow trzyma srednia i skrajne
    TestMiernika t;
    t.start(0, 0, false, 0);
    for (uint32_t s = 0; s < 1000; s++) t.tick(s * 1000, 0, s == 500 ? 900 : (float) (s % 2 ? 110 : 90), 4, -1);
    float mx = 0, mn = 1e9;
    double sr = 0;
    for (int i = 0; i < t.punktow(); i++) mx = std::max(mx, t.d->p[i].mx), mn = std::min(mn, t.d->p[i].mn), sr += t.d->p[i].sr;
    T(mx == 900 && mn == 90, "krotki szczyt widac takze po polaczeniu");
    T(ok(sr / t.punktow(), 100.8, 0.005), "srednia z wykresu");
    T(t.etapow == 1, "pojedynczy szczyt nie robi etapu");
  }
  {  // skoki 120 -> 340 -> 60 mA z szumem
    TestMiernika t;
    t.start(0, 0, false, 0);
    auto szum = [](uint32_t s, float a) { return a * (((s * 7919) % 13) / 6.0f - 1); };
    for (uint32_t s = 0; s < 180; s++) t.tick(s * 1000, 0, (s < 60 ? 120 : s < 120 ? 340 : 60) + szum(s, s >= 60 && s < 120 ? 50 : 8), 4, -1);
    T(t.etapow == 3, "trzy etapy");
    T(t.d->e[1].od == 60 && t.d->e[2].od == 120, "poczatki etapow co do sekundy");
    T(ok(t.d->e[1].p.sr(), 340, 0.03) && ok(t.d->e[2].p.sr(), 60, 0.05), "srednie etapow");
    T(ok(t.d->e[1].skad, 120, 0.05), "skad skoczyl");
    T(t.d->e[0].sek == 60 && t.d->e[1].sek == 60 && t.d->e[2].sek == 60, "czasy etapow");
    double q = 0;
    for (int i = 0; i < 3; i++) q += t.d->e[i].mah;
    T(ok(q, t.mah, 1e-6), "suma etapow = calosc");
    t.nazwij(1, "bardzo dluga nazwa etapu testu");
    T(strlen(t.d->e[1].nazwa) == 19, "nazwa ucieta");
    T(t.etap_w(119) == 1 && t.etap_w(0) == 0 && t.etap_w(170) == 2, "etap w sekundzie");
  }
  {  // najwyzej 20 etapow, potem nic nie ginie
    TestMiernika t;
    t.start(0, 0, false, 0);
    for (uint32_t s = 0; s < 1000; s++) t.tick(s * 1000, 0, s / 20 % 2 ? 300 : 50, 4, -1);
    double q = 0;
    for (int i = 0; i < t.etapow; i++) q += t.d->e[i].mah;
    T(t.etapow == 20 && ok(q, t.mah, 1e-6), "20 etapow i pelna suma");
  }
  {  // brak odczytu przez chwile
    TestMiernika t;
    t.start(0, 100, false, 0);
    uint32_t s = 0;
    for (; t.trwa; s++) t.tick(s * 1000, 0, s > 40 && s < 60 ? NAN : 100, 4, -1);
    T(s == 100 && std::isnan(t.d->p[50].sr) && t.d->p[70].sr == 100, "dziura na wykresie, test trwa");
  }
  {  // plan z badanego modulu: od "bez Wi-Fi" cisza
    PlanEtapow pl;
    TestMiernika t;
    T(pl.etap(0) == -1, "bez wiadomosci brak planu");
    t.start(1, 0, true, 0);
    SyncEtap x;
    x.sek = 35, x.lekki = 64, x.gleboki = 90, x.karta = 0;
    std::string n;
    for (uint32_t s = 0; s < 2000 && t.trwa; s++) {
      const uint32_t ms = s * 1000;
      if (s >= 50 && s < 50 + 7 * 35 && s % 5 == 0) x.etap = (s - 50) / 35, x.trwa = ((s - 50) % 35) * 1000, pl.wez(x, "Panel", ms);
      if (s < 50) T(t.czeka(), "czeka na modul");
      t.tick(ms, s, s < 50 ? 500 : 100 + pl.etap(ms) * 10, 4, pl.etap(ms));
    }
    T(!t.trwa && t.od_ts == 50, "sam ruszyl i sam skonczyl");
    T(t.etapow == 14, "11 etapow bez karty, dwa sny i start");
    T(strcmp(t.d->e[0].nazwa, "ekran 100%") == 0 && strcmp(t.d->e[9].nazwa, "dioda") == 0 && strcmp(t.d->e[11].nazwa, "lekki sen") == 0, "nazwy, karta pominieta");
    T(t.d->e[9].od == 9 * 35 && t.d->e[12].od == 11 * 35 + 64 && t.d->e[13].od == 11 * 35 + 154, "czasy wg planu");
    T(t.d->e[3].p.n == 30 && t.d->e[3].p.mn == 130 && t.d->e[3].p.mx == 130, "pierwsze 5 s etapu pominiete w sredniej");
    x.przerwany = 1, pl.wez(x, "Panel", 0);
    T(pl.etap(0) == -1 && pl.przerwany, "przerwany test");
  }
  {  // niezaczety test znika
    TestMiernika t;
    t.start(0, 0, true, 0), t.stop();
    T(!t.jest(), "czekanie przerwane");
  }
  {  // licznik ze zrodlem INA
    Licznik l;
    l.ustaw_profil(LP_MIERNIK, 1);
    T(l.ina() == 0 && l.u.jm == LJ_AH, "profil");
    for (int s = 0; s < 7200; s++) l.tick_ina(s < 3600 ? 500 : 100, 4, 1);
    T(ok(l.s.razem, 600) && ok(l.wh_razem(), 2.4) && ok(l.mah_razem(), 600), "0,6 Ah i 2,4 Wh");
    T(ok(l.srednio_ma(), 300) && l.imin == 100 && l.imax == 500, "srednia i skrajne");
    l.u.cena = 1;
    T(ok(l.koszt(600), 0.0024), "koszt z Wh");
    T(lic_ile(LJ_AH, 600) == "0.60 Ah" && lic_ile(LJ_AH, 42) == "42 mAh" && lic_tempo(LJ_AH, l.na_s) == "100 mA", "napisy");
    l.zeruj(5);
    T(l.s.od_zera == 0 && l.wh_od_zera() == 0 && std::isnan(l.srednio_ma()) && l.s.razem > 0, "zerowanie");
    l.u.jm = LJ_KWH;
    l.s = LicStan{};
    for (int s = 0; s < 3600; s++) l.tick_ina(250, 4, 1);
    T(ok(l.s.razem, 1) && ok(l.mah_razem(), 250) && ok(l.wh_razem(), 1), "jednostka Wh");
    T(l.napraw(), "ustawienia poprawne");
    std::string z = l.tekst();
    Licznik m;
    T(m.z_tekstu(z.c_str()) && m.u.zrodlo == LZ_INA1 && m.u.jm == LJ_KWH, "kopia");
    m.u.sposob = LS_IMPULSY;
    T(!m.napraw(), "INA z impulsami odrzucone");
  }
  printf("%d sprawdzen, %d zle\n", ile, zle);
  return zle != 0;
}
