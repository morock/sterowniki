// =====================================================================
//  EspTool 4,3" - radio internetowe i muzyka MP3 z karty SD (Menu -> Radio)
//
//  Dźwięk: kodek ES8311 + wzmacniacz na płytce (głośnik na złączu SPK).
//  Tor w YAML (panel43.yaml): odtwarzacz (media_player "Radio") -> resampler
//  -> mikser <- resampler <- melodie RTTTL (alarmy, budziki, klik) -> I2S.
//  Głośność radia jest programowa (wspólna dla toru I2S); melodie dostają
//  swoją głośność przez wzmocnienie() - patrz pogoda::glosnosc_pwm().
//
//  Stacje i tytuły utworów: radio43_stacje.h (z radia 3,5").
//  Karta SD: zamontowana przez dziennik (pogoda::sd, /sd). Dekoder ESPHome
//  gra tylko z adresów HTTP, więc moduł ma mały serwer plików (port 8081):
//  odtwarzacz otwiera http://127.0.0.1:8081/<plik>. Z tego samego adresu
//  (IP modułu zamiast 127.0.0.1) muzyki z karty może słuchać inne urządzenie.
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#ifdef PLYTKA7
#include "esp_heap_caps.h"
#include "freertos/idf_additions.h"
#endif
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"
#include "esphome/components/media_player/media_player.h"
#include "esphome/components/speaker/speaker.h"
#include "lvgl.h"
#include "dziennik.h"
#include "kociol_ui.h"
#include "radio43_stacje.h"

