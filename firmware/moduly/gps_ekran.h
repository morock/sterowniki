// =====================================================================
//  GPS w module (v0.74): UART na złączu czujników, ekran "GPS" i zapis trasy na kartę SD. Tylko z gps.yaml (Z_GPS).
//  Domyślnie sam sprawdza oba piny złącza: gdzie nic nie nadaje, tam szuka się DHT22 i DS18B20. Pozycja nie idzie do dziennika, sieci modułów, HA ani na stronę WWW.
//  Trasy wychodzą z karty tylko do własnego komputera i tylko po wpisaniu jego kodu (gps_wysylka.h).
// =====================================================================
#pragma once
#include "kociol_ui.h"
#ifdef Z_GPS
#include <sys/time.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "czujniki.h"
#include "dziennik.h"
#include "duze_cyfry.h"
#include "gps.h"
#include "gps_wysylka.h"
#include "pamiec.h"

namespace kolaj {

class Jazda {
 public:
  static const uint8_t AUTO = 255;
  static const int DIODA = 4;  // v0.89: IO4 po wylutowaniu diody LED, tylko na życzenie; przewody czujników zostają wolne
  struct Ust {
    uint32_t magic = 0x47505355;
    uint8_t pin = AUTO;  // 0 = GPS wyłączony
    uint8_t trasa = 1;  // zapis GPX na kartę
    uint8_t wysylka = 0;  // trasy na komputer w domu
    uint8_t wolne = 0;
  } u;
  gps::Dane d;
  gps::Przejazd p;
  gps::Parking parking;
  gps::Wysylka wys;
  int karta = 0;  // zakładka ekranu
  void (*log)(int, const std::string &) = nullptr;
  void (*pin_zmieniony)(int nr, bool gps) = nullptr;  // nr w czujniki.h; stary odczyt czujnika trzeba skasować
  bool wifi = false;                                   // jest sieć: zegar prowadzi internet

  bool (*wolny)(int io) = nullptr;                     // false = pin miernika baterii

  bool wl() const { return pin_ && !proba_; }
  bool odpowiada() const { return szukanie_ok_; }
  bool jedzie() const { return wl() && p.jedzie; }

  void start() {
    czytaj_("ust", u);
    czytaj_("licz", p.l);
    czytaj_("auto", parking.a);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_gps", NVS_READONLY, &h) == ESP_OK) {
      char b[33] = {};
      size_t r = sizeof(b);
      if (nvs_get_str(h, "kod", b, &r) == ESP_OK) wys.kod = b;
      nvs_close(h);
    }
    wys.katalog = std::string(pogoda::SD_KATALOG) + "/trasy";
    if (u.pin != AUTO && u.pin && nr_(u.pin) < 0) u.pin = AUTO;
    if (u.pin && u.pin != AUTO) wlacz_(u.pin);
  }
  // co 200 ms
  void tick() {
    const uint32_t ms = esphome::millis();
    if (wys.tick(ms, u.wysylka && wifi && !p.jedzie && pogoda::sd.ok()) && log && wys.wynik == gps::Wysylka::OK) log(pogoda::K_OK, TL("Trasa wyslana na komputer"));
    if (!pin_) return u.pin == AUTO ? sluchaj_(ms) : void();
    uint8_t b[256];
    int n;
    const uint32_t dobre = d.zdan + d.ubx;
    while ((n = uart_read_bytes(PORT, b, sizeof(b), 0)) > 0)
      for (int i = 0; i < n; i++) {
        skl_.bajt(d, b[i], ms);
        if (d.rmc == rmc_) continue;
        rmc_ = d.rmc;
        pomiar_(ms);
      }
    if (d.zdan + d.ubx != dobre) {
      if (!szukanie_ok_ && log) log(pogoda::K_OK, esphome::str_sprintf("GPS: IO%d, %d", pin_, PREDKOSCI[pr_]));
      szukanie_ok_ = true;
      proba_ = 0;
    } else if (szukanie_ok_ && ms - d.ostatnie > 6000) {
      szukanie_ok_ = false;
      szuka_od_ = ms;
      zapomnij_();
      if (log) log(pogoda::K_UWAGA, TL("GPS: modul zamilkl"));
    } else if (!szukanie_ok_ && ms - szuka_od_ > 1300) {
      szuka_od_ = ms;
      pr_ = (pr_ + 1) % 5;
      uart_set_baudrate(PORT, PREDKOSCI[pr_]);
      uart_flush_input(PORT);
      skl_.od_nowa();
    }
    if (p.jedzie && p.tick(ms) < 0) koniec_();
    if (parking.tick(ms)) zapisz_auto_(ms);
    if (u.pin == AUTO && !p.jedzie && !szukanie_ok_ && (proba_ ? ms - proba_ > 9000 : ms - d.ostatnie > 30000)) {
      // to nie GPS albo ktoś go odłączył: pin wraca do czujników
      if (proba_) nastepny_ = ms + 600000;
      wylacz_();
      return;
    }
    if (p.ile && (p.ile >= 24 || ms - zapis_ > 30000)) zapisz_trase_(ms);
    if (p.jedzie && ms - liczniki_ > 60000) zapisz_liczniki_();
  }
  // restart albo sen: to, co w pamięci, idzie na kartę
  void koniec() {
    if (!wl()) return;
    zapisz_trase_(esphome::millis(), true);
    if (p.jedzie) zapisz_liczniki_();
  }

