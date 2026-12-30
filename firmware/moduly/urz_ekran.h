#pragma once
// Ekran jednego podłączonego urządzenia (v0.92): co to jest, gdzie siedzi i wszystkie jego odczyty na żywo.
// Dotknięcie wiersza na ekranie "Podlaczone". Tu też strony wyświetlacza LCD (lcd_i2c.h). Włączany na końcu urzadzenia.h.
#ifdef Z_BME
#include "wy_i2c.h"

namespace kolaj {

struct UrzEkran {
  Urz x;
  lv_obj_t *n = nullptr, *w = nullptr, *lcd = nullptr;
  int poznany = -2;  // lcd_poznaj, -2 = nie sprawdzano
};
inline UrzEkran urz_e;

// odczyty dopisywane parami: nazwa i wartość
struct UrzDane {
  std::string n, w;
  void d(const char *co, const std::string &ile) { n += (n.empty() ? "" : "\n") + std::string(TL(co)), w += (w.empty() ? "" : "\n") + (ile.empty() ? std::string("--") : ile); }
  void f(const char *co, const char *wzor, float v) { d(co, std::isnan(v) ? std::string("--") : esphome::str_sprintf(wzor, v)); }
};
inline float urz_rosa(float t, float h) {  // punkt rosy
  if (std::isnan(t) || std::isnan(h) || h < 1) return NAN;
  const float g = logf(h / 100) + 17.62f * t / (243.12f + t);
  return 243.12f * g / (17.62f - g);
}
inline const char *urz_opis(const Urz &x) {
  switch (x.rodzaj) {
    case U_DHT: return "Czujnik temperatury i wilgotnosci.";
    case U_DS: return "Czujnik temperatury na jednym przewodzie, do 4 sztuk razem.";
    case U_GPS: return "Odbiornik polozenia, predkosci i czasu.";
    case U_INA219: return "Miernik napiecia i pradu, 1 kanal.";
    case U_INA3221: return "Miernik napiecia i pradu, 3 kanaly.";
    case U_BMP280: case U_BMP180: return "Czujnik cisnienia i temperatury.";
    case U_BME280: return "Czujnik cisnienia, temperatury i wilgotnosci.";
    case U_BME680: return "Czujnik cisnienia, temperatury, wilgotnosci i gazow. Program jeszcze go nie czyta.";
    case U_KOMPAS: return "Kompas. Kalibracja: Czujniki, Kompas i przechyl.";
    case U_MPU: return "Zyroskop z czujnikiem przyspieszenia.";
    case U_EKSPANDER: return "16 wejsc dla Kotla i Rekuperacji.";
    case U_SD: return "Karta microSD, format FAT32.";
    default: break;
  }
  if (lcd_zn.to(x.a, x.b, x.x)) return "Wyswietlacz znakowy na ekspanderze PCF8574.";
  if (x.x == 0x3C || x.x == 0x3D) return "Ekspander PCF8574A (8 wejsc i wyjsc) albo maly wyswietlacz OLED.";
  if (const int u = pcf_adres(x.x) ? Urzadzenia::jaki(x.x) : 0; u > UW_PCF8574) return "Ekspander: 16 wejsc i wyjsc.";
  if (pcf_adres(x.x)) return "Ekspander: 8 wejsc i wyjsc (PCF8574). Czesto siedzi z tylu wyswietlacza LCD.";
  return x.x == 0x5C                   ? "Czujnik swiatla BH1750."
         : x.x == 0x68                 ? "Zegar DS3231 z bateryjka."
         : x.x == 0x44 || x.x == 0x45  ? "Czujnik temperatury i wilgotnosci SHT3x."
                                       : "Program nie zna tego ukladu, pokazuje jego pierwsze rejestry.";
}
inline uint8_t urz_crc_(const uint8_t *b) {  // SHT3x
  uint8_t c = 0xFF;
  for (int i = 0; i < 2; i++) {
    c ^= b[i];
    for (int k = 0; k < 8; k++) c = c & 0x80 ? c << 1 ^ 0x31 : c << 1;
  }
  return c;
}
// układ bez własnej obsługi w programie: pytamy go tylko wtedy, gdy ekran jest otwarty
inline void urz_inne_(const Urz &x, UrzDane &o) {
  #ifdef POKAZ_WWW
  return o.d("Stan", TL("odpowiada")), o.d("P0 - P3", "1 1 1 0 "), o.d("P4 - P7", "1 1 1 1 ");
  #endif
  MiekkieI2C m(x.a, x.b);
  uint8_t b[8] = {};
  if (!m.jest(x.x)) return o.d("Stan", TL("nie odpowiada"));
  o.d("Stan", TL("odpowiada"));
  if (pcf_adres(x.x)) {  // tylko odczyt: zapis przestawiłby wyjścia
    const int u = Urzadzenia::jaki(x.x) ? Urzadzenia::jaki(x.x) : (int) UW_PCF8574;
    uint16_t v = 0;
    if (!WejI2C::czytaj(m, u, x.x, v)) return;
    for (int i = 0; i < uw_nog(u); i += 4) {
      std::string t;
      for (int k = 0; k < 4; k++) t += v >> (i + k) & 1 ? "1 " : "0 ";
      o.d((noga_txt(u, i) + " - " + noga_txt(u, i + 3)).c_str(), t);
    }
    return;
  }
  if (x.x == 0x5C) {
    const bool ok = m.odbierz(x.x, b, 2);
    const uint8_t r = 0x10;  // pomiar ciągły; pierwszy wynik po 0,2 s
    m.ciag(x.x, &r, 1);
    return o.f("Swiatlo", "%.0f lx", ok ? (b[0] << 8 | b[1]) / 1.2f : NAN);
  }
  if (x.x == 0x44 || x.x == 0x45) {
    const uint8_t r[2] = {0x24, 0x00};
    if (!m.ciag(x.x, r, 2)) return;
    m.czekaj(16);
    const bool ok = m.odbierz(x.x, b, 6) && urz_crc_(b) == b[2] && urz_crc_(b + 3) == b[5];
    const float t = ok ? (b[0] << 8 | b[1]) * 175 / 65535.0f - 45 : NAN, h = ok ? (b[3] << 8 | b[4]) * 100 / 65535.0f : NAN;
    o.f("Temperatura", "%.1f°", t), o.f("Wilgotnosc", "%.0f%%", h), o.f("Punkt rosy", "%.1f°", urz_rosa(t, h));
    return;
  }
  uint16_t v[4] = {};
  for (int i = 0; i < 4; i++) m.czytaj(x.x, i * 2, v[i]);
  if (x.x == 0x68) {
    uint16_t t = 0;
    const int s = v[0] >> 8, mi = v[0] & 0xFF, g = v[1] >> 8;
    if ((s & 15) < 10 && s < 0x60 && (mi & 15) < 10 && mi < 0x60 && (g & 15) < 10 && m.czytaj(x.x, 0x11, t)) {
      o.d("Godzina", esphome::str_sprintf("%02x:%02x:%02x", g & 0x3F, mi, s));
      o.d("Data", esphome::str_sprintf("%02x.%02x.20%02x", v[2] & 0x3F, v[3] >> 8 & 0x1F, v[3] & 0xFF));
      o.f("Temperatura", "%.1f°", (int16_t) t / 256.0f);
      return;
    }
  }
  o.d("Rejestry 0 - 7", esphome::str_sprintf("%02X %02X %02X %02X\n%02X %02X %02X %02X", v[0] >> 8, v[0] & 255, v[1] >> 8, v[1] & 255, v[2] >> 8, v[2] & 255, v[3] >> 8, v[3] & 255));
  o.n += "\n ";
}
inline void urz_dane(const Urz &x, UrzDane &o) {
  auto pin = [](int io) { return pogoda::czujniki.io(0) == io ? 0 : 1; };
  switch (x.rodzaj) {
    case U_DHT: {
      const int p = pin(x.a);
      o.d("Miejsce", pogoda::NAZWY[p]);
      o.f("Temperatura", "%.1f°", kui.wt[p]), o.f("Wilgotnosc", "%.0f%%", kui.wh[p]), o.f("Punkt rosy", "%.1f°", urz_rosa(kui.wt[p], kui.wh[p]));
      return;
    }
    case U_DS:
      for (int i = 0; i < pogoda::Czujniki::ILE_DS; i++)
        if (pogoda::czujniki.ds_wykryty(i) && pogoda::czujniki.io(pogoda::czujniki.ds_pin(i)) == x.a) o.f(pogoda::NAZWY[pogoda::DS_PIERWSZY + i], "%.1f°", kui.wt[pogoda::DS_PIERWSZY + i]);
      if (o.n.empty()) o.d("Stan", TL("nie odpowiada"));
      return;
    #ifdef Z_GPS
    case U_GPS: {
      const gps::Dane &d = jazda.d;
      o.d("Pozycja", !jazda.odpowiada() ? TL("nie odpowiada") : !d.pozycja ? TL("szuka satelitow") : d.tryb == 3 ? "3D" : "2D");
      o.d("Satelity", esphome::str_sprintf("%d z %d", d.uzyte, (int) d.sat.size()));
      if (d.pozycja) o.d("Szerokosc", esphome::str_sprintf("%.5f°", d.szer)), o.d("Dlugosc", esphome::str_sprintf("%.5f°", d.dlug));
      o.f("Predkosc", "%.1f km/h", d.predk), o.f("Wysokosc", "%.0f m", d.wys), o.f("Kierunek", "%.0f°", d.kurs), o.f("Dokladnosc (HDOP)", "%.1f", d.hdop);
      return;
    }
    #endif
    case U_INA219: case U_INA3221:
      if (!bateria.miernik() || bateria.adres != x.x) return o.d("Stan", TL("nie odpowiada"));
      if (x.rodzaj == U_INA3221)
        for (int k = 0; k < 3; k++) {
          static const char *const K[3] = {"Kanal 1", "Kanal 2", "Kanal 3"};
          o.d(K[k], std::isnan(bateria.kv[k]) ? std::string("--") : esphome::str_sprintf("%.2f V  %.0f mA  %.2f W", bateria.kv[k], bateria.ki[k], bateria.kv[k] * bateria.ki[k] / 1000));
        }
      if (!bateria.jest()) return;
      o.f("Napiecie", "%.2f V", bateria.v), o.f("Prad", "%.0f mA", bateria.i), o.f("Moc", "%.2f W", bateria.w), o.f("Bateria", "%.0f%%", bateria.proc);
      return;
    case U_BMP280: case U_BME280: case U_BMP180: {
      const bool gl = bme.wykryty() && x.x == bme.adres();
      if (!gl && !(bme.drugi() && x.x == (bme.adres() ^ 1))) return o.d("Stan", TL(bme.powod(x.x) ? bme.powod(x.x) : "nie odpowiada"));
      const BmeOdczyt &b = gl ? bme.o : bme.o2;
      o.f("Cisnienie", "%.1f hPa", b.hpa), o.f("Temperatura", "%.1f°", b.temp);
      if (!std::isnan(b.wilg)) o.f("Wilgotnosc", "%.0f%%", b.wilg), o.f("Punkt rosy", "%.1f°", urz_rosa(b.temp, b.wilg));
      if (gl) o.f("Zmiana przez 3 h", "%+.1f hPa", bme.zmiana3h());
      o.d("Odczyt", TL("co 30 s"));
      return;
    }
    case U_KOMPAS:
      if (!ruch.kompas()) return o.d("Stan", TL("nie odpowiada"));
      o.d("Uklad", ruch.uklad());
      o.d("Kierunek", std::isnan(ruch.kier) ? std::string("--") : esphome::str_sprintf("%.0f° %s", ruch.kier, strona_swiata(ruch.kier)));
      o.d("Kalibracja", ruch.skalibrowany() ? TL("zrobiona") : TL("do zrobienia"));
      return;
    case U_MPU:
      if (!ruch.zyro()) return o.d("Stan", TL("nie odpowiada"));
      o.f("Przod / tyl", "%.0f°", ruch.p.przod), o.f("Na bok", "%.0f°", ruch.p.bok);
      o.f("Przyspieszenie", "%+.2f g", ruch.p.gp), o.f("Bok", "%+.2f g", ruch.p.gb), o.f("Najwiecej", "%.2f g", ruch.max_g), o.f("Obrot", "%.0f°/s", ruch.p.obrot);
      return;
    case U_EKSPANDER: {
      static const char *const R[3] = {"Podajnik", "Pompa", "Zasilanie"};
      static const int N[3] = {R_PODAJNIK, R_POMPA, R_ZASILANIE};
      if (!wejscia.adres) return o.d("Stan", TL("nie odpowiada"));
      if (sync_modul.rola != M_KOCIOL) return o.d("Stan", TL("odpowiada"));
      for (int i = 0; i < 3; i++) {
        const int s = wejscia.stan(N[i]);
        o.d(R[i], s < 0 ? "--" : s ? "1" : "0");
      }
      return;
    }
    case U_SD:
      if (!pogoda::sd.ok()) return o.d("Stan", TL("nie odpowiada"));
      o.d("Karta", pogoda::sd.opis_karty());
      o.d("Pojemnosc", esphome::str_sprintf("%.1f GB", pogoda::sd.rozmiar_mb() / 1024.0f));
      o.d("Wolne", esphome::str_sprintf("%.1f GB", pogoda::sd.wolne_mb() / 1024.0f));
      return;
    case U_BME680: return o.d("Stan", TL("odpowiada"));
    default:
      if (lcd_zn.to(x.a, x.b, x.x)) return o.d("Stan", lcd_zn.jest() ? TL("dziala") : TL("nie odpowiada"));
      return urz_inne_(x, o);
  }
}
inline void odswiez_urz1() {
  if (!urz_e.w) return;
  UrzDane o;
  urz_dane(urz_e.x, o);
  u_txt(urz_e.n, o.n);
  u_txt(urz_e.w, o.w);
  if (!urz_e.lcd) return;
  std::string t;
  for (int i = 0; i < 4; i++) t += (i ? "\n" : "") + lcd_zn.w[i];
  u_txt(urz_e.lcd, t);
}
inline std::string buduj_urz1(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  const Urz &x = urz_e.x;
  const bool moj = lcd_zn.to(x.a, x.b, x.x);
  urz_e.n = urz_e.w = urz_e.lcd = nullptr;
  const bool eks = !moj && x.rodzaj == U_INNE && pcf_adres(x.x), we = eks && (wej.l.uklad(x.a, x.b, x.x) >= 0 || wyj.l.uklad(x.a, x.b, x.x) >= 0 || dht8_l.uklad(x.a, x.b, x.x) >= 0), zgoda = eks_zgoda(x.a, x.b, x.x);
  if (eks && !zgoda) u_opis(l, "ZABLOKOWANE: za ekspanderem moga byc przekazniki, grzalki, silowniki albo brama. Proba LCD i wyjscia moga je przelaczyc.", 0xFFD166);
  u_opis(l, (std::string(TL(urz_opis(x))) + "\n" + Urzadzenia::gdzie(x)).c_str(), 0xC8D0D8);
  lv_obj_t *k = u_rzad(l, LV_SIZE_CONTENT, &st_karta);
  lv_obj_set_flex_align(k, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  urz_e.n = u_napis(k, "", F12, 0x8FD3FF);
  lv_obj_set_width(urz_e.n, 118);
  urz_e.w = u_napis(k, "", F12, 0xFFFFFF);
  lv_obj_set_width(urz_e.w, 10);
  lv_obj_set_flex_grow(urz_e.w, 1);
  lv_obj_null_on_delete(&urz_e.n), lv_obj_null_on_delete(&urz_e.w);
  auto para = [&](const char *a, int aa, const char *b, int ab, lv_event_code_t kiedy, uint32_t kol) {
    lv_obj_t *r = u_rzad(l, 32);
    lv_obj_set_flex_grow(u_przycisk(r, a, akcja_cb, kiedy, aa, kol, F12), 1);
    if (b) lv_obj_set_flex_grow(u_przycisk(r, b, akcja_cb, kiedy, ab, kol, F12), 1);
  };
  if (moj) {
    u_opis(l, "Teraz na wyswietlaczu:");
    lv_obj_t *p = u_rzad(l, LV_SIZE_CONTENT, &st_karta);
    lv_obj_set_style_bg_color(p, barwa(0x7FA832), 0);
    urz_e.lcd = u_napis(p, "", F12, 0x10200A);
    lv_obj_null_on_delete(&urz_e.lcd);
    const std::string s = lcd_zn.strona() ? esphome::str_sprintf("Strona: %d", lcd_zn.strona()) : std::string(TL("Strony: zmieniaja sie"));
    para(s.c_str(), A_LCD_STRONA, lcd_zn.swiatlo() ? "Zgas podswietlenie" : "Zapal podswietlenie", A_LCD_SWIATLO, LV_EVENT_CLICKED, 0);
    para(lcd_zn.male() ? "Zmien na 20x4" : "Zmien na 16x2", lcd_zn.male() ? A_LCD_DUZE : A_LCD_MALE, "Wylacz LCD", A_LCD_WYL, LV_EVENT_LONG_PRESSED, 0xB23A3A);
    u_opis(l, "Czerwone: przytrzymaj. Swieci, ale nie widac liter: pokrec niebieskim potencjometrem z tylu.");
  } else if (eks && !zgoda) {
    u_opis(l, "Odlacz im zasilanie albo upewnij sie, ze przelaczenie niczego nie zepsuje. Potem przytrzymaj:");
    u_przycisk_szer(l, "Nic niebezpiecznego, odblokuj", LV_EVENT_LONG_PRESSED, A_EKS_ZGODA, 0xB23A3A, F12);
  } else if (we) {
    para("Wejscia", A_WEJ_NOGI, "Wyjscia", A_WYJ_NOGI, LV_EVENT_CLICKED, 0x2E7D32);
    if (Urzadzenia::jaki(x.x) == UW_MCP) u_przycisk_szer(l, "Czujniki DHT22", LV_EVENT_CLICKED, A_DHT8_EKS, 0x2E7D32, F12);
  } else if (eks) {
    para("Wejscia", A_WEJ_NOGI, "Wyjscia", A_WYJ_NOGI, LV_EVENT_CLICKED, 0x2E7D32);
    if (Urzadzenia::jaki(x.x) == UW_MCP) u_przycisk_szer(l, "Czujniki DHT22", LV_EVENT_CLICKED, A_DHT8_EKS, 0x2E7D32, F12);
    u_opis(l, "Wejscia: drzwi, zalanie, ruch, przycisk. Wyjscia: przekazniki.");
    u_przycisk_szer(l, "Zablokuj ten ekspander", LV_EVENT_CLICKED, A_EKS_COFNIJ, 0, F12);
    if (Urzadzenia::jaki(x.x) > UW_PCF8574) return odswiez_urz1(), Urzadzenia::nazwa(x);  // wyświetlacz siedzi na PCF8574
    u_opis(l, lcd_zn.wl() ? "Drugi wyswietlacz: wybor zastapi poprzedni." : urz_e.poznany == 1 ? "Tak, to wyswietlacz LCD. Przytrzymaj jego rozmiar:" : "Jest za nim wyswietlacz LCD? Przytrzymaj jego rozmiar:", urz_e.poznany == 1 ? 0x81C995 : 0x8A949E);
    if (urz_e.poznany < 1) u_przycisk_szer(l, "Sprawdz, czy to LCD", LV_EVENT_LONG_PRESSED, A_LCD_POZNAJ, 0, F12);
    if (!urz_e.poznany || urz_e.poznany == -1) u_opis(l, urz_e.poznany ? "Ekspander nie odpowiada." : "LCD nie odpowiedzial. Jesli jednak tam jest, wybierz rozmiar sam.", 0xFFD166);
    para("LCD 20x4", A_LCD_DUZE, "LCD 16x2", A_LCD_MALE, LV_EVENT_LONG_PRESSED, 0x2E7D32);
  }
  odswiez_urz1();
  return Urzadzenia::nazwa(x);
}
inline bool urz_wybierz(int i) {  // 0-11 = ostatnie szukanie, 12-23 = zapisane
  const ListaUrz &s = urzadzenia.l;
  const bool z = i >= ListaUrz::ILE;
  if (z) i -= ListaUrz::ILE;
  if (i < 0 || i >= (z ? (int) s.z.ile : s.ile_teraz)) return false;
  urz_e.poznany = -2;
  urz_e.x = z ? s.z.w[i] : s.teraz[i];
  return true;
}
inline void lcd_akcja(int a) {
  const Urz &x = urz_e.x;
  if (a == A_EKS_ZGODA || a == A_EKS_COFNIJ) {
    wyj.zgody.zmien(x.a, x.b, x.x, a == A_EKS_ZGODA);
    return wyj.zapisz();
  }
  if (x.rodzaj == U_INNE && (Urzadzenia::jaki(x.x) > UW_PCF8574 || wej.l.uklad(x.a, x.b, x.x) >= 0 || wyj.l.uklad(x.a, x.b, x.x) >= 0 || dht8_l.uklad(x.a, x.b, x.x) >= 0 || !eks_zgoda(x.a, x.b, x.x))) return;
  if (a == A_LCD_SWIATLO) lcd_zn.zmien_swiatlo();
  else if (a == A_LCD_STRONA) lcd_zn.zmien_strone();
  else if (a == A_LCD_WYL) lcd_zn.wylacz();
  else if (a == A_LCD_POZNAJ) {
    #ifdef POKAZ_WWW
    urz_e.poznany = 1;
    #else
    if (x.rodzaj != U_INNE || !x.b) return;
    MiekkieI2C m(x.a, x.b);
    urz_e.poznany = lcd_poznaj(m, x.x);
    #endif
  } else if (x.rodzaj == U_INNE && x.b) lcd_zn.wlacz(x.a, x.b, x.x, a == A_LCD_MALE);
}

inline bool lcd_tu(int io, std::string &t) {  // ekran Podlaczenia
  if (!(lcd_zn.na_pinie(io) || wej.na_pinie(io)) || (bateria.miernik() && (bateria.sda == io || bateria.scl == io))) return false;
  if (!lcd_zn.na_pinie(io)) return t = TL("Ekspander"), true;
  t = std::string(lcd_zn.nazwa()) + (lcd_zn.sda() == io ? " (SDA)" : " (SCL)");
  return true;
}

// strony wyświetlacza: do 20 znaków w linii, na 16x2 po dwie linie
inline bool lcd_tresc(int nr, std::string *w) {
  int n = 0;
  auto d = [&](const std::string &t) {
    if (n < 4) w[n++] = t;
  };
  auto s = [](const char *f, auto... a) { return esphome::str_sprintf(f, a...); };
  const uint32_t ms = esphome::millis();
  switch (nr) {
    case 0: {
      if (koc.czas_ok) {
        const time_t t = koc.teraz;
        struct tm a;
        localtime_r(&t, &a);
        d(s("%02d:%02d:%02d  %02d.%02d", a.tm_hour, a.tm_min, a.tm_sec, a.tm_mday, a.tm_mon + 1));
      } else {
        d("Bociek");
      }
      const int cis = bme.jest() ? 1 : 0;
      for (int i = 0; i < pogoda::CZUJNIKI && n < 4 - cis; i++) {
        if (!cz_jest(i)) continue;
        std::string t = lcd_tekst(pogoda::NAZWY[i], 8);
        d(t + s("%5.1f°", kui.wt[i]) + (std::isnan(kui.wh[i]) ? std::string("") : s(" %.0f%%", kui.wh[i])));
      }
      if (cis) d(s("%.1f hPa", bme.o.hpa) + (std::isnan(bme.zmiana3h()) ? std::string("") : s(" %+.1f", bme.zmiana3h())));
      return true;
    }
    case 1: {
      if (bateria.jest()) d(s("%.2f V  %.0f mA  %.0f%%", bateria.v, bateria.i, bateria.proc));
      wifi_ap_record_t ap;
      if (!kui.ssid.empty() && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) d(s("Wi-Fi %d dBm", (int) ap.rssi));
      else d(TL("Brak Wi-Fi"));
      d(s("RAM %u kB", (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024)));
      d(std::string(TL("Dziala ")) + trwa(ms / 1000));
      return true;
    }
    case 2:
      if (ruch.kompas() && !std::isnan(ruch.kier)) d(std::string(TL("Kierunek ")) + s("%.0f° %s", ruch.kier, strona_swiata(ruch.kier)));
      if (ruch.zyro() && !std::isnan(ruch.p.bok)) d(std::string(TL("Przechyl ")) + s("%.0f° / %.0f°", ruch.p.przod, ruch.p.bok));
      #ifdef Z_GPS
      if (jazda.wl() && jazda.odpowiada()) {
        if (!std::isnan(jazda.d.predk)) d(s("%.0f km/h", jazda.d.predk));
        d(s("GPS %d / %d sat", jazda.d.uzyte, (int) jazda.d.sat.size()));
      }
      #endif
      return n > 0;
    case 3:
      #ifdef Z_REK_OT
      if (!rek.ot_jest(ms)) return false;
      d(TL("Rekuperator"));
      d(s("%d / %d m3/h", (int) rek.ot.nawiew, (int) rek.ot.wywiew));
      d(s("%d / %d Pa", (int) rek.ot.cisn_naw, (int) rek.ot.cisn_wyw));
      if (rek.co2()) d(s("CO2 %d ppm", rek.co2()));
      return true;
      #endif
    default: return false;
  }
}

}  // namespace kolaj
#endif
