// Miernik baterii w programie awaryjnym: INA219 albo INA3221 na tych samych pinach co w programie głównym (SDA IO23, SCL IO22 albo IO19; od 1.7 także IO27 i IO22).
#pragma once
#include <cmath>
#include "nvs.h"
#include "miekkie_i2c.h"
#include "awaryjny.h"

namespace kolaj {

class AwMiernik {
 public:
  void start() {
    size_t r = sizeof(u_);
    nvs_handle_t h;
    if (nvs_open("kolaj_bat", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "ust", &u_, &r) != ESP_OK || u_.magic != 0x42415431) u_ = {};
    nvs_close(h);
  }
  void sekunda(AwBateria &b, uint32_t s) {
    if (!adres_ && (s % 10 != 2 || !szukaj_())) {
      b.jest = false;
      return;
    }
    if (!czytaj_(b)) {
      if (++bledy_ < 5) return;
      adres_ = 0, b.jest = false;
      return;
    }
    bledy_ = 0;
    b.poj = u_.pojemnosc;
    b.uklad = trzy_ ? "INA3221" : "INA219";
  }

 private:
  BatUst u_ = {};
  int sda_ = 23, scl_ = 22, bledy_ = 0;
  uint8_t adres_ = 0;
  bool trzy_ = false;
  bool szukaj_() {
    static const uint8_t PARY[6][2] = {{23, 22}, {22, 23}, {23, 19}, {19, 23}, {27, 22}, {22, 27}};  // od 1.7 także złącze CN1
    for (const auto &p : PARY) {
      const int d = p[0], c = p[1];
      MiekkieI2C m(d, c);
      for (uint8_t x = 0x40; x <= 0x45; x++) {
        uint16_t pr = 0, nr = 0;
        if (!m.jest(x)) continue;
        if (m.czytaj(x, 0xFE, pr) && m.czytaj(x, 0xFF, nr) && pr == 0x5449 && nr == 0x3220) {
          m.pisz(x, 0, 0x7727);
          trzy_ = true;
        } else if (m.pisz(x, 0, 0x8000) && m.czytaj(x, 0, nr) && nr == 0x399F) {
          m.pisz(x, 0, 0x3FFF);
          trzy_ = false;
        } else {
          continue;
        }
        sda_ = d, scl_ = c, adres_ = x, bledy_ = 0;
        ESP_LOGI("awaryjny", "%s 0x%02X, SDA IO%d, SCL IO%d", trzy_ ? "INA3221" : "INA219", x, d, c);
        return false;  // pierwszy pomiar za sekundę
      }
    }
    return false;
  }
  bool czytaj_(AwBateria &b) {
    MiekkieI2C m(sda_, scl_);
    uint16_t v = 0, i = 0;
    const float mn = u_.mnoznik > 0.5f ? u_.mnoznik : 1, znak = u_.odwrotnie ? -1 : 1;
    if (!trzy_) {
      if (!m.czytaj(adres_, 2, v) || !m.czytaj(adres_, 1, i)) return false;
      b.v = (v >> 3) * 0.004f * mn, b.ma = (int16_t) i * 0.1f * znak;
    } else {
      float kv[3];
      int k = -1;
      for (int n = 0; n < 3; n++) {
        if (!m.czytaj(adres_, 2 + 2 * n, v)) return false;
        kv[n] = (int16_t) v * 0.001f;
        if (k < 0 && kv[n] > 2.5f && kv[n] < 4.4f) k = n;  // pierwszy kanał z napięciem ogniwa, jak w programie głównym
      }
      char t[64];
      snprintf(t, sizeof(t), "Kanały: K1 %.2f V, K2 %.2f V, K3 %.2f V", kv[0], kv[1], kv[2]);
      b.kanaly = t;
      if (k < 0) return b.jest = false, true;
      if (!m.czytaj(adres_, 1 + 2 * k, i)) return false;
      b.v = kv[k] * mn, b.ma = (int16_t) i * 0.05f * znak;
    }
    return b.jest = b.v > 1, true;
  }
};
inline AwMiernik aw_miernik;

}  // namespace kolaj
