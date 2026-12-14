// EspTool - Radio internetowe: stacje, informacje o utworze, dziennik, bateria
//
// Stacje: tylko strumienie MP3 (dekoder ESPHome nie obsługuje AAC ani HLS).
// Kolejność MUSI być taka sama jak opcje listy "Stacja" w radio.yaml.
//
// Informacje o utworze (osobne zadanie w tle, nie przeszkadza w graniu):
//  - ICY: krótkie połączenie ze strumieniem z nagłówkiem Icy-MetaData,
//    odczyt pierwszego bloku metadanych (StreamTitle) i nagłówków icy-*
//    (nazwa stacji, jakość kbps, gatunek, opis) - działa dla większości stacji,
//  - RMF: serwis rmfon.pl (wykonawca, tytuł, płyta, rok, następny utwór),
//  - Eurozet: rds.eurozet.pl (wykonawca, tytuł, start, czas trwania).
#pragma once
#include <cstring>
#include <ctime>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include <array>
#include "lvgl.h"
#include "esphome/core/preferences.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace radio {

static const char *const TAG_META = "radio.meta";

enum Zrodlo { Z_ICY = 0, Z_RMF = 1, Z_EUROZET = 2 };

// Kategorie (kolejność = kolejność na liście "Wszystkie")
inline const char *const KATEGORIE[] = {"Pop", "Rock", "Dance", "Disco polo", "Złote lata",
                                        "Spokojne", "Informacje", "Regionalne", "Elektronika"};
inline constexpr int LICZBA_KAT = sizeof(KATEGORIE) / sizeof(KATEGORIE[0]);

struct Stacja {
  const char *nazwa;
  const char *url;
  int kat;
  Zrodlo zrodlo;
  const char *klucz;  // RMF: "radio5", Eurozet: "radiozet"
};

// Uwaga: nazwy muszą być takie same jak opcje listy "Stacja" w radio.yaml
inline const Stacja STACJE[] = {
    // Pop
    {"RMF FM", "http://31.192.216.8/rmf_fm", 0, Z_RMF, "radio5"},
    {"Radio ZET", "http://zet-net-01.cdn.eurozet.pl:8400/", 0, Z_EUROZET, "radiozet"},
    {"RMF MAXX", "https://rs103-krk-cyfronet.rmfstream.pl/rmf_maxxx", 0, Z_RMF, "radio6"},
    {"Eska Warszawa", "https://waw.ic.smcdn.pl/2380-1.mp3", 0, Z_ICY, ""},
    {"VOX FM", "http://ic2.smcdn.pl/3990-1.mp3", 0, Z_ICY, ""},
    {"Super FM", "http://stream.super.fm:8000/superfm.mp3", 0, Z_ICY, ""},
    {"ZET Same Hity", "https://zt.cdn.eurozet.pl/ZETHIT.mp3", 0, Z_ICY, ""},
    {"Meloradio", "https://ml02.cdn.eurozet.pl/mel-wro.mp3", 0, Z_ICY, ""},
    // Rock
    {"RMF Polski Rock", "http://195.150.20.9/rmf_polski_rock", 1, Z_ICY, ""},
    {"RMF Classic Rock", "https://rs201-krk.rmfstream.pl/rmf_classic_rock", 1, Z_ICY, ""},
    {"Antyradio", "https://an.cdn.eurozet.pl/ant-web.mp3", 1, Z_EUROZET, "antyradio"},
    {"Antyradio Made in Poland", "https://an04.cdn.eurozet.pl/ANTPOL.mp3", 1, Z_ICY, ""},
    {"Eska Rock", "http://n04-eu3.rcs.revma.com/1nnezw8qz7zuv", 1, Z_ICY, ""},
    {"ZET Pop Rock", "https://zt.cdn.eurozet.pl/ZETPRK.mp3", 1, Z_ICY, ""},
    {"Rockserwis.fm", "http://stream9.nadaje.com:8002/live", 1, Z_ICY, ""},
    {"Radio Afera", "http://radio.afera.com.pl/afera128.mp3", 1, Z_ICY, ""},
    // Dance
    {"RMF Dance", "https://rs202-krk.rmfstream.pl/rmf_dance", 2, Z_ICY, ""},
    {"RMF 4 Dance & RnB", "https://rs6-krk2.rmfstream.pl/rmf_4", 2, Z_ICY, ""},
    {"Planeta FM", "http://pl01.cdn.eurozet.pl/pla-net.mp3", 2, Z_ICY, ""},
    {"ZET Dance", "http://pl01.cdn.eurozet.pl/ZETDAN.mp3", 2, Z_ICY, ""},
    {"Radioparty House", "http://house.radioparty.pl:8010/", 2, Z_ICY, ""},
    {"Energy 2000", "http://energy2000.radioparty.pl:8005/", 2, Z_ICY, ""},
    // Disco polo
    {"RMF Disco Polo", "https://rs101-krk-cyfronet.rmfstream.pl/rmf_disco_polo", 3, Z_ICY, ""},
    {"Disco Party Disco Polo", "https://s1.slotex.pl/shoutcast/7432/stream?sid=1", 3, Z_ICY, ""},
    // Złote lata
    {"Złote Przeboje", "https://radiostream.pl/tuba8904-1.mp3", 4, Z_ICY, ""},
    {"RMF Gold", "https://rs102-krk-cyfronet.rmfstream.pl/rmf_gold", 4, Z_RMF, "radio15"},
    {"RMF 80s Disco", "https://rs102-krk-cyfronet.rmfstream.pl/rmf_80s_disco", 4, Z_RMF, "radio109"},
    {"ZET 90s", "https://zt02.cdn.eurozet.pl/ZET090.mp3", 4, Z_ICY, ""},
    {"ZET 2000", "https://zt04.cdn.eurozet.pl/ZET200.mp3", 4, Z_ICY, ""},
    {"Radio Plus", "https://pl02.cdn.eurozet.pl/plu-waw.mp3", 4, Z_ICY, ""},
    // Spokojne
    {"RMF Classic", "http://rmfstream1.interia.pl:8000/rmf_classic", 5, Z_RMF, "radio7"},
    {"RMF Muzyka Klasyczna", "https://rs101-krk-cyfronet.rmfstream.pl/rmf_muzyka_klasyczna", 5, Z_RMF, "radio86"},
    {"RMF Muzyka Filmowa", "http://31.192.216.4/rmf_muzyka_filmowa", 5, Z_ICY, ""},
    {"Chillizet", "https://ch.cdn.eurozet.pl/chi-net.mp3", 5, Z_ICY, ""},
    {"Chilli ZET Deep", "http://ch02.cdn.eurozet.pl/CHIDEP.mp3", 5, Z_ICY, ""},
    {"Chillout Radio", "http://panel.nadaje.com:9004/", 5, Z_ICY, ""},
    {"Jazzkultura", "http://stream.radio.co/s1136b59f3/listen", 5, Z_ICY, ""},
    {"Smooth Jazz", "https://bcast.vigormultimedia.com:48888/sjcompl320mp3", 5, Z_ICY, ""},
    // Informacje
    {"TOK FM", "http://stream30.radiostream.pl/tuba10-1.mp3", 6, Z_ICY, ""},
    {"RMF24", "http://rmfstream1.interia.pl/rmf_24", 6, Z_RMF, "radio190"},
    {"Nowy Świat", "https://stream.rcs.revma.com/ypqt40u0x1zuv", 6, Z_ICY, ""},
    {"Radio Wnet", "http://audio.radiownet.pl:8000/stream", 6, Z_ICY, ""},
    // Regionalne
    {"Radio Kraków", "http://stream3.nadaje.com:9116/radiokrakow", 7, Z_ICY, ""},
    {"Radio Gdańsk", "http://stream.task.gda.pl:8000/rg1", 7, Z_ICY, ""},
    {"Radio Szczecin", "http://stream4.nadaje.com:11986/prs", 7, Z_ICY, ""},
    {"Radio Wrocław", "http://stream4.nadaje.com:9240/prw", 7, Z_ICY, ""},
    {"Radio Katowice", "http://stream4.nadaje.com:9212/radiokatowice", 7, Z_ICY, ""},
    {"Radio Lublin", "https://streaming.radio.lublin.pl:8843/128k", 7, Z_ICY, ""},
    {"Radio Poznań", "http://stream4.nadaje.com:8578/poznan", 7, Z_ICY, ""},
    // Elektronika (techno, dubstep, drum & bass, trance, ambient) - na końcu listy,
    // żeby numery wcześniejszych stacji (i zapisane ulubione) się nie zmieniły
    {"Sunshine Live Techno", "http://stream.sunshine-live.de/techno/mp3-192/stream.sunshine-live.de/", 8, Z_ICY, ""},
    {"Techno.FM", "http://stream.techno.fm/radio.mp3", 8, Z_ICY, ""},
    {"Disco Party Club", "https://s3.slotex.pl/shoutcast/7354/stream", 8, Z_ICY, ""},
    {"SomaFM Dub Step Beyond", "https://ice4.somafm.com/dubstep-128-mp3", 8, Z_ICY, ""},
    {"UK Bass Radio", "https://www.ukbassradio.com/stream", 8, Z_ICY, ""},
    {"Bassdrive (drum & bass)", "http://chi2.bassdrive.net/", 8, Z_ICY, ""},
    {"Sunshine Live Drum & Bass", "http://stream.sunshine-live.de/dnb/mp3-192/stream.sunshine-live.de/", 8, Z_ICY, ""},
    {"RauteMusik Trance", "https://trance-high.rautemusik.fm/", 8, Z_ICY, ""},
    {"Frisky (progressive)", "http://stream2.friskyradio.com/frisky_mp3_hi", 8, Z_ICY, ""},
    {"SomaFM DEF CON", "https://ice4.somafm.com/defcon-128-mp3", 8, Z_ICY, ""},
    {"SomaFM Beat Blender", "https://ice4.somafm.com/beatblender-128-mp3", 8, Z_ICY, ""},
    {"SomaFM Groove Salad", "https://ice4.somafm.com/groovesalad-128-mp3", 8, Z_ICY, ""},
};
inline constexpr int LICZBA = sizeof(STACJE) / sizeof(STACJE[0]);
static_assert(LICZBA <= 64, "ulubione zapisywane w 64 bitach");

