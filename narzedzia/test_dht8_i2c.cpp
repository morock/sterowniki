// Cały odczyt DHT22 przez MCP23017: prawdziwy kod magistrali (miekkie_i2c.h) na udawanych pinach, z modelem układu i czujników.
//   g++ -std=c++17 -w -I narzedzia/zaslepki_i2c -o test_dht8_i2c narzedzia/test_dht8_i2c.cpp && ./test_dht8_i2c
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../firmware/moduly/miekkie_i2c.h"
#include "../firmware/moduly/dht8_lista.h"
using namespace kolaj;
uint64_t takty = 0;
UdawaneGpio GPIO;
uint32_t GPIO_PIN_MUX_REG[40];
static const int SDA = 27, SCL = 22;
static double us() { return takty / 240.0; }

struct Dht {  // chwile zmian stanu po puszczeniu linii
  std::vector<double> z;
  double puszczona = -1e9, w_dol = -1;
  float t, h;
  void ruszaj() {
    const int H = lroundf(h * 10), T = lroundf(std::fabs(t) * 10) | (t < 0 ? 0x8000 : 0);
    uint8_t d[5] = {(uint8_t) (H >> 8), (uint8_t) H, (uint8_t) (T >> 8), (uint8_t) T, 0};
    d[4] = d[0] + d[1] + d[2] + d[3];
    double x = us() + 30;
    z = {x, x + 80, x += 160};
    for (int i = 0; i < 40; i++) z.push_back(x += 50), z.push_back(x += d[i / 8] >> (7 - i % 8) & 1 ? 70 : 26);
    z.push_back(x + 50);
  }
  bool stan() const {
    bool v = true;
    for (double x : z) {
      if (us() < x) break;
      v = !v;
    }
    return v;
  }
};
struct Mcp {
  bool jest = true;
  uint8_t r[22];  // numeracja BANK = 0: parzyste A, nieparzyste B
  Dht d[16];
  uint16_t sa = 0;
  Mcp() { for (auto &x : r) x = 0; r[0] = r[1] = 0xFF; }
  bool bank() const { return r[0x0A] & 0x80; }
  int reg(uint8_t a) const { return bank() ? (a & 0x0F) * 2 + (a >> 4 & 1) : a; }
  uint8_t czyt(uint8_t a) {
    const int x = reg(a);
    if (x != 0x12 && x != 0x13) return x < 22 ? r[x] : 0;
    uint8_t v = 0;
    for (int i = 0; i < 8; i++) {
      const int n = i + 8 * (x - 0x12);
      const bool wyj = !(r[x - 0x12] >> i & 1);
      v |= (wyj ? r[x + 2] >> i & 1 : sa >> n & 1 ? d[n].stan() : 1) << i;
    }
    return v;
  }
  void pisz(uint8_t a, uint8_t v) {
    const int x = reg(a);
    if (x >= 22) return;
    const uint8_t bylo = r[x];
    r[x] = v;
    if (x == 0x0A || x == 0x0B) r[0x0A] = r[0x0B] = v;
    if (x > 1) return;
    for (int i = 0; i < 8; i++) {
      Dht &c = d[i + 8 * x];
      if (bylo >> i & 1 && !(v >> i & 1) && !(r[0x14 + x] >> i & 1)) c.w_dol = us();
      if (!(bylo >> i & 1) && v >> i & 1 && c.w_dol >= 0) {
        if (us() - c.w_dol > 1000) c.ruszaj();
        c.w_dol = -1;
      }
    }
  }
  // magistrala
  bool ps = true, pc = true, trzyma = false;
  int bit = -1, tryb = 0;  // tryb: 0 cisza, 1 adres, 2 rejestr, 3 zapis, 4 odczyt
  uint8_t baj = 0, wsk = 0, wy = 0;
  uint8_t nast() { const uint8_t w = wsk; if (!(r[0x0A] & 0x20)) wsk++; return w; }
  void ruch(bool s, bool c) {
    if (c && pc && s != ps) {
      if (!s) bit = 0, baj = 0, tryb = jest ? 1 : 0, trzyma = false;
      else tryb = 0, trzyma = false;
    } else if (c && !pc && tryb) {
      if (bit < 8 && tryb != 4) baj = baj << 1 | s;
      if (bit == 8 && tryb == 4 && s) tryb = 0;
    } else if (!c && pc && tryb) {
      if (++bit == 1 && zacznij) bit = 0, zacznij = false;
      if (tryb == 4) {
        if (bit == 9) bit = 0;
        if (bit == 0) wy = czyt(nast());
        trzyma = bit < 8 && !(wy >> (7 - bit) & 1);
      } else if (bit == 8) {
        trzyma = tryb != 1 || baj >> 1 == 0x20;
        if (!trzyma) tryb = 0;
        else if (tryb == 2) wsk = baj;
        else if (tryb == 3) pisz(nast(), baj);
      } else if (bit == 9) {
        trzyma = false, bit = 0;
        tryb = tryb == 1 ? (baj & 1 ? 4 : 2) : 3;
        if (tryb == 4) wy = czyt(nast()), trzyma = !(wy >> 7 & 1);
        baj = 0;
      }
    }
    if (c && !pc) {}
    ps = s, pc = c;
  }
  bool zacznij = false;
};
static Mcp mcp;
static double rosnie = 0, puszczona = -1e9;  // podciąganie podnosi SDA dopiero po takim czasie
bool linia(int p) {
  if (p == SDA) return GPIO.stan[SDA] && !mcp.trzyma && us() - puszczona >= rosnie;
  return GPIO.stan[p];
}
static bool w_ruchu = false, bylo_nisko = false;
static void puszczenie() {
  const bool nisko = !GPIO.stan[SDA] || mcp.trzyma;
  if (bylo_nisko && !nisko) puszczona = us();
  bylo_nisko = nisko;
}
void zmiana() {
  if (w_ruchu) return;
  w_ruchu = true;
  puszczenie();
  // START: pierwszy spadek zegara po nim nie jest bitem
  const bool s = linia(SDA), c = GPIO.stan[SCL];
  if (c && mcp.pc && mcp.ps && !s) mcp.ruch(s, c), mcp.zacznij = true;
  else mcp.ruch(s, c);
  puszczenie();
  mcp.ps = linia(SDA);
  w_ruchu = false;
}
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  for (auto &x : GPIO.stan) x = true;
  uint8_t b[DHT_PROBEK], dt[DHT_PROBEK];
  float t, h;
  uint16_t v;
  mcp.r[0x01] = 0xFE, mcp.r[0x15] = 0x01;  // B0 to włączony przekaźnik
  for (int i : {0, 1, 2, 3, 4, 5, 6, 9, 14}) mcp.sa |= 1 << i, mcp.d[i].t = i * 3.3f - 9, mcp.d[i].h = 30 + i;
  {
    MiekkieI2C m(SDA, SCL);
    sprawdz(m.czytaj(0x20, 0x00, v) && v == 0xFFFE && !m.czytaj(0x21, 0x00, v), "zwykly odczyt i model ukladu");
    const int n = dht_port(m, 0x20, 0, 0x7F, b, dt);
    int suma = 0;
    for (int i = 1; i < n; i++) suma += dt[i];
    printf("   probek %d, co %.1f us\n", n, suma / (n - 1.0));
    bool ok = n > 250;
    for (int i = 0; i < 7; i++) ok &= dht_rozbierz(b, dt, n, i, t, h) == DW_OK && std::fabs(t - mcp.d[i].t) < 0.06f && h == 30 + i;
    sprawdz(ok, "port A: siedem czujnikow w jednym odczycie");
    sprawdz(m.pisz1(0x20, 0x05, 0) && m.czytaj(0x20, 0x00, v) && v == 0xFFFE && mcp.r[0x15] == 1, "powrot do BANK = 0, przekaznik na B0 nietkniety");
  }
  {
    MiekkieI2C m(SDA, SCL);
    const int n = dht_port(m, 0x20, 1, 0x7E, b, dt);
    sprawdz(dht_rozbierz(b, dt, n, 1, t, h) == DW_OK && std::fabs(t - mcp.d[9].t) < 0.06f && dht_rozbierz(b, dt, n, 6, t, h) == DW_OK && dht_rozbierz(b, dt, n, 2, t, h) == DW_CISZA, "port B: dwa czujniki i wolna noga");
    sprawdz(m.pisz1(0x20, 0x05, 0) && mcp.r[0x01] == 0xFE && mcp.r[0x15] == 1 && !(mcp.r[0x0A] & 0xA0), "przekaznik dalej wlaczony");
    for (double r : {0.5, 1.0, 1.3, 2.5}) {
      rosnie = r;
      const int n = dht_port(m, 0x20, 0, 0x7F, b, dt);
      const DhtWynik w = n > 0 ? dht_rozbierz(b, dt, n, 3, t, h) : DW_CISZA;
      printf("   SDA rosnie %.1f us (zmierzone %.2f): probek %d, wynik %d\n", r, m.rosnie / 100.0, n, w);
      sprawdz(r > 2 ? w != DW_OK : w == DW_OK && std::fabs(t - mcp.d[3].t) < 0.06f, "slabsze podciaganie");
      sprawdz(m.pisz1(0x20, 0x05, 0) && !(mcp.r[0x0A] & 0xA0), "powrot");
    }
    rosnie = 0;
    mcp.jest = false;
    sprawdz(dht_port(m, 0x20, 0, 0x7F, b, dt) == -1, "odlaczony ekspander");
  }
  puts("wszystko dobrze");
}
