// Bociek – akumulator na T-Display (kopia z Miernika Wi-Fi 0.06: pomiar także w uśpieniu, historia 48 h, nauka baterii).
// Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
//
// Jak to działa
//  - W uśpieniu płytka co kilka minut budzi się na ok. pół sekundy BEZ Wi-Fi i ekranu,
//    mierzy napięcie i zasypia dalej (m_bat_start, jeszcze przed startem reszty programu).
//  - Historia i stan są w pamięci RTC, która przeżywa uśpienie; kopia idzie do flash,
//    żeby przetrwały też odłączenie zasilania.
//  - Nauka: płytka nie mierzy prądu, więc liczymy zużycie z czasu i orientacyjnego prądu
//    w każdym trybie. Zakres 3,30–4,20 V jest podzielony na odcinki po 0,05 V i dla
//    każdego zapamiętujemy, ile mAh mieści się między jego końcami. Nie trzeba
//    rozładowywać do zera – każdy przejechany odcinek poprawia prognozę.
//  - Pojemność w prawdziwych mAh daje ładowanie: ładowarka na płytce podaje stały, znany
//    prąd (ustawienie „Prąd ładowania”), więc wiadomo, ile wpłynęło między dwoma
//    napięciami spoczynkowymi: przed podłączeniem i 5 min po odłączeniu.
//  - Ładowarkę poznajemy po układzie USB-UART: zasilany z kabla trzyma linię RX (GPIO3)
//    w stanie wysokim, bez kabla linia opada. Zanim płytka pierwszy raz zobaczy stan niski
//    (dowód, że ta metoda na niej działa), decyduje wyraźna zmiana napięcia.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_rom_crc.h"
#include "esp_rtc_time.h"
#include "esp_sleep.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

static const char *const TAG_B = "bateria";

// --- prądy orientacyjne (mA) – punkt wyjścia do nauki ---
static const float I_PRACA = 45.0f;    // Wi-Fi połączone, ekran zgaszony
static const float I_EKRAN = 55.0f;    // dodatkowo ekran przy pełnej jasności
static const float I_SEN = 0.5f;       // głębokie uśpienie
static const float I_POMIAR = 40.0f;   // krótkie wybudzenie na pomiar
static const float T_POMIAR_S = 0.6f;
static const float R_WEWN = 0.25f;     // opór ogniwa z przewodami (om): poprawka na obciążenie

static const float M_PUSTY_V = 3.35f;  // poniżej: oszczędzanie ogniwa

// --- krzywa domyślna ogniwa Li-Ion/Li-Po ---
static const int B_ODC = 18;           // 3,30..4,20 V co 0,05 V
static const float B_DOL = 3.30f, B_KROK = 0.05f;

inline float m_krzywa(float v) {
  static const float V[] = {3.30f, 3.50f, 3.60f, 3.65f, 3.70f, 3.75f, 3.80f, 3.90f, 4.00f, 4.10f, 4.20f};
  static const float P[] = {0, 5, 12, 20, 30, 40, 50, 65, 80, 90, 100};
  if (v <= V[0]) return 0;
  if (v >= V[10]) return 100;
  for (int i = 1; i < 11; i++)
    if (v < V[i]) return P[i - 1] + (P[i] - P[i - 1]) * (v - V[i - 1]) / (V[i] - V[i - 1]);
  return 100;
}

enum TrybZas : uint8_t { T_EKRAN = 0, T_CIEMNY = 1, T_SEN = 2, T_USB = 3 };

static const int H_ILE = 576;          // 48 h co 5 min
static const uint32_t H_OKRES = 300;

// Nauka
struct BatNauka {
  float mah[B_ODC];       // zmierzone mAh w odcinku
  uint8_t razy[B_ODC];    // ile razy zmierzony (0 = jeszcze nie)
  float v_pelny;          // napięcie po pełnym naładowaniu (spoczynek po odłączeniu)
  float v_min;            // najniższe widziane na baterii
  float i_sen;            // prąd w uśpieniu wyliczony z długich uśpień
  uint16_t ladowan;       // ile razy podłączono ładowarkę
  uint16_t sen_razy;
  // pojemność z ładowania (stały prąd ładowarki)
  float poj_lad;
  uint16_t lad_razy;
  uint8_t rx_dziala;      // widzieliśmy RX w stanie niskim: wykrywanie po RX jest pewne
  // kalibracja miernikiem: do 3 punktów (odczyt płytki, napięcie z miernika)
  uint8_t kal_ile;
  float kal_x[3], kal_y[3];
};

