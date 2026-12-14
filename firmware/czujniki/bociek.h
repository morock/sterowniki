// Bociek – pomocnicze obliczenia (GPL-3.0)
#pragma once
#include <cctype>
#include <cmath>
#include <string>

// Punkt rosy ze wzoru Magnusa, °C
inline float bociek_punkt_rosy(float t, float rh) {
  if (std::isnan(t) || std::isnan(rh) || rh <= 0) return NAN;
  const float a = 17.62f, b = 243.12f;
  float g = std::log(rh / 100.0f) + a * t / (b + t);
  return b * g / (a - g);
}

// Czy wersja "a" (np. "0.1.10") jest nowsza niż "b" – porównanie liczb po kropkach
inline bool bociek_nowsza(const std::string &a, const std::string &b) {
  size_t i = 0, j = 0;
  while (i < a.size() || j < b.size()) {
    long x = 0, y = 0;
    while (i < a.size() && a[i] != '.') { if (isdigit((unsigned char) a[i])) x = x * 10 + (a[i] - '0'); i++; }
    while (j < b.size() && b[j] != '.') { if (isdigit((unsigned char) b[j])) y = y * 10 + (b[j] - '0'); j++; }
    if (x != y) return x > y;
    i++; j++;
  }
  return false;
}
