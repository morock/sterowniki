// Test startu ekranu CYD 2,8" na oko: każdy sposób uruchomienia pokazuje swoją cyfrę (biała na granatowym,
// podkreślona od dołu). Przy złym sposobie ekran zostaje biały i cyfry nie widać.
#pragma once
#include "test_spi.h"

namespace test {
// Wszystkie próby: ILI9341. Cyfra 1 = sposób, który działa; następne dokładają to, co robi zwykły program.
struct Start {
  bool cs;         // CS puszczany między poleceniem a parametrami (tak wysyła ESPHome)
  bool sprzetowe;  // sprzętowe SPI 40 MHz zamiast powolnego
  bool rozpoznaj;  // przed startem rozpoznawanie sterownika z programu
  bool piny;       // dioda, dotyk, karta SD, czujniki ustawione jak w programie
  bool koniec;     // na końcu wyłączone odwrócenie kolorów i układ E8, jak w programie
  const char *opis;
};
static const Start STARTY[9] = {
    {false, false, false, false, false, "wzor"},
    {true, false, false, false, false, "CS puszczany"},
    {false, true, false, false, false, "SPI 40 MHz"},
    {true, true, false, false, false, "SPI 40 MHz + CS puszczany"},
    {false, false, true, false, false, "rozpoznawanie przed startem"},
    {false, false, false, true, false, "piny jak w programie"},
    {true, true, true, false, true, "wszystko oprocz pinow"},
    {true, true, true, true, true, "wszystko"},
    {false, false, false, false, false, "wzor jeszcze raz"},
};

static const gpio_num_t WYSOKIE[] = {GPIO_NUM_4, GPIO_NUM_16, GPIO_NUM_17, GPIO_NUM_33, GPIO_NUM_5};
static const gpio_num_t NISKIE[] = {GPIO_NUM_26, GPIO_NUM_25, GPIO_NUM_32, GPIO_NUM_18, GPIO_NUM_23};
static const gpio_num_t WEJSCIA[] = {GPIO_NUM_22, GPIO_NUM_27};
inline void piny_programu(bool wl) {
  for (gpio_num_t p : WYSOKIE) gpio_set_level(p, 1), gpio_set_direction(p, wl ? GPIO_MODE_OUTPUT : GPIO_MODE_INPUT);
  for (gpio_num_t p : NISKIE) gpio_set_level(p, 0), gpio_set_direction(p, wl ? GPIO_MODE_OUTPUT : GPIO_MODE_INPUT);
  for (gpio_num_t p : WEJSCIA) gpio_set_direction(p, GPIO_MODE_INPUT), gpio_set_pull_mode(p, wl ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
}

class Nadajnik {
 public:
  Sprzet spi;
  bool sprzetowe = false, cs = false;
  void dane(const uint8_t *d, size_t n) {
    if (sprzetowe) {
      if (d != Sprzet::bufor()) memcpy(Sprzet::bufor(), d, n);
      spi.wyslij(Sprzet::bufor(), n);
    } else {
      while (n--) bajt(*d++);
    }
  }
  void komenda(uint8_t c, const uint8_t *d = nullptr, size_t n = 0) {
    gpio_set_level(CS, 0);
    gpio_set_level(DC, 0);
    dane(&c, 1);
    gpio_set_level(DC, 1);
    if (cs) gpio_set_level(CS, 1);
    if (n) gpio_set_level(CS, 0), dane(d, n);
    gpio_set_level(CS, 1);
  }
};

inline bool cyfra_punkt(int c, int x, int y) {  // siedem segmentów, 240x320
  static const uint8_t S[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const uint8_t s = S[c];
  if (y >= 285 && y < 300) return x >= 50 && x < 190;  // podkreślenie = dół
  const bool sr = x >= 65 && x < 175, lewo = x >= 50 && x < 75, prawo = x >= 165 && x < 190;
  const bool gora = y >= 35 && y < 140, dol = y >= 140 && y < 245;
  return ((s & 1) && sr && y >= 30 && y < 55) || ((s & 2) && prawo && gora) || ((s & 4) && prawo && dol) ||
         ((s & 8) && sr && y >= 225 && y < 250) || ((s & 16) && lewo && dol) || ((s & 32) && lewo && gora) ||
         ((s & 64) && sr && y >= 128 && y < 153);
}
inline void pokaz() {
  static int nr = 0;
  const int c0 = nr++ % 9;
  const Start &p = STARTY[c0];
  przygotuj();
  piny_programu(false);
  // uśpienie rozładowuje napięcia ekranu, żeby poprzednia próba nie pomagała następnej
  komenda(0x28);
  komenda(0x10);
  esphome::delay(500);
  gpio_set_level(BL[0], 1);
  if (p.piny) piny_programu(true);
  if (p.rozpoznaj) {
    static pogoda::Ekran e;
    e.rozpoznaj();
    przygotuj();
    gpio_set_level(BL[0], 1);
    if (p.piny) piny_programu(true);
  }
  Nadajnik n;
  n.cs = p.cs;
  n.sprzetowe = p.sprzetowe && n.spi.start(40, 0);
  const uint32_t gotowy = esphome::millis() + 120;
  const uint8_t *t = pogoda::EK_SZABLON[2].init;
  const size_t ile = pogoda::EK_SZABLON[2].dlugosc;
  for (size_t i = 0; i + 1 < ile;) {
    const uint8_t c = t[i], x = t[i + 1];
    i += 2;
    if (x == 255) {
      const int zost = (int) (gotowy - esphome::millis());
      esphome::delay(c ? c : zost > 0 ? zost : 0);
    } else {
      n.komenda(c, t + i, x);
      i += x;
    }
  }
  static const uint8_t K[4] = {0, 0, 0, 239}, W[4] = {0, 0, 1, 63}, UKLAD = 0x48, UKLAD_P = 0xE8;  // 48 = cyfry nie są odbite
  n.komenda(0x36, &UKLAD, 1);
  n.komenda(0x2A, K, 4);
  n.komenda(0x2B, W, 4);
  n.komenda(0x2C);
  gpio_set_level(CS, 0);
  uint8_t *w = Sprzet::bufor();
  for (int y = 0; y < 320; y++) {
    for (int x = 0; x < 240; x++) {
      const uint16_t k = cyfra_punkt(c0 + 1, x, y) ? 0xFFFF : 0x0010;
      w[2 * x] = k >> 8, w[2 * x + 1] = k & 255;
    }
    n.dane(w, 480);
    if (y % 16 == 0) esphome::App.feed_wdt();
  }
  gpio_set_level(CS, 1);
  if (p.koniec) n.komenda(0x20), n.komenda(0x36, &UKLAD_P, 1);
  if (n.sprzetowe) n.spi.stop();
  ESP_LOGI("test", "CYFRA %d: %s%s", c0 + 1, p.opis, p.sprzetowe && !n.sprzetowe ? " BLAD SPI" : "");
}
}  // namespace test