// Wszystko, co ma przeżyć uśpienie
struct BatRtc {
  uint32_t magic;
  BatNauka n;
  uint16_t h[H_ILE];      // bity 0-12: mV, 13-14: tryb; 0 = brak pomiaru
  uint16_t poz, ile;
  uint32_t slot;          // ostatni zapisany (czas RTC / 5 min)
  float voc;              // ostatnie napięcie bez obciążenia
  uint32_t t_voc;         // kiedy (s, zegar RTC)
  uint8_t usb, pelny, pusty, strona;
  // bieżące rozładowanie
  uint32_t t_bateria;     // od kiedy na baterii (s)
  float zuzyte;           // mAh od odłączenia ładowarki
  uint8_t po_pelnym;      // 1 = czekamy 5 min, żeby zapamiętać napięcie pełnego
  int8_t odc;             // odcinek, który właśnie mierzymy (-1 = żaden)
  float odc_czesc, odc_mah;
  // uśpienie
  uint8_t spi;
  uint32_t t_sen;         // kiedy zasnął / ostatni pomiar we śnie
  uint32_t sen_t0;        // okno do nauki prądu uśpienia
  float sen_v0;
  uint32_t pomiarow;      // pomiary we śnie od ostatniego włączenia
  uint32_t t_meld;        // ostatni meldunek przez Wi-Fi
  uint16_t okres_min, meld_min;
  // bieżące ładowanie
  float lad_v0;           // napięcie spoczynkowe przed podłączeniem (0 = nieznane)
  float lad_mah;          // ile wpłynęło
  uint16_t lad_cv;        // minuty w końcowej fazie (prąd maleje)
  uint8_t lad_czeka;      // po odłączeniu czekamy 5 min na napięcie spoczynkowe
  uint8_t test;           // trwa test baterii
  uint32_t crc;
};
static RTC_NOINIT_ATTR BatRtc br;
static const uint32_t BAT_MAGIC = 0x4D420004;

static bool m_raport = false;          // wybudzony tylko po to, żeby zameldować się w HA
static float m_mah_bufor = 0;          // zużycie od ostatniego kroku
static float m_prad_lad = 500;         // prąd ładowarki na płytce (mA), z ustawień
static float m_pojemnosc = 1000;       // z ustawień; używana, dopóki nauka nie powie więcej

inline uint32_t m_rtc_s() { return (uint32_t) (esp_rtc_get_time_us() / 1000000ULL); }
inline uint32_t m_bat_crc() { return esp_rom_crc32_le(0, (const uint8_t *) &br, offsetof(BatRtc, crc)); }
inline void m_bat_zamknij() { br.crc = m_bat_crc(); }

// --- kopia we flash ---
inline void m_bat_do_flash() {
  nvs_handle_t h;
  if (nvs_open("miernik", NVS_READWRITE, &h) != ESP_OK) return;
  m_bat_zamknij();
  esp_err_t e = nvs_set_blob(h, "bat", &br, sizeof(br));
  if (e == ESP_OK) e = nvs_commit(h);
  nvs_close(h);
  if (e != ESP_OK) ESP_LOGW(TAG_B, "Zapis do flash: %s", esp_err_to_name(e));
}

inline void m_hist_wstaw(uint16_t x) {
  br.h[br.poz] = x;
  br.poz = (br.poz + 1) % H_ILE;
  if (br.ile < H_ILE) br.ile++;
}
inline void m_hist_dodaj(float voc, TrybZas tryb, uint32_t t) {
  uint32_t s = t / H_OKRES;
  if (s == br.slot && br.ile) return;
  uint32_t dziura = s > br.slot ? s - br.slot - 1 : 0;
  uint16_t x = (uint16_t) std::min(8191.0f, std::max(1.0f, voc * 1000.0f)) | ((uint16_t) tryb << 13);
  if (dziura > H_ILE) dziura = H_ILE;
  // zegar RTC lekko pływa, więc pojedyncza luka to nie brak pomiaru
  for (uint32_t i = 0; i < dziura && br.ile; i++) m_hist_wstaw(dziura <= 2 ? x : 0);
  m_hist_wstaw(x);
  br.slot = s;
}

