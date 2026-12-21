// Bociek – Miernik: zrzut ekranów do logu (tylko do sprawdzania układu; nie ma go w wersji publicznej).
#pragma once
#include <vector>
#include "esphome/components/display/display.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "miernik.h"

class Zrzut : public esphome::display::Display {
 public:
  static const int PAS = 27;
  int y0 = 0;
  std::vector<uint16_t> b = std::vector<uint16_t>(240 * PAS);
  void draw_pixel_at(int x, int y, esphome::Color c) override {
    if (x < 0 || x >= 240 || y < y0 || y >= y0 + PAS) return;
    b[(y - y0) * 240 + x] = ((c.r & 0xF8) << 8) | ((c.g & 0xFC) << 3) | (c.b >> 3);
  }
  void update() override {}
  esphome::display::DisplayType get_display_type() override { return esphome::display::DISPLAY_TYPE_COLOR; }
  void strona(int nr, esphome::display::DisplayPage *p) {
    for (y0 = 0; y0 < 135; y0 += PAS) {
      std::fill(b.begin(), b.end(), 0);
      p->get_writer()(*this);
      int n = b.size(), i = 0;
      char t[260];
      while (i < n) {
        int od = i, k = 0;
        while (i < n && k < 240) {
          int ile = 1;
          while (i + ile < n && ile < 255 && b[i + ile] == b[i]) ile++;
          k += snprintf(t + k, sizeof(t) - k, "%04X%02X", b[i], ile);
          i += ile;
        }
        ESP_LOGI("zrzut", "Z%d %d %s", nr, y0 * 240 + od, t);
        esphome::App.feed_wdt();
      }
    }
  }

 protected:
  int get_width_internal() override { return 240; }
  int get_height_internal() override { return 135; }
};

// przykładowe dane: dwie doby z ładowaniem i uśpieniem (wywołujący przywraca prawdziwy stan)
inline void zrzut_demo() {
  br.poz = 0;
  br.ile = 0;
  float v = 4.12f;
  for (int i = 0; i < H_ILE; i++) {
    TrybZas t = i > 400 && i < 440 ? T_USB : (i % 90 < 8 ? T_EKRAN : (i % 90 < 14 ? T_CIEMNY : T_SEN));
    v += t == T_USB ? 0.014f : (t == T_SEN ? -0.0004f : -0.006f);
    v = std::min(4.18f, std::max(3.4f, v));
    m_hist_wstaw(i > 350 && i < 362 ? 0 : (uint16_t) (v * 1000) | ((uint16_t) t << 13));
  }
  br.usb = br.pelny = br.pusty = 0;
  br.voc = v;
  br.zuzyte = 310;
  for (int i = 6; i < 15; i++) {
    br.n.razy[i] = 2;
    br.n.mah[i] = m_odc_domyslny(i) * 1.15f;
  }
  br.odc = 5;
  br.n.ladowan = 4;
  br.n.v_min = 3.52f;
  br.n.v_pelny = 4.14f;
}