inline int popraw(int i) {
  if (i < 0) return LICZBA - 1;
  if (i >= LICZBA) return 0;
  return i;
}

inline uint32_t teraz_ms() { return (uint32_t) (esp_timer_get_time() / 1000); }

// =====================================================================
// Tekst: UTF-8, ucieczki JSON, kodowanie Windows-1250 z niektórych serwerów
// =====================================================================
inline void dodaj_utf8(std::string &o, uint32_t cp) {
  if (cp < 0x80) o += (char) cp;
  else if (cp < 0x800) { o += (char) (0xC0 | (cp >> 6)); o += (char) (0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) {
    o += (char) (0xE0 | (cp >> 12)); o += (char) (0x80 | ((cp >> 6) & 0x3F)); o += (char) (0x80 | (cp & 0x3F));
  } else {
    o += (char) (0xF0 | (cp >> 18)); o += (char) (0x80 | ((cp >> 12) & 0x3F));
    o += (char) (0x80 | ((cp >> 6) & 0x3F)); o += (char) (0x80 | (cp & 0x3F));
  }
}

inline bool poprawne_utf8(const std::string &s) {
  size_t i = 0, n = s.size();
  while (i < n) {
    unsigned char c = s[i];
    int k = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (k < 0 || i + k >= n + (k == 0 ? 1 : 0)) return false;
    for (int j = 1; j <= k; j++)
      if (i + j >= n || (((unsigned char) s[i + j]) >> 6) != 2) return false;
    i += k + 1;
  }
  return true;
}

// Windows-1250 -> UTF-8 (polskie litery; reszta znaków spoza ASCII jako '?')
inline std::string z_cp1250(const std::string &s) {
  static const struct { unsigned char b; uint16_t cp; } M[] = {
      {0xA5, 0x104}, {0xB9, 0x105}, {0xC6, 0x106}, {0xE6, 0x107}, {0xCA, 0x118}, {0xEA, 0x119},
      {0xA3, 0x141}, {0xB3, 0x142}, {0xD1, 0x143}, {0xF1, 0x144}, {0xD3, 0xD3}, {0xF3, 0xF3},
      {0x8C, 0x15A}, {0x9C, 0x15B}, {0x8F, 0x179}, {0x9F, 0x17A}, {0xAF, 0x17B}, {0xBF, 0x17C}};
  std::string o;
  for (unsigned char c : s) {
    if (c < 0x80) { o += (char) c; continue; }
    uint32_t cp = '?';
    for (auto &m : M)
      if (m.b == c) cp = m.cp;
    dodaj_utf8(o, cp);
  }
  return o;
}

inline std::string napraw_tekst(const std::string &s) { return poprawne_utf8(s) ? s : z_cp1250(s); }

// Rozwija ucieczki \uXXXX, \/, \", \\, \n (JSON i niektóre tytuły ICY)
inline std::string rozwin(const std::string &s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    char c = s[i];
    if (c != '\\' || i + 1 >= s.size()) { o += c; continue; }
    char d = s[++i];
    if (d == 'u' && i + 4 < s.size()) {
      uint32_t cp = strtoul(s.substr(i + 1, 4).c_str(), nullptr, 16);
      i += 4;
      if (cp >= 0xD800 && cp < 0xDC00 && i + 6 < s.size() && s[i + 1] == '\\' && s[i + 2] == 'u') {
        uint32_t lo = strtoul(s.substr(i + 3, 4).c_str(), nullptr, 16);
        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
        i += 6;
      }
      dodaj_utf8(o, cp);
    } else if (d == 'n' || d == 'r' || d == 't') o += ' ';
    else o += d;
  }
  return o;
}