// ---------------------------------------------------------------------
//  Muzyka z karty SD: lista plików MP3 i serwer plików
// ---------------------------------------------------------------------
namespace sdm {

static const char *const TAG = "karta_mp3";
inline constexpr int MAKS_PLIKOW = 300;    // tyle plików zapamiętujemy
inline constexpr int MAKS_NA_LISCIE = 150;  // tyle wierszy na ekranie
inline constexpr int PORT = 8081;

inline bool karta() { return pogoda::sd.ok(); }

// ścieżki względem /sd, np. "Muzyka/Dzem/01 Wehikul.mp3"
inline std::vector<std::string> pliki;
inline volatile bool skan_gotowy = false;
inline volatile bool skan_trwa = false;
inline volatile uint32_t skan_wersja = 0;

inline bool to_mp3(const char *n) {
  size_t l = strlen(n);
  return l > 4 && strcasecmp(n + l - 4, ".mp3") == 0 && n[0] != '.';
}

inline void skanuj_katalog(const std::string &wzgl, int glebokosc, std::vector<std::string> &out) {
  if (glebokosc > 4 || (int) out.size() >= MAKS_PLIKOW) return;
  std::string pelna = "/sd" + (wzgl.empty() ? std::string("") : "/" + wzgl);
  DIR *d = opendir(pelna.c_str());
  if (!d) return;
  std::vector<std::string> katalogi;
  struct dirent *e;
  while ((e = readdir(d)) != nullptr && (int) out.size() < MAKS_PLIKOW) {
    if (e->d_name[0] == '.') continue;
    std::string w = wzgl.empty() ? std::string(e->d_name) : wzgl + "/" + e->d_name;
    if (e->d_type == DT_DIR) {
      if (strcasecmp(e->d_name, "System Volume Information") != 0) katalogi.push_back(w);
    } else if (to_mp3(e->d_name)) {
      out.push_back(w);
    }
  }
  closedir(d);
  std::sort(katalogi.begin(), katalogi.end());
  for (auto &k : katalogi) skanuj_katalog(k, glebokosc + 1, out);
}

inline std::vector<std::string> nowe_pliki;
inline void zadanie_skan(void *) {
  std::vector<std::string> nowe;
  if (karta()) {
    skanuj_katalog("", 0, nowe);
    std::sort(nowe.begin(), nowe.end(),
              [](const std::string &a, const std::string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
  }
  nowe_pliki.swap(nowe);
  skan_gotowy = true;  // listę podmienia główna pętla (przejmij()), żeby ekran nie czytał jej w trakcie zmiany
  ESP_LOGI(TAG, "Karta SD: %d plikow MP3", (int) nowe_pliki.size());
#ifdef PLYTKA7
  vTaskDeleteWithCaps(nullptr);
#else
  vTaskDelete(nullptr);
#endif
}

// skanowanie w tle (karta może mieć dużo plików)
inline void skanuj() {
  if (skan_trwa) return;
  skan_trwa = true;
  skan_gotowy = false;
#ifdef PLYTKA7
  if (xTaskCreatePinnedToCoreWithCaps(zadanie_skan, "sd_skan", 8192, nullptr, 1, nullptr, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) skan_trwa = false;
#else
  if (xTaskCreatePinnedToCore(zadanie_skan, "sd_skan", 8192, nullptr, 1, nullptr, 0) != pdPASS) skan_trwa = false;
#endif
}
// wywoływane z głównej pętli: true = jest nowa lista
inline bool przejmij() {
  if (!skan_trwa || !skan_gotowy) return false;
  pliki.swap(nowe_pliki);
  nowe_pliki.clear();
  skan_trwa = false;
  skan_wersja++;
  return true;
}

// nazwa do wyświetlenia: plik bez ".mp3"
inline std::string nazwa(int i) {
  if (i < 0 || i >= (int) pliki.size()) return "";
  const std::string &p = pliki[i];
  size_t s = p.rfind('/');
  std::string plik = s == std::string::npos ? p : p.substr(s + 1);
  if (plik.size() > 4) plik.resize(plik.size() - 4);
  return plik;
}
// katalog, w którym leży plik (tylko ostatni człon)
inline std::string katalog(int i) {
  if (i < 0 || i >= (int) pliki.size()) return "";
  const std::string &p = pliki[i];
  size_t s = p.rfind('/');
  if (s == std::string::npos) return "";
  std::string k = p.substr(0, s);
  size_t t = k.rfind('/');
  return t == std::string::npos ? k : k.substr(t + 1);
}

// adres pliku dla odtwarzacza (znaki spoza ASCII i spacje jako %XX)
inline std::string adres(int i, const char *host = "127.0.0.1") {
  if (i < 0 || i >= (int) pliki.size()) return "";
  static const char *HEX = "0123456789ABCDEF";
  std::string u = std::string("http://") + host + ":" + std::to_string(PORT) + "/";
  for (unsigned char c : pliki[i]) {
    if (isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') u += (char) c;
    else { u += '%'; u += HEX[c >> 4]; u += HEX[c & 15]; }
  }
  return u;
}

inline int nastepny(int akt, int krok, bool losowo) {
  int n = (int) pliki.size();
  if (n == 0) return -1;
  if (losowo && n > 1) {
    int r;
    do r = (int) (esp_random() % n); while (r == akt);
    return r;
  }
  return ((akt + krok) % n + n) % n;
}

// --- serwer plików z karty (port 8081) ---
inline httpd_handle_t serwer = nullptr;

inline std::string dekoduj_url(const char *s) {
  std::string o;
  for (size_t i = 0; s[i] && s[i] != '?'; i++) {
    if (s[i] == '%' && isxdigit((unsigned char) s[i + 1]) && isxdigit((unsigned char) s[i + 2])) {
      char h[3] = {s[i + 1], s[i + 2], 0};
      o += (char) strtol(h, nullptr, 16);
      i += 2;
    } else {
      o += s[i];
    }
  }
  return o;
}

inline esp_err_t obsluz_plik(httpd_req_t *req) {
  std::string sciezka = dekoduj_url(req->uri);
  if (sciezka.find("..") != std::string::npos || !karta()) {
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "brak");
    return ESP_FAIL;
  }
  if (sciezka == "/" || sciezka.empty()) {  // lista plików
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    for (auto &p : pliki) {
      httpd_resp_send_chunk(req, p.c_str(), p.size());
      httpd_resp_send_chunk(req, "\n", 1);
    }
    httpd_resp_send_chunk(req, nullptr, 0);
    return ESP_OK;
  }
  std::string pelna = "/sd" + sciezka;
  FILE *f = fopen(pelna.c_str(), "rb");
  if (!f) {
    httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "brak pliku");
    return ESP_FAIL;
  }
  httpd_resp_set_type(req, "audio/mpeg");
  const size_t ROZM = 8192;
  char *buf = (char *) heap_caps_malloc(ROZM, MALLOC_CAP_DEFAULT);
  if (!buf) {
    fclose(f);
    return ESP_FAIL;
  }
  esp_err_t wynik = ESP_OK;
  size_t n;
  while ((n = fread(buf, 1, ROZM, f)) > 0) {
    if (httpd_resp_send_chunk(req, buf, n) != ESP_OK) {  // słuchacz się rozłączył (np. zmiana utworu)
      wynik = ESP_FAIL;
      break;
    }
  }
  free(buf);
  fclose(f);
  if (wynik == ESP_OK) httpd_resp_send_chunk(req, nullptr, 0);
  return wynik;
}

inline void uruchom_serwer() {
  if (serwer) return;
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = PORT;
  cfg.ctrl_port = 32790;
  cfg.max_open_sockets = 3;
  cfg.stack_size = 6144;
#ifdef PLYTKA7
  cfg.task_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
#endif
  cfg.lru_purge_enable = true;
  cfg.uri_match_fn = httpd_uri_match_wildcard;
  cfg.core_id = 0;
  if (httpd_start(&serwer, &cfg) != ESP_OK) {
    serwer = nullptr;
    ESP_LOGW(TAG, "Serwer plikow nie wystartowal");
    return;
  }
  static httpd_uri_t u = {};
  u.uri = "/*";
  u.method = HTTP_GET;
  u.handler = obsluz_plik;
  httpd_register_uri_handler(serwer, &u);
  ESP_LOGI(TAG, "Serwer plikow z karty SD na porcie %d", PORT);
}

}  // namespace sdm

// ---------------------------------------------------------------------
//  Ekran Radio (Menu -> Radio)
// ---------------------------------------------------------------------
namespace kolaj {

class Radio43 {
 public:
  struct Ust {
    int32_t stacja = 0;
    int32_t filtr = -1;  // -1 = wszystkie, 0.. = kategoria
    int32_t sd_nr = 0;
    uint8_t losowo = 0;
    uint8_t tryb_sd = 0;
    uint8_t glos_ok = 0;  // 1 = głośności już raz przyciszone do 5 % (mały głośnik)
  };
  // true tylko przy pierwszym starcie z dźwiękiem: YAML ustawia wtedy wszystkie głośności na 5 %
  bool pierwszy_start() {
    if (u.glos_ok) return false;
    u.glos_ok = 1;
    zapisz_();
    return true;
  }
  Ust u;
  esphome::media_player::MediaPlayer *mp = nullptr;
  esphome::speaker::Speaker *wyj = nullptr;  // głośnik I2S (wspólna głośność)

  void start(esphome::media_player::MediaPlayer *m, esphome::speaker::Speaker *w) {
    mp = m;
    wyj = w;
    pref_ = esphome::global_preferences->make_preference<Ust>(0x52414434u);
    if (!pref_.load(&u)) u = Ust();
    u.stacja = radio::popraw(u.stacja);
    if (u.filtr < -1 || u.filtr >= radio::LICZBA_KAT) u.filtr = -1;
    radio::uruchom_meta();
    sdm::uruchom_serwer();
  }

  bool gra() const { return mp && mp->state == esphome::media_player::MEDIA_PLAYER_STATE_PLAYING; }

  // wzmocnienie melodii RTTTL dla żądanej amplitudy a (0..1): tor I2S ma głośność radia
  float wzmocnienie(float a) {
    if (!wyj) return a;
    if (gra()) {
      const float v = wyj->get_volume();
      const float lin = v >= 1.0f ? 1.0f : v <= 0.0f ? 0.0f : powf(10.0f, -49.0f * (1.0f - v) / 20.0f);
      return lin <= 0.0f ? 1.0f : std::min(1.0f, a / lin);
    }
    if (wyj->get_volume() < 0.999f) wyj->set_volume(1.0f);  // radio milczy: melodia sama ustala głośność
    return a;
  }

  void graj_stacje(int i) {
    if (!mp) return;
    i = radio::popraw(i);
    u.stacja = i;
    u.tryb_sd = 0;
    zapisz_();
    zacznij_();
    radio::akt_stacja = i;
    radio::akt_gra = true;
    otworz_(radio::STACJE[i].url);
  }
  void graj_sd(int i) {
    if (!mp) return;
    const int n = (int) sdm::pliki.size();
    if (n == 0) {
      komunikat_ = sdm::karta() ? TL("Na karcie nie ma plikow MP3") : TL("Brak karty SD");
      odswiez();
      return;
    }
    if (i < 0 || i >= n) i = 0;
    u.sd_nr = i;
    u.tryb_sd = 1;
    zapisz_();
    zacznij_();
    radio::akt_gra = false;  // bez pobierania tytułów stacji
    radio::akt_stacja = -1;
    otworz_(sdm::adres(i));
  }
  void wznow() { u.tryb_sd ? graj_sd(u.sd_nr) : graj_stacje(u.stacja); }
  void zatrzymaj() {
    chce_ = false;
    usyp_min_ = 0;
    radio::akt_gra = false;
    if (mp) {
      auto c = mp->make_call();
      c.set_command(esphome::media_player::MEDIA_PLAYER_COMMAND_STOP);
      c.perform();
    }
    odswiez();
  }
  void przelacz(int krok) {
    if (u.tryb_sd) graj_sd(sdm::nastepny(u.sd_nr, krok, u.losowo));
    else graj_stacje(nastepna_stacja_(krok));
  }
  void glosnosc(int krok) {
    if (!mp) return;
    float v = std::round(mp->volume * 20.0f) / 20.0f + krok * 0.05f;
    v = std::min(1.0f, std::max(0.05f, v));
    auto c = mp->make_call();
    c.set_volume(v);
    c.perform();
    odswiez();
  }

  // co sekundę z YAML
  void tick() {
    if (!mp) return;
    const bool k = sdm::karta();
    if (k != karta_byla_ || (k && !sdm::skan_gotowy && !sdm::skan_trwa && sdm::skan_wersja == 0)) {
      karta_byla_ = k;
      sdm::skanuj();
    }
    if (sdm::przejmij() && u.tryb_sd) buduj_liste_();
    const uint32_t t = esphome::millis();
    const auto st = mp->state;
    if (st == esphome::media_player::MEDIA_PLAYER_STATE_PLAYING) {
      gral_ = true;
      proba_ms_ = t;
      if (wyj && fabsf(wyj->get_volume() - mp->volume) > 0.001f) wyj->set_volume(mp->volume);
    } else if (st == esphome::media_player::MEDIA_PLAYER_STATE_PAUSED) {
      chce_ = false;  // pauza z Home Assistanta
    } else if (chce_) {
      if (u.tryb_sd && gral_) {
        przelacz(1);  // koniec utworu
      } else if (t - proba_ms_ > (u.tryb_sd ? 10000u : 20000u)) {
        ESP_LOGW(TAG_, "Nie gra - %s", u.tryb_sd ? "nastepny plik" : "ponawiam");
        if (u.tryb_sd) przelacz(1);
        else graj_stacje(u.stacja);
      }
    }
    if (usyp_min_ && (int32_t) (t - usyp_do_) >= 0) zatrzymaj();
    odswiez();
  }
  void na_stan() {
    if (gra() && wyj && mp) wyj->set_volume(mp->volume);
    odswiez();
  }

  // --- ekran ---
  void buduj(lv_obj_t *l) {
    for (auto &w : w_st_) w = nullptr;
    for (auto &w : w_sd_) w = nullptr;
    komunikat_.clear();
    lv_obj_t *k = u_pole(l, &st_karta);
    lv_obj_set_size(k, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
    l_zr_ = napis_(k, &lv_font_montserrat_16, 0xFFFFFF, LV_LABEL_LONG_DOT);
    l_tyt_ = napis_(k, &lv_font_montserrat_14, 0xC8D0D8, LV_LABEL_LONG_SCROLL_CIRCULAR);
    l_info_ = napis_(k, &lv_font_montserrat_12, 0x8A949E, LV_LABEL_LONG_DOT);

    lv_obj_t *r = u_rzad(l, 34);
    lv_obj_set_style_pad_column(r, 4, 0);
    przycisk_(r, LV_SYMBOL_PREV, K_POPRZ, 0x2C3846);
    b_graj_ = przycisk_(r, LV_SYMBOL_PLAY, K_GRAJ, 0x2E7D32);
    przycisk_(r, LV_SYMBOL_NEXT, K_NAST, 0x2C3846);
    przycisk_(r, LV_SYMBOL_MINUS, K_CISZEJ, 0x2C3846);
    l_glos_ = u_napis(r, "", &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_set_width(l_glos_, 42);
    lv_obj_set_style_text_align(l_glos_, LV_TEXT_ALIGN_CENTER, 0);
    przycisk_(r, LV_SYMBOL_PLUS, K_GLOSNIEJ, 0x2C3846);

    r = u_rzad(l, 30);
    lv_obj_set_style_pad_column(r, 4, 0);
    b_radio_ = przycisk_(r, LV_SYMBOL_AUDIO " Radio", K_TRYB_RADIO, 0x2C3846, &lv_font_montserrat_12);
    b_sd_ = przycisk_(r, LV_SYMBOL_SD_CARD " Karta", K_TRYB_SD, 0x2C3846, &lv_font_montserrat_12);
    b_usyp_ = przycisk_(r, "", K_USYP, 0x2C3846, &lv_font_montserrat_12);

    kat_ = u_rzad(l, 28);
    lv_obj_add_flag(kat_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(kat_, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(kat_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_pad_column(kat_, 4, 0);

    kont_ = u_pole(l, &st_pusty);
    lv_obj_set_size(kont_, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(kont_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(kont_, 3, 0);
    lv_obj_remove_flag(kont_, LV_OBJ_FLAG_CLICKABLE);

    buduj_kat_();
    buduj_liste_();
    odswiez();
  }

  void odswiez() {
    if (kui.otwarty != E_RADIO || !l_zr_ || !mp) return;
    const bool g = gra();
    std::string zr, tyt, info;
    if (u.tryb_sd) {
      const int n = (int) sdm::pliki.size();
      zr = n ? pogoda::bez_ogonkow(sdm::nazwa(u.sd_nr)) : std::string(TL("Karta SD"));
      tyt = n ? pogoda::bez_ogonkow(sdm::katalog(u.sd_nr)) : std::string(sdm::karta() ? (sdm::skan_trwa ? TL("Szukam plikow MP3...") : TL("Na karcie nie ma plikow MP3")) : TL("Wloz karte microSD z plikami MP3"));
      info = n ? esphome::str_sprintf("Karta SD %d/%d", u.sd_nr + 1, n) : std::string(TL("Karta SD"));
      if (chce_ && g) info += esphome::str_sprintf("  |  %u:%02u", (unsigned) ((esphome::millis() - od_ms_) / 60000), (unsigned) ((esphome::millis() - od_ms_) / 1000 % 60));
    } else {
      zr = pogoda::bez_ogonkow(radio::STACJE[u.stacja].nazwa);
      auto m = radio::kopia_meta();
      const bool ta = m.stacja == u.stacja && chce_;
      if (!chce_) tyt = g ? TL("Gra z Home Assistanta") : "";
      else if (!ta || (m.tekst.empty() && m.blad.empty())) tyt = TL("Szukam informacji o utworze...");
      else if (m.tekst.empty()) tyt = TL("Brak tytulu: ") + m.blad;
      else tyt = m.tekst;
      tyt = pogoda::bez_ogonkow(tyt);
      info = esphome::str_sprintf("Stacja %d/%d", u.stacja + 1, radio::LICZBA);
      if (ta && m.kbps > 0) info += esphome::str_sprintf("  |  %d kbps", m.kbps);
    }
    const char *stan = g ? TL("Gra") : chce_ ? (gral_ ? TL("Ponownie...") : TL("Laczenie...")) : "Stop";
    info = std::string(stan) + "  |  " + info;
    if (usyp_min_) info += esphome::str_sprintf("  |  usypianie %d min", (int) ((usyp_do_ - esphome::millis()) / 60000) + 1);
    if (!komunikat_.empty()) info = komunikat_;
    u_txt(l_zr_, zr);
    u_txt(l_tyt_, tyt);
    u_txt(l_info_, info);
    u_kolor(l_info_, !komunikat_.empty() ? 0xFFD166 : g ? 0x4CD964 : chce_ ? 0xFFD166 : 0x8A949E);
    const bool graj = chce_ || g;
    u_txt(lv_obj_get_child(b_graj_, 0), graj ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY);
    lv_obj_set_style_bg_color(b_graj_, barwa(graj ? 0xC62828 : 0x2E7D32), 0);
    u_txt(l_glos_, esphome::str_sprintf("%d%%", (int) std::lround(mp->volume * 100.0f)));
    lv_obj_set_style_bg_color(b_radio_, barwa(u.tryb_sd ? 0x2C3846 : 0x1E88E5), 0);
    lv_obj_set_style_bg_color(b_sd_, barwa(u.tryb_sd ? 0x1E88E5 : 0x2C3846), 0);
    u_txt(lv_obj_get_child(b_usyp_, 0), usyp_min_ ? esphome::str_sprintf("Usyp. %d", usyp_min_) : std::string(TL("Usypianie")));
    if (b_los_) u_txt(lv_obj_get_child(b_los_, 0), u.losowo ? LV_SYMBOL_SHUFFLE " Losowo" : LV_SYMBOL_SHUFFLE " Po kolei");
    // zaznaczenie grającej pozycji
    const int akt = u.tryb_sd ? u.sd_nr : u.stacja;
    if (akt != zazn_ || u.tryb_sd != zazn_sd_) {
      zazn_ = akt;
      zazn_sd_ = u.tryb_sd;
      lv_obj_t **w = u.tryb_sd ? w_sd_ : w_st_;
      const int ile = u.tryb_sd ? sdm::MAKS_NA_LISCIE : radio::LICZBA;
      for (int i = 0; i < ile; i++)
        if (w[i]) lv_obj_set_style_border_width(w[i], i == akt ? 2 : 0, 0);
    }
  }

 private:
  static constexpr const char *TAG_ = "radio";
  enum { K_POPRZ, K_GRAJ, K_NAST, K_CISZEJ, K_GLOSNIEJ, K_TRYB_RADIO, K_TRYB_SD, K_USYP, K_LOSOWO, K_ODSWIEZ,
         K_KAT0 = 20, K_STACJA0 = 100, K_PLIK0 = 1000 };
  esphome::ESPPreferenceObject pref_;
  bool chce_ = false, gral_ = false, karta_byla_ = false;
  uint32_t od_ms_ = 0, proba_ms_ = 0, usyp_do_ = 0;
  int usyp_min_ = 0;
  int zazn_ = -1;
  uint8_t zazn_sd_ = 0xFF;
  std::string komunikat_;
  lv_obj_t *l_zr_ = nullptr, *l_tyt_ = nullptr, *l_info_ = nullptr, *l_glos_ = nullptr;
  lv_obj_t *b_graj_ = nullptr, *b_radio_ = nullptr, *b_sd_ = nullptr, *b_usyp_ = nullptr, *b_los_ = nullptr;
  lv_obj_t *kat_ = nullptr, *kont_ = nullptr;
  lv_obj_t *w_st_[radio::LICZBA] = {};
  lv_obj_t *w_sd_[sdm::MAKS_NA_LISCIE] = {};

  void zapisz_() { pref_.save(&u); }
  void zacznij_() {
    chce_ = true;
    gral_ = false;
    komunikat_.clear();
    od_ms_ = proba_ms_ = esphome::millis();
  }
  void otworz_(const std::string &url) {
    if (wyj) wyj->set_volume(mp->volume);  // melodia mogła zostawić pełną głośność
    auto c = mp->make_call();
    c.set_media_url(url);
    c.perform();
    odswiez();
  }
  int nastepna_stacja_(int krok) {
    int m = 0;
    while (m < radio::LICZBA - 1 && radio::KOLEJNOSC[m] != u.stacja) m++;
    for (int n = 0; n < radio::LICZBA; n++) {
      m = ((m + krok) % radio::LICZBA + radio::LICZBA) % radio::LICZBA;
      const int i = radio::KOLEJNOSC[m];
      if (u.filtr < 0 || radio::STACJE[i].kat == u.filtr) return i;
    }
    return u.stacja;
  }

  static void u_kolor(lv_obj_t *o, uint32_t k) {
    if (o) lv_obj_set_style_text_color(o, barwa(k), 0);
  }
  static lv_obj_t *napis_(lv_obj_t *p, const lv_font_t *f, uint32_t kolor, lv_label_long_mode_t tryb) {
    lv_obj_t *l = u_napis(p, "", f, kolor);
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_long_mode(l, tryb);
    return l;
  }
  static lv_obj_t *przycisk_(lv_obj_t *r, const char *t, int dane, uint32_t kolor, const lv_font_t *f = &lv_font_montserrat_14) {
    lv_obj_t *b = u_przycisk(r, t, zdarzenie_, LV_EVENT_CLICKED, dane, kolor, f);
    lv_obj_set_width(b, 10);
    lv_obj_set_flex_grow(b, 1);
    return b;
  }
  lv_obj_t *wiersz_(lv_obj_t *p, const std::string &t, int dane) {
    lv_obj_t *b = lv_button_create(p);
    lv_obj_add_style(b, &st_btn, 0);
    lv_obj_set_size(b, lv_pct(100), 28);
    lv_obj_set_style_pad_hor(b, 8, 0);
    lv_obj_set_style_bg_color(b, barwa(0x1E2630), 0);
    lv_obj_set_style_bg_color(b, barwa(0x2C3846), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, barwa(0x4FC3F7), 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_label_set_text(l, t.c_str());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_add_event_cb(b, zdarzenie_, LV_EVENT_CLICKED, (void *) (intptr_t) dane);
    return b;
  }

  // pasek nad listą: kategorie stacji albo przyciski karty
  void buduj_kat_() {
    if (!kat_) return;
    lv_obj_clean(kat_);
    b_los_ = nullptr;
    if (u.tryb_sd) {
      b_los_ = przycisk_(kat_, "", K_LOSOWO, 0x2C3846, &lv_font_montserrat_12);
      przycisk_(kat_, LV_SYMBOL_REFRESH " Odswiez liste", K_ODSWIEZ, 0x2C3846, &lv_font_montserrat_12);
      return;
    }
    for (int nr = -1; nr < radio::LICZBA_KAT; nr++) {
      const int k = nr < 0 ? -1 : radio::KOLEJNOSC_KAT[nr];
      const std::string n = k < 0 ? std::string("Wszystkie") : pogoda::bez_ogonkow(radio::KATEGORIE[k]);
      lv_obj_t *b = u_przycisk(kat_, n.c_str(), zdarzenie_, LV_EVENT_CLICKED, K_KAT0 + 1 + k, k == u.filtr ? 0x1E88E5 : 0x2C3846,
                               &lv_font_montserrat_12);
      lv_obj_set_width(b, LV_SIZE_CONTENT);
      lv_obj_set_style_pad_hor(b, 8, 0);
    }
  }
  // lista stacji (wybrana kategoria) albo plików z karty
  void buduj_liste_() {
    if (kui.otwarty != E_RADIO || !kont_) return;
    lv_obj_clean(kont_);
    for (auto &w : w_st_) w = nullptr;
    for (auto &w : w_sd_) w = nullptr;
    zazn_ = -1;
    if (!u.tryb_sd) {
      for (int i : radio::KOLEJNOSC)
        if (u.filtr < 0 || radio::STACJE[i].kat == u.filtr) w_st_[i] = wiersz_(kont_, pogoda::bez_ogonkow(radio::STACJE[i].nazwa), K_STACJA0 + i);
      return;
    }
    const int ile = std::min((int) sdm::pliki.size(), sdm::MAKS_NA_LISCIE);
    if (ile == 0) {
      lv_obj_t *l = u_opis(kont_, sdm::karta() ? (sdm::skan_trwa ? TL("Szukam plikow MP3...") : "Na karcie nie ma plikow MP3. Wgraj je (moga byc w katalogach) i nacisnij Odswiez liste.")
                                              : "Brak karty SD. Wloz karte microSD (FAT32) z plikami MP3.");
      (void) l;
      return;
    }
    std::string ost = "\x01";
    for (int i = 0; i < ile; i++) {
      const std::string k = sdm::katalog(i);
      if (k != ost) {
        ost = k;
        lv_obj_t *h = u_napis(kont_, k.empty() ? TL("(glowny katalog)") : pogoda::bez_ogonkow(k).c_str(), &lv_font_montserrat_12, 0x8AB4F8);
        lv_obj_set_style_pad_top(h, 4, 0);
      }
      w_sd_[i] = wiersz_(kont_, pogoda::bez_ogonkow(sdm::nazwa(i)), K_PLIK0 + i);
    }
    if ((int) sdm::pliki.size() > ile)
      u_opis(kont_, esphome::str_sprintf("... i %d kolejnych (graja po kolei)", (int) sdm::pliki.size() - ile).c_str());
  }

  static void zdarzenie_(lv_event_t *e);
  void klik_(int d) {
    komunikat_.clear();
    if (d >= K_PLIK0) { graj_sd(d - K_PLIK0); return; }
    if (d >= K_STACJA0) { graj_stacje(d - K_STACJA0); return; }
    if (d >= K_KAT0) {
      u.filtr = d - K_KAT0 - 1;
      zapisz_();
      for (uint32_t i = 0; i < lv_obj_get_child_count(kat_); i++)
        lv_obj_set_style_bg_color(lv_obj_get_child(kat_, i), barwa((int) i - 1 == u.filtr ? 0x1E88E5 : 0x2C3846), 0);
      buduj_liste_();
      odswiez();
      return;
    }
    switch (d) {
      case K_POPRZ: przelacz(-1); return;
      case K_NAST: przelacz(1); return;
      case K_GRAJ: (chce_ || gra()) ? zatrzymaj() : wznow(); return;
      case K_CISZEJ: glosnosc(-1); return;
      case K_GLOSNIEJ: glosnosc(1); return;
      case K_TRYB_RADIO: case K_TRYB_SD:
        if ((d == K_TRYB_SD) != (bool) u.tryb_sd) {
          u.tryb_sd = d == K_TRYB_SD;
          zapisz_();
          if (chce_) wznow();  // gra dalej, ale z nowego źródła
          buduj_kat_();
          buduj_liste_();
          lv_obj_scroll_to_y(kui.lista, 0, LV_ANIM_OFF);
        }
        odswiez();
        return;
      case K_USYP: {
        static const int M[] = {0, 15, 30, 60, 90};
        int i = 0;
        while (i < 4 && M[i] != usyp_min_) i++;
        usyp_min_ = M[(i + 1) % 5];
        usyp_do_ = esphome::millis() + usyp_min_ * 60000u;
        odswiez();
        return;
      }
      case K_LOSOWO: u.losowo = !u.losowo; zapisz_(); odswiez(); return;
      case K_ODSWIEZ: sdm::skanuj(); buduj_liste_(); odswiez(); return;
      default: return;
    }
  }
};

inline Radio43 radio43;
inline void Radio43::zdarzenie_(lv_event_t *e) { radio43.klik_((int) (intptr_t) lv_event_get_user_data(e)); }

}  // namespace kolaj
