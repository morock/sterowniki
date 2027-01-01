// Test historii 7 i 30 dni (firmware/moduly/historia.h) - historia w RAM (pełna) i we flashu (zwarta) dają te same wyniki, przejścia
// między nimi niczego nie gubią:
//   g++ -std=c++17 -Wall -DBEZ_EKRANU=1 -I narzedzia/zaslepki -I firmware/czujniki/bez_ekranu -I firmware/moduly
//       narzedzia/test_historia.cpp -o test_historia && ./test_historia
#include <memory>
#include <random>
#include "historia.h"
uint32_t esphome::zegar = 0;
using namespace pogoda;
static int nr = 0;
static void ma(bool ok, const std::string &co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co.c_str());
  if (!ok) exit(1);
}
static std::unique_ptr<Historia> start(bool zwarta) {  // jak po restarcie modułu
  oszcz.ustaw(O_HISTORIA, zwarta);
  auto h = std::make_unique<Historia>();
  h->init();
  return h;
}
static const int TYDZIEN = 5;  // okresy do 7 dni
static bool rowne(float a, float b, float o) { return std::fabs(a - b) <= o; }
static bool te_same(const Historia &a, const Historia &b, time_t t, bool minuty = true) {
  for (int s = 0; s < CZUJNIKI; s++)
    for (int o = 0; o < TYDZIEN + 24; o++) {
      const uint32_t g = t / 3600;
      const Zakres z = zakres(std::min(o, TYDZIEN - 1), t);
      const Wynik x = o < TYDZIEN ? a.zapytaj(s, z.start, z.koniec) : a.zapytaj(s, g - o * 6, g - o * 6 + 1);
      const Wynik y = o < TYDZIEN ? b.zapytaj(s, z.start, z.koniec) : b.zapytaj(s, g - o * 6, g - o * 6 + 1);
      if (x.t_ok != y.t_ok || x.h_ok != y.h_ok || x.tmin != y.tmin || x.tmax != y.tmax || x.hmin != y.hmin || x.hmax != y.hmax ||
          x.kiedy_tmin != y.kiedy_tmin || x.kiedy_hmax != y.kiedy_hmax || x.od != y.od || !rowne(x.tavg, y.tavg, 0.02f) || !rowne(x.havg, y.havg, 0.02f)) {
        printf("czujnik %d okres %d: %.2f/%.2f/%.3f i %.2f/%.2f/%.3f\n", s, o, x.tmin, x.tmax, x.tavg, y.tmin, y.tmax, y.tavg);
        return false;
      }
      int32_t m1[200], n1[200], m2[200], n2[200], l1 = 0, h1 = 0, l2 = 0, h2 = 0;
      const bool w1 = a.wykres(s, z, s < 2, m1, n1, l1, h1), w2 = b.wykres(s, z, s < 2, m2, n2, l2, h2);
      if (w1 != w2 || l1 != l2 || h1 != h2 || memcmp(m1, m2, z.punkty * 4) || memcmp(n1, n2, z.punkty * 4)) return printf("wykres\n"), false;
    }
  return true;
}
int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  std::mt19937 los(7);
  time_t t = 1798000000;
  ma(sizeof(Kubel) == 28 && sizeof(Zwarte) == 4 + 168 * 10, "rozmiary: " + std::to_string(sizeof(Kubel) * 168) + " B i " + std::to_string(sizeof(Zwarte)) + " B");
  // te same pomiary do obu postaci: 10 dni co minutę, z przerwami w pracy
  auto pelna = start(false);
  nvs_dane.clear();
  auto zwarta = start(true);
  auto pomiar = [&](std::initializer_list<std::pair<Historia *, bool>> kto) {  // historia, zwarta (pamięć przydziela pierwszy pomiar)
    const float f = t / 9000.0f, sz = (los() % 100) / 50.0f;
    const float T[6] = {21 + 3 * sinf(f) + sz, NAN, -8 + 9 * sinf(f / 3) - sz, 60 + 20 * sinf(f) + sz, NAN, los() % 50 ? 22 + sz : NAN};
    const float H[6] = {50 + 20 * cosf(f) + sz, los() % 3 ? 40 + sz : NAN, NAN, NAN, NAN, NAN};
    for (auto [h, zw] : kto) {
      oszcz.ustaw(O_HISTORIA, zw);
      for (int i = 0; i < 6; i++) h->dodaj(i, T[i], H[i], t);
    }
  };
  for (int i = 0; i < 14400; i++, t += 60) {
    if (i == 3000) t += 5 * 3600;
    pomiar({{pelna.get(), false}, {zwarta.get(), true}});
  }
  ma(te_same(*pelna, *zwarta, t - 60), "10 dni: min, max, srednie, minuty i wykresy takie same");
  ma(pelna->ile_godzin(0) == zwarta->ile_godzin(0) && zwarta->ile_godzin(0) > 160 && zwarta->ile_godzin(4) == 0, "liczba godzin");

  // moduł z 0.41: we flashu tylko pełna postać; po aktualizacji zwarta
  for (int i = 0; i < 2; i++) {  // za drugim razem ta sama godzina, bez zapisu
    nvs_dane.clear();
    pelna->dodaj(0, 21, 50, t);
    zwarta->dodaj(0, 21, 50, t);
  }
  oszcz = {};
  pelna->zapisz();
  auto &fl = nvs_dane["pogoda_hist"];
  ma(fl.count("h0") && fl["h0"].size() == 4704 && !fl.count("t0"), "stary zapis we flashu");
  auto n = start(true);
  ma(te_same(*pelna, *n, t), "przejecie starego zapisu bez strat");
  {
    fl.clear(), pelna->dodaj(0, 21, 50, t), pelna->zapisz();
    nvs_zepsute = true;
    auto z = start(true);
    ma(fl.count("h0") && !fl.count("t0") && te_same(*pelna, *z, t), "flash pelny: stary zapis zostaje, historia dziala z RAM");
    nvs_zepsute = false;
    z->zapisz();
    ma(!fl.count("h0") && fl.count("t0") && te_same(*pelna, *start(true), t), "i przechodzi, gdy zapis sie uda");
  }
  ma(!fl.count("h0") && !fl.count("h3") && fl.count("t0") && fl.count("w0") && fl.count("t3") && !fl.count("w3"), "po zapisie tylko zwarta, DS18B20 bez wilgotnosci");
  ma(te_same(*pelna, *start(true), t), "odczyt zwartej po restarcie");
  // wyłączenie oszczędzania i z powrotem
  auto w = start(false);
  ma(te_same(*pelna, *w, t), "wylaczenie oszczedzania: powrot do pelnej");
  w->zapisz();
  ma(fl.count("h0") && !fl.count("t0") && !fl.count("w0"), "we flashu znowu tylko pelna");
  auto n2 = start(true);
  n2->zapisz();
  // powrót na chwilę do starszego programu: nie widzi zwartej, zaczyna własną od zera
  {
    auto k = fl;
    fl.clear();
    auto stara = start(false);
    for (int i = 0; i < 180; i++, t += 60) pomiar({{pelna.get(), false}, {stara.get(), false}});
    stara->zapisz();
    for (auto &x : k) fl.insert(x);
  }
  ma(fl.count("h0") && fl.count("t0"), "obie postacie we flashu");
  auto po = start(true);
  const uint32_t g = t / 3600;
  ma(po->ile_godzin(0) >= pelna->ile_godzin(0) - 1 && po->zapytaj(0, g - 100, g - 99).t_ok && po->zapytaj(0, g - 1, g).t_ok, "godziny z obu sie uzupelniaja");
  po->zapisz();
  ma(!fl.count("h0"), "zostaje jedna");
  // dawne 85,0 z DS18B20
  po->dodaj(2, 20, NAN, t += 7200), po->dodaj(2, 20.4f, NAN, t + 60), po->dodaj(2, 85, NAN, t + 120);
  po->zapisz();
  ma(start(true)->zapytaj(2, t / 3600, t / 3600 + 1).tmax < 21, "falszywe 85,0 znika po starcie");
  // długa przerwa, cofnięty zegar, czyszczenie
  t += 30 * 86400;
  po->dodaj(0, 5, 60, t);
  ma(po->ile_godzin(0) == 1 && po->zapytaj(0, t / 3600 - 167, t / 3600 + 1).tmax == 5, "po miesiacu przerwy nie ma starych godzin");
  po->dodaj(0, 7, 60, t - 40 * 86400);
  ma(po->ile_godzin(0) == 1, "zegar cofniety o ponad tydzien");
  po->dodaj(0, 9, 60, t);
  po->wyczysc();
  ma(po->ile_godzin(0) == 0 && start(true)->ile_godzin(0) == 0, "wyczyszczenie takze we flashu");
  {  // nieudany zapis pełnej godziny nie gubi jej
    nvs_dane.clear();
    auto x = start(true);
    t = t / 3600 * 3600;
    x->dodaj(0, 10, 50, t), x->dodaj(0, 11, 51, t += 3600);
    nvs_zepsute = true;
    x->dodaj(0, 12, 52, t += 3600);
    ma(x->zapytaj(0, t / 3600 - 1, t / 3600).tmax == 11, "nieudany zapis: godzina czeka w RAM");
    nvs_zepsute = false;
    x->dodaj(0, 13, 53, t += 3600);
    const auto w = start(true)->zapytaj(0, t / 3600 - 3, t / 3600 + 1);
    ma(w.tmin == 10 && w.tmax == 12 && w.hmax == 52, "i trafia do flasha za nastepnym razem");
  }
  {  // ile czyta i pisze przez dobę: ekran pyta o dzisiejsze min / maks co 10 s
    nvs_dane.clear();
    auto x = start(true);
    nvs_zapisow = nvs_odczytow = 0;
    for (int i = 0; i < 8640; i++, t += 10, esphome::zegar += 10000) {
      if (i % 6 == 0) x->dodaj(0, 20 + sinf(i / 900.0f), 50, t), x->dodaj(2, 60, NAN, t);
      x->dzis(0, t), x->dzis(2, t), x->dzis(4, t), x->ile_godzin(0);
      x->zwolnij_nieuzywane();
    }
    printf("   doba: %d zapisow, %d odczytow\n", nvs_zapisow, nvs_odczytow);
    ma(nvs_zapisow <= 90 && nvs_odczytow < 200, "malo zapisow i odczytow flasha");
  }
  {  // 30 dni: 40 dni pomiarów porównane z policzonymi wprost, z restartami; potem przejście z zapisu 0.51
    nvs_dane.clear();
    esphome::zegar = 0;
    t = 1801000000 / 3600 * 3600;
    std::vector<std::pair<time_t, float>> wsz;
    auto x = start(true);
    auto dni = [&](int ile) {
      for (int i = 0; i < ile * 288; i++, t += 300, esphome::zegar += 300000) {
        const float v = lroundf((10 + 8 * sinf(t / 200000.0f) + 5 * sinf(t / 13000.0f)) * 10) / 10.0f;
        x->dodaj(0, v, 100 - v, t), wsz.push_back({t, v});
        if (i % 1000 == 999) x->zapisz(), x = start(true);
      }
    };
    auto dobrze = [&]() {
      const Zakres z = zakres(5, t - 1);
      const Wynik w = x->zapytaj(0, z.start, z.koniec);
      float mn = 1e9, mx = -1e9, suma = 0;
      time_t kmn = 0, kmx = 0, od = 0;
      int n = 0;
      for (auto [c, v] : wsz) {
        if (c < (time_t) z.start * 3600) continue;
        if (!od) od = c;
        if (v < mn) mn = v, kmn = c;
        if (v > mx) mx = v, kmx = c;
        suma += v, n++;
      }
      int32_t lo, hi;
      static int32_t a[125], b[125];
      const bool jest = x->wykres(0, z, false, a, b, lo, hi);
      int puste = 0;
      for (int i = 0; i < z.punkty; i++) puste += a[i] == LV_CHART_POINT_NONE;
      printf("   %.1f %.1f, %.1f %.1f, %.2f %.2f, wykres %d %d, pustych %d\n", w.tmin, mn, w.tmax, mx, w.tavg, suma / n, (int) lo, (int) hi, puste);
      return jest && fabsf(w.tmin - mn) < 0.05f && fabsf(w.tmax - mx) < 0.05f && std::abs(w.kiedy_tmin - kmn) <= 120 && std::abs(w.kiedy_tmax - kmx) <= 120 &&
             fabsf(w.tavg - suma / n) < 0.1f && fabsf(w.hmin - 100 + mx) < 0.06f && w.od == od && lo == lroundf(mn * 10) && hi == lroundf(mx * 10) && !puste;
    };
    dni(40);
    ma(dobrze(), "30 dni: min, max, srednia, minuty i wykres jak policzone wprost");
    ma(nvs_dane["pogoda_hist"].size() == 5  /* z rekordami */ && nvs_dane["pogoda_hist"]["T0"].size() == sizeof(Miesiac), "zapis miesieczny " + std::to_string(sizeof(Miesiac)) + " B");
    x->zapisz();
    nvs_dane["pogoda_hist"].erase("T0"), nvs_dane["pogoda_hist"].erase("W0");
    wsz.erase(wsz.begin(), wsz.end() - 166 * 12);
    x = start(true);
    x->dodaj(0, wsz.back().second, 100 - wsz.back().second, t - 300), x->zapisz();
    const Zakres z = zakres(5, t - 1);
    ma(nvs_dane["pogoda_hist"].count("T0") && x->zapytaj(0, z.start, z.koniec).t_ok, "po aktualizacji miesiac zaczyna od zapisanych 7 dni");
    dni(35);
    ma(dobrze(), "i dalej rosnie");
    x->wyczysc();
    ma(!nvs_dane["pogoda_hist"].count("T0") && !x->zapytaj(0, z.start, z.koniec).t_ok, "czyszczenie obejmuje miesiac");
  }
  {  // v0.95: ostatnie 24 godziny i max / min od resetu
    nvs_dane.clear();
    rekordy = {};
    for (bool zwarta : {true, false}) {
      nvs_dane.clear();
      rekordy = {};
      auto x = start(zwarta);
      const time_t r = 1798700400;  // pełna godzina
      for (int m = 0; m < 60 * 48; m++) {  // minimum co dobę po 5 godzinach, drugiej doby wyżej
        const int d = m / 1440, k = m % 1440;
        x->dodaj(0, 20 + d + fabsf(k - 300) / 100.0f, 50, r + m * 60);
      }
      const time_t k = r + 48 * 3600 - 60;
      const Wynik w = x->doba(0, k);
      ma(w.t_ok && rowne(w.tmin, 21, 0.01f) && labs((long) (w.kiedy_tmin - (r + 29 * 3600))) <= 300 && w.od == r + 24 * 3600, "24 h: minimum z ostatniej doby i jego godzina");
      const auto &e = rekordy.r[0];
      ma(e.w[1] == 200 && labs((long) e.k[1] - (r + 5 * 3600)) <= 300 && e.w[0] == 324 && e.od[0] == r, "od poczatku: minimum z pierwszej doby");
      rekordy.kasuj(0, false, 25.5f, 50, k);
      ma(e.w[0] == 255 && e.w[1] == 255 && e.od[0] == (uint32_t) k && e.od[1] == r && e.w[2] == 500 && e.k[2], "kasowanie temperatury zostawia wilgotnosc");
      x->dodaj(0, 24.1f, 51, k + 120), x->zapisz();
      rekordy = {};
      x = start(zwarta);
      ma(e.w[1] == 241 && e.k[1] == (uint32_t) k + 120 && e.w[2] == 510 && e.od[0] == (uint32_t) k, "rekordy zostaja po restarcie");
      x->wyczysc();
      ma(!e.od[0] && !x->doba(0, k).t_ok, "czyszczenie historii obejmuje rekordy");
    }
  }
  puts("Wszystko dobrze");
}
