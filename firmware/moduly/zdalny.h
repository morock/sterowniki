// =====================================================================
//  EspTool - dom z daleka (v0.49): kilka odczytów i przycisków z Home Assistanta, gdy moduł jest poza domem
//
//  Moduł pyta sam, przez https, więc w domu nie trzeba otwierać portów dla modułu. Po stronie Home Assistanta działa
//  narzedzia/ha/custom_components/bociek_dom: oddaje tylko to, co jest tam na liście. Adres przychodzi
//  raz, w domu, przez akcję dom_z_daleka i zostaje w pamięci modułu; na ekranie widać tylko nazwę serwera.
//
//  Odpowiedź (linie, pola po średniku):
//    BOCIEK1;czas;wynik    wynik naciśnięcia: 0 nie było, 1 zrobione, 2 nie udało się
//    O;nazwa;wartość       odczyt
//    P;nazwa;stan          przycisk: 0 wyłączone, 1 włączone, 2 niedostępne
//    W;numer;tekst         wiadomość
//    K                     koniec; bez niego odpowiedź jest ucięta i nie jest pokazywana
//
//  Szyfrowanie zajmuje na czas połączenia kilkadziesiąt kB RAM, dlatego: osobne krótkie zadanie, jedno połączenie
//  naraz, nigdy razem z pogodą i tylko gdy pamięci jest dość.
// =====================================================================
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include "pamiec.h"
#ifdef BEZ_ZDALNEGO  // zdalny_brak.yaml: ekranu nie ma, nic się nie łączy
#define ZDALNY_BEZ_SIECI
#endif

namespace kolaj {

struct ZdalneUst {
  uint32_t magic;
  uint8_t tryb;     // ZD_TRYB_TXT
  uint8_t co;       // numer w ZD_CO_TXT
  uint8_t wolne[2];
  char host[80];
  char sciezka[96];
};
enum { ZD_WYL, ZD_AUTO, ZD_ZAWSZE };
static const char *const ZD_TRYB_TXT[3] = {"wylaczony", "poza domem", "zawsze"};
static const char *const ZD_CO_TXT[4] = {"1 min", "5 min", "15 min", "tylko na ekranie"};
static const uint8_t ZD_CO_MIN[4] = {1, 5, 15, 0};

struct ZdalneDane {
  static const int ODCZYTOW = 8, PRZYCISKOW = 6;
  struct Odczyt { char n[24], w[17]; } o[ODCZYTOW];
  struct Przycisk { char n[24]; uint8_t stan; } p[PRZYCISKOW];
  uint8_t ile_o, ile_p, wynik;
  uint32_t wiad;  // numer, 0 = brak
  char tekst[101];
};

class Zdalny {
 public:
  static const uint32_t MAGIC = 0x5A444C31;  // "ZDL1"
  static const int BUF = 1536;
  ZdalneUst u{};
  ZdalneDane d{};
  uint32_t kiedy = 0;     // millis ostatniej dobrej odpowiedzi, 0 = jeszcze nie było
  int nacisnal = -1;      // przycisk w drodze
  enum Blad : uint8_t { OK, BRAK_PAMIECI, BRAK_SIECI, ZLY_ADRES, ODMOWA, ZLA_ODPOWIEDZ };
  Blad blad = OK;
  int najmniej = 0;       // najmniej wolnego RAM w czasie połączenia
  uint32_t wiad_pokazana = 0;

#ifdef BEZ_ZDALNEGO
  bool jest() const { return false; }
#else
  bool jest() const { return u.host[0] != 0; }
#endif
  bool zajety() const { return stan_ != WOLNE; }

