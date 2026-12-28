// Strona /klucz: g++ -std=c++17 -Wall -I firmware/moduly narzedzia/test_klucz.cpp; ./a.out [klucz|formularz|zly|zapisany] > strona.html
#include "klucz_strona.h"
#include <cassert>
#include <cstring>
using namespace kolaj;
int main(int n, char **a) {
  char b[129];
  const std::string k32(32, 'a'), k128(128, 'b');
  assert(klucz_oczysc(" " + k32 + "\r\n", b, sizeof(b)) && b == k32);
  assert(klucz_oczysc(k128, b, sizeof(b)) && b == k128);
  assert(!klucz_oczysc(k128 + "c", b, sizeof(b)));
  assert(!klucz_oczysc(std::string(31, 'a') + "   ", b, sizeof(b)) && !klucz_oczysc("", b, sizeof(b)));
  const std::string x = n > 1 ? a[1] : "";
  const KluczWidok w = x == "formularz" ? KL_FORMULARZ : x == "zly" ? KL_ZLY : x == "zapisany" ? KL_PRZYJETY : KL_ZWYKLY;
  puts(klucz_strona(w == KL_ZWYKLY && n > 1 ? a[1] : nullptr, w).c_str());
}
