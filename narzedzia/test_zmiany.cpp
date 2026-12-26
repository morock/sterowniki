// python3 narzedzia/zmiany.py; g++ -std=c++17 -w -I firmware/moduly narzedzia/test_zmiany.cpp -o /tmp/test_zmiany && /tmp/test_zmiany
// drugi raz z -DZMIANY_WSZYSTKIE; z argumentem wypisuje całość (porównanie z changelog.txt robi test w Pythonie)
#include <cstdio>
#include <cstdlib>
#define ZMIANY_SAMA_LOGIKA
#include "co_nowego.h"
using namespace kolaj;
static int nr = 0;
static void ma(bool ok, const char *co) { printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co); if (!ok) exit(1); }
int main(int n, char **) {
  if (n > 1) {
    for (int i = 0; i < ZM_ILE; i++) printf("%s|%s|%s\n\n", ZM_WERSJE[i][0], ZM_WERSJE[i][1], zm_tekst(i).c_str());
    return 0;
  }
#ifdef ZMIANY_WSZYSTKIE
  ma(zm_szukaj("0.01") == ZM_ILE - 1 && ZM_ILE >= 80, "cala historia do 0.01");
#else
  ma(ZM_ILE == 10 && zm_szukaj("0.01") == -1, "tylko 10 ostatnich");
#endif
  ma(zm_szukaj(ZM_WERSJE[0][0]) == 0 && zm_szukaj((std::string(ZM_WERSJE[1][0]) + "-43.01").c_str()) == 1, "wersja, takze z dopiskiem plytki");
  ma(zm_szukaj("0.6") == -1 && zm_szukaj("") == -1 && zm_szukaj("9.99") == -1, "nieznana wersja");
  ma(zm_tekst(-1).empty() && zm_tekst(ZM_ILE).empty(), "poza lista");
  bool ok = true;
  for (int i = 0; i < ZM_ILE; i++) {
    const std::string t = zm_tekst(i);
    ok &= t.size() > 5;
    for (char c : t) ok &= c == '\n' || (c >= 32 && c < 127);
  }
  ma(ok, "kazdy opis jest i ma tylko znaki z ekranu");
}
