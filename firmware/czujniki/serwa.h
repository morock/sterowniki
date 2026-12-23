#pragma once
// 16 serw na PCA9685 (I2C, 50 Hz). Rusza najwyżej jedno serwo co 150 ms (mniejszy skok prądu),
// po 2 s bez zmiany sygnał jest zdejmowany: serwo nie drży i nie brzęczy.
#include "esphome/components/pca9685/pca9685_output.h"
#include "esphome/core/hal.h"
#include <algorithm>

namespace serwa {
static const int ILE = 16;

class Serwa {
 public:
  esphome::pca9685::PCA9685Output *pca = nullptr;
  bool jest() const { return pca && !pca->is_failed(); }
  // poz 0-100 %, mn / mx = wypełnienie skrajnych położeń (2,5-12,5 %)
  void ustaw(int i, float poz, float mn, float mx) {
    if (i < 0 || i >= ILE || std::isnan(poz) || std::isnan(mn) || std::isnan(mx)) return;
    mn = std::min(mn, mx);
    cel_[i] = (mn + (mx - mn) * poz / 100.0f) / 100.0f;
    czeka_[i] = true;
  }
  void zwolnij() {  // wszystkie bez sygnału
    for (int i = 0; i < ILE; i++) czeka_[i] = false, wylacz_(i);
  }
  void tick() {  // co 150 ms
    if (!jest()) return;
    const uint32_t ms = esphome::millis();
    for (int i = 0; i < ILE; i++)
      if (trzyma_[i] && !czeka_[i] && ms - od_[i] > 2000) wylacz_(i);
    for (int k = 0; k < ILE; k++) {
      const int i = (nast_ + k) % ILE;
      if (!czeka_[i]) continue;
      czeka_[i] = false, trzyma_[i] = true, od_[i] = ms;
      pca->write_channel(i, cel_[i]);
      nast_ = i + 1;
      return;
    }
  }

 private:
  void wylacz_(int i) {
    trzyma_[i] = false;
    if (jest()) pca->write_channel(i, 0);
  }
  float cel_[ILE] = {};
  uint32_t od_[ILE] = {};
  bool czeka_[ILE] = {}, trzyma_[ILE] = {};
  int nast_ = 0;
};
inline Serwa serwa;
}  // namespace serwa