inline std::string przytnij(std::string s) {
  while (s.size() >= 3 && (unsigned char) s[0] == 0xEF && (unsigned char) s[1] == 0xBB && (unsigned char) s[2] == 0xBF)
    s.erase(0, 3);  // znacznik BOM na początku tytułu
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
  return s.substr(i);
}

// Pola tekstowe/liczbowe obiektu JSON zaczynającego się od '{' na pozycji p
// (tylko pierwszy poziom; zagnieżdżone obiekty są pomijane, ale można je
// znaleźć osobno przez znajdz_obiekt).
inline std::string pole_json(const std::string &s, size_t p, const char *klucz) {
  if (p == std::string::npos || p >= s.size() || s[p] != '{') return "";
  int gl = 0;
  bool w_tekscie = false;
  std::string szukany = std::string("\"") + klucz + "\"";
  for (size_t i = p; i < s.size(); i++) {
    char c = s[i];
    if (w_tekscie) {
      if (c == '\\') i++;
      else if (c == '"') w_tekscie = false;
      continue;
    }
    if (c == '{') gl++;
    else if (c == '}') { if (--gl == 0) break; }
    else if (c == '"') {
      if (gl == 1 && s.compare(i, szukany.size(), szukany) == 0) {
        size_t j = i + szukany.size();
        while (j < s.size() && (s[j] == ' ' || s[j] == ':')) j++;
        if (j >= s.size()) return "";
        if (s[j] == '"') {
          size_t k = j + 1;
          while (k < s.size() && s[k] != '"') { if (s[k] == '\\') k++; k++; }
          return rozwin(s.substr(j + 1, k - j - 1));
        }
        size_t k = j;
        while (k < s.size() && s[k] != ',' && s[k] != '}') k++;
        return przytnij(s.substr(j, k - j));
      }
      w_tekscie = true;
    }
  }
  return "";
}

// Pozycja '{' obiektu pod kluczem (pierwsze wystąpienie po pozycji od)
inline size_t znajdz_obiekt(const std::string &s, const char *klucz, size_t od = 0) {
  std::string szukany = std::string("\"") + klucz + "\"";
  size_t i = s.find(szukany, od);
  if (i == std::string::npos) return i;
  i = s.find('{', i + szukany.size());
  return i;
}

// =====================================================================
// Informacje o utworze i stacji (wspólne dla zadania w tle i ekranu)
// =====================================================================
struct Meta {
  int stacja = -1;
  std::string tekst;       // co gra (jedna linia)
  std::string dodatki;     // np. płyta, rok
  std::string nastepny;    // RMF: następny utwór
  std::string icy_nazwa, icy_gatunek, icy_opis, icy_www;
  int kbps = 0;
  time_t start = 0;        // Eurozet: start utworu (czas lokalny)
  int dlugosc = 0;         // Eurozet: czas trwania [s]
  uint32_t zmiana_ms = 0;  // kiedy zmienił się tekst
  std::string zrodlo;      // skąd informacja
  std::string blad;        // ostatni błąd pobierania
};

inline std::mutex meta_mx;
inline Meta meta;
inline volatile uint32_t meta_wersja = 0;
inline volatile int akt_stacja = -1;
inline volatile bool akt_gra = false;

inline Meta kopia_meta() {
  std::lock_guard<std::mutex> l(meta_mx);
  return meta;
}

// Pobranie całej (małej) odpowiedzi HTTP do napisu
inline esp_err_t pobierz(const char *url, std::string &out, size_t max_bajtow) {
  esp_http_client_config_t cfg = {};
  cfg.url = url;
  cfg.timeout_ms = 8000;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.user_agent = "EspTool-radio";
  cfg.buffer_size = 2048;
  cfg.max_redirection_count = 5;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c) return ESP_FAIL;
  esp_err_t err = ESP_OK;
  for (int r = 0; r < 5; r++) {
    err = esp_http_client_open(c, 0);
    if (err != ESP_OK) break;
    esp_http_client_fetch_headers(c);
    int st = esp_http_client_get_status_code(c);
    if (st == 301 || st == 302 || st == 303 || st == 307 || st == 308) {
      esp_http_client_set_redirection(c);
      esp_http_client_close(c);
      continue;
    }
    if (st != 200) err = ESP_FAIL;
    break;
  }
  if (err == ESP_OK) {
    out.clear();
    char buf[1024];
    while (out.size() < max_bajtow) {
      int n = esp_http_client_read(c, buf, sizeof(buf));
      if (n <= 0) break;
      out.append(buf, n);
    }
  }
  esp_http_client_close(c);
  esp_http_client_cleanup(c);
  return err;
}

// Duża odpowiedź (np. rmfon.pl ~100 kB) czytana kawałkami: zatrzymujemy tylko
// obiekt JSON pod kluczem (np. "radio5":{...}), bez trzymania całości w pamięci.
inline esp_err_t pobierz_obiekt(const char *url, const char *klucz, std::string &out) {
  out.clear();
  esp_http_client_config_t cfg = {};
  cfg.url = url;
  cfg.timeout_ms = 8000;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.user_agent = "EspTool-radio";
  cfg.buffer_size = 2048;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c) return ESP_FAIL;
  esp_err_t err = ESP_OK;
  for (int r = 0; r < 5; r++) {
    err = esp_http_client_open(c, 0);
    if (err != ESP_OK) break;
    esp_http_client_fetch_headers(c);
    int st = esp_http_client_get_status_code(c);
    if (st == 301 || st == 302 || st == 303 || st == 307 || st == 308) {
      esp_http_client_set_redirection(c);
      esp_http_client_close(c);
      continue;
    }
    if (st != 200) err = ESP_FAIL;
    break;
  }
  if (err == ESP_OK) {
    std::string szukany = std::string("\"") + klucz + "\"";
    std::string okno;          // ogon poprzedniego kawałka + bieżący (szukanie klucza)
    bool mam = false, w_tekscie = false, ucieczka = false;
    int gl = 0;
    char buf[1024];
    bool koniec = false;
    while (!koniec) {
      int n = esp_http_client_read(c, buf, sizeof(buf));
      if (n <= 0) break;
      int i = 0;
      if (!mam) {
        okno.append(buf, n);
        size_t k = okno.find(szukany);
        if (k == std::string::npos) {
          if (okno.size() > 64) okno.erase(0, okno.size() - 64);
          continue;
        }
        size_t b = okno.find('{', k + szukany.size());
        if (b == std::string::npos) {  // nawias w następnym kawałku
          okno.erase(0, k);
          continue;
        }
        mam = true;
        std::string reszta = okno.substr(b);
        okno.clear();
        // przetwarzamy resztę tego kawałka znak po znaku poniżej
        for (char ch : reszta) {
          out += ch;
          if (w_tekscie) { if (ucieczka) ucieczka = false; else if (ch == '\\') ucieczka = true; else if (ch == '"') w_tekscie = false; }
          else if (ch == '"') w_tekscie = true;
          else if (ch == '{') gl++;
          else if (ch == '}' && --gl == 0) { koniec = true; break; }
        }
        continue;
      }
      for (; i < n && !koniec; i++) {
        char ch = buf[i];
        out += ch;
        if (w_tekscie) { if (ucieczka) ucieczka = false; else if (ch == '\\') ucieczka = true; else if (ch == '"') w_tekscie = false; }
        else if (ch == '"') w_tekscie = true;
        else if (ch == '{') gl++;
        else if (ch == '}' && --gl == 0) koniec = true;
      }
      if (out.size() > 16000) break;  // zabezpieczenie
    }
    if (!koniec) { out.clear(); err = ESP_FAIL; }
  }
  esp_http_client_close(c);
  esp_http_client_cleanup(c);
  return err;
}

