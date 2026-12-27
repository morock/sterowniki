// Zaślepka pogoda.h tylko dla uklad.h (test_instalacja.cpp)
#pragma once
#include <cmath>
#include <string>
#include <ctime>
#include "nvs.h"
#ifndef TL
#define TL(x) (x)
#endif
namespace pogoda {
static const int CZUJNIKI = 6;
inline std::string bez_ogonkow(std::string s) {
  static const char *const Z[][2] = {{"ą", "a"}, {"ć", "c"}, {"ę", "e"}, {"ł", "l"}, {"ń", "n"}, {"ó", "o"},
                                     {"ś", "s"}, {"ź", "z"}, {"ż", "z"}, {"Ą", "A"}, {"Ć", "C"}, {"Ę", "E"},
                                     {"Ł", "L"}, {"Ń", "N"}, {"Ó", "O"}, {"Ś", "S"}, {"Ź", "Z"}, {"Ż", "Z"}};
  for (auto &z : Z)
    for (size_t i; (i = s.find(z[0])) != std::string::npos;) s.replace(i, 2, z[1]);
  return s;
}
inline const char *NAZWY[CZUJNIKI] = {"Czujnik 1", "Czujnik 2", "DS1", "DS2", "DS3", "DS4"};
inline time_t z_lokalnego(const tm &t) { tm a = t; return mktime(&a); }
struct { esp_err_t otworz(const char *n, nvs_open_mode_t t, nvs_handle_t *h) { return nvs_open(n, t, h); } } pamiec;
}