  // ---- ustawienia ----
  bool ustaw_pin(int io) {  // false = IO35 zajęte
    if (io == u.pin || (io && io != AUTO && nr_(io) < 0)) return true;
    if (io == 35 && wolny && !wolny(io)) return false;
    koniec_sluchania_();
    if (pin_ && io != AUTO) wylacz_();  // działający moduł przy przejściu na Auto zostaje
    u.pin = io;
    nastepny_ = 0, start_ = 3;
    if (io && io != AUTO) wlacz_(io);
    pisz_("ust", u);
    if (log) log(pogoda::K_INFO, io == AUTO ? std::string("GPS: Auto") : io ? esphome::str_sprintf("GPS: IO%d", io) : std::string(TL("GPS wylaczony")));
    return true;
  }
  void trasa_zmien() { u.trasa = !u.trasa, pisz_("ust", u); }
  void wysylka_zmien() {
    u.wysylka = !u.wysylka, pisz_("ust", u);
    wys.wynik = gps::Wysylka::NIC;
    wys.teraz();
  }
  bool ustaw_kod(const std::string &k) {
    if (k.size() < 6 || k.size() > 32) return false;
    wys.kod = k;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_gps", NVS_READWRITE, &h) == ESP_OK) {
      if (nvs_set_str(h, "kod", k.c_str()) == ESP_OK) nvs_commit(h);
      nvs_close(h);
    }
    if (!u.wysylka) wysylka_zmien();
    return true;
  }
  bool auto_tu() {
    if (!wl() || !parking.tu(d, gps::utc(d))) return false;
    pisz_("auto", parking.a);
    return true;
  }
  void auto_usun() { parking.usun(), pisz_("auto", parking.a); }
  void zeruj() { p.zeruj_razem(gps::utc(d)), zapisz_liczniki_(); }

  // ---- ekran ----
  void buduj(lv_obj_t *l) {
    const lv_font_t *F12 = &lv_font_montserrat_12;
    lv_obj_t *r;
    memset(slupek_, 0, sizeof(slupek_));
    if (!wl() && karta != 2) karta = 4;
    strzalka_ = nullptr;
    r = u_rzad(l, 28);
    lv_obj_set_style_pad_column(r, 3, 0);
    static const char *const K[5] = {"Jazda", "Przejazd", "Auto", "Satelity", "Ustaw"};
    for (int i = 0; i < 5; i++) lv_obj_set_size(u_przycisk(r, TL(K[i]), akcja_cb, LV_EVENT_CLICKED, A_GPS_K0 + i, karta == i ? 0x1E88E5 : 0, F12), 58, 28);
    kui.a[0] = u_opis(l, "", 0xE0E6EC);
    if (karta == 0) {
      lv_obj_t *k = u_pole(l, &st_karta);
      lv_obj_set_size(k, lv_pct(100), 62);
      kui.a[1] = u_napis(k, "--", &pogoda::cyfry_48, 0xFFFFFF);
      lv_obj_align(kui.a[1], LV_ALIGN_RIGHT_MID, -120, 0);
      lv_obj_align(u_napis(k, "km/h", &lv_font_montserrat_16, 0xC8D0D8), LV_ALIGN_LEFT_MID, 178, 10);
      kui.a[2] = u_napis(k, "", &lv_font_montserrat_20, 0xFFD166);
      lv_obj_align(kui.a[2], LV_ALIGN_RIGHT_MID, -6, 0);
      r = u_rzad(l, 40);
      for (int i = 0; i < 3; i++) {
        lv_obj_t *o = u_pole(r, &st_karta);
        lv_obj_set_size(o, 98, 40);
        static const char *const N[3] = {"Przejazd", "Czas jazdy", "Wysokosc"};
        lv_obj_align(u_napis(o, TL(N[i]), F12, 0x8A949E), LV_ALIGN_TOP_MID, 0, -3);
        kui.a[3 + i] = u_napis(o, "--", &lv_font_montserrat_14, 0xFFFFFF);
        lv_obj_align(kui.a[3 + i], LV_ALIGN_BOTTOM_MID, 0, 2);
      }
    } else if (karta == 1) {
      kui.a[1] = u_opis(l, "", 0xFFFFFF);
      kui.a[2] = u_opis(l, "", 0xC8D0D8);
      u_przycisk_szer(l, u.trasa ? "Zapis trasy na karte: TAK" : "Zapis trasy na karte: NIE", LV_EVENT_CLICKED, A_GPS_TRASA, 0, F12);
      u_przycisk_szer(l, "Zeruj licznik razem (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_GPS_ZERUJ, 0xB23A3A, F12);
    } else if (karta == 2) {
      r = u_rzad(l, 104);
      lv_obj_t *k = strzalka_ = u_pole(r, &st_karta);
      lv_obj_set_size(k, 104, 104);
      lv_obj_add_event_cb(k, rysuj_cb_, LV_EVENT_DRAW_MAIN, this);
      k = u_pole(r, &st_karta);
      lv_obj_set_size(k, 194, 104);
      kui.a[1] = u_napis(k, "--", &pogoda::cyfry_28, 0xFFFFFF);
      lv_obj_align(kui.a[1], LV_ALIGN_TOP_LEFT, 4, 2);
      kui.a[2] = u_napis(k, "", F12, 0xC8D0D8);
      lv_obj_set_width(kui.a[2], 178);
      lv_obj_align(kui.a[2], LV_ALIGN_TOP_LEFT, 4, 42);
      r = u_rzad(l, 32);
      lv_obj_set_size(u_przycisk(r, TL("Zapisz to miejsce"), akcja_cb, LV_EVENT_CLICKED, A_GPS_TU, 0x2E7D32, F12), 149, 32);
      lv_obj_set_size(u_przycisk(r, TL("Usun (przytrzymaj)"), akcja_cb, LV_EVENT_LONG_PRESSED, A_GPS_USUN, 0xB23A3A, F12), 149, 32);
      odswiez_auto_();
    } else if (karta == 3) {
      r = u_rzad(l, 118);
      lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
      for (auto &s : slupek_) {
        s = u_pole(r, &st_wiersz);
        lv_obj_set_style_pad_all(s, 0, 0);
        lv_obj_set_style_radius(s, 3, 0);
        lv_obj_set_size(s, 21, 4);
        lv_obj_set_style_text_font(s, F12, 0);
      }
      kui.a[1] = u_opis(l, "", 0xC8D0D8);
    } else {
      r = u_rzad(l, 32);
      auto klawisz = [&](const char *n, int a, bool wybrany) { lv_obj_set_width(u_przycisk(r, n, akcja_cb, LV_EVENT_CLICKED, a, wybrany ? 0x1E88E5 : 0, F12), 46); };
      klawisz(TL("Sam"), A_GPS_AUTO, u.pin == AUTO);
      for (int i = 0; i < 2; i++) {
        const int io = pogoda::czujniki.io(i);
        if (pogoda::czujniki.zajety(i) && !pogoda::czujniki.gps(i)) continue;  // miernik baterii
        klawisz(esphome::str_sprintf("IO%d", io).c_str(), A_GPS_PIN0 + i, io == u.pin);
      }
      klawisz("IO35", A_GPS_PIN0 + 3, u.pin == 35);
      klawisz("IO4", A_GPS_PIN0 + 2, u.pin == DIODA);
      klawisz(TL("Wylacz"), A_GPS_WYL, u.pin == 0);
      u_opis(l, "Sam: modul rozpoznaje, czy na pinie jest GPS, czy czujnik temperatury. Na jednym pinie dziala tylko jedno z nich.");
      u_opis(l, "GPS (np. NEO-6M): VCC do 3.3V, GND do GND, TX do IO27 albo IO22.");
      u_opis(l, "Gdy IO27 i IO22 zajmuja inne czujniki: IO35 na zlaczu P3 (na zmiane z CAN i licznikiem) albo IO4 po wylutowaniu diody LED. Trzeba wybrac recznie.");
      u_przycisk_szer(l, u.wysylka ? "Trasy na moj komputer: TAK" : "Trasy na moj komputer: NIE", LV_EVENT_CLICKED, A_GPS_WYSYLKA, 0, F12);
      kui.a[1] = u_opis(l, "");
      if (!wys.kod.empty()) u_przycisk_szer(l, "Zmien kod komputera", LV_EVENT_CLICKED, A_GPS_KOD, 0, F12);
    }
  }
  void odswiez() {
    if (!kui.a[0]) return;
    std::string t;
    uint32_t c = 0xFFB74D;
    if (!wl()) t = u.pin == AUTO ? TL("Nie slychac modulu GPS. Po podlaczeniu znajdzie sie w ciagu 2 minut.") : TL("GPS wylaczony"), c = 0xC8D0D8;
    else if (!szukanie_ok_) t = esphome::str_sprintf("Modul GPS nie odpowiada na IO%d", pin_), c = 0xFF8A80;
    else if (!d.zdan) t = TL("Modul GPS mowi binarnie (UBX), potrzebne jest NMEA"), c = 0xFF8A80;
    else if (!d.pozycja) t = TL("Szuka satelitow, potrzebuje widoku nieba");
    else if (!p.dobry(d)) t = TL("Slaby sygnal, pozycja niepewna");
    else t = p.jedzie ? TL("Jazda") : TL("Pozycja ustalona"), c = 0x9BE38F;
    if (szukanie_ok_ && d.pozycja) t += esphome::str_sprintf(", satelitow %d", d.uzyte);
    u_txt(kui.a[0], t);
    u_kolor(kui.a[0], c);
    const bool ok = szukanie_ok_ && p.dobry(d);
    if (karta == 4 && kui.a[1]) u_txt(kui.a[1], wysylka_txt_());
    if (karta == 0 && kui.a[5]) {
      const bool stoi = ok && d.predk < gps::Przejazd::RUCH;
      u_txt(kui.a[1], !ok ? std::string("--") : esphome::str_sprintf("%.0f", stoi ? 0 : d.predk));
      u_txt(kui.a[2], !ok || stoi || std::isnan(d.kurs) ? std::string("--") : std::string(strona(d.kurs)) + esphome::str_sprintf(" %.0f°", d.kurs));
      u_txt(kui.a[3], km(p.l.ostatni.m));
      u_txt(kui.a[4], czas(p.l.ostatni.s));
      u_txt(kui.a[5], !ok || std::isnan(d.wys) ? std::string("--") : esphome::str_sprintf("%.0f m", d.wys));
    } else if (karta == 1 && kui.a[2]) {
      auto w = [](const char *n, const gps::Odcinek &o) {
        return std::string(n) + ": " + km(o.m) + ", " + czas(o.s) + esphome::str_sprintf("\n   srednio %.0f, najwiecej %.0f km/h", o.srednia(), o.max);
      };
      u_txt(kui.a[1], w(p.jedzie ? TL("Teraz") : TL("Ostatni"), p.l.ostatni) + "\n" + w(TL("Dzis"), p.l.dzis) + "\n" + w(TL("Razem"), p.l.razem));
      u_txt(kui.a[2], !u.trasa ? std::string(TL("Trasa nie jest zapisywana.")) : !pogoda::sd.ok() ? std::string(TL("Brak karty SD, trasa sie nie zapisze.")) : plik_.empty() ? std::string(TL("Trasa zapisze sie sama, gdy ruszysz.")) : TL("Plik: trasy/") + plik_);
    } else if (karta == 2 && kui.a[2]) {
      odswiez_auto_();
    } else if (karta == 3 && kui.a[1]) {
      int slychac = 0;
      for (const auto &s : d.sat) slychac += s.sila > 0;
      for (int i = 0; i < SLUPKOW; i++) {
        if (!slupek_[i]) continue;
        const int sila = i < (int) d.sat.size() ? std::max(0, d.sat[i].sila) : 0;
        const int h = 4 + std::min(sila, 50) * 2;
        if (lv_obj_get_style_height(slupek_[i], LV_PART_MAIN) != h) lv_obj_set_height(slupek_[i], h);
        lv_obj_set_style_bg_color(slupek_[i], barwa(sila >= 30 ? 0x43A047 : sila >= 20 ? 0xFB8C00 : sila ? 0xE53935 : 0x37474F), 0);
      }
      std::string x = esphome::str_sprintf("Widac %u, slychac %d, uzyte %d", (unsigned) d.sat.size(), slychac, d.uzyte);
      if (!std::isnan(d.hdop)) x += esphome::str_sprintf(", dokladnosc %.1f", d.hdop);
      u_txt(kui.a[1], x + esphome::str_sprintf("\nZielony = mocny sygnal. IO%d, %d, bledow %u", pin_, PREDKOSCI[pr_], (unsigned) d.zlych));
    }
  }
  static std::string odleglosc_txt(double m) { return m < 995 ? esphome::str_sprintf("%.0f m", m < 20 ? m : round(m / 5) * 5) : esphome::str_sprintf("%.*f km", m < 9950 ? 2 : 1, m / 1000); }
  static const char *strona(float k) {
    static const char *const S[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return S[(int) lroundf(k / 45) & 7];
  }
  static std::string km(double m) { return esphome::str_sprintf("%.*f km", m < 99950, m / 1000); }
  static std::string czas(uint32_t s) { return esphome::str_sprintf("%u:%02u h", (unsigned) (s / 3600), (unsigned) (s / 60 % 60)); }

 private:
  lv_obj_t *strzalka_ = nullptr;
  float kat_ = NAN;  // dokąd na ekranie, 0 = w górę
  void odswiez_auto_() {
    const gps::Auto &a = parking.a;
    float kat = NAN;
    std::string t = "--", o;
    if (!a.czas) {
      o = TL("Miejsce zapisze sie samo, gdy staniesz po jezdzie.");
    } else {
      const time_t c = gps::w_polsce((time_t) a.czas);
      struct tm x;
      gmtime_r(&c, &x);
      o = esphome::str_sprintf("Zapisane %d.%02d o %d:%02d\n", x.tm_mday, x.tm_mon + 1, x.tm_hour, x.tm_min);
      if (wl() && szukanie_ok_ && p.dobry(d)) {
        const double m = gps::odleglosc(d.szer, d.dlug, a.szer / 1e6, a.dlug / 1e6);
        const float n = gps::namiar(d.szer, d.dlug, a.szer / 1e6, a.dlug / 1e6);
        const bool idzie = d.predk >= gps::Przejazd::RUCH && !std::isnan(d.kurs);
        t = odleglosc_txt(m);
        if (m < 12) o += TL("Jestes na miejscu");
        else kat = idzie ? n - d.kurs : n, o += idzie ? TL("Idz tam, gdzie strzalka") : esphome::str_sprintf("Kierunek %s. Rusz, a strzalka obroci sie jak Ty.", strona(n));
      } else {
        o += wl() ? TL("Czekam na pozycje z GPS") : TL("Podlacz modul GPS");
      }
    }
    u_txt(kui.a[1], t);
    u_txt(kui.a[2], o);
    if (std::isnan(kat) != std::isnan(kat_) || fabsf(kat - kat_) > 2) {
      kat_ = kat;
      if (strzalka_) lv_obj_invalidate(strzalka_);
    }
  }
  static void rysuj_cb_(lv_event_t *e) {
    auto *j = (Jazda *) lv_event_get_user_data(e);
    lv_area_t o;
    lv_obj_get_coords((lv_obj_t *) lv_event_get_target(e), &o);
    if (std::isnan(j->kat_)) return;
    const float x = (o.x1 + o.x2) / 2.f, y = (o.y1 + o.y2) / 2.f, k = j->kat_ * (float) M_PI / 180, s = sinf(k), c = cosf(k);
    // dwie połówki grotu z wcięciem z tyłu
    static const int8_t P[4][2] = {{0, -42}, {28, 34}, {0, 18}, {-28, 34}};
    lv_point_precise_t q[4];
    for (int i = 0; i < 4; i++) q[i].x = x + P[i][0] * c - P[i][1] * s, q[i].y = y + P[i][0] * s + P[i][1] * c;
    for (int i = 0; i < 2; i++) {
      lv_draw_triangle_dsc_t t;
      lv_draw_triangle_dsc_init(&t);
      t.color = barwa(i ? 0xE0A800 : 0xFFD166);
      t.opa = LV_OPA_COVER;
      t.p[0] = q[0], t.p[1] = q[i ? 1 : 3], t.p[2] = q[2];
      lv_draw_triangle(lv_event_get_layer(e), &t);
    }
  }
  std::string wysylka_txt_() {
    if (!u.wysylka) return TL("Pozycja i trasa zostaja w module i na karcie SD, nigdzie nie sa wysylane.");
    if (!pogoda::sd.ok()) return TL("Brak karty SD");
    if (!wifi) return TL("Trasy pojda, gdy modul wroci do domowego Wi-Fi.");
    static const char *const W[6] = {"Szukam komputera...", "Wyslano", "Nie widze komputera w tej sieci", "Komputer ma inny kod", "Przerwane, sprobuje jeszcze raz", "Za malo pamieci"};
    std::string t = wys.czeka == 0 ? TL("Wszystkie trasy sa na komputerze") : wys.trwa() ? TL("Wysylam...") : TL(W[wys.wynik]);
    if (wys.czeka > 0) t += esphome::str_sprintf(", czeka: %d", wys.czeka);
    return t;
  }
  static constexpr uart_port_t PORT = UART_NUM_2;
  static constexpr int PREDKOSCI[5] = {9600, 38400, 57600, 115200, 4800};
  static constexpr int SLUPKOW = 12;
  gps::Skladacz skl_;
  bool szukanie_ok_ = false, zegar_ = false;
  int pin_ = 0;         // gdzie GPS naprawdę pracuje
  int nr_sluch_ = -1;   // pin, którego właśnie słuchamy
  uint8_t start_ = 3;   // piny do sprawdzenia od razu po starcie, zanim ktoś zapyta tam o DHT
  uint32_t proba_ = 0, sluch_od_ = 0, nastepny_ = 0, bajtow_ = 0;
  int pr_ = 0, bledy_ = 0;
  uint32_t szuka_od_ = 0, rmc_ = 0, zapis_ = 0, liczniki_ = 0;
  std::string plik_;
  lv_obj_t *slupek_[SLUPKOW] = {};

  static int nr_(int io) {
    for (int i = 0; i < 2; i++)
      if (pogoda::czujniki.io(i) == io) return i;
    return io == DIODA || io == 35 ? 2 : -1;
  }
  // Moduł GPS nadaje co sekundę sam z siebie, a DHT i DS milczą, dopóki się ich nie zapyta. Jakiekolwiek bajty = próba GPS.
  void sluchaj_(uint32_t ms) {
    if (nr_sluch_ >= 0) {
      uint8_t b[64];
      for (int n; (n = uart_read_bytes(PORT, b, sizeof(b), 0)) > 0;) bajtow_ += n;
      if (bajtow_ < 20 && ms - sluch_od_ < 1300) return;
      const int io = pogoda::czujniki.io(nr_sluch_);
      const bool cos = bajtow_ >= 20;
      koniec_sluchania_();
      if (cos) wlacz_(io), proba_ = ms | 1;
      return;
    }
    if (!start_ && (int32_t) (ms - nastepny_) < 0) return;
    for (int i = 0; i < 2; i++) {
      const int nr = start_ ? i : (ostatni_nr_ + 1 + i) & 1;
      if (start_ && !(start_ & 1 << nr)) continue;
      start_ &= ~(1 << nr);
      nastepny_ = ms + 60000;
      // później tylko tam, gdzie nie ma czujnika
      const bool sprawdz = !pogoda::czujniki.zajety(nr) && (!wolny || wolny(pogoda::czujniki.io(nr))) &&
                           (ms < 60000 || pogoda::czujniki.tryb(nr) == pogoda::PIN_SZUKAM);
      if (!sprawdz) continue;
      ostatni_nr_ = nr;
      pogoda::czujniki.sluchaj(nr, true);
      gpio_reset_pin((gpio_num_t) pogoda::czujniki.io(nr));
      if (!uart_(pogoda::czujniki.io(nr), 256)) return koniec_sluchania_(nr);
      nr_sluch_ = nr, sluch_od_ = ms, bajtow_ = 0;
      return;
    }
  }
  void koniec_sluchania_(int nr = -1) {
    if (nr < 0) nr = nr_sluch_;
    nr_sluch_ = -1;
    if (nr < 0) return;
    uart_driver_delete(PORT);
    gpio_reset_pin((gpio_num_t) pogoda::czujniki.io(nr));
    pogoda::czujniki.sluchaj(nr, false);
  }
  int ostatni_nr_ = 1;
  // tylko odbiór, więc zamienione przewody niczego nie uszkodzą
  static bool uart_(int io, int bufor) {
    uart_config_t k = {};
    k.baud_rate = PREDKOSCI[0], k.data_bits = UART_DATA_8_BITS, k.parity = UART_PARITY_DISABLE, k.stop_bits = UART_STOP_BITS_1;
    k.flow_ctrl = UART_HW_FLOWCTRL_DISABLE, k.source_clk = UART_SCLK_DEFAULT;
    if (uart_driver_install(PORT, bufor, 0, 0, nullptr, 0) != ESP_OK) return false;
    uart_param_config(PORT, &k);
    uart_set_pin(PORT, UART_PIN_NO_CHANGE, io, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (io != 35) gpio_set_pull_mode((gpio_num_t) io, GPIO_PULLUP_ONLY);  // IO35 nie ma rezystora
    pogoda::io35_gps = io == 35;
    return true;
  }
  void wylacz_() {
    if (p.jedzie) p.koniec(), koniec_();
    uart_driver_delete(PORT);
    gpio_reset_pin((gpio_num_t) pin_);
    const int nr = nr_(pin_);
    if (nr < 2) {
      pogoda::czujniki.oddaj_gps(nr);
      if (pin_zmieniony) pin_zmieniony(nr, false);
    }
    if (szukanie_ok_ || !proba_) ESP_LOGI("gps", "IO%d wraca do czujnikow", pin_);
    pin_ = 0, proba_ = 0;
    pogoda::io35_gps = false;
    szukanie_ok_ = false;
    d = gps::Dane();
    rmc_ = 0;
  }
  void wlacz_(int io) {
    pin_ = io, proba_ = 0;
    d = gps::Dane();
    d.ostatnie = esphome::millis();
    rmc_ = 0;
    const int nr = nr_(io);
    if (nr < 2) {
      pogoda::czujniki.zajmij_gps(nr);
      if (pin_zmieniony) pin_zmieniony(nr, true);
    }
    gpio_reset_pin((gpio_num_t) io);  // odłącza też sterowanie diodą
    pr_ = 0, szukanie_ok_ = false;
    skl_.od_nowa();
    if (!uart_(io, 2048) && log) log(pogoda::K_UWAGA, TL("GPS: brak pamieci na odbior"));
    szuka_od_ = esphome::millis();
  }
  void zapomnij_() {  // stara prędkość ani pozycja nie może zostać na ekranie
    d.pozycja = d.ruch_ok = false;
    d.uzyte = 0;
    d.predk = d.kurs = d.wys = d.hdop = NAN;
    d.sat.clear();
  }
  void pomiar_(uint32_t ms) {
    const time_t t = gps::utc(d);
    if (d.ruch_ok && t) zegar_ustaw_(t);
    if (parking.krok(d, ms, t)) zapisz_auto_(ms);
    const int w = p.krok(d, ms, t);
    if (w > 0) {
      plik_.clear();
      zapis_ = ms;
      if (log) log(pogoda::K_INFO, TL("Przejazd: start"));
    }
    if (w < 0) koniec_();
  }
  void koniec_() {
    zapisz_trase_(esphome::millis(), true);
    zapisz_liczniki_();
    if (log) log(pogoda::K_OK, TL("Przejazd: ") + km(p.l.ostatni.m) + ", " + czas(p.l.ostatni.s));
  }
  // postój: w aucie zaraz może zniknąć prąd, więc trasa i liczniki też od razu
  void zapisz_auto_(uint32_t ms) {
    pisz_("auto", parking.a);
    zapisz_trase_(ms, true);
    if (p.jedzie) zapisz_liczniki_();
  }
  // bez internetu zegar prowadzą satelity
  void zegar_ustaw_(time_t t) {
    const time_t teraz = ::time(nullptr);
    const bool byl = teraz > 1600000000;
    if (byl && (wifi || std::abs((long) (teraz - t)) < 3)) return;
    timeval v = {.tv_sec = t, .tv_usec = 500000};  // zdanie przychodzi ok. pół sekundy po pomiarze
    settimeofday(&v, nullptr);
    if (!byl) pogoda::dziennik.ustal_czas(t);
    if (!zegar_ && log) log(pogoda::K_OK, TL("Zegar ustawiony z GPS"));
    zegar_ = true;
  }
  void zapisz_trase_(uint32_t ms, bool juz = false) {
    if (!p.ile || (!juz && bledy_ >= 3 && ms - zapis_ < 60000)) return;
    zapis_ = ms;
    if (!u.trasa) {
      p.ile = 0;
      return;
    }
    if (!pogoda::sd.ok()) return;  // czeka na kartę; najstarsze punkty same wypadają
    const std::string k = std::string(pogoda::SD_KATALOG) + "/trasy";
    if (plik_.empty()) {
      mkdir(k.c_str(), 0775);
      plik_ = gps::gpx_nazwa(p.l.ostatni.od);
    }
    if (gps::gpx_dopisz((k + "/" + plik_).c_str(), p.p, p.ile)) {
      p.ile = 0, bledy_ = 0;
    } else if (++bledy_ == 3 && log) {
      log(pogoda::K_UWAGA, TL("GPS: trasa nie zapisuje sie na karcie"));
    }
  }
  void zapisz_liczniki_() { liczniki_ = esphome::millis(), pisz_("licz", p.l); }
  template<typename T> static void czytaj_(const char *n, T &x) {
    nvs_handle_t h;
    T y;
    const uint32_t m = y.magic;
    size_t r = sizeof(y);
    if (pogoda::pamiec.otworz("kolaj_gps", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, n, &y, &r) == ESP_OK && r == sizeof(y) && y.magic == m) x = y;
    nvs_close(h);
  }
  template<typename T> static void pisz_(const char *n, const T &x) {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_gps", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, n, &x, sizeof(x)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }
};
inline Jazda jazda;

}  // namespace kolaj
#endif
