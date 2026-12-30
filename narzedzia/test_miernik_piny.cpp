// Test szukania miernika INA219 / INA3221 na pinach (bateria.h, szukaj_), na komputerze:
//   python3 - > /tmp/szukaj.inc  (wycinek bateria.h od "pin złącza czujników wolny dla miernika" do "skończony cykl")
//   g++ -std=c++17 -w -I/tmp -o /tmp/t narzedzia/test_miernik_piny.cpp && /tmp/t
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#define ESP_LOGI(...)
#define ESP_LOGW(...)
namespace pogoda {
enum { PIN_SZUKAM, PIN_DHT, PIN_DS };
struct { int t[2], z[2], g[2], io_[2] = {22, 27};
  int io(int p) { return io_[p]; } bool nasluch(int p) { return g[p]; } int tryb(int p) { return t[p]; } bool zajety(int p) { return z[p]; } } czujniki;
}
static int SDA, SCL; static bool T3; static int zle;
struct MiekkieI2C { bool ok; bool rst = false;
  MiekkieI2C(int d, int c) : ok(d == SDA && c == SCL) {
    for (int p = 0; p < 2; p++) if ((d == pogoda::czujniki.io(p) || c == pogoda::czujniki.io(p)) && (pogoda::czujniki.g[p] || pogoda::czujniki.t[p])) zle++; }
  bool jest(uint8_t x) { return ok && x == 0x40; }
  bool pisz(uint8_t, uint8_t, uint16_t v) { rst = v == 0x8000; return ok; }
  bool czytaj(uint8_t, uint8_t r, uint16_t &v) { v = r == 0xFE ? (T3 ? 0x5449 : 0) : r == 0xFF ? 0x3220 : rst ? 0x399F : 0; return ok; } };
struct B { int pin_scl, sda = 23, scl = 22, kanal = 0; bool trzy = false, byl_ = false, zglosil_brak_ = false; bool (*wspolny)(int) = nullptr;
  void znaleziono_(int d, int c, uint8_t) { sda = d, scl = c, byl_ = true; if (d == 23 || c == 23) pin_scl = d == 23 ? c : d;
    for (int p = 0; p < 2; p++) if (pogoda::czujniki.io(p) == d || pogoda::czujniki.io(p) == c) pogoda::czujniki.z[p] = 1; }
#include "szukaj.inc"
};
static int bledy; static void spr(bool ok, const char *o) { printf("%s %s\n", ok ? "ok  " : "BLAD", o); bledy += !ok; }
static void zero() { for (int p = 0; p < 2; p++) pogoda::czujniki.t[p] = pogoda::czujniki.z[p] = pogoda::czujniki.g[p] = 0; }
int main() {
  const int P[6][2] = {{23, 19}, {19, 23}, {23, 22}, {22, 23}, {27, 22}, {22, 27}};
  for (int ps : {19, 22}) for (auto &p : P) for (int t = 0; t < 2; t++) {
    zero(); SDA = p[0], SCL = p[1], T3 = t; B b{ps}; char o[80];
    sprintf(o, "zwykly SCL %d: SDA %d SCL %d %s, potem ponownie po zgubieniu", ps, SDA, SCL, t ? "INA3221" : "INA219");
    spr(b.szukaj_() && b.sda == SDA && b.scl == SCL && b.trzy == T3 && (SDA == 23 || SCL == 23 || b.pin_scl == ps) && b.szukaj_(), o);
  }
  SDA = 27, SCL = 22, T3 = true;
  { zero(); pogoda::czujniki.t[0] = 1; B b{19}; spr(!b.szukaj_(), "DHT na IO22: CN1 nietykane"); }
  { zero(); pogoda::czujniki.g[1] = pogoda::czujniki.z[1] = 1; B b{19}; spr(!b.szukaj_(), "GPS na IO27: CN1 nietykane"); }
  { zero(); pogoda::czujniki.z[0] = 1; B b{19}; spr(!b.szukaj_(), "licznik na IO22: CN1 nietykane"); }
  { zero(); pogoda::czujniki.z[0] = pogoda::czujniki.z[1] = 1; B b{19}; b.wspolny = [](int) { return true; }; spr(b.szukaj_(), "BMP280 na tej samej parze: miernik znaleziony"); }
  spr(!zle, "ani razu nie dotknieto zajetego pinu"); return bledy;
}
