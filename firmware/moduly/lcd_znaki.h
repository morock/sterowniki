// =====================================================================
//  Wyświetlacz znakowy LCD 2004 / 1602 (HD44780) za ekspanderem PCF8574 przez I2C (v0.92).
//  Sama logika, magistrala jako parametr (np. MiekkieI2C). Test: narzedzia/test_lcd.cpp. Używa go lcd_i2c.h.
//  Połączenie jak na płytkach HW-61 / FC-113: P0 = RS, P1 = RW, P2 = E, P3 = podświetlenie, P4-P7 = D4-D7.
// =====================================================================
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

namespace kolaj {

// adresy PCF8574 (0x20-0x27) i PCF8574A (0x38-0x3F): każdy zapis przestawia wyjścia, więc bez zgody tylko odczyt
inline bool pcf_adres(uint8_t x) { return (x >= 0x20 && x <= 0x27) || (x >= 0x38 && x <= 0x3F); }

// napis UTF-8 na znaki wyświetlacza (bez ogonków, stopień = 0xDF), dopełniony spacjami do kol znaków
inline std::string lcd_tekst(const std::string &t, int kol) {
  static const struct { uint16_t u; char z; } Z[] = {{0xB0, '\xDF'}, {0x105, 'a'}, {0x107, 'c'}, {0x119, 'e'}, {0x142, 'l'}, {0x144, 'n'}, {0xF3, 'o'}, {0x15B, 's'}, {0x17A, 'z'}, {0x17C, 'z'},
                                                     {0x104, 'A'}, {0x106, 'C'}, {0x118, 'E'}, {0x141, 'L'}, {0x143, 'N'}, {0xD3, 'O'}, {0x15A, 'S'}, {0x179, 'Z'}, {0x17B, 'Z'}};
  std::string o;
  for (size_t i = 0; i < t.size() && (int) o.size() < kol; i++) {
    const uint8_t c = t[i];
    if (c < 0x80) {
      o += c >= 0x20 ? (char) c : ' ';
      continue;
    }
    char z = '?';
    if ((c & 0xE0) == 0xC0 && i + 1 < t.size()) {
      const uint16_t u = (c & 0x1F) << 6 | (t[i + 1] & 0x3F);
      for (auto &x : Z)
        if (x.u == u) z = x.z;
    }
    while (i + 1 < t.size() && ((uint8_t) t[i + 1] & 0xC0) == 0x80) i++;
    o += z;
  }
  o.resize(kol, ' ');
  return o;
}

// Czy za ekspanderem siedzi LCD: pytamy go o zajętość (RS = 0, RW = 1). Gdy E jest wysoko, wolny sterownik trzyma D7 nisko,
// a gdy nisko, puszcza linie i rezystory podciągają je do góry. Ruszają się tylko P0 i P2, razem ok. 3 ms; reszta wyjść = 1.
// 1 = LCD, 0 = coś innego, -1 = brak odpowiedzi. Na końcu wyjścia wracają do stanu sprzed pytania.
template<class I2C> int lcd_poznaj(I2C &m, uint8_t adres) {
  uint8_t przed = 0, v = 0;
  if (!pcf_adres(adres) || !m.odbierz(adres, &przed, 1)) return -1;
  int dobrze = 0;
  bool ok = true;
  for (int i = 0; i < 4 && ok; i++) {  // parzyście, żeby w trybie 4-bitowym nie zgubić połówki
    const uint8_t w = 0xFE, n = 0xFA;  // E wysoko / nisko; P3 (podświetlenie) = 1
    uint8_t a = 0, b = 0;
    ok = m.ciag(adres, &n, 1) && m.ciag(adres, &w, 1) && m.odbierz(adres, &a, 1) && m.ciag(adres, &n, 1) && m.odbierz(adres, &b, 1);
    if (i % 2 == 0) dobrze += ok && !(a & 0x80) && (b & 0xF0) == 0xF0;
    else dobrze += ok && (b & 0xF0) == 0xF0;
  }
  v = przed;
  m.ciag(adres, &v, 1);
  return !ok ? -1 : dobrze == 4;
}

template<class I2C> class LcdZnaki {
 public:
  int kol = 20, wier = 4;
  bool swiatlo = true;

  // działa z każdego stanu układu (także w połowie znaku); trwa ok. 20 ms
  bool start(I2C &m, uint8_t adres) {
    adres_ = adres;
    memset(ekr_, 0, sizeof(ekr_));
    for (int i = 0; i < 3; i++) {
      if (!pol_(m, 0x30)) return false;
      m.czekaj(5);
    }
    if (!pol_(m, 0x20) || !rozkaz(m, 0x28) || !rozkaz(m, 0x08) || !rozkaz(m, 0x01)) return false;
    m.czekaj(3);
    return rozkaz(m, 0x06) && rozkaz(m, 0x0C);
  }
  bool rozkaz(I2C &m, uint8_t v) {
    uint8_t b[4];
    bajt_(b, v, 0);
    return m.ciag(adres_, b, 4);
  }
  // linia już dopełniona (lcd_tekst); zmieniona idzie na wyświetlacz. 1 = zapisana, 0 = bez zmian, -1 = brak odpowiedzi
  int linia(I2C &m, int nr, const std::string &t) {
    if (nr < 0 || nr >= wier || (int) t.size() != kol) return 0;
    if (memcmp(ekr_[nr], t.data(), kol) == 0) return 0;
    static const uint8_t GDZIE[4] = {0x00, 0x40, 0x14, 0x54};
    uint8_t b[4 * 21];
    bajt_(b, 0x80 | GDZIE[nr], 0);
    for (int i = 0; i < kol; i++) bajt_(b + 4 + 4 * i, t[i], 1);
    if (!m.ciag(adres_, b, 4 + 4 * kol)) return -1;
    memcpy(ekr_[nr], t.data(), kol);
    return 1;
  }
  bool podswietl(I2C &m) {
    const uint8_t b = swiatlo ? 8 : 0;
    return m.ciag(adres_, &b, 1);
  }

 private:
  // jeden znak = dwie połówki, każda z impulsem E; bajt I2C trwa ok. 0,1 ms, czyli dłużej niż wykonanie rozkazu (37 us)
  void bajt_(uint8_t *b, uint8_t v, uint8_t rs) const {
    const uint8_t s = (swiatlo ? 8 : 0) | rs, g = (v & 0xF0) | s, d = (uint8_t) (v << 4) | s;
    b[0] = g | 4, b[1] = g, b[2] = d | 4, b[3] = d;
  }
  bool pol_(I2C &m, uint8_t v) {
    const uint8_t s = v | (swiatlo ? 8 : 0), b[2] = {(uint8_t) (s | 4), s};
    return m.ciag(adres_, b, 2);
  }
  uint8_t adres_ = 0;
  char ekr_[4][20] = {};
};

}  // namespace kolaj
