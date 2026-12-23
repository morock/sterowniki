// EspTool 4,3" - radio internetowe: stacje i informacje o utworze
// Przeniesione z radia 3,5" (esphome-radio, radio.h v0.07) bez zmian w logice;
// bez pogody, budzików i dziennika (panel ma własne).
//
// Stacje: tylko strumienie MP3 (dekoder ESPHome nie obsługuje AAC ani HLS).
// Informacje o utworze (osobne zadanie w tle, nie przeszkadza w graniu):
//  - ICY: krótkie połączenie ze strumieniem z nagłówkiem Icy-MetaData,
//    odczyt pierwszego bloku metadanych (StreamTitle) i nagłówków icy-*,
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

// Kategorie: numer jest zapisany w module, więc nowe tylko na końcu; kolejność na ekranie daje KOLEJNOSC_KAT
inline const char *const KATEGORIE[] = {"Pop", "Rock", "Dance", "Disco polo", "Złote lata",
                                        "Spokojne", "Informacje", "Regionalne", "Elektronika", "Święta", "Morock"};
inline constexpr int LICZBA_KAT = sizeof(KATEGORIE) / sizeof(KATEGORIE[0]);
inline const int KOLEJNOSC_KAT[] = {9, 10, 0, 1, 2, 3, 4, 5, 6, 7, 8};
static_assert(sizeof(KOLEJNOSC_KAT) / sizeof(int) == LICZBA_KAT);