struct IcyNaglowki {
  int metaint = 0;
  int br = 0;
  std::string nazwa, gatunek, opis, www;
};

inline esp_err_t icy_zdarzenie(esp_http_client_event_t *e) {
  if (e->event_id != HTTP_EVENT_ON_HEADER || !e->user_data) return ESP_OK;
  auto *h = (IcyNaglowki *) e->user_data;
  const char *k = e->header_key, *v = e->header_value;
  if (!strcasecmp(k, "icy-metaint")) h->metaint = atoi(v);
  else if (!strcasecmp(k, "icy-br")) h->br = atoi(v);
  else if (!strcasecmp(k, "icy-name")) h->nazwa = v;
  else if (!strcasecmp(k, "icy-genre")) h->gatunek = v;
  else if (!strcasecmp(k, "icy-description")) h->opis = v;
  else if (!strcasecmp(k, "icy-url")) h->www = v;
  return ESP_OK;
}

// Odczyt tytułu ze strumienia (pierwszy blok metadanych ICY)
inline bool pobierz_icy(const char *url, IcyNaglowki &h, std::string &tytul, std::string &blad) {
  esp_http_client_config_t cfg = {};
  cfg.url = url;
  cfg.timeout_ms = 8000;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.user_agent = "EspTool-radio";
  cfg.buffer_size = 2048;
  cfg.event_handler = icy_zdarzenie;
  cfg.user_data = &h;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c) { blad = "brak pamieci"; return false; }
  esp_http_client_set_header(c, "Icy-MetaData", "1");
  bool ok = false;
  for (int r = 0; r < 5; r++) {
    if (esp_http_client_open(c, 0) != ESP_OK) { blad = "brak polaczenia"; break; }
    esp_http_client_fetch_headers(c);
    int st = esp_http_client_get_status_code(c);
    if (st == 301 || st == 302 || st == 303 || st == 307 || st == 308) {
      esp_http_client_set_redirection(c);
      esp_http_client_close(c);
      continue;
    }
    if (st != 200) { blad = "HTTP " + std::to_string(st); break; }
    ok = true;
    break;
  }
  if (ok && (h.metaint <= 0 || h.metaint > 65536)) {
    ok = false;
    blad = "stacja nie podaje tytulow";
  }
  if (ok) {
    // pomijamy dźwięk do pierwszego bloku metadanych
    char buf[1024];
    int zostalo = h.metaint;
    while (zostalo > 0) {
      int n = esp_http_client_read(c, buf, zostalo < (int) sizeof(buf) ? zostalo : (int) sizeof(buf));
      if (n <= 0) { ok = false; blad = "przerwany strumien"; break; }
      zostalo -= n;
    }
    unsigned char dl = 0;
    if (ok && esp_http_client_read(c, (char *) &dl, 1) != 1) { ok = false; blad = "przerwany strumien"; }
    if (ok) {
      std::string m;
      int ile = dl * 16;
      while ((int) m.size() < ile) {
        int n = esp_http_client_read(c, buf, std::min((int) sizeof(buf), ile - (int) m.size()));
        if (n <= 0) break;
        m.append(buf, n);
      }
      tytul.clear();
      size_t a = m.find("StreamTitle='");
      if (a != std::string::npos) {
        a += 13;
        size_t b = m.find("';", a);
        if (b == std::string::npos) b = m.find('\'', a);
        if (b != std::string::npos) tytul = przytnij(rozwin(napraw_tekst(m.substr(a, b - a))));
      }
    }
  }
  esp_http_client_close(c);
  esp_http_client_cleanup(c);
  return ok;
}

// "VOX FM: Wykonawca - Tytuł" -> bez przedrostka z nazwą stacji
inline std::string bez_przedrostka(const std::string &t) {
  size_t d = t.find(": ");
  if (d != std::string::npos && d < 26 && t.find(" - ") > d) return t.substr(d + 2);
  return t;
}

inline time_t czas_lokalny(const std::string &s) {  // "2026-12-13 20:04:24"
  struct tm t = {};
  if (sscanf(s.c_str(), "%d-%d-%d %d:%d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min,
             &t.tm_sec) != 6)
    return 0;
  t.tm_year -= 1900;
  t.tm_mon -= 1;
  t.tm_isdst = -1;
  return mktime(&t);
}

inline void ustaw_tekst(Meta &m, const std::string &t) {
  if (t != m.tekst) {
    m.tekst = t;
    m.zmiana_ms = teraz_ms();
  }
}

// =====================================================================
// Pogoda z internetu (open-meteo.com, bez klucza): temperatura, wilgotność,
// opis, min/max dziś. Miejsce ustawiane w panelu WWW (szerokość/długość).
// =====================================================================
struct Pogoda {
  bool ok = false;
  float temp = NAN, wilg = NAN, tmin = NAN, tmax = NAN;
  int kod = -1;
  uint32_t czas_ms = 0;
  std::string blad;
};
inline std::mutex pogoda_mx;
inline Pogoda pogoda;
inline volatile float szer = 52.23f, dlug = 21.01f;
inline volatile bool pogoda_wl = true, pogoda_teraz = false;

inline Pogoda kopia_pogody() {
  std::lock_guard<std::mutex> l(pogoda_mx);
  return pogoda;
}

inline const char *opis_pogody(int k) {
  if (k == 0) return "Bezchmurnie";
  if (k == 1) return "Przewaznie slonecznie";
  if (k == 2) return "Czesciowe zachmurzenie";
  if (k == 3) return "Pochmurno";
  if (k == 45 || k == 48) return "Mgla";
  if (k >= 51 && k <= 57) return "Mzawka";
  if (k >= 61 && k <= 67) return "Deszcz";
  if (k >= 71 && k <= 77) return "Snieg";
  if (k >= 80 && k <= 82) return "Przelotny deszcz";
  if (k == 85 || k == 86) return "Przelotny snieg";
  if (k >= 95) return "Burza";
  return "";
}

