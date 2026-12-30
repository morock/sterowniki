#pragma once
// Udawane piny ESP32: każdy zapis trafia do zmiana(), czas płynie przy każdym odczycie licznika (test: test_dht8_i2c.cpp)
#include <cstdint>
extern void zmiana();
extern bool linia(int pin);
struct UdawaneGpio {
  bool stan[40];
  uint32_t enable = 0;
  struct { UdawaneGpio *g; int s; void operator=(uint32_t m) { for (int i = 0; i < 32; i++) if (m >> i & 1) g->stan[i] = s; zmiana(); } } out_w1ts{this, 1}, out_w1tc{this, 0};
  struct { UdawaneGpio *g; int s; void operator=(uint32_t m) { g->enable = s ? g->enable | m : g->enable & ~m; } } enable_w1ts{this, 1}, enable_w1tc{this, 0};
  struct { UdawaneGpio *g; operator uint32_t() const { uint32_t v = 0; for (int i = 0; i < 32; i++) v |= (uint32_t) linia(i) << i; return v; } } in{this};
  struct { UdawaneGpio *g; uint32_t operator>>(int i) const { return g->stan[i]; } } out{this};
  union Pin { uint32_t val; struct { uint32_t x : 2, pad_driver : 1; }; } pin[40] = {};
  struct { uint32_t val; } func_out_sel_cfg[40] = {};
};
extern UdawaneGpio GPIO;
extern uint32_t GPIO_PIN_MUX_REG[40];
#define REG_READ(r) (r)
#define REG_WRITE(r, v) ((r) = (v))
#define REG_SET_BIT(r, b) ((r) |= (b))
#define REG_CLR_BIT(r, b) ((r) &= ~(b))
#define PIN_INPUT_ENABLE(r)
#define PIN_FUNC_SELECT(r, f)
#define PIN_FUNC_GPIO 2
#define FUN_PU 1
#define FUN_PD 2