// --- krzywa: nauczona + reszta przeskalowana z domyślnej ---
inline float m_odc_domyslny(int i) {
  return (m_krzywa(B_DOL + (i + 1) * B_KROK) - m_krzywa(B_DOL + i * B_KROK)) * m_pojemnosc / 100.0f;
}
inline float m_skala() {
  float d0 = 0.1f * m_pojemnosc, l = d0, d = d0;
  for (int i = 0; i < B_ODC; i++)
    if (br.n.razy[i]) { l += br.n.mah[i]; d += m_odc_domyslny(i); }
  return l / d;
}
inline int m_nauka_ile() {
  int n = 0;
  for (int i = 0; i < B_ODC; i++) n += br.n.razy[i] != 0;
  return n;
}
inline float m_zostalo_do(float v) {  // mAh od 3,30 V do v
  float s = m_skala(), suma = 0;
  for (int i = 0; i < B_ODC; i++) {
    float dol = B_DOL + i * B_KROK;
    if (v <= dol) break;
    float cz = std::min(1.0f, (v - dol) / B_KROK);
    suma += cz * (br.n.razy[i] ? br.n.mah[i] : m_odc_domyslny(i) * s);
  }
  return suma;
}
inline float m_bat_pojemnosc() { return m_zostalo_do(br.n.v_pelny); }
// do pokazania: pojemność z ładowania ma znany prąd, więc jest bliższa prawdy
inline bool m_poj_znana() { return br.n.lad_razy || m_nauka_ile() >= 6; }
inline float m_poj_pokaz() { return br.n.lad_razy ? br.n.poj_lad : m_bat_pojemnosc(); }
inline float m_bat_mah() { return m_zostalo_do(br.voc); }
inline float m_bat_procent() {
  if (br.voc <= 0) return NAN;
  float c = m_bat_pojemnosc();
  return c > 1 ? std::min(100.0f, 100.0f * m_bat_mah() / c) : NAN;
}
inline int m_nauka_procent() {  // jaką część pojemności (wg krzywej) już zmierzono
  float d = 0, l = 0;
  for (int i = 0; i < B_ODC; i++) {
    d += m_odc_domyslny(i);
    if (br.n.razy[i]) l += m_odc_domyslny(i);
  }
  return d > 0 ? (int) lroundf(100 * l / d) : 0;
}

// średni prąd w spoczynku: uśpienie + pomiary + meldunki
inline float m_prad_spoczynku() {
  if (br.n.sen_razy) return br.n.i_sen;
  float i = I_SEN + I_POMIAR * T_POMIAR_S / (std::max<int>(1, br.okres_min) * 60.0f);
  if (br.meld_min) i += (I_PRACA + 30) * 12.0f / (br.meld_min * 60.0f);
  return i;
}
inline uint32_t m_na_baterii_s() {
  uint32_t t = m_rtc_s();
  return br.usb || t < br.t_bateria ? 0 : t - br.t_bateria;
}
// godziny: z ekranem, w spoczynku, w dotychczasowym tempie (NAN = za wcześnie)
inline float m_godz_ekran(float jasnosc) { return m_bat_mah() / (I_PRACA + I_EKRAN * jasnosc); }
inline float m_godz_spoczynek() { return m_bat_mah() / m_prad_spoczynku(); }
inline float m_godz_tempo() {
  uint32_t s = m_na_baterii_s();
  if (s < 1800 || br.zuzyte < 5) return NAN;
  return m_bat_mah() / (br.zuzyte * 3600.0f / s);
}
inline std::string m_czas(float godz) {
  char t[24];
  if (std::isnan(godz)) return "--";
  if (godz >= 72) snprintf(t, sizeof(t), "%.0f dni", godz / 24);
  else if (godz >= 10) snprintf(t, sizeof(t), "%.0f h", godz);
  else if (godz >= 1) snprintf(t, sizeof(t), "%d h %02d min", (int) godz, (int) (godz * 60) % 60);
  else snprintf(t, sizeof(t), "%.0f min", std::max(0.0f, godz * 60));
  return t;
}

// --- nauka ---
inline void m_odc_zapisz(int i, float mah) {
  if (i < 0 || i >= B_ODC) return;
  float d = m_odc_domyslny(i);
  if (mah < 0.05f * d || mah > 10 * d) return;
  br.n.mah[i] = br.n.razy[i] ? 0.6f * br.n.mah[i] + 0.4f * mah : mah;
  if (br.n.razy[i] < 255) br.n.razy[i]++;
  ESP_LOGI(TAG_B, "Nauka: odcinek %.2f V = %.1f mAh", B_DOL + i * B_KROK, mah);
}

