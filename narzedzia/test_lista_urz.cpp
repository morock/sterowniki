// Test porównania zapisanych urządzeń z nowym szukaniem (firmware/moduly/lista_urz.h):
//   g++ -std=c++20 -Wall -I firmware/moduly -o /tmp/tlista narzedzia/test_lista_urz.cpp && /tmp/tlista
#include <cstdio>
#include "lista_urz.h"
using namespace kolaj;
static int zle = 0, ile = 0;
static void spr(bool ok, const char *co) {
  ile++;
  if (!ok) zle++, printf("ZLE: %s\n", co);
}
int main() {
  const Urz dht{U_DHT, 22}, dht27{U_DHT, 27}, ina{U_INA3221, 23, 19, 0x40}, bmp{U_BMP280, 23, 19, 0x76}, ds2{U_DS, 27, 0, 2}, ds3{U_DS, 27, 0, 3}, sd{U_SD};
  ListaUrz l;
  spr(l.poprawny() && l.ile_nowych() == 0 && l.ile_brak() == 0, "pusta");
  l.widze(dht), l.widze(ina), l.widze(sd), l.widze(dht);
  spr(l.ile_teraz == 3, "bez powtórek");
  l.zapisz_wszystko();
  spr(l.z.ile == 3 && !l.ile_nowych() && !l.ile_brak(), "wszystko OK");
  // doszedł BMP280, zniknął DHT22
  l.zacznij(), l.widze(ina), l.widze(bmp), l.widze(sd);
  spr(l.ile_nowych() == 1 && l.nowe(1) && l.ile_brak() == 1 && l.brak(0), "nowe i brak");
  spr(!l.dodaj(0) && l.dodaj(1) && !l.dodaj(1), "dodaje tylko nowe, raz");
  spr(l.z.ile == 4 && l.ile_brak() == 1 && l.brak(0), "brak zostaje na liście");
  spr(l.usun(0) && l.z.ile == 3 && !l.ile_brak() && !l.usun(3) && !l.usun(-1), "usuwa tylko wskazane");
  // DHT22 przełożony z IO22 na IO27
  l = ListaUrz();
  l.widze(dht), l.zapisz_wszystko(), l.zacznij(), l.widze(dht27);
  spr(l.ile_nowych() == 1 && l.ile_brak() == 1 && l.dodaj(0) && l.z.ile == 1 && l.z.w[0].a == 27, "przełożony zastępuje");
  // drugi taki sam, pierwszy działa
  l.zacznij(), l.widze(dht27), l.widze(dht);
  spr(l.dodaj(1) && l.z.ile == 2 && !l.ile_brak(), "drugi taki sam to nowy wpis");
  // liczba DS18B20
  l = ListaUrz();
  l.widze(ds3), l.zapisz_wszystko(), l.zacznij(), l.widze(ds2);
  spr(l.brak(0) && l.odpowiada(0) == 2 && !l.ile_nowych(), "mniej DS");
  l.zacznij(), l.widze(ds3), l.zapisz_wszystko(), l.z.w[0] = ds2;
  spr(l.nowe(0) && !l.brak(0) && l.dodaj(0) && l.z.ile == 1 && l.z.w[0].x == 3, "więcej DS");
  // pełna lista
  l = ListaUrz();
  for (int i = 0; i < 20; i++) l.widze({U_INNE, 23, 19, (uint8_t) (0x20 + i)});
  spr(l.ile_teraz == ListaUrz::ILE, "nie wychodzi poza tablicę");
  l.zapisz_wszystko(), l.zacznij(), l.widze(bmp);
  spr(l.ile_brak() == ListaUrz::ILE && !l.dodaj(0) && l.z.ile == ListaUrz::ILE, "pełna: nie dodaje i nic nie gubi");
  // inny układ na adresie nie zastępuje innego nieznanego
  l = ListaUrz();
  l.widze({U_INNE, 23, 19, 0x3C}), l.zapisz_wszystko(), l.zacznij(), l.widze({U_INNE, 23, 19, 0x68});
  spr(l.dodaj(0) && l.z.ile == 2, "różne inne układy");
  // zapisany jako nieznany, nowy program już go zna
  l = ListaUrz();
  l.widze({U_INNE, 27, 22, 0x77}), l.widze({U_INNE, 27, 22, 0x0D}), l.zapisz_wszystko(), l.zacznij(), l.widze({U_BMP180, 27, 22, 0x77}), l.widze({U_KOMPAS, 27, 22, 0x0D});
  spr(l.nazwij() && l.z.ile == 2 && !l.ile_brak() && !l.ile_nowych() && l.z.w[0].rodzaj == U_BMP180 && !l.nazwij(), "nieznany dostaje nazwę");
  printf("%d/%d %s\n", ile - zle, ile, zle ? "SA BLEDY" : "wszystko dobrze");
  return zle != 0;
}
