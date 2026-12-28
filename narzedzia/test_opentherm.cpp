// g++ -std=c++17 -Wall -I firmware/czujniki narzedzia/test_opentherm.cpp -o /tmp/t && /tmp/t
#include <cstdlib>
#include "opentherm_brink.h"
using namespace ot;
static int zle = 0, ile_t = 0;
#define SPR(w) do { ile_t++; if (!(w)) zle++, printf("ZLE %d: %s\n", __LINE__, #w); } while (0)
// odpowiedź rekuperatora jako zbocza; rozrzut = losowe przesunięcie w us
static void graj(Odbiornik &o, uint32_t r, uint32_t t, int rozrzut = 0) {
  bool st = false;
  auto ust = [&](bool s, uint32_t kiedy) { if (s != st) st = s, o.zbocze(s, kiedy + (rozrzut ? rand() % (2 * rozrzut) - rozrzut : 0)); };
  auto bit = [&](bool b) { ust(b, t); ust(!b, t + 500); t += 1000; };
  bit(1);
  for (int i = 31; i >= 0; i--) bit(r >> i & 1);
  bit(1);
}
static uint32_t odp(uint32_t p, int typ, int hb, int lb) {
  uint32_t r = (uint32_t) typ << 28 | (p & 0xFF0000) | hb << 8 | lb;
  return nieparzyste(r) ? r | 0x80000000u : r;
}
int main() {
  for (int id = 0; id < 256; id++) { auto p = pytanie(id, id * 7, id * 3); SPR(!nieparzyste(p) && (p >> 28 & 7) == 0); }  // zawsze odczyt
  SPR(polecenie(50) == 0x10470032u && (polecenie(200) & 0xFF) == 100);  // jak w brink_openhab
  for (int i = 0; i < 256; i++) SPR(!nieparzyste(polecenie(i)) && (polecenie(i) >> 28 & 7) == 1 && (polecenie(i) >> 16 & 255) == 71);
  SPR(procent(1) == 32 && procent(0) == 0 && procent(7) == 32);
  { Lacze b; uint32_t t = 5000, u = 0; int pol = 0, odc = 0;  // pierwsza ramka = bieg 1, potem co 8 s, także w czasie spisu
    auto k = [&](bool cisza) { auto r = b.nastepne_pytanie(t); b.odb.czekaj(); b.wyslano(t); if (!cisza) graj(b.odb, odp(r, b.pisze ? 5 : 4, r >> 8 & 255, r & 255), u += 1000000); SPR(b.sprawdz(t + (cisza ? 901 : 60))); t += 1000; return r; };
    SPR((k(false) & 0x7FFFFFFF) == (polecenie(32) & 0x7FFFFFFF) && b.sterowany(t) && !b.d.wydajnosc == false);
    b.spisz(); for (int i = 0; i < 40; i++) { k(false); b.pisze ? pol++ : odc++; } SPR(pol == 5 && odc == 35 && b.spis == 36);
    b.ustaw(3); SPR((k(false) & 0xFF) == 68 && b.pisze); b.ustaw(9); SPR(b.bieg == 3);
    b.stoj(true, t); SPR((k(false) & 0xFF) == 0 && b.pisze); t += Lacze::POSTOJ_MS; SPR(b.zadane(t) == 68 && !b.postoj(t));  // sam wraca
    for (int i = 0; i < 35; i++) { k(true); } SPR(!b.sterowany(t) && b.bieg == 3); }
  Odbiornik o;
  int dobrych = 0;
  for (int i = 0; i < 2000; i++) { uint32_t r = rand() * 2654435761u ^ rand(); o.czekaj(); graj(o, r, 4294960000u + i * 50000u, 90); dobrych += o.stan == Odbiornik::GOTOWE && o.ramka == r; }
  SPR(dobrych == 2000);
  o.czekaj(); o.zbocze(true, 100); o.zbocze(false, 130); SPR(o.stan == Odbiornik::BLAD);  // szpilka
  Lacze l; uint32_t ms = 5000, us = 0;
  auto krok = [&](int typ, int hb, int lb, bool cisza = false) {
    l.polecono = ms;  // tu tylko pytania
    auto p = l.nastepne_pytanie(ms); l.odb.czekaj(); l.wyslano(ms);
    if (!cisza) graj(l.odb, odp(p, typ, hb < 0 ? l.teraz.tsp : hb, lb), us += 1000000);
    else SPR(!l.sprawdz(ms + 500));
    SPR(l.sprawdz(ms + (cisza ? 901 : 60))); ms += 1000;
  };
  krok(4, 5, 128); SPR(l.d.dwor == 5.5f); krok(4, 0xFE, 0x80); SPR(l.d.dom == -1.5f);
  krok(4, 0, 42); SPR(l.d.wydajnosc == 42); krok(4, -1, 44); SPR(std::isnan(l.d.nawiew)); krok(4, -1, 1); SPR(l.d.nawiew == 300);
  krok(4, 9, 44); krok(4, -1, 1); SPR(std::isnan(l.d.wywiew));  // zły numer parametru: nie sklejać
  SPR(l.stan(ms) == "Polaczony");
  for (int i = 0; i < 40; i++) { krok(4, -1, 7); SPR(l.teraz.id != 70); }  // bez zgody stan niepytany
  l.pytaj_o_stan = true; for (int i = 0; i < 16; i++) krok(4, 0, 0x21); SPR(l.d.stan == 0x21); l.pytaj_o_stan = false;
  { Lacze q; for (int i = 0; i < 6; i++) q.d.przyjmij({89, (uint8_t) i}, 0x40000000u | i << 8 | (i % 2 ? 1 : 44)); SPR(q.d.u(0) == 300 && q.d.u(2) == 300 && std::isnan(q.d.nawiew)); q.d.brak(); SPR(std::isnan(q.d.u(1)));
    int b = 0; uint32_t t = 0; for (int i = 0; i < 6 * ILE; i++) { q.polecono = nz(t += 1000); q.nastepne_pytanie(t); if (q.teraz.id == 89 && q.teraz.tsp < 6) b |= 1 << q.teraz.tsp; } SPR(b == 63); }
  krok(7, 0, 0); SPR(l.wynik == W_NIEZNANE && l.polaczony(ms)); SPR(l.polaczony(l.ostatnie_ok - 1) && l.stan(l.ostatnie_ok - 1) == "Polaczony" && !l.polaczony(l.ostatnie_ok + 0x90000000u) && minelo(100, 100) == 0 && minelo(105, 100) == 5);
  l.spisz(); int n = 0; while (l.spis >= 0) { krok(n % 2 ? 7 : 4, 1, 2); SPR(!l.wiersz.empty() && l.teraz.id != 70); n++; } SPR(n == Lacze::SPIS - 1);
  for (int i = 0; i < 25; i++) krok(0, 0, 0, true);
  SPR(!l.polaczony(ms) && std::isnan(l.d.dwor) && l.d.kod == -1); puts(l.stan(ms).c_str());
  // strony OLED: bez łączności stan, licznik i Wi-Fi; z danymi po kolei co 2 s, bez pustych
  { Ekranik e; std::string s; for (int i = 0; i < 6; i++, ms += 1000) e.nastepna(l, ms, "192.168.1.101"), s += e.k.tytul + "|"; puts(s.c_str());
    SPR(s == "Rekuperator|Rekuperator|Odbiór|Odbiór|Wi-Fi|Wi-Fi|"); }
  l.nr = 0; l.pytaj_o_stan = false; for (int i = 0; i < 28; i++) krok(4, -1, 5);
  { Ekranik e; std::string s; for (int i = 0; i < 8; i++, ms += 2000) e.nastepna(l, ms, "192.168.1.101"), s += e.k.tytul + "=" + e.k.duze + "|"; puts(s.c_str());
    SPR(s.rfind("Z dworu=", 0) == 0 && s.find("BRAK") == std::string::npos && s.find("nan") == std::string::npos && s.find("Nawiew=1285|") != std::string::npos); }
  { Lacze r; r.ustaw_reczny(5, 1000); SPR(r.zadane(2000) == 5 && r.reczny_teraz(2000) == 5 && r.nastepne_pytanie(2000) == polecenie(5));
    r.stoj(true, 3000); SPR(r.zadane(3000) == 0); r.stoj(false, 0); SPR(r.zadane(4000) == 5 && r.zadane(1000 + Lacze::RECZNY_MS) == 32);
    r.ustaw_reczny(5, 1000), r.ustaw(2); SPR(r.zadane(2000) == 45); r.ustaw_reczny(250, 1000); SPR(r.zadane(2000) == 100); r.ustaw_reczny(0, 1000); SPR(r.zadane(2000) == 45); }
  // próba I1: udawany rekuperator trzyma prawdziwą wartość; kruchy = co czwarte pytanie bez odpowiedzi
  { static int zapamietane; static uint32_t t; static int zapisow;
    struct Rek { int i1 = 100, kod = 0; bool przyjmuje = true, kruchy = false, zywy = true; int nr = 0, najw = 100, najm = 100; };
    auto sek = [&](Lacze &q, Rek &k, int ile, const char *koniec = nullptr) { for (int i = 0; i < ile; i++) {
        t += 1000; q.d.nawiew = q.d.wywiew = 150;
        uint32_t r = q.nastepne_pytanie(t); q.odb.czekaj(); q.wyslano(t); const int id = r >> 16 & 255, hb = r >> 8 & 255; const bool zap = (r >> 28 & 7) == 1; int lb = r & 255;
        if (zap && id == 89) { SPR(hb == 11 && zapamietane == 1); zapisow++; }  // jedyny zapisywany parametr, flaga zawsze wcześniej
        if (!k.zywy || (k.kruchy && rand() % 4 == 0)) { SPR(q.sprawdz(t + 901)); continue; }
        if (zap && id == 89 && k.przyjmuje) k.i1 = lb, k.najw = k.i1 > k.najw ? k.i1 : k.najw, k.najm = k.i1 < k.najm ? k.i1 : k.najm;
        if (!zap) lb = id == 89 && hb == 11 ? k.i1 : id == 72 ? k.kod : id == 89 && (hb & 1) ? 0 : 150;
        graj(q.odb, odp(r, zap ? 5 : 4, hb, lb), 5000000u + t * 1000); SPR(q.sprawdz(t + 60));
        if (koniec && q.i1.tekst() == koniec) return; } };
    auto nowy = [&](Lacze &q, Rek &k, int cel) { q.i1.zapamietaj = [](bool b) { zapamietane = b; }; q.ustaw(3); sek(q, k, 20); q.proba(cel, t); };
    for (int cel : {100, -100}) for (int kruchy = 0; kruchy < 50; kruchy++) { Lacze q; Rek k; k.kruchy = kruchy; t = 1000, zapisow = 0, zapamietane = 0; nowy(q, k, cel); const uint32_t od = t;
      sek(q, k, 60); SPR(q.i1.stan == ProbaI1::TRWA && k.i1 == 100 + cel && zapamietane == 1 && q.d.i1 == cel && zapisow <= 8);
      const int z = zapisow; sek(q, k, 700); SPR(k.i1 == 100 + cel && zapisow == z);  // bez ciągłego zapisywania
      sek(q, k, 170); SPR(t - od > 900000 && k.i1 == 100 && q.i1.stan == ProbaI1::SPOKOJ && !zapamietane && q.i1.tekst() == "minelo 15 minut"); }
    auto trwa = [&](Lacze &q, Rek &k) { t = 1000, zapamietane = 0; nowy(q, k, 100); sek(q, k, 40); SPR(q.i1.stan == ProbaI1::TRWA && k.i1 == 200); };
    { Lacze q; Rek k; trwa(q, k); q.ustaw(1); sek(q, k, 10); SPR(k.i1 == 100 && !zapamietane); }              // zmiana biegu
    { Lacze q; Rek k; trwa(q, k); q.stoj(true, t); sek(q, k, 10); SPR(k.i1 == 100); }
    { Lacze q; Rek k; trwa(q, k); k.kod = 2; sek(q, k, 40); SPR(k.i1 == 100 && q.i1.tekst() == "kod usterki"); }
    { Lacze q; Rek k; trwa(q, k); q.i1.wracaj("przycisk", t); sek(q, k, 10); SPR(k.i1 == 100 && !zapamietane); }
    { Lacze q; Rek k; trwa(q, k); k.zywy = false; sek(q, k, 60); SPR(zapamietane && q.i1.stan == ProbaI1::WRACA); k.zywy = true; sek(q, k, 60); SPR(k.i1 == 100 && !zapamietane); }  // utrata łączności
    { Lacze q; Rek k; k.i1 = 200, zapamietane = 1; q.i1.zapamietaj = [](bool b) { zapamietane = b; }; q.i1.wracaj("restart", t); sek(q, k, 15); SPR(k.i1 == 100 && !zapamietane); }
    { Lacze q; Rek k; k.przyjmuje = false, zapamietane = 0, zapisow = 0; nowy(q, k, 100); sek(q, k, 60); SPR(k.i1 == 100 && k.najw == 100 && !zapamietane && zapisow == 5 && q.i1.tekst() == "rekuperator nie przyjal"); }
    { Lacze q; Rek k; k.i1 = 115, zapisow = 0, zapamietane = 0; nowy(q, k, 100); sek(q, k, 30); SPR(k.i1 == 115 && !zapisow && !zapamietane); }  // ustawione przez człowieka
    { Lacze q; Rek k; zapisow = 0; nowy(q, k, 100); q.ustaw(1); sek(q, k, 30); SPR(!zapisow); q.proba(100, t); sek(q, k, 10); SPR(!zapisow && q.i1.tekst() == "potrzebne 150 m3/h"); }
  }
  { SPR(procent_m3h(40) == 18 && procent_m3h(70) == procent(1) && procent_m3h(100) == procent(2) && procent_m3h(150) == procent(3) && procent_m3h(130) == 59 && procent_m3h(160) == 73 && procent_m3h(0) == 18 && procent_m3h(999) == 82);
    Lacze r; r.ustaw(4); SPR(r.bieg == 1);  // bez tabeli tylko 3 biegi
    const int P[5] = {40, 70, 100, 130, 160}; r.nastepne_pytanie(1000); for (int b = 1; b <= 5; b++) r.ustaw_proc(b, procent_m3h(P[b - 1]));
    SPR(r.nastepne_pytanie(2000) == polecenie(18)); r.ustaw_proc(1, 18); SPR(r.polecono == 2000);
    for (int b = 1; b <= 5; b++) { r.ustaw(b); SPR(r.bieg == b && r.nastepne_pytanie(3000) == polecenie(procent_m3h(P[b - 1]))); }
    r.ustaw(6); r.ustaw(0); SPR(r.bieg == 5); r.d.nawiew = r.d.wywiew = 160; r.ostatnie_ok = 3000; r.d.ok = 1; SPR(!r.polaczony(3000) || !r.przeszkoda(3000)); r.ustaw(4); SPR(r.przeszkoda(3000)); }
  auto p = pytanie(80); SPR(ocen(p, odp(p, 4, 0, 0) ^ 1) == W_PARZYSTOSC && ocen(p, odp(pytanie(81), 4, 0, 0)) == W_INNE);
  printf("%d/%d\n", ile_t - zle, ile_t); return zle != 0;
}