// zmiana zasilania
inline void m_bat_ustaw_usb(bool usb, uint32_t t) {
  if ((bool) br.usb == usb) return;
  br.usb = usb;
  br.odc = -1;
  br.sen_t0 = 0;
  if (usb) {
    br.n.ladowan++;
    // napięcie sprzed podłączenia jest spoczynkowe dopiero po 10 min na baterii
    br.lad_v0 = t - br.t_bateria > 600 && br.voc > 3.2f && br.voc < 4.1f ? br.voc : 0;
    br.lad_mah = 0;
    br.lad_cv = 0;
    br.lad_czeka = 0;
    br.pelny = 0;
    br.pusty = 0;
    ESP_LOGI(TAG_B, "Ładowanie: start; napięcie %.3f V; V0 %.3f V",
             br.voc, br.lad_v0);
  } else {
    const bool pelny = br.pelny;
    ESP_LOGI(TAG_B, "Ładowanie: koniec; %.1f mAh; %s; napięcie %.3f V",
             br.lad_mah, pelny ? "pełny" : "niepełny", br.voc);
    br.t_bateria = t;
    br.zuzyte = 0;
    br.po_pelnym = pelny;
    br.lad_czeka = br.lad_v0 > 0 && br.lad_mah > 20;
    br.pelny = 0;
    ESP_LOGI(TAG_B, "Rozładowanie: start; napięcie %.3f V", br.voc);
  }
}

inline float m_prad_teraz();

// jeden krok (co minutę albo po pomiarze we śnie): napięcie bez obciążenia i zużycie
inline void m_bat_krok(float voc, float mah, TrybZas tryb, uint32_t t) {
  const bool loguj = br.t_voc && t - br.t_voc >= 300;
  br.voc = voc;
  br.t_voc = t;
  m_hist_dodaj(voc, br.usb ? T_USB : tryb, t);
  if (br.usb) {
    if (loguj) ESP_LOGI(TAG_B, "Ładowanie: %.3f V; %.1f mAh; prąd %.1f mA",
                        voc, br.lad_mah, m_prad_lad);
    m_bat_zamknij();
    return;
  }
  br.zuzyte += mah;
  if (loguj) ESP_LOGI(TAG_B, "Rozładowanie: %.3f V; %.1f mAh; prąd %.1f mA",
                      voc, br.zuzyte, m_prad_teraz());
  if (voc > 3.0f && voc < br.n.v_min) br.n.v_min = voc;
  if (voc < M_PUSTY_V) br.pusty = 1;
  else if (voc > M_PUSTY_V + 0.1f) br.pusty = 0;
  // po odłączeniu ładowarki ogniwo przez kilka minut opada do napięcia spoczynkowego
  if (t - br.t_bateria < 300) { br.odc = -1; m_bat_zamknij(); return; }
  if (br.po_pelnym) {
    if (voc > 3.95f && voc < 4.3f) br.n.v_pelny = 0.5f * br.n.v_pelny + 0.5f * std::min(voc, 4.2f);
    br.po_pelnym = 0;
  }
  if (br.lad_czeka) {
    br.lad_czeka = 0;
    // jaką część pojemności przybyło według krzywej napięcia
    float cz = (m_zostalo_do(voc) - m_zostalo_do(br.lad_v0)) / std::max(1.0f, m_bat_pojemnosc());
    if (cz >= 0.2f) {
      float poj = br.lad_mah * 0.98f / cz;
      if (poj > 50 && poj < 20000) {
        br.n.poj_lad = br.n.lad_razy ? 0.6f * br.n.poj_lad + 0.4f * poj : poj;
        br.n.lad_razy++;
        ESP_LOGI(TAG_B, "Nauka: z ładowania %.0f mAh (wpłynęło %.0f mAh = %.0f%%)", poj, br.lad_mah, cz * 100);
      }
    }
  }
  int i = (int) floorf((voc - B_DOL) / B_KROK);
  i = std::max(-1, std::min(B_ODC - 1, i));
  if (br.odc < 0) {
    if (i >= 0) {
      br.odc = i;
      br.odc_czesc = std::min(1.0f, (voc - (B_DOL + i * B_KROK)) / B_KROK);
      br.odc_mah = 0;
    }
  } else {
    br.odc_mah += mah;
    if (voc < B_DOL + br.odc * B_KROK - 0.003f) {
      int przeskok = br.odc - i;  // zwykle 1; po długim uśpieniu może być więcej
      float ile = br.odc_czesc + przeskok - 1;
      if (przeskok <= 3 && ile > 0.05f) {
        float na_odc = br.odc_mah / ile;
        if (br.odc_czesc >= 0.5f) m_odc_zapisz(br.odc, na_odc);
        for (int k = br.odc - 1; k > i; k--) m_odc_zapisz(k, na_odc);
      }
      br.odc = i;  // -1 poniżej 3,30 V
      br.odc_czesc = 1;
      br.odc_mah = 0;
    }
  }
  m_bat_zamknij();
}

