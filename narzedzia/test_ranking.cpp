// Wspólny ranking: dwa moduły wymieniają wyniki prawdziwym kodem wysyłania i odbioru z synchro.h przez UDP (127.0.0.1).
// Powstał po v0.44, która wysyłała nowy typ pakietu, a sama go nie przyjmowała.
// Uruchomienie (z katalogu repo):
//   python3 narzedzia/wytnij_ranking.py > /tmp/ranking.inc
//   g++ -std=c++17 -Wall -g -fsanitize=address,undefined -I /tmp -I firmware/moduly narzedzia/test_ranking.cpp -o /tmp/tr && /tmp/tr
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdio>
#include <map>
#include <string>
#include "wyniki.h"
#define ESP_LOGI(...) (void) 0
#define ESP_LOGW(...) (void) 0

namespace kolaj {
static const char *const TAG_S __attribute__((unused)) = "s";
static const uint32_t SYNC_MAGIC = 0x4B4F4331;
#include "ranking.inc"  // enum SyncTyp, SyncNaglowek i metody wycięte z synchro.h

struct Siec {
  static const int BUF = 1200;
  std::string nazwa, klucz = std::string(32, 'k');
  int gniazdo_ = -1, zgubione = 0, gub = 0;
  sockaddr_in cel{};
  uint32_t ost_wyn_ = 0, ost_pyt_ = 0;
  alignas(4) uint8_t buf_[BUF];
  sockaddr_in wszyscy_() const { return cel; }
  // podpis zastępczy: liczy się droga pakietu, HMAC sprawdza płytka
  bool hmac_(const void *d, size_t n, uint8_t *p) const {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *) d)[i]) * 16777619u;
    for (int i = 0; i < 32; i++) p[i] = h >> i % 4 * 8;
    return true;
  }
  bool podpis_ok_(const void *d, size_t n, const uint8_t *p) const {
    uint8_t x[32];
    return hmac_(d, n, x) && !memcmp(x, p, 32);
  }
  void wyslij_(SyncTyp typ, const void *dane, size_t ile, const sockaddr_in &a) {
    if (gub > 0 && gub--) return void(zgubione++);
    SyncNaglowek h{SYNC_MAGIC, 3, typ, (uint16_t) ile, {}};
    strncpy(h.nazwa, nazwa.c_str(), sizeof(h.nazwa) - 1);
    std::string p((const char *) &h, sizeof(h));
    p.append((const char *) dane, ile);
    ::sendto(gniazdo_, p.data(), p.size(), 0, (const sockaddr *) &a, sizeof(a));
  }
  void inny_(const SyncNaglowek &) {}
  METODY_RANKINGU
};
}  // namespace kolaj
using namespace kolaj;

