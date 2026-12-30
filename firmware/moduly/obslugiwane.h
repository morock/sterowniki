#pragma once
// =====================================================================
//  Obsługiwane moduły (v0.94): Ustawienia -> Czujniki, bateria -> Obslugiwane. Kafelek na moduł, po dotknięciu: co to jest,
//  jak podłączyć i gdzie program go szuka. Płytka 2,8" z programem awaryjnym.
//  Nowy moduł albo inny pin w programie = poprawić też tutaj.
// =====================================================================
#ifdef Z_BME
#include "urz_ekran.h"

namespace kolaj {

struct Obslugiwany {
  const char *nazwa, *krotko, *opis, *podlacz, *szuka;
  uint8_t r[3];  // rodzaje z lista_urz.h: kafelek jest wyróżniony, gdy taki moduł jest podłączony
  uint8_t od, ile;  // albo adresy I2C (rodzaj U_INNE)
};
// powtarzające się wskazówki
static const char *const OB_I2C = "Zlacze CN1: VCC do 3.3V, GND do GND, SDA do IO27, SCL do IO22. Kilka modulow I2C moze siedziec na tych samych przewodach, kazdy z innym adresem.";
static const char *const OB_SAM = "Sam, na IO27 i IO22, takze gdy SDA i SCL sa zamienione. Nowy modul: Podlaczone, lupa.";
static const char *const OB_LUPA = "Podlaczone, lupa: szuka na IO27 i IO22, w obu kolejnosciach.";
static const Obslugiwany OB[] = {
    {"DHT22", "temp., wilg.", "Czujnik temperatury i wilgotnosci. Moga byc dwa, a na ekspanderze MCP23017 jeszcze osiem.", "Zlacze CN1: plus do 3.3V, minus do GND, DATA do IO27 albo IO22. Goly czujnik bez plytki: rezystor 4,7 - 10 k miedzy DATA i 3.3V.",
     "Sam, na IO27 i IO22. Na MCP23017: Czujniki, 8 x DHT22.", {U_DHT}, 0, 0},
    {"DS18B20", "temperatura", "Wodoszczelny czujnik temperatury, do 4 sztuk na jednym przewodzie.", "Zlacze CN1: czerwony do 3.3V, czarny do GND, zolty do IO27 albo IO22. Rezystor 4,7 k miedzy zoltym i 3.3V.",
     "Sam, na IO27 i IO22.", {U_DS}, 0, 0},
    {"BME280", "cis., wilg.", "Cisnienie, temperatura i wilgotnosc. BMP280 jest taki sam, tylko bez wilgotnosci.", OB_I2C, OB_SAM, {U_BME280, U_BMP280}, 0, 0},
    {"BMP180", "cisnienie", "Cisnienie i temperatura. BMP085 dziala tak samo.", OB_I2C, OB_SAM, {U_BMP180}, 0, 0},
    {"GPS", "NEO-6M", "Polozenie, predkosc, trasa na karte SD. Plytki z SDA i SCL maja tez kompas.", "VCC do 3.3V, GND do GND, TX modulu do IO27 albo IO22 (zlacze CN1). RX zostaje wolny.",
     "Sam na IO27 i IO22. Recznie (ekran GPS): IO35 na zlaczu P3 albo IO4 po wylutowaniu diody LED.", {U_GPS}, 0, 0},
    {"GY-271", "kompas", "Kompas HMC5883L albo QMC5883. Po podlaczeniu trzeba go skalibrowac: Czujniki, Kompas.", OB_I2C, OB_SAM, {U_KOMPAS}, 0, 0},
    {"MPU6050", "przechyl", "Zyroskop i czujnik przyspieszenia: przechyl w samochodzie.", OB_I2C, OB_SAM, {U_MPU}, 0, 0},
    {"INA219", "prad, 1 kan.", "Miernik napiecia i pradu, do 26 V. Bateria modulu albo obce urzadzenie.", "Zasilanie i dane: VCC do 3.3V, GND do GND, SDA do IO27, SCL do IO22. Prad plynie od VIN+ do VIN-.",
     "Sam na IO27 i IO22 oraz na pinach karty SD: IO23 z IO19, IO22 albo IO27.", {U_INA219}, 0, 0},
    {"INA3221", "prad, 3 kan.", "Miernik napiecia i pradu, trzy kanaly do 26 V ze wspolna masa.", "Zasilanie i dane: VCC do 3.3V, GND do GND, SDA do IO27, SCL do IO22. Kanal: IN+ od zasilania, IN- do urzadzenia.",
     "Sam na IO27 i IO22 oraz na pinach karty SD: IO23 z IO19, IO22 albo IO27.", {U_INA3221}, 0, 0},
    {"PCF8574", "8 wej. / wyj.", "Ekspander: 8 nog na styki drzwi, czujnik zalania, przyciski albo przekazniki.", OB_I2C, "Podlaczone, lupa: IO27 i IO22, adresy 0x20 - 0x27 i 0x38 - 0x3F. Potem dotknij go na liscie i odblokuj.", {}, UW_PCF8574, 0},
    {"PCF8575", "16 wej. / wyj.", "Ekspander jak PCF8574, tylko 16 nog: P00 - P07 i P10 - P17.", OB_I2C, "Podlaczone, lupa: IO27 i IO22, adresy 0x20 - 0x27. Potem dotknij go na liscie i odblokuj.", {U_EKSPANDER}, UW_PCF8575, 0},
    {"MCP23017", "16 wej. / wyj.", "Ekspander 16 nog, najlepszy do przekaznikow i czujnikow DHT22. A7 i B7 tylko jako wyjscia. MCP23S17 (SPI) nie zadziala.", "Zlacze CN1: VCC do 3.3V, GND do GND, SDA do IO27, SCL do IO22. RESET do 3.3V, A0 - A2 do GND (adres 0x20).",
     "Podlaczone, lupa: IO27 i IO22, adresy 0x20 - 0x27. Potem dotknij go na liscie i odblokuj.", {}, UW_MCP, 0},
    {"Przekazniki", "z ekspandera", "Modul przekaznikow sterowany z ekranu albo z Home Assistanta: Czujniki, Wyjscia.",
     "IN do nogi ekspandera, GND wspolne. Modul 5 V z osobnym JD-VCC: VCC do 3.3V, JD-VCC do 5 V, zworka zdjeta. Zasilany tylko z 5 V moze sie nie wylaczac.",
     "Nie da sie go wykryc. Dodaj noge ekspandera recznie: Wyjscia.", {}, 0, 0},
    {"LCD 20x4", "albo 16x2", "Wyswietlacz znakowy z plytka I2C z tylu, jako drugi ekran.", "Zlacze CN1: VCC do 3.3V, GND do GND, SDA do IO27, SCL do IO22. Przy 5 V potrzebny jest konwerter poziomow. Kontrast: potencjometr z tylu.",
     "Podlaczone, lupa, dotknij ekspandera, odblokuj, potem: Sprawdz, czy to LCD.", {}, 0xFF, 0},
    {"AM312", "ruch", "Maly czujnik ruchu: zapala ekran. HC-SR501 tez, bo ma na wyjsciu 3,3 V, ale zasila sie go z 5 V.", "Plus do 3.3V na CN1, minus do GND, OUT do IO35 na zlaczu P3. Mozna tez do nogi ekspandera.",
     "Nie da sie go wykryc. Czujniki, Wejscia, Dodaj czujnik ruchu na IO35.", {}, 0, 0},
    {"VP230", "CAN w aucie", "Podsluch szyny CAN w samochodzie. Modul niczego nie nadaje.", "3V3 i GND z CN1, CRX do IO35 (zlacze P3), CTX do 3.3V, CANH i CANL do auta. Rezystor 120 om na module wylutuj.",
     "Nie da sie go wykryc. Wlacz w: Czujniki, Nasluch CAN.", {}, 0, 0},
    {"Licznik", "impulsy", "Przeplywomierz, czujnik Halla, kontaktron: litry, kilogramy, metry, obroty.", "Sygnal do IO35 (P3) z rezystorem 10 k do 3.3V albo do IO27 / IO22 (CN1). Najwyzej 3,3 V, sygnal 12 / 24 V tylko przez transoptor.",
     "Nie da sie go wykryc. Menu, Funkcja modulu, Licznik.", {}, 0, 0},
    {"SHT3x", "temp., wilg.", "Dokladny czujnik temperatury i wilgotnosci. Na razie sam odczyt po dotknieciu na liscie Podlaczone.", OB_I2C, OB_LUPA, {}, 0x44, 2},
    {"BH1750", "swiatlo", "Czujnik swiatla. Na razie sam odczyt po dotknieciu na liscie Podlaczone. ADDR do 3.3V (adres 0x5C).", OB_I2C, OB_LUPA, {}, 0x5C, 1},
    {"DS3231", "zegar", "Zegar z bateryjka. Na razie sam odczyt po dotknieciu na liscie Podlaczone.", OB_I2C, OB_LUPA, {}, 0x68, 1},
    {"Karta SD", "historia", "microSD do 32 GB, format FAT32: historia, trasy, kopia ustawien.", "Gniazdo na plytce.", "Sam, po wlozeniu. Piny: CS IO5, SCK IO18, MISO IO19, MOSI IO23.", {U_SD}, 0, 0},
    {"Glosnik", "dzwieki", "Maly glosnik 8 om, 1 - 2 W: budzik, alarmy, dzwieki gier.", "Zlacze SPEAK na plytce (IO26, wzmacniacz juz jest).", "Nie da sie go wykryc. Ustawienia, Dzwiek.", {}, 0, 0},
};
static const int OB_ILE = sizeof(OB) / sizeof(OB[0]);
inline int ob_nr = 0;

inline bool ob_jest(const Obslugiwany &o) {
  const ListaUrz &s = urzadzenia.l;
  const bool z = !urzadzenia.szukano;
  for (int i = 0; i < (z ? (int) s.z.ile : s.ile_teraz); i++) {
    const Urz &x = z ? s.z.w[i] : s.teraz[i];
    for (uint8_t r : o.r)
      if (r && r == x.rodzaj) return true;
    if (x.rodzaj != U_INNE || !o.od) continue;
    if (lcd_zn.to(x.a, x.b, x.x)) {
      if (o.od == 0xFF) return true;
    } else if (o.od < 0x10 ? pcf_adres(x.x) && Urzadzenia::jaki(x.x) == o.od : x.x >= o.od && x.x < o.od + o.ile) {
      return true;
    }
  }
  return false;
}
inline void buduj_obs(lv_obj_t *l) {
  u_opis(l, "Dotknij modulu: co robi, jak go podlaczyc i gdzie program go szuka. Wyroznione: podlaczone teraz.", 0xC8D0D8);
  lv_obj_t *r = nullptr;
  for (int i = 0; i < OB_ILE; i++) {
    if (i % 3 == 0) r = u_rzad(l, 42);
    u_kafel_opis(r, 98, 42, TL(OB[i].nazwa), TL(OB[i].krotko), A_OBS0 + i, ob_jest(OB[i]));
  }
}
inline std::string buduj_obs1(lv_obj_t *l) {
  const Obslugiwany &o = OB[ob_nr];
  if (ob_jest(o)) u_opis(l, "Podlaczony teraz.", 0x81C995);
  u_opis(l, o.opis, 0xFFFFFF);
  u_opis(u_karta(l, "Jak podlaczyc", 0x8FD3FF), o.podlacz, 0xE0E6EC);
  u_opis(u_karta(l, "Gdzie program szuka", 0x8FD3FF), o.szuka, 0xE0E6EC);
  u_opis(l, "Podlaczaj przy odlaczonym zasilaniu. Na piny plytki najwyzej 3,3 V.", 0xFFD166);
  u_przycisk_szer(l, "Podlaczone", LV_EVENT_CLICKED, A_URZ, 0, &lv_font_montserrat_12);
  return TL(o.nazwa);
}

}  // namespace kolaj
#endif