// prąd uśpienia z długiego snu: ile ubyło (wg krzywej) w jakim czasie
inline void m_bat_nauka_snu(uint32_t t) {
  if (!br.sen_t0 || br.usb || t <= br.sen_t0) return;
  float h = (t - br.sen_t0) / 3600.0f;
  float ubylo = m_zostalo_do(br.sen_v0) - m_zostalo_do(br.voc);
  if (h >= 12 && ubylo >= 0.03f * m_bat_pojemnosc()) {
    float i = std::max(0.1f, std::min(20.0f, ubylo / h));
    br.n.i_sen = br.n.sen_razy ? 0.6f * br.n.i_sen + 0.4f * i : i;
    br.n.sen_razy++;
    ESP_LOGI(TAG_B, "Nauka: uśpienie bierze ok. %.2f mA", i);
  }
  br.sen_t0 = 0;
}

// --- pomiar napięcia (ten sam kod we śnie i na jawie, żeby wyniki były porównywalne) ---
static adc_oneshot_unit_handle_t m_adc_u = nullptr;
static adc_cali_handle_t m_adc_c = nullptr;
static float m_adc_rozrzut = 0;        // mV między 1. a 3. ćwiartką próbek (diagnostyka)
static float m_v_surowe = NAN;         // ostatni odczyt przed kalibracją

inline void m_adc_start() {
  const gpio_num_t en = GPIO_NUM_14;   // włącza dzielnik napięcia
  rtc_gpio_deinit(en);
  gpio_reset_pin(en);
  gpio_set_direction(en, GPIO_MODE_OUTPUT);
  gpio_set_level(en, 1);
  adc_oneshot_unit_init_cfg_t ui = {};
  ui.unit_id = ADC_UNIT_1;
  if (adc_oneshot_new_unit(&ui, &m_adc_u) != ESP_OK) { m_adc_u = nullptr; return; }
  adc_oneshot_chan_cfg_t ch = {};
  ch.atten = ADC_ATTEN_DB_12;
  ch.bitwidth = ADC_BITWIDTH_DEFAULT;
  adc_oneshot_config_channel(m_adc_u, ADC_CHANNEL_6, &ch);  // GPIO34
  adc_cali_line_fitting_config_t k = {};
  k.unit_id = ADC_UNIT_1;
  k.atten = ADC_ATTEN_DB_12;
  k.bitwidth = ADC_BITWIDTH_DEFAULT;
  k.default_vref = 1100;
  if (adc_cali_create_scheme_line_fitting(&k, &m_adc_c) != ESP_OK) m_adc_c = nullptr;
}
// 32 próbki z odstępem (dzielnik ma duży opór, gęste próbkowanie zaniża wynik),
// skrajne ćwiartki odrzucone
inline float m_adc_surowe() {
  if (!m_adc_u || !m_adc_c) return NAN;
  int p[32], n = 0;
  for (int i = 0; i < 32; i++) {
    int r, mv;
    if (adc_oneshot_read(m_adc_u, ADC_CHANNEL_6, &r) == ESP_OK &&
        adc_cali_raw_to_voltage(m_adc_c, r, &mv) == ESP_OK)
      p[n++] = mv;
    esphome::delayMicroseconds(300);
  }
  if (n < 16) return NAN;
  std::sort(p, p + n);
  float s = 0;
  for (int i = n / 4; i < n - n / 4; i++) s += p[i];
  m_adc_rozrzut = 2.0f * (p[n - 1 - n / 4] - p[n / 4]);
  return m_v_surowe = 2.0f * s / (n - 2 * (n / 4)) / 1000.0f;
}