struct Modul {
  Siec s;
  Wyniki w;
  std::map<int, GraczDane> g;
  std::map<int, ObcyWynik> x;
} M[2];
static int akt = 0, ile_t = 0, zle = 0;
static void na(int m) { M[akt].w = wyniki, akt = m, wyniki = M[m].w; }
static void ok_(bool b, const char *t) {
  ile_t++;
  if (!b) zle++, printf("BLAD: %s\n", t);
}
#define SPR(w) ok_(w, #w)
static uint32_t ms = 100000;
static void kroki(int n) {  // oba moduły co 200 ms
  for (; n--; ms += 200)
    for (int m = 0; m < 2; m++) {
      na(m);
      M[m].s.odbierz_(ms);
      M[m].s.wyniki_gier_(ms);
    }
}
static Wynik razem(int m, int g, int p) {
  na(m);
  GraczDane d;
  wyniki.dane(0, d);
  Wynik r = d.pole(g, p);
  wyniki.dla_obcych([&](const char *, const GraczDane &o) { Wyniki::dolicz(r, const_cast<GraczDane &>(o).pole(g, p)); });
  return r;
}
static bool rowne() {
  for (int g = 0; g < GIER; g++)
    for (int p = 0; p < POZIOMOW; p++) {
      const Wynik a = razem(0, g, p), b = razem(1, g, p);
      if (memcmp(&a, &b, sizeof(a))) return printf("  rozne: gra %d poziom %d: %u / %u\n", g, p, a.rekord, b.rekord), false;
    }
  return true;
}
int main() {
  sockaddr_in a[2]{};
  for (int m = 0; m < 2; m++) {
    a[m].sin_family = AF_INET;
    a[m].sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t n = sizeof(a[m]);
    M[m].s.gniazdo_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    SPR(!::bind(M[m].s.gniazdo_, (sockaddr *) &a[m], n) && !::getsockname(M[m].s.gniazdo_, (sockaddr *) &a[m], &n));
    fcntl(M[m].s.gniazdo_, F_SETFL, O_NONBLOCK);
  }
  for (int m = 0; m < 2; m++) {
    M[m].s.nazwa = m ? "mobilna" : "praca";
    M[m].s.cel = a[!m];
    M[m].s.ost_pyt_ = ms;
    Wyniki &w = M[m].w;
    w.gracz = 0;
    w.nr = 1;
    w.imie = [](int i) { return i ? "" : "Ola"; };
    w.czytaj = [](int i, GraczDane &d) { return M[akt].g.count(i) && (d = M[akt].g[i], true); };
    w.zapisz = [](int i, const GraczDane &d) { M[akt].g[i] = d; return true; };
    w.czytaj_obcy = [](int m, int i, ObcyWynik &x) { return M[akt].x.count(m * 10 + i) && (x = M[akt].x[m * 10 + i], true); };
    w.zapisz_obcy = [](int m, int i, const ObcyWynik *x) { M[akt].x[m * 10 + i] = *x; return true; };
  }
  wyniki = M[0].w;
  // każda gra i każdy poziom dochodzi na drugi moduł
  for (int g = 0; g < GIER; g++)
    for (int p = 0; p < POZIOMOW; p++) {
      na((g + p) % 2);
      wyniki.dodaj(g, p, 100 + g * 10 + p, true, 50);
      kroki(10);
      SPR(razem(0, g, p).rekord == 100 + g * 10 + p && razem(1, g, p).rekord == 100 + g * 10 + p);
    }
  SPR(rowne());
  // zgubiony pierwszy pakiet: wynik dochodzi drugi raz po 3 s
  na(0);
  wyniki.dodaj(0, 0, 500, true, 40);
  M[0].s.gub = 2;
  kroki(5);
  SPR(M[0].s.zgubione == 2 && razem(1, 0, 0).rekord != 500);
  kroki(20);
  SPR(razem(1, 0, 0).rekord == 500 && rowne());
  // zgubione oba: wyrównuje pytanie co 15 minut
  na(1);
  wyniki.dodaj(3, 4, 900, true, 0);
  M[1].s.gub = 4;
  kroki(40);
  SPR(razem(0, 3, 4).rekord != 900);
  kroki(5 * 60 * 16);
  SPR(razem(0, 3, 4).rekord == 900 && rowne());
  // otwarty ranking pyta od razu
  na(1);
  wyniki.dodaj(2, 2, 700, true, 0);
  M[1].s.gub = 4;
  kroki(40);
  na(0);
  wyniki.pytaj = true;
  kroki(40);
  SPR(razem(0, 2, 2).rekord == 700 && rowne());
  // moduł do v0.43 (sam S_WYNIK) nadal się liczy, a nowszy pakiet dla starszych jest pomijany
  na(1);
  SyncWynik x;
  SyncWynikStary st;
  wyniki.paczka(0, "stary", x);
  x.o.d.pole(0, 1).rekord = 999;
  Wyniki::na_stary(x, st);
  st.pelny = 0;
  M[1].s.hmac_(&st, offsetof(SyncWynikStary, podpis), st.podpis);
  M[1].s.nazwa = "stary";
  M[1].s.wyslij_(S_WYNIK, &st, sizeof(st), a[0]);
  M[1].s.nazwa = "mobilna";
  kroki(2);
  SPR(razem(0, 0, 1).rekord == 999);
  // zły podpis i nieznany typ
  na(1);
  wyniki.paczka(0, "mobilna", x);
  x.o.nr += 100;
  x.o.d.pole(1, 1).rekord = 60000;
  M[1].s.wyslij_(S_WYNIK2, &x, sizeof(x), a[0]);
  M[1].s.wyslij_(S_KONIEC, &x, sizeof(x), a[0]);
  kroki(2);
  SPR(razem(0, 1, 1).rekord != 60000);
  printf("%d/%d OK\n", ile_t - zle, ile_t);
  return zle != 0;
}
