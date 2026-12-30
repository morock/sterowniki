#pragma once
// DHT22 na MCP23017 (v0.95): odczyt co 30 s, każdy port osobno (ok. 8 ms). Logika: dht8_lista.h.
// Tylko MCP23017: PCF8574 rozmawia najwyżej 100 kHz, za wolno na bity czujnika. A7 i B7 nie nadają się na wejścia.
// Na czas odczytu układ dostaje IOCON.BANK = 1 i SEQOP = 1 (ciągłe czytanie jednego rejestru), potem wraca do 0.
#ifdef Z_BME
#include "dht8_lista.h"
#include "wy_i2c.h"

namespace kolaj {

class Dht8 {
 public:
  static const int ILE = WyjLista::ILE;
  WyjLista &l = dht8_l;
  float t[ILE], h[ILE];
  uint32_t kiedy[ILE] = {};               // ostatni dobry odczyt
  uint16_t dobre[ILE] = {}, zle[ILE] = {};
  DhtWynik wynik[ILE] = {};
  uint8_t co_us = 0;                      // średni odstęp próbek, do sprawdzania
  WejLista::Uklad u = {};                 // układ, na którym szukamy
  std::string raport;                     // co wyszło z ostatniej próby szukania
  uint32_t rosnie = 0;                    // narastanie SDA, setne us
  int szukam = 0, znalazl = -1;           // ile prób zostało; ile nowych (-1 = nie szukano)
  void (*podaj)(int i) = nullptr;         // nowy odczyt albo koniec szukania (i = -1)