// --- kalibracja miernikiem: 1 punkt = skala, 2-3 punkty = prosta ---
inline float m_kal(float x) {
  const int n = br.n.kal_ile;
  if (!n || std::isnan(x)) return x;
  float sx = 0, sy = 0, lo = 9, hi = 0;
  for (int i = 0; i < n; i++) {
    sx += br.n.kal_x[i]; sy += br.n.kal_y[i];
    lo = std::min(lo, br.n.kal_x[i]); hi = std::max(hi, br.n.kal_x[i]);
  }
  sx /= n; sy /= n;
  float a = sy / sx;
  if (n > 1 && hi - lo > 0.15f) {
    float g = 0, m = 0;
    for (int i = 0; i < n; i++) {
      g += (br.n.kal_x[i] - sx) * (br.n.kal_y[i] - sy);
      m += (br.n.kal_x[i] - sx) * (br.n.kal_x[i] - sx);
    }
    a = std::max(0.8f, std::min(1.25f, g / m));
  }
  return sy + a * (x - sx);
}
// dopisuje punkt; punkt bliski któremuś (do 0,08 V) zastępuje go
inline bool m_kal_dodaj(float x, float y) {
  if (std::isnan(x) || x < 2.5f || y < 2.5f || y > 4.5f || fabsf(y / x - 1) > 0.15f) return false;
  int i = 0;
  while (i < br.n.kal_ile && fabsf(br.n.kal_x[i] - x) > 0.08f) i++;
  if (i == 3) {  // komplet: zastąp najbliższy
    i = 0;
    for (int k = 1; k < 3; k++)
      if (fabsf(br.n.kal_x[k] - x) < fabsf(br.n.kal_x[i] - x)) i = k;
  }
  br.n.kal_x[i] = x;
  br.n.kal_y[i] = y;
  if (i == br.n.kal_ile) br.n.kal_ile++;
  return true;
}
inline std::string m_kal_opis() {
  if (!br.n.kal_ile) return "brak (wpisz napięcie z miernika i zapisz punkt)";
  std::string s;
  char t[40];
  for (int i = 0; i < br.n.kal_ile; i++) {
    snprintf(t, sizeof(t), "%s%.3f -> %.3f V", i ? ", " : "", br.n.kal_x[i], br.n.kal_y[i]);
    s += t;
  }
  return s;
}

// --- ładowarka: linia RX układu USB-UART ---
inline bool m_rx_wysoki() {
  gpio_input_enable(GPIO_NUM_3);
  gpio_set_pull_mode(GPIO_NUM_3, GPIO_PULLDOWN_ONLY);
  esphome::delayMicroseconds(50);
  // dane z komputera dają krótkie zera, dlatego liczy się którakolwiek z próbek
  for (int i = 0; i < 40; i++) {
    if (gpio_get_level(GPIO_NUM_3)) return true;
    esphome::delayMicroseconds(50);
  }
  return false;
}

inline void m_spij_teraz() {
  uint32_t okres = std::max<uint32_t>(1, br.okres_min);
  if (br.pusty) okres = std::max<uint32_t>(okres, 30);
  br.spi = 1;
  m_bat_zamknij();
  // dzielnik napięcia i podświetlenie na pewno wyłączone
  for (gpio_num_t g : {GPIO_NUM_14, GPIO_NUM_4}) {
    rtc_gpio_init(g);
    rtc_gpio_set_direction(g, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_dis(g);
    rtc_gpio_pulldown_en(g);
  }
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_timer_wakeup((uint64_t) okres * 60000000ULL);
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_35, 0);  // prawy przycisk
  esp_deep_sleep_start();
}

