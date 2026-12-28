// Test modułu "Rekuperacja" na OpenTherm (firmware/czujniki/opentherm_siec.h), na komputerze:
//   g++ -std=c++17 -Wall -I firmware/czujniki narzedzia/test_opentherm_siec.cpp -o t && ./t
#include "opentherm_siec.h"
#include <vector>
static int ile_t, zle;
#define SPR(w) do { ile_t++; if (!(w)) zle++, printf("ZLE %d: %s\n", __LINE__, #w); } while (0)
using namespace ot;
struct P { std::vector<uint8_t> b; bool w; };
int main() {
  Lacze l;
  SiecRek s{l};
  std::vector<P> out;
  uint32_t los = 7, ms = 100000;
  s.nazwa = "opentherm", s.klucz = std::string(32, 'k');
  s.losowa = [&] { return los += 11; };
  s.hmac = [](const std::string &k, const uint8_t *d, size_t n, uint8_t *o) { for (int i = 0; i < 32; i++) { uint32_t h = i * 77 + k[0]; for (size_t j = 0; j < n; j++) h = h * 31 + d[j]; o[i] = h; } };
  s.wyslij = [&](const uint8_t *b, size_t n, bool w) { out.push_back({{b, b + n}, w}); };
  auto typ = [&](size_t i) { return out[i].b[5]; };
  auto wez = [&](auto &x, size_t i) { SPR(out[i].b.size() == 32 + sizeof x); memcpy(&x, out[i].b.data() + 32, sizeof x); };
  auto daj = [&](uint8_t t, const void *d, size_t n, const char *kto = "cyd") { std::vector<uint8_t> b(32 + n); SyncNaglowek h{}; h.magic = SYNC_MAGIC, h.wersja = 3, h.typ = t, h.dlugosc = n; strcpy(h.nazwa, kto); memcpy(b.data(), &h, 32); memcpy(b.data() + 32, d, n); out.clear(); s.odbierz(b.data(), b.size(), ms); };
  s.oglos(ms); SPR(out.size() == 3 && typ(0) == S_OBECNY && typ(1) == S_NAZWA && typ(2) == S_EKRAN && out[0].w);
  SyncObecny o; wez(o, 0); SPR(!o.alarm && o.rola == 3 && !strcmp(o.opis, "lacze z rekuperatorem"));
  l.ostatnie_ok = ms, l.d.dwor = 6, l.d.dom = 24.3f, l.d.nawiew = 71, l.d.cisn_naw = 74, l.d.cisn_wyw = 20, l.d.kod = 0;
  SPR(s.skrot(ms) == "bieg 1, 71 m3/h, 74/20 Pa");
  s.tick(ms, 497000, 5); l.d.dwor = 8; s.tick(ms, 497000, 5); s.tick(ms, 497002, 5);
  int8_t p0 = 0; daj(S_CHCE, &p0, 1); SPR(out.size() == 4 && typ(0) == S_REK && typ(1) == S_REKX && typ(2) == S_REKOT && typ(3) == S_HIST && !out[0].w);
  RekOt e; wez(e, 2); SPR(e.dwor == 80 && e.dom == 243 && e.nawiew == 71 && e.wywiew == INT16_MIN && e.cisn_naw == 74 && e.cisn_wyw == 20 && e.kod == 0 && e.stan == 255 && e.moc == 255 && e.zadane == 32 && e.flagi == 1 && e.u[0] == INT16_MIN);
  RekDane r; wez(r, 0); SPR(r.p[0].t == 8 && r.p[0].tmin == 6 && std::isnan(r.p[1].t) && r.u.tryb == 1 && r.u.przeplyw[0] == 71 && r.u.przeplyw[2] == 150 && r.u.harm_tryb[0] == -1);
  AkwHist h; wez(h, 3); SPR(h.ost == 497002 && h.t[167] == 800 && h.t[166] == AKW_BRAK && h.t[165] == 700 && h.t[0] == AKW_BRAK);
  int8_t p5 = REK_OT0; daj(S_CHCE, &p5, 1); wez(h, 3); SPR(h.czujnik == REK_OT0 && h.t[167] == 740 && h.t[166] == AKW_BRAK && h.t[165] == 740);
  p5 = REK_OT0 + 2; daj(S_CHCE, &p5, 1); wez(h, 3); SPR(h.t[167] == 710); p5 = REK_OT0 + 3; daj(S_CHCE, &p5, 1); SPR(out.size() == 3);
  uint32_t id = 1;
  auto kaz = [&](uint32_t co, float v, bool zly = false, bool stara = false) { daj(S_CHCE, "\xff", 1); RekDane q; wez(q, 0); SyncPolecenie p{}; p.id = ++id, p.sol[0] = q.sol[0] + stara, p.sol[1] = q.sol[1], p.co = co, p.wartosc = v; s.hmac(s.klucz, (uint8_t *) &p, offsetof(SyncPolecenie, podpis), p.podpis); p.podpis[3] ^= zly; daj(S_POLECENIE, &p, sizeof p); if (!out.empty()) wez(q, 0); auto w = out.empty() ? -1 : (int) q.ost_wynik; daj(S_POLECENIE, &p, sizeof p); SPR(out.empty()); return w; };
  SPR(kaz(P_REK_TRYB, 3) == 1 && l.bieg == 3);
  SPR(kaz(P_REK_TRYB, 2, true) == -1 && kaz(P_REK_TRYB, 2, false, true) == -1 && l.bieg == 3);
  SPR(kaz(P_REK_TRYB, 7) == 0 && kaz(P_REK_HARM_WL, 1) == 0 && kaz(P_REK_TRYB, NAN) == 0 && l.bieg == 3);
  SPR(kaz(P_REK_TRYB, 0) == 1 && l.bieg == 1);
  SPR(kaz(P_REK_WIETRZ, 3) == 1 && l.bieg == 3 && s.wietrz == 3 && kaz(P_REK_WIETRZ, 2) == 1 && l.bieg == 2);
  ms += SiecRek::WIETRZ_MS; s.tick(ms, 0, 0); SPR(l.bieg == 1 && !s.wietrz);
  kaz(P_REK_WIETRZ, 3), kaz(P_REK_WIETRZ, 3); SPR(l.bieg == 1 && !s.wietrz);
  kaz(P_REK_WIETRZ, 3), l.ustaw(2), s.tick(ms, 0, 0); SPR(l.bieg == 2 && !s.wietrz);
  SPR(kaz(P_REK_TRYB, 4) == 1 && l.postoj(ms)); daj(S_CHCE, "\xff", 1); wez(r, 0); SPR(r.u.tryb == 4);
  SPR(kaz(P_REK_ON, 1) == 1 && !l.postoj(ms) && l.bieg == 2);
  s.klucz = ""; SPR(kaz(P_REK_TRYB, 3) == -1 && l.bieg == 2);
  daj(S_CHCE_CZ, "\0", 1); SyncCzujniki c; wez(c, 0); SPR(c.c[1].t == 243 && c.c[2].t == SYNC_BRAK && c.glowny == 0 && c.hist[23] == 80);
  daj(S_CHCE, "\xff", 1, "opentherm"); SPR(out.empty());
  ms += 70000; SPR(s.ostrzezenie(ms) == "rekuperator nie odpowiada"); l.ostatnie_ok = ms; s.tick(ms, 0, 0); l.d.kod = 5; SPR(s.skrot(ms) == "usterka rekuperatora, kod 5");
  l.d.kod = 3; puts(s.skrot(ms).c_str()); SPR(s.ostrzezenie(ms).empty() && s.skrot(ms).find("duzy opor nawiewu") != std::string::npos && s.skrot(ms).size() < 42);
  l.d.kod = 6; SPR(s.ostrzezenie(ms).empty() && s.skrot(ms).find("wywiewu") != std::string::npos);
  l.d.kod = 3, l.d.stan = 1; SPR(s.ostrzezenie(ms) == "usterka rekuperatora, kod 3"); l.d.stan = -1, l.d.kod = 5;
  for (int n = 0; n < 200; n++) { std::vector<uint8_t> b(n, 0x43); s.odbierz(b.data(), n, ms); }
  printf("%d/%d\n", ile_t - zle, ile_t);
  return zle != 0;
}