inline float liczba_json(const std::string &s, size_t p, const char *klucz) {
  std::string v = pole_json(s, p, klucz);
  size_t a = v.find_first_of("-0123456789");
  if (a == std::string::npos) return NAN;
  return strtof(v.c_str() + a, nullptr);
}

inline void odswiez_pogode() {
  static uint32_t ost = 0;
  uint32_t t = teraz_ms();
  if (!pogoda_wl) return;
  if (!pogoda_teraz && ost != 0 && t - ost < 15u * 60u * 1000u) return;
  if (!pogoda_teraz && ost == 0 && t < 20000) return;  // po starcie poczekaj na Wi-Fi
  pogoda_teraz = false;
  ost = t;
  char url[300];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f"
           "&current=temperature_2m,relative_humidity_2m,weather_code"
           "&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1",
           (double) szer, (double) dlug);
  std::string b;
  esp_err_t e = pobierz(url, b, 6000);
  Pogoda w;
  w.czas_ms = t;
  size_t c = e == ESP_OK ? znajdz_obiekt(b, "current") : std::string::npos;
  if (c != std::string::npos) {
    w.temp = liczba_json(b, c, "temperature_2m");
    w.wilg = liczba_json(b, c, "relative_humidity_2m");
    float k = liczba_json(b, c, "weather_code");
    w.kod = k == k ? (int) k : -1;
    size_t d = znajdz_obiekt(b, "daily");
    if (d != std::string::npos) {
      w.tmax = liczba_json(b, d, "temperature_2m_max");
      w.tmin = liczba_json(b, d, "temperature_2m_min");
    }
    w.ok = w.temp == w.temp;
  }
  if (!w.ok) {
    w.blad = "brak danych pogody";
    if (e != ESP_OK) ost = t - 14u * 60u * 1000u;  // błąd sieci: spróbuj za minutę
  }
  std::lock_guard<std::mutex> l(pogoda_mx);
  if (!w.ok && pogoda.ok) { pogoda.blad = w.blad; return; }  // zostaw ostatnie dobre dane
  pogoda = w;
}

// =====================================================================
// Budziki: 4 budziki (godzina, dni tygodnia, stacja)
// =====================================================================
struct Budzik {
  uint8_t wl = 0;
  uint8_t h = 7;
  uint8_t m = 0;
  uint8_t dni = 0x1F;  // bit 0 = pn ... bit 6 = nd; 0 = jednorazowo
  int16_t stacja = 0;
};
inline constexpr int LICZBA_BUD = 4;
using Budziki = std::array<Budzik, LICZBA_BUD>;
inline Budziki budziki_tab;
inline Budziki bud_zapisane;
inline esphome::ESPPreferenceObject bud_pref;

inline const char *const DNI_KROTKO[] = {"pn", "wt", "śr", "cz", "pt", "sb", "nd"};
inline const char *const DNI_PELNE[] = {"poniedziałek", "wtorek", "środa", "czwartek",
                                        "piątek", "sobota", "niedziela"};
inline const char *const MIESIACE[] = {"stycznia", "lutego", "marca", "kwietnia", "maja", "czerwca", "lipca",
                                       "sierpnia", "września", "października", "listopada", "grudnia"};

// dzień tygodnia 0 = pn ... 6 = nd (z ESPTime: 1 = niedziela ... 7 = sobota)
inline int dzien_pn(int day_of_week) { return (day_of_week + 5) % 7; }

// Najniższa / najwyższa temperatura od północy (czujniki DHT na stronie zegara)
struct MinMax {
  float mn = NAN, mx = NAN;
  int dzien = -1;
  void dodaj(float v, int d) {
    if (std::isnan(v)) return;
    if (d != dzien) { dzien = d; mn = mx = v; return; }
    if (v < mn) mn = v;
    if (v > mx) mx = v;
  }
};
inline MinMax mm_dom1, mm_dom2;

// Najbliższy budzik: minuty do dzwonienia (-1 gdy brak), numer budzika, dzień (0 = pn)
inline int nastepny_budzik(const Budziki &b, int dzien, int minuta_dnia, int *nr, int *dzien_bud) {
  int najl = -1;
  for (int i = 0; i < LICZBA_BUD; i++) {
    if (!b[i].wl) continue;
    int t = b[i].h * 60 + b[i].m;
    for (int d = 0; d <= 7; d++) {
      int dz = (dzien + d) % 7;
      if (d == 0 && t <= minuta_dnia) continue;
      if (b[i].dni != 0 && !((b[i].dni >> dz) & 1)) continue;
      int za = d * 1440 + t - minuta_dnia;
      if (najl < 0 || za < najl) {
        najl = za;
        if (nr) *nr = i;
        if (dzien_bud) *dzien_bud = dz;
      }
      break;
    }
  }
  return najl;
}

// Minuty do najbliższego dzwonienia jednego budzika (-1 gdy wyłączony)
inline int za_ile_budzik(const Budzik &b, int dzien, int minuta_dnia, int *dzien_bud) {
  Budziki t{};
  t[0] = b;
  int nr = 0;
  return nastepny_budzik(t, dzien, minuta_dnia, &nr, dzien_bud);
}

inline std::string opis_dni(uint8_t dni) {
  if (dni == 0) return "jednorazowo";
  if (dni == 0x7F) return "codziennie";
  if (dni == 0x1F) return "pn-pt";
  if (dni == 0x60) return "weekend";
  std::string o;
  for (int i = 0; i < 7; i++)
    if ((dni >> i) & 1) o += std::string(o.empty() ? "" : ", ") + DNI_KROTKO[i];
  return o;
}

