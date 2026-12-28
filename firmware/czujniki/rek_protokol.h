// Protokół sieci modułów dla rekuperatorów bez ekranu (rek_siec.h, opentherm_siec.h).
// Struktury bajt w bajt jak w synchro.h / rekuperacja.h / akwarium.h; zmiana tam = zmiana tutaj.
#pragma once
#include <cstddef>
#include <cstdint>

namespace rek_siec {

// ---- protokół (kopie z synchro.h, rekuperacja.h, akwarium.h, pogoda.h) ----
static const uint16_t SYNC_PORT = 45028;
static const uint32_t SYNC_MAGIC = 0x4B4F4332;  // "KOC2"
static const uint8_t SYNC_WERSJA = 3;
static const int16_t SYNC_BRAK = INT16_MIN;
enum SyncTyp : uint8_t { S_SZUKAM, S_BIEZACE, S_STAN, S_GODZINY, S_DODATKI, S_USTAWIENIA, S_TEMP, S_TYPOW, S_POLECENIE = 20, S_OBECNY, S_CHCE, S_AKW, S_HIST, S_REK, S_NAZWA, S_CHCE_CZ, S_CZUJNIKI, S_EKRAN, S_ROZUMIEM, S_REKX, S_REKOT = 39 };
static const uint8_t M_REKUPERACJA = 3;

struct SyncNaglowek {
  uint32_t magic;
  uint8_t wersja, typ;
  uint16_t dlugosc;
  char nazwa[24];
};
struct SyncPolecenie {
  uint32_t id, sol[2];
  uint32_t co;
  float wartosc;
  uint32_t ts;
  uint8_t podpis[32];
};
struct SyncObecny {
  uint8_t rola, alarm;
  char opis[42];
};
struct SyncNazwa {
  char nazwa[20], opis[32];
  int16_t prognoza;
  uint8_t rez[10];
};
static const int CZUJNIKI = 6;  // pogoda::CZUJNIKI
struct SyncCzujnik {
  char n[12];
  int16_t t, h, tmin, tmax;
};
struct SyncCzujniki {
  SyncCzujnik c[CZUJNIKI];
  int8_t glowny;
  uint8_t rez[3];
  int32_t ost;
  int16_t hist[24];
};
struct SyncEkran {
  uint8_t czujnikow, rez[3];
  char co[20];
};

static const int HARM_N = 6;
static const int TRYB_OFF = 4;
static const int REK_PUNKTOW = 4;
enum PunktRek { PR_CZERPNIA, PR_NAWIEW, PR_WYCIAG, PR_WYRZUT };
struct RekUst {
  uint32_t magic;
  uint8_t zrodlo[REK_PUNKTOW];
  int16_t przeplyw[3];
  uint8_t boost_wl, harm_wl;
  float prog_boost, prog_obl;
  int16_t harm_godz[HARM_N];
  int8_t harm_tryb[HARM_N];
  uint8_t przekazniki;
  uint8_t tryb, ost_bieg;
};
static const uint32_t REK_MAGIC = 0x52454B31;  // "REK1"
struct RekPunkt {
  float t, h, tmin, tmax;
};
struct RekDane {
  RekPunkt p[REK_PUNKTOW];
  RekUst u;
  float sprawnosc;
  uint32_t wietrz_s;
  uint8_t wietrz, boost, obl, ekspander;
  uint32_t sol[2], ost_polecenie, ost_wynik;
};
static const int AKW_GODZ = 168;
static const int16_t AKW_BRAK = INT16_MIN;
struct AkwHist {
  int32_t ost;
  int32_t czujnik;
  int16_t t[AKW_GODZ];
};
enum PolecenieRek { P_REK_TRYB = 10, P_REK_WIETRZ, P_REK_ON, P_REK_HARM_WL, P_REK_HARM, P_REK_ZRODLO, P_REK_PRZEPLYW,
                    P_REK_BOOST_WL, P_REK_PROG_BOOST, P_REK_PROG_OBL, P_REK_HIST, P_REK_KONIEC };  // P_REK_HIST: ts = punkt
// v0.27: dodatki (S_REKX) - BMP i własne źródła pomiarów (rekuperacja.h: RekDod)
static const int REK_ZRODEL_MAX = 12;
struct RekDod {
  float bmp_t, bmp_p;
  uint8_t zrodel;
  uint8_t zr[REK_PUNKTOW];
  uint8_t co2[2];  // 0.6.1: CO2 w pokoju, ppm, młodszy bajt pierwszy; 0 = brak
  uint8_t rez;
  char nazwy[REK_ZRODEL_MAX][10];
};
static_assert(sizeof(RekDod) == 136, "RekDod");
// v0.79: pełne odczyty rekuperatora przez OpenTherm (S_REKOT); -32768 i 255 = brak danych
struct RekOt {
  int16_t dwor, dom;                // x10 °C
  int16_t nawiew, wywiew;           // m3/h
  int16_t cisn_naw, cisn_wyw;       // Pa
  int16_t u[3];                     // nastawy U1-U3, m3/h
  uint8_t moc, zadane;              // %
  uint8_t kod, komunikat, mroz, stan;  // ID 72, TSP 54, TSP 68, ID 70 (bit 0 usterka, bit 5 filtr)
  uint8_t flagi, rez;               // bit 0 łączność, bit 1 rekuperator przyjmuje bieg
  uint8_t rez2[2];                  // przepływy biegów 4 i 5, m3/h (0.6.0); 0 = tylko 3 biegi
  uint32_t dobre, zle;
};
static_assert(sizeof(RekOt) == 36, "RekOt");
// punkty wykresu z OpenTherm (0.79 / 0.4.4): ciśnienie nawiewu, wywiewu (Pa) i przepływ nawiewu (m3/h), wartości x10 jak ciśnienie powietrza
static const int REK_OT0 = REK_PUNKTOW + 1, REK_OT_ILE = 3;
inline int16_t rek_ot_punkt(const RekOt &o, int i) { return i == 0 ? o.cisn_naw : i == 1 ? o.cisn_wyw : o.nawiew; }

static_assert(sizeof(SyncNaglowek) == 32, "SyncNaglowek");
static_assert(sizeof(SyncPolecenie) == 56, "SyncPolecenie");
static_assert(sizeof(RekUst) == 48, "RekUst");
static_assert(sizeof(RekDane) == 140, "RekDane");

}  // namespace rek_siec
