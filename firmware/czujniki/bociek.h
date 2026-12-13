// Bociek – pomocnicze obliczenia (GPL-3.0)
#pragma once
#include <cmath>

// Punkt rosy ze wzoru Magnusa, °C
inline float bociek_punkt_rosy(float t, float rh) {
  if (std::isnan(t) || std::isnan(rh) || rh <= 0) return NAN;
  const float a = 17.62f, b = 243.12f;
  float g = std::log(rh / 100.0f) + a * t / (b + t);
  return b * g / (a - g);
}