// Zadanie w tle: co 20-30 s odświeża informacje dla grającej stacji
inline void zadanie_meta(void *) {
  int ost = -1;
  uint32_t ost_icy = 0, ost_api = 0;
  std::string bufor;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    odswiez_pogode();
    int s = akt_stacja;
    if (!akt_gra || s < 0 || s >= LICZBA) continue;
    if (s != ost) {
      ost = s;
      ost_icy = ost_api = 0;
      {
        std::lock_guard<std::mutex> l(meta_mx);
        meta = Meta();
        meta.stacja = s;
        meta.zmiana_ms = teraz_ms();
      }
      meta_wersja++;
      vTaskDelay(pdMS_TO_TICKS(2500));  // najpierw niech ruszy dźwięk
      if (akt_stacja != s) continue;
    }
    const Stacja &st = STACJE[s];
    uint32_t t = teraz_ms();
    bool zmiana = false;

    if (ost_icy == 0 || t - ost_icy > (st.zrodlo == Z_ICY ? 20000u : 120000u)) {
      ost_icy = t;
      IcyNaglowki h;
      std::string tytul, blad;
      bool ok = pobierz_icy(st.url, h, tytul, blad);
      std::lock_guard<std::mutex> l(meta_mx);
      if (meta.stacja != s) continue;
      if (!h.nazwa.empty()) meta.icy_nazwa = napraw_tekst(h.nazwa);
      if (!h.gatunek.empty()) meta.icy_gatunek = napraw_tekst(h.gatunek);
      if (!h.opis.empty()) meta.icy_opis = napraw_tekst(h.opis);
      if (!h.www.empty()) meta.icy_www = h.www;
      if (h.br > 0) meta.kbps = h.br;
      if (st.zrodlo == Z_ICY) {
        meta.zrodlo = "strumien (ICY)";
        if (ok && !tytul.empty()) ustaw_tekst(meta, bez_przedrostka(tytul));
        meta.blad = ok ? (tytul.empty() ? "stacja nie podaje tytulu" : "") : blad;
      }
      zmiana = true;
    }

    if (st.zrodlo == Z_RMF && (ost_api == 0 || t - ost_api > 30000)) {
      ost_api = t;
      esp_err_t e = pobierz_obiekt("https://www.rmfon.pl/stacje/ajax_playing_main.txt", st.klucz, bufor);
      std::lock_guard<std::mutex> l(meta_mx);
      if (meta.stacja != s) continue;
      meta.zrodlo = "rmfon.pl";
      size_t p = e == ESP_OK && !bufor.empty() ? 0 : std::string::npos;
      if (p != std::string::npos) {
        std::string w = pole_json(bufor, p, "name"), u = pole_json(bufor, p, "utwor");
        std::string pl = pole_json(bufor, p, "plyta"), rok = pole_json(bufor, p, "rok");
        ustaw_tekst(meta, w.empty() ? u : (u.empty() ? w : w + " - " + u));
        meta.dodatki = pl.empty() ? "" : ("Plyta: " + pl + (rok.empty() || rok == "0" ? "" : " (" + rok + ")"));
        size_t n = znajdz_obiekt(bufor, "next", p);
        meta.nastepny = "";
        if (n != std::string::npos) {
          std::string nw = pole_json(bufor, n, "name"), nu = pole_json(bufor, n, "utwor");
          if (!nu.empty()) meta.nastepny = nw.empty() ? nu : nw + " - " + nu;
        }
        meta.blad = "";
      } else {
        meta.blad = "brak danych z rmfon.pl";
      }
      bufor.clear();
      bufor.shrink_to_fit();
      zmiana = true;
    }

    if (st.zrodlo == Z_EUROZET && (ost_api == 0 || t - ost_api > 20000)) {
      ost_api = t;
      std::string url = std::string("https://rds.eurozet.pl/reader/var/") + st.klucz + ".json";
      esp_err_t e = pobierz(url.c_str(), bufor, 8000);
      std::lock_guard<std::mutex> l(meta_mx);
      if (meta.stacja != s) continue;
      meta.zrodlo = "rds.eurozet.pl";
      size_t p = e == ESP_OK ? znajdz_obiekt(bufor, "now") : std::string::npos;
      if (p != std::string::npos) {
        std::string w = pole_json(bufor, p, "artist"), u = pole_json(bufor, p, "title");
        ustaw_tekst(meta, w.empty() ? u : (u.empty() ? w : w + " - " + u));
        meta.start = czas_lokalny(pole_json(bufor, p, "startDate"));
        std::string d = pole_json(bufor, p, "duration");
        meta.dlugosc = (!d.empty() && d.find('-') == std::string::npos) ? atoi(d.c_str()) : 0;
        meta.blad = "";
      } else {
        meta.blad = "brak danych z rds.eurozet.pl";
      }
      bufor.clear();
      zmiana = true;
    }
    if (zmiana) meta_wersja++;
  }
}

inline void uruchom_meta() {
  static bool jest = false;
  if (jest) return;
  jest = true;
  xTaskCreatePinnedToCore(zadanie_meta, "radio_meta", 16384, nullptr, 2, nullptr, 0);
}

// =====================================================================
// Historia utworów i dziennik zdarzeń (w pamięci)
// =====================================================================
struct Wpis {
  time_t t;
  int poziom;  // 0 info, 1 ok, 2 uwaga, 3 alarm
  std::string tekst;
};
enum { K_INFO = 0, K_OK = 1, K_UWAGA = 2, K_ALARM = 3 };

inline std::vector<Wpis> dziennik;
inline std::vector<Wpis> utwory;
inline uint32_t dziennik_nowy = 0;

inline void dopisz(std::vector<Wpis> &v, size_t max, time_t t, int p, const std::string &txt) {
  v.push_back({t, p, txt});
  if (v.size() > max) v.erase(v.begin());
}

inline void loguj(int poziom, const std::string &txt, time_t t) {
  static const char *P[] = {"I", "OK", "UWAGA", "ALARM"};
  ESP_LOGI("dziennik", "[%s] %s", P[poziom & 3], txt.c_str());
  dopisz(dziennik, 150, t, poziom, txt);
  dziennik_nowy++;
}

inline std::string godz(time_t t, bool z_data) {
  if (t < 1600000000) return "--:--";
  struct tm tm;
  localtime_r(&t, &tm);
  char b[24];
  if (z_data) snprintf(b, sizeof(b), "%02d.%02d %02d:%02d", tm.tm_mday, tm.tm_mon + 1, tm.tm_hour, tm.tm_min);
  else snprintf(b, sizeof(b), "%02d:%02d", tm.tm_hour, tm.tm_min);
  return b;
}

// Tekst dla etykiety z kolorami (recolor: #RRGGBB tekst#), najnowsze na górze
inline std::string tekst_dziennika() {
  static const char *KOL[] = {"#C8D0D8 ", "#4CD964 ", "#FFD166 ", "#FF5050 "};
  std::string o;
  for (int i = (int) dziennik.size() - 1; i >= 0; i--) {
    auto &w = dziennik[i];
    std::string t = w.tekst;
    for (auto &c : t)
      if (c == '#') c = '-';
    o += "#8A949E " + godz(w.t, true) + "#  " + KOL[w.poziom & 3] + t + "#\n";
  }
  return o.empty() ? std::string("Brak wpisow") : o;
}

inline std::string tekst_utworow() {
  std::string o;
  for (int i = (int) utwory.size() - 1; i >= 0; i--) {
    auto &w = utwory[i];
    std::string t = w.tekst;
    for (auto &c : t)
      if (c == '#') c = '-';
    const char *zr = w.poziom >= 0 && w.poziom < LICZBA ? STACJE[w.poziom].nazwa : "Karta SD";
    o += "#8AB4F8 " + godz(w.t, false) + "  " + zr + "#\n" + t + "\n\n";
  }
  return o.empty() ? std::string("Tu pojawia sie grane utwory (gdy stacja podaje tytuly).") : o;
}