  // "https://host[:port]/api/webhook/..."; pusty adres = zapomnij
  static bool rozbierz(const std::string &a, char *host, size_t ile_h, char *sc, size_t ile_s) {
    if (a.rfind("https://", 0) != 0) return false;
    for (char c : a)
      if (c <= ' ' || c > '~') return false;
    const size_t k = a.find('/', 8);
    if (k == std::string::npos || k == 8) return false;
    const std::string h = a.substr(8, k - 8), s = a.substr(k);
    if (h.size() >= ile_h || s.size() >= ile_s || h.find('@') != std::string::npos || s.rfind("/api/webhook/", 0) != 0) return false;
    strcpy(host, h.c_str());
    strcpy(sc, s.c_str());
    return true;
  }
  bool ustaw(const std::string &adres) {
    if (zajety()) return false;
    if (adres.empty()) {
      u.host[0] = u.sciezka[0] = 0;
    } else {
      if (!rozbierz(adres, u.host, sizeof(u.host), u.sciezka, sizeof(u.sciezka))) return false;
      if (u.tryb == ZD_WYL) u.tryb = ZD_AUTO;
    }
    d = {};
    kiedy = proba_ = 0;
    return zapisz();
  }
  void wczytaj() {
    nvs_handle_t h;
    ZdalneUst x{};
    size_t r = sizeof(x);
    u = {MAGIC, ZD_AUTO, 1, {}, "", ""};
    if (pogoda::pamiec.otworz("kolaj_zdal", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "ust", &x, &r) == ESP_OK && r == sizeof(x) && x.magic == MAGIC && x.tryb < 3 && x.co < 4) {
      u = x;
      u.host[sizeof(u.host) - 1] = u.sciezka[sizeof(u.sciezka) - 1] = 0;
    }
    nvs_close(h);
  }
  bool zapisz() {
    nvs_handle_t h;
    u.magic = MAGIC;
    if (pogoda::pamiec.otworz("kolaj_zdal", NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_blob(h, "ust", &u, sizeof(u)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  }

  // Cała odpowiedź HTTP. Zwraca ODMOWA, gdy serwer nie zna adresu, a stare dane zostają, gdy odpowiedź jest zła.
  static Blad czytaj(const char *b, ZdalneDane &cel) {
    if (strncmp(b, "HTTP/1.", 7) != 0 || strlen(b) < 12) return ZLA_ODPOWIEDZ;
    if (strncmp(b + 8, " 200", 4) != 0) return ODMOWA;
    const char *t = strstr(b, "\r\n\r\n");
    if (!t) return ZLA_ODPOWIEDZ;
    t += 4;
    // nieznany webhook: Home Assistant odpowiada 200 i pustą treścią, żeby nie zdradzać, które adresy istnieją
    if (!*t) return ODMOWA;
    if (strncmp(t, "BOCIEK1;", 8) != 0) return ZLA_ODPOWIEDZ;
    ZdalneDane x{};
    const char *w = strchr(t + 8, ';');
    x.wynik = w && w[1] >= '0' && w[1] <= '2' ? w[1] - '0' : 0;
    bool koniec = false;
    for (const char *l = strchr(t, '\n'); l && l[1] && !koniec; l = strchr(l + 1, '\n')) {
      const char *a = l + 1;
      if (*a == 'K' && (a[1] == '\n' || !a[1])) koniec = true;
      if (a[1] != ';') continue;
      const char *p1 = a + 2, *k = strchr(a, '\n');
      if (!k) break;
      const char *sr = (const char *) memchr(p1, ';', k - p1);
      if (!sr) continue;
      if (*a == 'O' && x.ile_o < ZdalneDane::ODCZYTOW) {
        auto &o = x.o[x.ile_o++];
        kopia_(o.n, sizeof(o.n), p1, sr);
        kopia_(o.w, sizeof(o.w), sr + 1, k);
      } else if (*a == 'P' && x.ile_p < ZdalneDane::PRZYCISKOW) {
        auto &o = x.p[x.ile_p++];
        kopia_(o.n, sizeof(o.n), p1, sr);
        o.stan = sr[1] >= '0' && sr[1] <= '1' ? sr[1] - '0' : 2;
      } else if (*a == 'W') {
        x.wiad = strtoul(p1, nullptr, 10);
        kopia_(x.tekst, sizeof(x.tekst), sr + 1, k);
      }
    }
    if (!koniec) return ZLA_ODPOWIEDZ;
    cel = x;
    return OK;
  }

  // Kiedy pytać: wlaczone, poza domem (albo "zawsze"), ekran świeci. Otwarty ekran "Dom z daleka" pyta także w domu.
  bool pora(uint32_t ms, bool siec, bool w_domu, bool swieci, bool otwarty) const {
    if (!jest() || !siec || zajety() || u.tryb == ZD_WYL) return false;
    if (nacisnal >= 0) return true;
    if (!swieci) return false;
    if (proba_ && blad != OK) return ms - proba_ >= (otwarty ? 20000u : 120000u);
    if (otwarty) return !proba_ || ms - proba_ >= 20000u;
    if (u.tryb == ZD_AUTO && w_domu) return false;
    const uint32_t co = ZD_CO_MIN[u.co] * 60000u;
    return co && (!proba_ || ms - proba_ >= co);
  }
  bool nacisnij(int nr) {
    if (nacisnal >= 0 || zajety() || nr < 0 || nr >= d.ile_p || d.p[nr].stan > 1) return false;
    nacisnal = nr;
    nr_nac_ = 0;
    return true;
  }
  // co sekundę; true = coś się zmieniło. zwraca też wynik naciśnięcia w d.wynik (wynik_nowy)
  bool wynik_nowy = false;
#ifndef ZDALNY_BEZ_SIECI
  bool tick(uint32_t ms, bool siec, bool w_domu, bool swieci, bool otwarty, bool inne_polaczenie, const char *modul, float bat, bool laduje, float wifi);
#endif

  std::string wiek(uint32_t ms) const {
    if (!kiedy) return "";
    const uint32_t s = (ms - kiedy) / 1000;
    char t[24];
    if (s < 90) snprintf(t, sizeof(t), "%u s", (unsigned) s);
    else if (s < 5400) snprintf(t, sizeof(t), "%u min", (unsigned) (s / 60));
    else snprintf(t, sizeof(t), "%u h", (unsigned) (s / 3600));
    return t;
  }

 private:
  enum Stan : uint8_t { WOLNE, PRACUJE, GOTOWE };
  static void kopia_(char *cel, size_t ile, const char *a, const char *b) {
    size_t n = b - a;
    if (n && a[n - 1] == '\r') n--;
    if (n >= ile) {
      n = ile - 1;
      while (n && ((uint8_t) a[n] & 0xC0) == 0x80) n--;  // nie w połowie znaku UTF-8
    }
    memcpy(cel, a, n);
    cel[n] = 0;
  }
  std::atomic<uint8_t> stan_{WOLNE};
  char *buf_ = nullptr;
  std::string zap_;
  uint32_t proba_ = 0, nr_nac_ = 0;
  Blad blad_zadania_ = OK;
#ifndef ZDALNY_BEZ_SIECI
  static void zadanie_(void *x);
  Blad polacz_();
#endif
};
inline Zdalny zdalny;

}  // namespace kolaj

#ifndef ZDALNY_BEZ_SIECI
#include <cmath>
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_tls.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace kolaj {

inline Zdalny::Blad Zdalny::polacz_() {
  std::string host = u.host;
  int port = 443;
  if (size_t i = host.rfind(':'); i != std::string::npos) port = atoi(host.c_str() + i + 1), host.resize(i);
  esp_tls_cfg_t cfg = {};
  cfg.crt_bundle_attach = esp_crt_bundle_attach;  // nieznany certyfikat = brak połączenia
  cfg.timeout_ms = 12000;
#ifdef CONFIG_ESP_TLS_CLIENT_SESSION_TICKETS
  // v0.50: serwer pamięta poprzednie połączenie - bez certyfikatów i długich obliczeń (mniej RAM i prądu);
  // gdy nie pamięta, sam robi zwykłe, pełne połączenie. Zmieniony adres albo błąd = zaczynamy od nowa
  static esp_tls_client_session_t *sesja = nullptr;
  static std::string sesja_host;
  if (sesja && sesja_host != u.host) esp_tls_free_client_session(sesja), sesja = nullptr;
  cfg.client_session = sesja;
#endif
  esp_tls_t *t = esp_tls_init();
  if (!t) return BRAK_PAMIECI;
  Blad w = BRAK_SIECI;
  if (esp_tls_conn_new_sync(host.c_str(), host.size(), port, &cfg, t) == 1) {
    size_t wys = 0;
    while (wys < zap_.size()) {
      const int n = esp_tls_conn_write(t, zap_.data() + wys, zap_.size() - wys);
      if (n <= 0) break;
      wys += n;
    }
    if (wys == zap_.size()) {
      int n = 0, r;
      while (n < BUF - 1 && (r = esp_tls_conn_read(t, buf_ + n, BUF - 1 - n)) > 0) n += r;
      buf_[n] = 0;
      w = n ? OK : ZLA_ODPOWIEDZ;
    }
  }
  najmniej = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
#ifdef CONFIG_ESP_TLS_CLIENT_SESSION_TICKETS
  esp_tls_client_session_t *nowa = w == OK ? esp_tls_get_client_session(t) : nullptr;
  if (sesja) esp_tls_free_client_session(sesja);
  sesja = nowa;
  sesja_host = nowa ? u.host : std::string();
#endif
  esp_tls_conn_destroy(t);
  return w;
}
inline void Zdalny::zadanie_(void *x) {
  auto *t = static_cast<Zdalny *>(x);
  t->blad_zadania_ = t->polacz_();
  t->stan_ = GOTOWE;
  vTaskDelete(nullptr);
}
inline bool Zdalny::tick(uint32_t ms, bool siec, bool w_domu, bool swieci, bool otwarty, bool inne, const char *modul, float bat, bool laduje, float wifi) {
  if (stan_ == GOTOWE) {
    blad = blad_zadania_;
    if (blad == OK) blad = czytaj(buf_, d);
    free(buf_);
    buf_ = nullptr;
    std::string().swap(zap_);
    if (blad == OK) kiedy = ms | 1;
    if (nacisnal >= 0) {
      if (blad != OK) d.wynik = 2;
      wynik_nowy = true;
      nacisnal = -1;
    }
    ESP_LOGI("zdalny", "Dom z daleka: %s, RAM przy polaczeniu %d kB", blad == OK ? "ok" : "blad", najmniej / 1024);
    stan_ = WOLNE;
    return true;
  }
  if (inne || !pora(ms, siec, w_domu, swieci, otwarty)) return false;
  proba_ = ms | 1;
  const auto CAPS = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  if (heap_caps_get_free_size(CAPS) < 48000 || heap_caps_get_largest_free_block(CAPS) < 17000 || !(buf_ = (char *) malloc(BUF))) {
    blad = BRAK_PAMIECI;
    if (nacisnal >= 0) nacisnal = -1, d.wynik = 2, wynik_nowy = true;
    ESP_LOGW("zdalny", "Dom z daleka: za malo RAM (%u B, blok %u B)", (unsigned) heap_caps_get_free_size(CAPS), (unsigned) heap_caps_get_largest_free_block(CAPS));
    return true;
  }
  buf_[0] = 0;
  std::string t = esphome::str_snprintf("{\"m\":\"%s\",\"lad\":%d", 60, modul, laduje);
  if (!std::isnan(bat)) t += esphome::str_snprintf(",\"bat\":%.0f", 16, bat);
  if (!std::isnan(wifi)) t += esphome::str_snprintf(",\"wifi\":%.0f", 16, wifi);
  if (wiad_pokazana) t += esphome::str_snprintf(",\"mam\":%u", 24, (unsigned) wiad_pokazana);
  if (nacisnal >= 0) t += esphome::str_snprintf(",\"p\":%d,\"nr\":%u", 32, nacisnal, (unsigned) (esp_random() >> 1));
  t += "}";
  // HTTP/1.0: cała odpowiedź w jednym kawałku, serwer sam zamyka połączenie
  zap_ = std::string("POST ") + u.sciezka + " HTTP/1.0\r\nHost: " + u.host + "\r\nUser-Agent: Bociek\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
         std::to_string(t.size()) + "\r\n\r\n" + t;
  stan_ = PRACUJE;
  if (xTaskCreate(zadanie_, "zdalny", 7168, this, 1, nullptr) != pdPASS) {
    free(buf_);
    buf_ = nullptr;
    blad = BRAK_PAMIECI;
    stan_ = WOLNE;
  }
  return true;
}

}  // namespace kolaj
#endif
