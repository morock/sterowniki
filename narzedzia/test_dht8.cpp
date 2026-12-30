// Test odczytu DHT22 przez ekspander (firmware/moduly/dht8_lista.h) na udawanych czujnikach:
//   g++ -std=c++17 -Wall -o test_dht8 narzedzia/test_dht8.cpp && ./test_dht8
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
#include "../firmware/moduly/dht8_lista.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static std::mt19937 los(7);
static double r(double a, double b) { return std::uniform_real_distribution<double>(a, b)(los); }
// przebieg jednego czujnika: chwile zmian stanu, od puszczenia linii (zaczyna w stanie 1)
struct Czujnik {
  std::vector<double> z;
  Czujnik(float t, float h, bool zla_suma = false) {
    const int H = lroundf(h * 10), T = lroundf(std::fabs(t) * 10) | (t < 0 ? 0x8000 : 0);
    uint8_t d[5] = {(uint8_t) (H >> 8), (uint8_t) H, (uint8_t) (T >> 8), (uint8_t) T, 0};
    d[4] = d[0] + d[1] + d[2] + d[3] + zla_suma;
    double x = r(20, 40);
    z.push_back(x), z.push_back(x += r(75, 85)), z.push_back(x += r(75, 85));
    for (int i = 0; i < 40; i++) {
      z.push_back(x += r(48, 55));
      z.push_back(x += d[i / 8] >> (7 - i % 8) & 1 ? r(68, 75) : r(22, 30));
    }
    z.push_back(x += r(45, 55));
  }
  bool stan(double t) const {
    bool v = true;
    for (double x : z) {
      if (t < x) break;
      v = !v;
    }
    return v;
  }
};
int main() {
  uint8_t b[DHT_PROBEK], dt[DHT_PROBEK];
  double poczatek = 60;
  auto probkuj = [&](const std::vector<Czujnik> &c, double co, double szum) {
    int n = 0;
    double t = r(poczatek, poczatek + 30), ost = t;
    long poprz = 0;
    for (; n < DHT_PROBEK && t < poczatek + 5730; n++, ost = t, t += co + r(0, szum)) {
      b[n] = 0xFF;
      for (size_t i = 0; i < c.size(); i++)
        if (!c[i].stan(t)) b[n] &= ~(1 << i);
      const long us = lround(t);
      dt[n] = n ? us - poprz : 0, poprz = us;
    }
    (void) ost;
    return n;
  };
  float t = 0, h = 0;
  int zle = 0, n = 0, falsz = 0;
  for (int k = 0; k < 2000; k++) {
    std::vector<Czujnik> c;
    float T[7], H[7];
    for (int i = 0; i < 7; i++) T[i] = lround(r(-400, 800)) / 10.0f, H[i] = lround(r(1, 1000)) / 10.0f, c.emplace_back(T[i], H[i]);
    n = probkuj(c, 18, 0.5);
    for (int i = 0; i < 7; i++) {
      const DhtWynik w = dht_rozbierz(b, dt, n, i, t, h);
      zle += w != DW_OK;
      falsz += w == DW_OK && (std::fabs(t - T[i]) > 0.05f || std::fabs(h - H[i]) > 0.05f);
    }
  }
  printf("   probka co 18 us: nieudanych %d z 14000, falszywych %d, probek %d\n", zle, falsz, n);
  sprawdz(!falsz && zle < 14, "siedem czujnikow naraz, takze mroz");
  for (double co : {16.0, 18.0, 20.0, 22.0, 22.6, 24.0}) {
    zle = falsz = 0;
    for (int k = 0; k < 3000; k++) {
      n = probkuj({Czujnik(21.5f, 47.3f)}, co, 1);
      const DhtWynik w = dht_rozbierz(b, dt, n, 0, t, h);
      zle += w != DW_OK, falsz += w == DW_OK && (t != 21.5f || h != 47.3f);
    }
    printf("   probka co %.0f us: nieudanych %d z 3000, falszywych %d\n", co, zle, falsz);
    sprawdz(!falsz && (co > 20 || zle < 30) && (co < 24 || zle == 3000), co < 24 ? "zapas czasu" : "za rzadkie probki odrzucone w calosci");
  }
  for (double p : {120.0, 170.0, 200.0, 240.0}) {  // słuchamy dopiero po odpowiedzi czujnika, jak na M1 30.12
    poczatek = p, zle = falsz = 0;
    for (int k = 0; k < 3000; k++) {
      const float T = lround(r(-200, 500)) / 10.0f, H = lround(r(1, 1000)) / 10.0f;
      n = probkuj({Czujnik(T, H)}, 22.8, 0.5);
      const DhtWynik w = dht_rozbierz(b, dt, n, 0, t, h);
      zle += w != DW_OK, falsz += w == DW_OK && (std::fabs(t - T) > 0.05f || std::fabs(h - H) > 0.05f);
    }
    printf("   start po %.0f us, probka co 23 us: nieudanych %d z 3000, falszywych %d\n", p, zle, falsz);
    sprawdz(falsz <= 3 && zle < 600, "spozniony poczatek");
  }
  poczatek = 60;
  n = probkuj({Czujnik(-7.3f, 88.8f), Czujnik(20, 50, true)}, 18, 0.5);
  sprawdz(dht_rozbierz(b, dt, n, 0, t, h) == DW_OK && t == -7.3f && h == 88.8f, "ujemna temperatura");
  sprawdz(dht_rozbierz(b, dt, n, 1, t, h) == DW_BLAD, "zla suma odrzucona");
  sprawdz(dht_rozbierz(b, dt, n, 2, t, h) == DW_CISZA, "wolna noga = cisza");
  for (int i = 0; i < n; i++) b[i] &= ~4;
  sprawdz(dht_rozbierz(b, dt, n, 2, t, h) == DW_CISZA, "noga zwarta do masy = cisza");
  {
    Czujnik c(20, 50);  // DHT11: 45 %, 23,4 C
    c = Czujnik(0x1704 / 10.0f, 0x2D00 / 10.0f);
    n = probkuj({c}, 18, 0.5);
    bool d11 = false;
    sprawdz(dht_rozbierz(b, dt, n, 0, t, h, &d11) == DW_OK && d11 && h == 45 && std::fabs(t - 23.4f) < 0.01f, "DHT11 rozpoznany");
  }
  for (int i = 0; i < n; i++) b[i] = los();
  int ok = 0;
  for (int i = 0; i < 8; i++) ok += dht_rozbierz(b, dt, n, i, t, h) == DW_OK;
  sprawdz(!ok, "same zaklocenia odrzucone");
  bool swiezy = !dht_stary(0, 400000);
  for (uint32_t ms : {0u, 6000u, 6001u, 0xFFFFFFFEu}) swiezy &= !dht_stary(dht_chwila(ms), ms) && !dht_stary(dht_chwila(ms), ms + 299000) && dht_stary(dht_chwila(ms), ms + 301000);
  sprawdz(swiezy, "odczyt nie znika zaraz po zapisaniu, dopiero po 5 min");
  puts("wszystko dobrze");
}