// =====================================================================
// Lista stacji na ekranie (LVGL): kategorie, ulubione (gwiazdka)
// =====================================================================
// filtr: -2 = ulubione, -1 = wszystkie, 0..LICZBA_KAT-1 = kategoria
inline int filtr = -1;
inline uint64_t ulubione = 0;
inline std::function<void(int)> wybrano;
inline std::function<void()> zmieniono;  // zapis ulubionych / filtra
inline const lv_font_t *czcionka_listy = &lv_font_montserrat_16;
inline const lv_font_t *czcionka_mala = &lv_font_montserrat_14;
inline const lv_font_t *czcionka_ikon = nullptr;
inline lv_obj_t *wiersze[LICZBA] = {};
inline lv_obj_t *gwiazdki[LICZBA] = {};
inline lv_obj_t *naglowki[LICZBA_KAT] = {};
inline lv_obj_t *chipy[LICZBA_KAT + 3] = {};  // [0] ulubione, [1] wszystkie, [2..] kategorie, [ost.] karta SD
inline std::function<void()> otworz_sd;  // przycisk "Karta SD" na pasku kategorii
inline lv_obj_t *pusto = nullptr;
inline lv_obj_t *lista_obj = nullptr;
inline int wybrana = 0;  // stacja wybrana w radiu (do przewinięcia listy)

#define GWIAZDKA "\U000F04CE"
#define GWIAZDKA_PUSTA "\U000F04D2"

inline bool ulubiona(int i) { return (ulubione >> i) & 1ULL; }
inline bool widoczna(int i) {
  if (filtr == -2) return ulubiona(i);
  if (filtr == -1) return true;
  return STACJE[i].kat == filtr;
}

inline void rysuj_gwiazdke(int i) {
  if (!gwiazdki[i]) return;
  lv_obj_t *l = lv_obj_get_child(gwiazdki[i], 0);
  lv_label_set_text(l, ulubiona(i) ? GWIAZDKA : GWIAZDKA_PUSTA);
  lv_obj_set_style_text_color(l, lv_color_hex(ulubiona(i) ? 0xFFD166 : 0x56606B), 0);
}