// Pierwsza rzecz po starcie. Po wybudzeniu zegarem zwykle kończy się ponownym uśpieniem.
static bool m_bat_ruszyl = false;
inline void m_bat_start() {
  if (m_bat_ruszyl) return;
  m_bat_ruszyl = true;
  const auto powod = esp_sleep_get_wakeup_cause();
  const uint32_t t = m_rtc_s();
  const bool ok = br.magic == BAT_MAGIC && br.crc == m_bat_crc() && t >= br.t_voc;
  if (!ok) {
    // po odłączeniu zasilania: historia i nauka z flash, czas liczymy od nowa
    nvs_flash_init();  // ESPHome zrobi to dopiero za chwilę (drugie wywołanie nic nie psuje)
    nvs_handle_t h;
    size_t n = sizeof(br);
    bool z_flash = false;
    if (nvs_open("miernik", NVS_READONLY, &h) == ESP_OK) {
      z_flash = nvs_get_blob(h, "bat", &br, &n) == ESP_OK && n == sizeof(br) && br.magic == BAT_MAGIC &&
                br.crc == m_bat_crc();
      nvs_close(h);
    }
    if (!z_flash) {
      memset(&br, 0, sizeof(br));
      br.magic = BAT_MAGIC;
      br.n.v_pelny = 4.15f;
      br.n.v_min = 4.2f;
      br.okres_min = 5;
      br.meld_min = 60;
    } else if (br.ile) {
      m_hist_wstaw(0);  // przerwa na wykresie
    }
    br.slot = t / H_OKRES ? t / H_OKRES - 1 : UINT32_MAX;
    br.t_voc = br.t_bateria = br.t_meld = t;
    br.zuzyte = 0;
    br.usb = br.pelny = br.po_pelnym = br.spi = 0;
    br.odc = -1;
    br.sen_t0 = 0;
  }
  const bool ze_snu = ok && br.spi;
  const bool bylo_usb = br.usb;
  m_adc_start();
  // czekamy, aż napięcie na dzielniku się ustali (najwyżej 0,3 s)
  float surowe = NAN;
  for (int i = 0; i < 15; i++) {
    esphome::delay(20);
    float x = m_adc_surowe();
    const bool stoi = fabsf(x - surowe) < 0.004f;
    surowe = x;
    if (stoi && i > 1) break;
  }
  const float v = m_kal(surowe);
  const bool rx = m_rx_wysoki();
  if (!rx) br.n.rx_dziala = 1;
  if (!std::isnan(v)) {
    const float stare = br.voc;
    const float voc = v + R_WEWN * I_POMIAR / 1000.0f;
    float mah = 0;
    if (ze_snu) {
      mah = (br.n.sen_razy ? br.n.i_sen : I_SEN) * (t - br.t_sen) / 3600.0f + I_POMIAR * T_POMIAR_S / 3600.0f;
    }
    if (br.n.rx_dziala) {
      m_bat_ustaw_usb(rx, t);
    } else if (ze_snu) {
      // na baterii napięcie we śnie nie rośnie (poza odbiciem zaraz po zaśnięciu)
      const float prog = br.pomiarow == 0 ? 0.12f : 0.08f;
      if (!br.usb && voc > stare + prog) m_bat_ustaw_usb(true, t);
      else if (br.usb && v < stare - 0.10f) m_bat_ustaw_usb(false, t);
    } else if (!ok) {
      br.usb = v > 4.27f;
    }
    if (v > 4.45f) m_bat_ustaw_usb(true, t);  // USB bez akumulatora
    const bool ladowarka = br.usb && !bylo_usb;
    m_bat_krok(br.usb ? v : voc, mah, T_SEN, t);
    if (ze_snu) {
      br.t_sen = t;
      br.pomiarow++;
      if (!br.sen_t0 && !br.usb) { br.sen_t0 = t; br.sen_v0 = br.voc; }
    }
    if (ze_snu && powod == ESP_SLEEP_WAKEUP_TIMER && !ladowarka) {
      const bool meldunek = br.meld_min && !br.pusty && t - br.t_meld >= br.meld_min * 60u;
      if (!meldunek) m_spij_teraz();  // stąd nie ma powrotu
      m_raport = true;
    }
  }
  // dalej normalny start
  if (ze_snu && !m_raport) m_bat_nauka_snu(t);
  br.spi = 0;
  gpio_deep_sleep_hold_dis();
  rtc_gpio_hold_dis(GPIO_NUM_35);
  rtc_gpio_deinit(GPIO_NUM_35);
  rtc_gpio_deinit(GPIO_NUM_4);
  m_bat_zamknij();
}

// ESPHome woła initArduino() (pusty zaczep) jako pierwszą rzecz w app_main. Pomiar musi się odbyć
// właśnie tu: gdyby wybudzenie doszło do safe_mode, każde liczyłoby się jako nieudany start
// i po 10 pomiarach moduł wchodziłby na 5 min w tryb awaryjny z włączonym Wi-Fi.
extern "C" void initArduino() { m_bat_start(); }

// --- praca z włączonym programem ---
static float m_v_raw = NAN;            // napięcie po medianie (ADC ESPHome)
static bool m_ekran_wl = false;
static float m_jasnosc = 1;            // wypełnienie podświetlenia 0..1

inline float m_prad_teraz() { return I_PRACA + (m_ekran_wl ? 8 + (I_EKRAN - 8) * m_jasnosc : 0); }

// co sekundę: pomiar i rozpoznanie ładowarki
inline float m_bat_sekunda() {
  const float v = m_kal(m_adc_surowe());
  if (std::isnan(v)) return v;
  static float okno[5];
  static int n = 0;
  okno[n++ % 5] = v;
  float x[5];
  const int ile = std::min(n, 5);
  std::copy(okno, okno + ile, x);
  std::sort(x, x + ile);
  m_v_raw = x[ile / 2];

  const uint32_t t = m_rtc_s();
  const bool rx = m_rx_wysoki();
  static int niskie = 0, wysokie = 0;
  niskie = rx ? 0 : niskie + 1;
  wysokie = rx ? wysokie + 1 : 0;
  if (niskie >= 3) br.n.rx_dziala = 1;
  if (br.n.rx_dziala) {
    if (niskie >= 3) m_bat_ustaw_usb(false, t);
    if (wysokie >= 3) m_bat_ustaw_usb(true, t);
  } else {
    if (v > 4.45f) m_bat_ustaw_usb(true, t);
    // średnie z 10 s: skok musi być wyraźnie większy niż zwykłe wahania
    static float sr[4];
    static float suma = 0;
    static int k = 0, ls = 0;
    suma += v;
    if (++k == 10) {
      memmove(sr, sr + 1, 3 * sizeof(float));
      sr[3] = suma / 10;
      suma = 0;
      k = 0;
      if (++ls >= 4) {
        const float przed = (sr[0] + sr[1]) / 2, po = (sr[2] + sr[3]) / 2;
        const float waha = std::max(fabsf(sr[0] - sr[1]), fabsf(sr[2] - sr[3]));
        const float prog = std::max(0.06f, 3 * waha);
        if (po - przed > prog) m_bat_ustaw_usb(true, t);
        else if (przed - po > prog) m_bat_ustaw_usb(false, t);
      }
    }
  }
  if (!br.usb) m_mah_bufor += m_prad_teraz() / 3600.0f;
  return v;
}

