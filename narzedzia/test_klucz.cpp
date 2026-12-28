// Strona /klucz: g++ -std=c++17 -Wall -I firmware/moduly narzedzia/test_klucz.cpp; ./a.out [klucz] > strona.html
#include "klucz_strona.h"
int main(int n, char **a) { puts(kolaj::klucz_strona(n > 1 ? a[1] : nullptr).c_str()); }
