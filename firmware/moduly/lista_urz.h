#pragma once
// =====================================================================
//  Lista podłączonych urządzeń (v0.78): co użytkownik zapisał i co wyszło z ponownego szukania.
//  Sama logika, bez sprzętu (test: narzedzia/test_lista_urz.cpp).
//    - bez zmian            -> "Wszystko OK",
//    - coś nowego           -> czeka na "Dodaj",
//    - zapisane milczy      -> zostaje na liście jako "brak"; usuwa je tylko użytkownik.
//  Układ wpisu jest zapisany w NVS (kolaj_urz / lista): numerów rodzajów nie zmieniać, nowe dopisywać na końcu.
// =====================================================================
#include <cstdint>
#include <cstring>

namespace kolaj {

enum RodzajUrz : uint8_t { U_BRAK, U_DHT, U_DS, U_GPS, U_INA219, U_INA3221, U_BMP280, U_BME280, U_BME680, U_EKSPANDER, U_SD, U_INNE, U_BMP180, U_KOMPAS, U_MPU };

struct Urz {
  uint8_t rodzaj = U_BRAK;
  uint8_t a = 0, b = 0;  // pin (a) albo SDA i SCL
  uint8_t x = 0;         // adres I2C; przy DS18B20 liczba sztuk
  bool to_samo(const Urz &o) const { return rodzaj == o.rodzaj && a == o.a && b == o.b && (rodzaj == U_DS || x == o.x); }
  bool na_pinie(int io) const { return rodzaj != U_SD && rodzaj != U_EKSPANDER && (a == io || (b && b == io)); }
};
static_assert(sizeof(Urz) == 4);

class ListaUrz {
 public:
  static const int ILE = 12;
  struct Zapis {
    uint8_t wersja = 1, ile = 0, zapas[2] = {};
    Urz w[ILE];
  } z;                // zapisane
  Urz teraz[ILE];     // ostatnie szukanie
  int ile_teraz = 0;

  void zacznij() { ile_teraz = 0; }
  void widze(const Urz &u) {
    for (int i = 0; i < ile_teraz; i++)
      if (teraz[i].to_samo(u)) return;
    if (ile_teraz < ILE) teraz[ile_teraz++] = u;
  }
  // zapisane urządzenie nie odpowiedziało (albo odpowiedziało mniej DS18B20 niż zapisano)
  bool brak(int i) const {
    const Urz *t = znajdz_(z.w[i], teraz, ile_teraz);
    return !t || (t->rodzaj == U_DS && t->x < z.w[i].x);
  }
  int odpowiada(int i) const {  // ile DS18B20 odpowiedziało
    const Urz *t = znajdz_(z.w[i], teraz, ile_teraz);
    return t ? t->x : 0;
  }
  // znalezione teraz, a nie zapisane (albo więcej DS18B20 niż zapisano)
  bool nowe(int i) const {
    const Urz *t = znajdz_(teraz[i], z.w, z.ile);
    return !t || (t->rodzaj == U_DS && teraz[i].x > t->x);
  }
  int ile_brak() const {
    int n = 0;
    for (int i = 0; i < z.ile; i++) n += brak(i);
    return n;
  }
  int ile_nowych() const {
    int n = 0;
    for (int i = 0; i < ile_teraz; i++) n += nowe(i);
    return n;
  }
  // dopisuje znalezione; to samo urządzenie przełożone na inne piny zastępuje dawny wpis
  bool dodaj(int i) {
    if (i < 0 || i >= ile_teraz || !nowe(i)) return false;
    const Urz u = teraz[i];
    int k = -1;
    for (int j = 0; j < z.ile && k < 0; j++)
      if (z.w[j].to_samo(u)) k = j;
    for (int j = 0; j < z.ile && k < 0; j++)
      if (z.w[j].rodzaj == u.rodzaj && u.rodzaj != U_INNE && odpowiada(j) == 0 && brak(j)) k = j;
    if (k >= 0) usun(k);  // na koniec listy: przy sporze o pin ważniejszy jest wpis późniejszy
    if (z.ile >= ILE) return false;
    z.w[z.ile++] = u;
    return true;
  }
  bool usun(int i) {
    if (i < 0 || i >= z.ile) return false;
    for (int j = i + 1; j < z.ile; j++) z.w[j - 1] = z.w[j];
    z.w[--z.ile] = Urz{};
    return true;
  }
  void zapisz_wszystko() {
    z = {};
    for (int i = 0; i < ile_teraz; i++) z.w[z.ile++] = teraz[i];
  }
  // v0.88: układ zapisany jako nieznany, a teraz rozpoznany na tym samym miejscu: wpis dostaje nazwę
  bool nazwij() {
    bool zm = false;
    for (int i = 0; i < z.ile; i++)
      for (int j = 0; j < ile_teraz && z.w[i].rodzaj == U_INNE; j++)
        if (teraz[j].rodzaj != U_INNE && teraz[j].a == z.w[i].a && teraz[j].b == z.w[i].b && teraz[j].x == z.w[i].x && nowe(j)) z.w[i] = teraz[j], zm = true;
    return zm;
  }
  bool poprawny() const { return z.wersja == 1 && z.ile <= ILE; }

 private:
  static const Urz *znajdz_(const Urz &u, const Urz *w, int n) {
    for (int i = 0; i < n; i++)
      if (w[i].to_samo(u)) return &w[i];
    return nullptr;
  }
};

}  // namespace kolaj