// co minutę: średnia z minuty, ładowanie, naładowanie, nauka
inline void m_bat_minuta(float srednie) {
  if (std::isnan(srednie)) return;
  static float tr[21];
  static int n = 0;
  static bool tr_usb = false;
  uint32_t t = m_rtc_s();
  if (tr_usb != (bool) br.usb) { n = 0; tr_usb = br.usb; }
  float voc = br.usb ? srednie : srednie + R_WEWN * m_prad_teraz() / 1000.0f;
  if (n == 21) { memmove(tr, tr + 1, 20 * sizeof(float)); n = 20; }
  tr[n++] = voc;
  if (br.usb) {
    // najpierw stały prąd, od ok. 4,15 V prąd maleje (o połowę co ok. 15 min)
    if (srednie >= 4.15f && br.lad_cv < 600) br.lad_cv++;
    if (!br.pelny) br.lad_mah += m_prad_lad / 60.0f * powf(0.5f, br.lad_cv / 15.0f);
    if (n == 21 && voc >= 4.08f && voc < 4.45f && fabsf(voc - tr[0]) < 0.010f) br.pelny = 1;
  }
  if (!br.n.rx_dziala) {
    // trend, gdyby skok napięcia umknął
    if (br.usb && n == 21 && voc < 4.0f && voc < tr[0] - 0.015f) m_bat_ustaw_usb(false, t);
    else if (!br.usb && n >= 16 && voc > tr[n - 16] + 0.04f) m_bat_ustaw_usb(true, t);
  }
  m_bat_krok(voc, m_mah_bufor, m_ekran_wl ? T_EKRAN : T_CIEMNY, t);
  m_mah_bufor = 0;
}

// --- test baterii: od pełnej do pustej z włączonym ekranem, bez usypiania ---
// 0 = wyłączony, 1 = ładuj do pełna, 2 = odłącz ładowarkę, 3 = trwa rozładowanie
inline int m_test_etap() {
  if (!br.test) return 0;
  return br.test == 1 ? 1 : (br.test == 3 ? 2 : 3);
}
// co sekundę; true = właśnie skończony
inline bool m_test_krok() {
  if (br.test == 1 && br.usb && br.pelny) br.test = 3;       // gotowy do odłączenia
  else if (br.test == 3 && !br.usb) br.test = 2;             // ruszył
  else if (br.test == 2 && br.usb) br.test = 0;              // przerwany ładowarką
  else if (br.test == 2 && br.pusty) { br.test = 0; m_bat_do_flash(); return true; }
  return false;
}

// przed uśpieniem
inline void m_bat_przed_snem() {
  uint32_t t = m_rtc_s();
  if (!std::isnan(m_v_raw)) {
    float voc = br.usb ? m_v_raw : m_v_raw + R_WEWN * m_prad_teraz() / 1000.0f;
    m_bat_krok(voc, m_mah_bufor, T_CIEMNY, t);
  }
  m_mah_bufor = 0;
  br.t_sen = t;
  if (!m_raport) { br.pomiarow = 0; br.sen_t0 = 0; }
  br.t_meld = t;  // przed chwilą byliśmy w sieci (albo jej nie było)
  m_bat_do_flash();
}

inline void m_bat_zeruj_nauke() {
  const BatNauka b = br.n;
  memset(&br.n, 0, sizeof(br.n));
  br.n.rx_dziala = b.rx_dziala;
  br.n.kal_ile = b.kal_ile;
  memcpy(br.n.kal_x, b.kal_x, sizeof(b.kal_x));
  memcpy(br.n.kal_y, b.kal_y, sizeof(b.kal_y));
  br.n.v_pelny = 4.15f;
  br.n.v_min = 4.2f;
  br.odc = -1;
  br.sen_t0 = 0;
  m_bat_do_flash();
}