struct Stacja {
  const char *nazwa;
  const char *url;
  int kat;
  Zrodlo zrodlo;
  const char *klucz;  // RMF: "radio5", Eurozet: "radiozet"
};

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
    // Święta: najpierw polskie, potem zagraniczne według popularności (radio-browser.info, 23.12.2026)
    {"RMF Święta", "https://rs202-krk.rmfstream.pl/rmf_swieta", 9, Z_ICY, ""},
    {"RMF Top 30 Święta", "https://rs202-krk.rmfstream.pl/rmf_top_30_swieta", 9, Z_ICY, ""},
    {"RMF Kolędy", "https://rs202-krk.rmfstream.pl/rmf_koledy", 9, Z_ICY, ""},
    {"Radio ZET na Święta", "https://zt06.cdn.eurozet.pl/ZETSWI.mp3", 9, Z_ICY, ""},
    {"Chilli ZET Christmas", "https://ch03.cdn.eurozet.pl/CHISWI.mp3", 9, Z_ICY, ""},
    {"Christmas Hits Radio (NL)", "https://stream06.dotpoint.nl:8006/stream", 9, Z_ICY, ""},
    {"Regenbogen Christmas Hits (DE)", "https://stream.regenbogen.de/christmas/mp3-128/radiobrowser", 9, Z_ICY, ""},
    {"Sky Radio Christmas (NL)", "https://29043.live.streamtheworld.com/SRGSTR08.mp3", 9, Z_ICY, ""},
    {"Heart Xmas (UK)", "http://media-ice.musicradio.com/HeartXmasMP3", 9, Z_ICY, ""},
    {"Classical Christmas FM", "https://christmasfm.cdnstream1.com/2550_128.mp3", 9, Z_ICY, ""},
    {"SomaFM Christmas Lounge (US)", "https://ice4.somafm.com/christmas-256-mp3", 9, Z_ICY, ""},
    {"Antenne Bayern Weihnachten (DE)", "http://mp3channels.webradio.antenne.de/weihnachts-hits", 9, Z_ICY, ""},
    {"181.FM Christmas Classics (US)", "https://listen.181fm.com/181-xtraditional_128k.mp3", 9, Z_ICY, ""},
    {"Smooth Christmas (UK)", "https://media-ice.musicradio.com/SmoothXmasMP3", 9, Z_ICY, ""},
    {"80s80s Christmas (DE)", "http://streams.80s80s.de/christmas/mp3-192/streams.80s80s.de/", 9, Z_ICY, ""},
    {"Christmas Hits 1 (FR)", "https://hits1christmas-audiomediaradio.radioca.st/christmas", 9, Z_ICY, ""},
    {"Christmas Soul & Jazz", "https://radio.g-tunes.app/christmas.mp3", 9, Z_ICY, ""},
    {"Christmas FM (Irlandia)", "https://christmasfm.cdnstream1.com/2547_128.mp3", 9, Z_ICY, ""},
    {"Christmas Movie Hits", "https://0nlineradio.radioho.st/0r-christmas-movie-hits/mp3-192", 9, Z_ICY, ""},
    {"Classic FM Christmas (UK)", "https://media-ssl.musicradio.com/ClassicFMXmasMP3", 9, Z_ICY, ""},
    {"Christmas Piano", "https://stream.epic-piano.com/christmas-piano", 9, Z_ICY, ""},
    // Morock: od dance i techno przez dubstep i trance do ambientu i klasyki
    {"Sunshine Live", "http://stream.sunshine-live.de/live/mp3-192/stream.sunshine-live.de/", 10, Z_ICY, ""},
    {"Melodic House & Techno", "https://stream.technolovers.fm/melodic-house-techno", 10, Z_ICY, ""},
    {"Dance Wave!", "https://dancewave.online/dance.mp3", 10, Z_ICY, ""},
    {"Intense Radio Dance", "https://secure.live-streams.nl/main", 10, Z_ICY, ""},
    {"SLAM! (NL)", "http://stream.slam.nl/slam", 10, Z_ICY, ""},
    {"Heart Dance (UK)", "https://media-ssl.musicradio.com/HeartDanceMP3", 10, Z_ICY, ""},
    {"Top 100 DJ Charts", "https://breakz-high.rautemusik.fm/", 10, Z_ICY, ""},
    {"TechnoBase.FM", "https://listener3.mp3.tb-group.fm/tb.mp3", 10, Z_ICY, ""},
    {"Sunshine Live Techno", "http://stream.sunshine-live.de/techno/mp3-192/stream.sunshine-live.de/", 10, Z_ICY, ""},
    {"SomaFM Dub Step Beyond", "https://ice4.somafm.com/dubstep-128-mp3", 10, Z_ICY, ""},
    {"UK Bass Radio", "https://www.ukbassradio.com/stream", 10, Z_ICY, ""},
    {"SomaFM DEF CON", "https://ice4.somafm.com/defcon-128-mp3", 10, Z_ICY, ""},
    {"1.FM Amsterdam Trance", "http://strm112.1.fm/atr_mobile_mp3", 10, Z_ICY, ""},
    {"RauteMusik Trance", "https://trance-high.rautemusik.fm/", 10, Z_ICY, ""},
    {"Frisky (progressive)", "http://stream2.friskyradio.com/frisky_mp3_hi", 10, Z_ICY, ""},
    {"1.FM Deep House", "http://strm112.1.fm/deephouse_mobile_mp3", 10, Z_ICY, ""},
    {"Ibiza Global Radio", "http://ibizaglobalradio.streaming-pro.com:8024/", 10, Z_ICY, ""},
    {"Anon.FM (elektronika)", "https://icecast.anon.fm/radio", 10, Z_ICY, ""},
    {"SomaFM Groove Salad", "https://ice4.somafm.com/groovesalad-128-mp3", 10, Z_ICY, ""},
    {"1.FM Ambient Psychill", "http://strm112.1.fm/ambientpsy_mobile_mp3", 10, Z_ICY, ""},
    {"Chillout Piano", "https://stream.epic-piano.com/chillout-piano", 10, Z_ICY, ""},
    {"Beautiful Instrumentals", "http://s3.voscast.com:10038/", 10, Z_ICY, ""},
    {"Klassik Radio (DE)", "https://live.streams.klassikradio.de/klassikradio-deutschland/stream/mp3", 10, Z_ICY, ""},
    {"Classic FM (UK)", "http://media-ice.musicradio.com/ClassicFMMP3", 10, Z_ICY, ""},
};
inline constexpr int LICZBA = sizeof(STACJE) / sizeof(STACJE[0]);
// numery stacji w kolejności na ekranie (kategorie wg KOLEJNOSC_KAT)
inline const std::array<int, LICZBA> KOLEJNOSC = [] {
  std::array<int, LICZBA> k{};
  int n = 0;
  for (int kat : KOLEJNOSC_KAT)
    for (int i = 0; i < LICZBA; i++)
      if (STACJE[i].kat == kat) k[n++] = i;
  return k;
}();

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

// Zadanie w tle: co 20-30 s odświeża informacje dla grającej stacji
inline void zadanie_meta(void *) {
  int ost = -1;
  uint32_t ost_icy = 0, ost_api = 0;
  std::string bufor;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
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

}  // namespace radio