inline void zastosuj_filtr() {
  int ile = 0;
  for (int i = 0; i < LICZBA; i++) {
    if (!wiersze[i]) continue;
    bool w = widoczna(i);
    if (w) { lv_obj_remove_flag(wiersze[i], LV_OBJ_FLAG_HIDDEN); ile++; }
    else lv_obj_add_flag(wiersze[i], LV_OBJ_FLAG_HIDDEN);
  }
  for (int k = 0; k < LICZBA_KAT; k++)
    if (naglowki[k]) {
      if (filtr == -1) lv_obj_remove_flag(naglowki[k], LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(naglowki[k], LV_OBJ_FLAG_HIDDEN);
    }
  if (pusto) {
    if (ile == 0) lv_obj_remove_flag(pusto, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(pusto, LV_OBJ_FLAG_HIDDEN);
  }
  for (int c = 0; c < LICZBA_KAT + 2; c++) {  // (karta SD bez podświetlenia)
    if (!chipy[c]) continue;
    bool akt = (c == 0 && filtr == -2) || (c == 1 && filtr == -1) || (c >= 2 && filtr == c - 2);
    lv_obj_set_style_bg_color(chipy[c], lv_color_hex(akt ? 0x1E88E5 : 0x1E2630), 0);
  }
}

// Następna / poprzednia stacja w obrębie bieżącego filtra
inline int nastepna(int akt, int krok) {
  int i = akt;
  for (int n = 0; n < LICZBA; n++) {
    i = popraw(i + krok);
    if (widoczna(i)) return i;
  }
  return popraw(akt + krok);  // filtr pusty (np. brak ulubionych)
}

inline void klik_cb(lv_event_t *e) {
  int i = (int) (intptr_t) lv_event_get_user_data(e);
  if (wybrano) wybrano(i);
}

inline void gwiazdka_cb(lv_event_t *e) {
  int i = (int) (intptr_t) lv_event_get_user_data(e);
  ulubione ^= (1ULL << i);
  rysuj_gwiazdke(i);
  if (filtr == -2) zastosuj_filtr();
  if (zmieniono) zmieniono();
}

inline void chip_cb(lv_event_t *e) {
  int c = (int) (intptr_t) lv_event_get_user_data(e);
  if (c == LICZBA_KAT + 2) {
    if (otworz_sd) otworz_sd();
    return;
  }
  filtr = c == 0 ? -2 : c == 1 ? -1 : c - 2;
  zastosuj_filtr();
  // lista od góry albo od grającej stacji, jeśli jest w tej kategorii
  if (lista_obj) {
    lv_obj_update_layout(lista_obj);
    if (wybrana >= 0 && wybrana < LICZBA && widoczna(wybrana) && wiersze[wybrana])
      lv_obj_scroll_to_view(wiersze[wybrana], LV_ANIM_OFF);
    else
      lv_obj_scroll_to_y(lista_obj, 0, LV_ANIM_OFF);
  }
  if (zmieniono) zmieniono();
}

inline lv_obj_t *nowy_chip(lv_obj_t *rzad, int c, const char *tekst, bool gwiazda) {
  lv_obj_t *b = lv_button_create(rzad);
  lv_obj_set_size(b, LV_SIZE_CONTENT, lv_pct(100));
  lv_obj_set_style_pad_hor(b, 10, 0);
  lv_obj_set_style_pad_ver(b, 0, 0);
  lv_obj_set_style_radius(b, 14, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_bg_color(b, lv_color_hex(0x1E2630), 0);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(b, 4, 0);
  if (gwiazda && czcionka_ikon) {
    lv_obj_t *g = lv_label_create(b);
    lv_label_set_text(g, GWIAZDKA);
    lv_obj_set_style_text_font(g, czcionka_ikon, 0);
    lv_obj_set_style_text_color(g, lv_color_hex(0xFFD166), 0);
  }
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, tekst);
  lv_obj_set_style_text_font(l, czcionka_mala, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
  lv_obj_add_event_cb(b, chip_cb, LV_EVENT_CLICKED, (void *) (intptr_t) c);
  chipy[c] = b;
  return b;
}

inline void utworz_kategorie(lv_obj_t *rzad) {
  nowy_chip(rzad, 0, "Ulubione", true);
  nowy_chip(rzad, 1, "Wszystkie", false);
  for (int k = 0; k < LICZBA_KAT; k++) nowy_chip(rzad, k + 2, KATEGORIE[k], false);
  lv_obj_t *sd = nowy_chip(rzad, LICZBA_KAT + 2, "Karta SD", false);
  lv_obj_set_style_bg_color(sd, lv_color_hex(0x37474F), 0);
}

inline void utworz_liste(lv_obj_t *lista) {
  lista_obj = lista;
  pusto = lv_label_create(lista);
  lv_obj_set_width(pusto, lv_pct(100));
  lv_label_set_long_mode(pusto, LV_LABEL_LONG_WRAP);
  lv_label_set_text(pusto, "Brak ulubionych stacji.\nDotknij gwiazdki przy stacji w zakładce Wszystkie.");
  lv_obj_set_style_text_font(pusto, czcionka_mala, 0);
  lv_obj_set_style_text_color(pusto, lv_color_hex(0x8A949E), 0);
  int kat = -1;
  for (int i = 0; i < LICZBA; i++) {
    if (STACJE[i].kat != kat) {
      kat = STACJE[i].kat;
      lv_obj_t *h = lv_label_create(lista);
      lv_label_set_text(h, KATEGORIE[kat]);
      lv_obj_set_style_text_font(h, czcionka_mala, 0);
      lv_obj_set_style_text_color(h, lv_color_hex(0x8AB4F8), 0);
      lv_obj_set_style_pad_top(h, 4, 0);
      naglowki[kat] = h;
    }
    lv_obj_t *b = lv_button_create(lista);
    lv_obj_set_width(b, lv_pct(100));
    lv_obj_set_height(b, 42);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_left(b, 10, 0);
    lv_obj_set_style_pad_right(b, 0, 0);
    lv_obj_set_style_pad_ver(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1E2630), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2C3846), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, lv_color_hex(0x4FC3F7), 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, STACJE[i].nazwa);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_flex_grow(l, 1);
    lv_obj_set_style_text_font(l, czcionka_listy, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_obj_add_event_cb(b, klik_cb, LV_EVENT_CLICKED, (void *) (intptr_t) i);
    // gwiazdka (ulubione) - osobny przycisk po prawej
    lv_obj_t *g = lv_button_create(b);
    lv_obj_set_size(g, 46, lv_pct(100));
    lv_obj_set_style_bg_opa(g, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(g, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(g, lv_color_hex(0x37474F), LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(g, 0, 0);
    lv_obj_set_style_pad_all(g, 0, 0);
    lv_obj_t *gl = lv_label_create(g);
    lv_obj_center(gl);
    if (czcionka_ikon) lv_obj_set_style_text_font(gl, czcionka_ikon, 0);
    lv_obj_add_event_cb(g, gwiazdka_cb, LV_EVENT_CLICKED, (void *) (intptr_t) i);
    wiersze[i] = b;
    gwiazdki[i] = g;
    rysuj_gwiazdke(i);
  }
  zastosuj_filtr();
}

inline void zaznacz(int akt, bool przewin) {
  wybrana = akt;
  for (int i = 0; i < LICZBA; i++) {
    if (!wiersze[i]) continue;
    lv_obj_set_style_border_width(wiersze[i], i == akt ? 2 : 0, 0);
  }
  if (przewin && akt >= 0 && akt < LICZBA && wiersze[akt] && !lv_obj_has_flag(wiersze[akt], LV_OBJ_FLAG_HIDDEN))
    lv_obj_scroll_to_view(wiersze[akt], LV_ANIM_ON);
}

inline std::string mm_ss(int s) {
  if (s < 0) s = 0;
  char b[16];
  if (s >= 3600) snprintf(b, sizeof(b), "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
  else snprintf(b, sizeof(b), "%d:%02d", s / 60, s % 60);
  return b;
}

inline std::string godz_min(uint32_t s) {
  char b[24];
  if (s >= 3600) snprintf(b, sizeof(b), "%u h %02u min", (unsigned) (s / 3600), (unsigned) ((s / 60) % 60));
  else snprintf(b, sizeof(b), "%u min", (unsigned) (s / 60));
  return b;
}

// =====================================================================
// Bateria: wykrywanie ładowania i szacowanie czasu pracy
// =====================================================================
// Próbka co 30 s, okno 10 próbek (5 min):
//  - skok w górę o >= 0,10 V względem minimum z okna (podłączenie ładowarki
//    daje ok. +0,3-0,4 V na pomiarze) -> ładowanie,
//  - albo powolny wzrost o >= 0,05 V przez pełne okno (5 min) -> ładowanie,
//  - nagły spadek o >= 60 mV (odłączenie ładowarki) -> koniec ładowania od razu
//    i 2 min przerwy (napięcie po odłączeniu najpierw spada, potem lekko odbija
//    w górę - to nie jest ładowanie),
//  - 5 min bez wzrostu -> nie ładuje (np. pełna).
struct Ladowanie {
  static constexpr int N = 10;
  float v[N];
  int n = 0, poz = 0;
  bool laduje = false;
  float ostatnie = NAN;
  uint32_t laduje_od_ms = 0;
  int przerwa = 0;  // ile próbek jeszcze nie wykrywać ładowania

  void probka(float x) {
    if (x != x || x < 2.5f) {
      laduje = false;
      n = 0;
      ostatnie = NAN;
      return;
    }
    if (ostatnie == ostatnie && x < ostatnie - 0.06f) {
      laduje = false;
      n = 0;
      przerwa = 4;
    }
    ostatnie = x;
    v[poz] = x;
    poz = (poz + 1) % N;
    if (n < N) n++;
    if (przerwa > 0) {
      przerwa--;
      if (przerwa == 0) n = 1;  // okno od nowa, od ustalonego napięcia
      return;
    }
    float mn = x;
    for (int i = 0; i < n; i++) {
      int k = (poz - 1 - i + N) % N;
      if (v[k] < mn) mn = v[k];
    }
    bool bylo = laduje;
    if (x - mn >= 0.10f || (n >= N && x - mn >= 0.05f)) laduje = true;
    else if (n >= N && x - mn < 0.01f) laduje = false;
    if (laduje && !bylo) laduje_od_ms = teraz_ms();
  }
  // zmiana napięcia w oknie [V na godzinę], NAN gdy za mało danych
  float trend_h() const {
    if (n < 4) return NAN;
    int najst = (poz - n + N * 2) % N, najn = (poz - 1 + N) % N;
    return (v[najn] - v[najst]) / ((n - 1) * 30.0f) * 3600.0f;
  }
};
inline Ladowanie ladowanie;

inline float bateria_proc(float v) {
  if (v != v || v < 2.5f) return NAN;
  float p = (v - 3.3f) / (4.15f - 3.3f) * 100.0f;
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  return p;
}

inline const char *ikona_baterii(float p) {
  return p > 85 ? "" : p > 60 ? "" : p > 35 ? "" : p > 12 ? "" : "";
}

// Dlaczego moduł wystartował (np. zanik zasilania przy odłączeniu USB)
inline std::string przyczyna_startu() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "wlaczenie zasilania";
    case ESP_RST_BROWNOUT: return "spadek napiecia (brownout)";
    case ESP_RST_SW: return "restart programowy";
    case ESP_RST_PANIC: return "blad programu";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_EXT: return "przycisk RST";
    case ESP_RST_DEEPSLEEP: return "wybudzenie";
    case ESP_RST_USB: return "USB";
    default: return "inna";
  }
}

}  // namespace radio