  Dht8() {
    for (int i = 0; i < ILE; i++) t[i] = h[i] = NAN;
  }
  void wczytaj() {
    size_t r = sizeof(l.z);
    nvs_handle_t n;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &n) != ESP_OK) return;
    if (nvs_get_blob(n, "dht8", &l.z, &r) != ESP_OK || r != sizeof(l.z) || !l.poprawny()) l.z = {};
    nvs_close(n);
  }
  void zapisz() {
    nvs_handle_t n;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &n) != ESP_OK) return;
    if (nvs_set_blob(n, "dht8", &l.z, sizeof(l.z)) == ESP_OK) nvs_commit(n);
    nvs_close(n);
    wej.piny();
  }
  bool wl() const { return l.ile() > 0; }
  void usun(int i) {
    l.usun(i);
    t[i] = h[i] = NAN, kiedy[i] = 0, dobre[i] = zle[i] = 0;
    zapisz();
    wej.zwolnij();
    if (podaj) podaj(i);
  }
  void szukaj() { szukam = 3, znalazl = 0, nast_ = esphome::millis() + 300; }

  void tick(uint32_t ms) {
    if (ms < 2000) return;
    if (!naprawione_) {  // restart w środku odczytu zostawiłby układ z BANK = 1; musi być przed pierwszym zapisem wyjść
      naprawione_ = true;
      for (const auto &x : l.z.uk)
        if (x.rodzaj && !WyjI2C::zajete(x)) bank0_(x);
    }
    if (ms < 6000 || (nast_ && (int32_t) (ms - nast_) < 0)) return;
    if (szukam) {
      nast_ = (ms + 2500) | 1;
      szukaj_();
      if (!--szukam && podaj) podaj(-1);
      return;
    }
    if (!wl()) return;
    // po nieudanym czujnik potrzebuje 2 s przerwy; najwyżej 3 próby na odczyt
    uint8_t zle = 0;
    for (int k = 0; k < WyjLista::UKLADOW; k++) {
      if (!l.z.uk[k].rodzaj) continue;
      uint16_t m = 0;
      for (int i = 0; i < ILE; i++)
        if (l.z.w[i].uk == k + 1 && (!proba_ || braki_ >> i & 1)) m |= 1 << l.z.w[i].noga;
      if (m) zle |= odczyt_(k, m, ms);
    }
    braki_ = zle;
    proba_ = zle && proba_ < 2 ? proba_ + 1 : 0;
    nast_ = (ms + (proba_ ? 2500 : 30000)) | 1;
    for (int i = 0; i < ILE; i++)
      if (dht_stary(kiedy[i], ms)) {
        t[i] = h[i] = NAN, kiedy[i] = 0;
        koc.log(pogoda::K_UWAGA, std::string(l.z.w[i].nazwa) + TL(": czujnik nie odpowiada"));
        if (podaj) podaj(i);
      }
  }

 private:
  struct Pomiar {
    DhtWynik w = DW_CISZA;
    float t = NAN, h = NAN;
    bool dht11 = false;
    int stanow = 0;
  };
  // próba w spoczynku i zapis surowych bajtów: tylko do logu, przy szukaniu
  static void surowe_(const char *co, int s, const uint8_t *b, const uint8_t *dt, int n) {
    std::string o;
    for (int i = 0, k; i < n && o.size() < 400; i = k) {  // bajt x ile razy pod rząd
      for (k = i + 1; k < n && b[k] == b[i];) k++;
      o += esphome::str_sprintf(k - i > 1 ? " %02Xx%d" : " %02X", b[i], k - i);
    }
    ESP_LOGI("dht8", "%s %c, %d:%s", co, 'A' + s, n, o.c_str());
  }
  void sprawdz_(const WejLista::Uklad &u) {
    #ifndef POKAZ_WWW
    if (WyjI2C::zajete(u)) return;
    uint8_t b[40], dt[40];
    for (int s = 0; s < 2; s++)
      for (uint32_t w : {0u, 150u}) {
        int n = 0;
        uint16_t r[5] = {};
        bool ok = true;
        {
          MiekkieI2C m(u.sda, u.scl);
          const uint8_t rej[5] = {0x00, 0x0A, 0x0C, 0x12, 0x14};
          for (int i = 0; i < 5; i++) ok &= m.czytaj(u.adres, rej[i], r[i]);
          m.wolniej = w;
          // nogi zostają takie, jakie są: kierunek A wpisujemy ten sam
          if (ok && m.pisz1(u.adres, 0x0A, 0xA0)) n = m.strumien(u.adres, 0x00, r[0] >> 8, s ? 0x19 : 0x09, b, dt, 40, 5700);
        }
        bank0_(u);
        if (!s && !w) ESP_LOGI("dht8", "uklad %d: kier %04X iocon %04X podc %04X stan %04X wyj %04X", ok, r[0], r[1], r[2], r[3], r[4]);
        surowe_(w ? "spoczynek wolno" : "spoczynek", s, b, dt, n);
      }
    #endif
  }
  static bool bank0_(const WejLista::Uklad &u) {
    #ifndef POKAZ_WWW
    MiekkieI2C m(u.sda, u.scl);
    for (int i = 0; i < 5; i++)
      if (m.pisz1(u.adres, 0x05, 0)) return true;  // BANK = 1: IOCON; BANK = 0: przerwania, których nie używamy
    #endif
    return false;
  }
  // p[noga] dla nóg z maski; false = układ nie odpowiada
  bool port_(const WejLista::Uklad &u, uint16_t maska, Pomiar *p, uint32_t start_us) {
    #ifdef POKAZ_WWW
    for (int i = 0; i < 16; i++)
      if (maska >> i & 1 && i % 8 < 4) p[i] = {DW_OK, 21.4f + i * 0.7f, 46.0f + i};
    return true;
    #else
    rap_.clear();
    bool jest = false;
    if (WyjI2C::zajete(u)) return rap_ = TL("piny zajete przez GPS albo licznik"), false;
    for (int s = 0; s < 2; s++) {
      const uint8_t m8 = maska >> (8 * s);
      if (!m8) continue;
      uint8_t b[DHT_PROBEK], dt[DHT_PROBEK];
      int n = 0;
      {
        MiekkieI2C m(u.sda, u.scl);
        m.zapas = zapas_;
        n = dht_port(m, u.adres, s, m8, b, dt, start_us);
        rosnie = m.rosnie;
      }
      const bool wrocil = bank0_(u);
      naprawione_ = wrocil;
      if (szukam) surowe_("szukanie", s, b, dt, n);
      if (n <= 0 || !wrocil) rap_ = TL(n < 0 ? "ekspander nie odpowiada" : !n ? "ekspander nie nadaza: daj rezystor 4,7 k miedzy SDA i 3.3V" : "ekspander: zaklocony zapis");
      if (!n) zapas_ = zapas_ < 180 ? zapas_ + 60 : 0;  // następna próba wolniej
      if (n <= 0 || !wrocil) continue;  // drugi port może się udać
      jest = true;
      int suma = 0;
      for (int i = 1; i < n; i++) suma += dt[i];
      co_us = n > 1 ? suma / (n - 1) : 0;
      for (int i = 0; i < 8; i++)
        if (m8 >> i & 1) p[8 * s + i].w = dht_rozbierz(b, dt, n, i, p[8 * s + i].t, p[8 * s + i].h, &p[8 * s + i].dht11, &p[8 * s + i].stanow);
    }
    return jest;
    #endif
  }
  uint8_t odczyt_(int k, uint16_t maska, uint32_t ms) {  // wynik: numery czujników bez odczytu, jako bity
    Pomiar p[16];
    bool d11 = false;
    for (int i = 0; i < ILE; i++) d11 |= l.z.w[i].uk == k + 1 && maska >> l.z.w[i].noga & 1 && l.z.w[i].flagi & YF_DHT11;
    const bool jest = port_(l.z.uk[k], maska, p, d11 ? 19000 : 1700);
    uint8_t zle_b = 0;
    for (int i = 0; i < ILE; i++) {
      if (l.z.w[i].uk != k + 1 || !(maska >> l.z.w[i].noga & 1)) continue;
      const Pomiar &x = p[l.z.w[i].noga];
      wynik[i] = jest ? x.w : DW_CISZA;
      if (!jest || x.w != DW_OK) {
        zle_b |= 1 << i, zle[i]++;
        continue;
      }
      // nagły skok bierzemy dopiero, gdy powtórzy się za 2,5 s (suma kontrolna przepuszcza 1 na 256 pomyłek)
      if (kiedy[i] && !(skok_ >> i & 1) && ms - kiedy[i] < 120000 && (std::fabs(x.t - t[i]) > 3 || std::fabs(x.h - h[i]) > 10)) {
        skok_ |= 1 << i, zle_b |= 1 << i;
        continue;
      }
      skok_ &= ~(1 << i);
      t[i] = x.t, h[i] = x.h, kiedy[i] = dht_chwila(ms), dobre[i]++;
      if (podaj) podaj(i);
    }
    return zle_b;
  }
  void szukaj_() {
    if (u.rodzaj != UW_MCP) return;
    uint16_t m = 0x7F7F;  // bez A7 i B7
    for (int n = 0; n < 16; n++)
      if (dht8_l.znajdz(dht8_l.uklad(u.sda, u.scl, u.adres), n) >= 0 || wej.l.znajdz(wej.l.uklad(u.sda, u.scl, u.adres), n) >= 0 || wyj.l.znajdz(wyj.l.uklad(u.sda, u.scl, u.adres), n) >= 0) m &= ~(1 << n);
    Pomiar p[16];
    if (!m) return;
    if (szukam == 3) sprawdz_(u);
    const bool dlugi = szukam == 2;  // druga próba: długi start, jak dla DHT11
    const bool jest = port_(u, m, p, dlugi ? 19000 : 1700);
    std::string o;
    for (int n = 0; n < 16; n++)
      if (m >> n & 1 && p[n].w == DW_BLAD) o += " " + noga_txt(u.rodzaj, n) + "(" + std::to_string(p[n].stanow) + ")";
    raport = !jest ? rap_ : esphome::str_sprintf("Probka co %u us, SDA %.1f us. ", (unsigned) co_us, rosnie / 100.0f) + (o.empty() ? std::string(TL("Inne nogi milcza.")) : TL("Zle odczyty:") + o);
    koc.log(pogoda::K_INFO, std::string("DHT ") + (dlugi ? "19 ms: " : "2 ms: ") + raport);
    if (!jest) return;
    bool nowe = false;
    for (int n = 0; n < 16; n++) {
      if (!(m >> n & 1) || p[n].w != DW_OK) continue;
      const int i = l.dodaj(u, n);
      if (i < 0) {
        koc.log(pogoda::K_UWAGA, TL("DHT22: brak miejsca (najwyzej 8)"));
        break;
      }
      l.nazwij(i, "DHT " + std::to_string(i + 1));
      t[i] = p[n].t, h[i] = p[n].h, kiedy[i] = dht_chwila(esphome::millis()), dobre[i] = 1, zle[i] = 0, wynik[i] = DW_OK;
      if (p[n].dht11) l.z.w[i].flagi |= YF_DHT11;
      znalazl++, nowe = true;
    }
    if (nowe) zapisz();
  }
  std::string rap_;
  uint32_t nast_ = 0;
  uint8_t braki_ = 0, proba_ = 0, zapas_ = 0, skok_ = 0;
  bool naprawione_ = false;
};
inline Dht8 dht8;

}  // namespace kolaj
#endif
