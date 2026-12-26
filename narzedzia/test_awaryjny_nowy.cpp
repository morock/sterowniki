// Wymiana programu awaryjnego ze strony (moduly/awaryjny_nowy.h): cały przebieg na udawanej pamięci flash i sieci.
//   g++ -std=c++20 -w -fsanitize=address,undefined -DESP_PLATFORM -I narzedzia/zaslepki_aw -I firmware/moduly narzedzia/test_awaryjny_nowy.cpp -o t && ./t
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
std::string opis;
std::vector<uint8_t> plik;
#include "esp_ota_ops.h"
#include "esp_heap_caps.h"
#include "esphome/core/application.h"
inline const char *TL(const char *t) { return t; }
#include "awaryjny_nowy.h"
using namespace kolaj;
using namespace esphome;
static int nr = 0;
static void ma(bool ok, const std::string &co) { printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co.c_str()); if (!ok) exit(1); }
static std::string dziennik;
static bool spokoj = false;
static std::vector<uint8_t> program(uint8_t ziarno, size_t n) {
  std::vector<uint8_t> v(n);
  uint32_t x = ziarno * 7919 + 1;
  for (auto &b : v) x = x * 1103515245 + 12345, b = x >> 16;
  v[0] = 0xE9;
  return v;
}
static std::string suma(const std::vector<uint8_t> &p) { std::string s; for (int i = 176; i < 184; i++) s += str_sprintf("%02x", p[i]); return s; }
static void na_stronie(const std::vector<uint8_t> &p, const std::string &w, bool zla_suma = false) {
  plik = p;
  md5::MD5Digest m; m.init(); m.add(p.data(), p.size());
  char t[33]; m.get_hex(t);
  if (zla_suma) t[31] = t[31] == '0' ? '1' : '0';
  opis = "{\"wersja\": \"" + w + "\", \"plik\": \"a-" + w + ".bin\", \"md5\": \"" + t + "\", \"sha\": \"" + suma(p) + "\"}";
}
static void w_module(const std::vector<uint8_t> &p, const std::string &w) { std::fill(flash.begin(), flash.end(), 0xFF); std::copy(p.begin(), p.end(), flash.begin()); aw_wersja_zapisz(w); }
static bool jest(const std::vector<uint8_t> &p) { return std::equal(p.begin(), p.end(), flash.begin()); }
static http_request::HttpRequestComponent siec;
static AwNowy *nowy() {  // świeży start modułu
  zegar = 0;
  auto *a = new AwNowy;
  a->adres = "https://x/beta/program-awaryjny.json"; a->http = &siec;
  a->wolno = []() -> bool { return true; }; a->spokoj = []() -> bool { return spokoj; };
  a->log = [](const std::string &t) { dziennik += t + "\n"; };
  dziennik.clear(); restartow = 0;
  return a;
}
static void minie(AwNowy *a, uint32_t s) { for (const uint32_t k = zegar + s * 1000; zegar < k && !restartow; zegar += 200) a->tick(zegar); }
int main() {
  const auto A = program(1, 979872), B = program(2, 979872), C = program(3, 700001);
  w_module(A, "1.4"); na_stronie(B, "1.4");
  auto *a = nowy(); minie(a, 3600);
  ma(jest(A) && dziennik.empty(), "ta sama wersja zbudowana od nowa: nic nie rusza");
  na_stronie(C, "1.5"); a = nowy(); minie(a, 280);
  ma(jest(A), "przed 5 minutami nie zaczyna"); minie(a, 200);
  ma(jest(C) && aw_wersja() == "v1.5", "nowa wersja wgrana, " + dziennik.substr(0, dziennik.size() - 1));
  ma(http_request::ostatni_adres == "https://x/beta/a-1.5.bin", "adres pliku");
  w_module(A, "1.4"); http_request::kod_pliku = 404; a = nowy(); minie(a, 700);
  ma(jest(A) && dziennik.find("polaczenie") != std::string::npos, "404: stary zostaje"); http_request::kod_pliku = 200;
  for (size_t n : {(size_t) 0, (size_t) 3000, (size_t) 8000}) { http_request::zerwij = n; a = nowy(); minie(a, 700); ma(jest(A), "zerwane na poczatku: stary zostaje"); }
  // Mobilna1 z 26.12: pamięć pocięta, blok 16 kB
  http_request::zerwij = SIZE_MAX; najwiekszy_blok = 16300; spokoj = false;
  a = nowy(); minie(a, 7200); ma(jest(A) && !restartow, "pocieta pamiec, ktos korzysta: stary zostaje, bez restartu");
  spokoj = true; a = nowy(); minie(a, 7200); ma(jest(A) && restartow == 1, "wolna chwila: jeden restart, stary zostaje");
  a = nowy(); minie(a, 86400); ma(jest(A) && restartow == 0, "po nim nadal malo pamieci: wiecej nie restartuje, stary zostaje");
  najwiekszy_blok = 60000; a = nowy(); minie(a, 200); ma(jest(C), "po restarcie pobiera od razu, nie po 5 minutach");
  w_module(A, "1.4"); http_request::zerwij = 400000; a = nowy(); minie(a, 380);
  ma(!jest(A) && AwNowy::brak() && dziennik.find("siec, 3") != std::string::npos, "zerwane w polowie: polowa nie udaje dobrego, " + dziennik.substr(0, dziennik.size() - 1));
  ma([] { esp_app_desc_t d; return !aw_przejdz(AW_NA_PROSBE); }() && !restartow, "brak: nie przechodzi do trybu awaryjnego");
  http_request::zerwij = SIZE_MAX; minie(a, 300); ma(jest(C), "ponowione po 2 minutach");
  w_module(A, "1.4"); http_request::cisza = 500000; a = nowy(); minie(a, 380); ma(dziennik.find("cisza") != std::string::npos && AwNowy::brak(), "cisza w sieci: przerywa");
  a = nowy(); http_request::cisza = SIZE_MAX; minie(a, 120); ma(jest(C), "po starcie bez awaryjnego pobiera po 30 s");
  esp_partition_erase_range(&FACTORY, 0, 4096); najwiekszy_blok = 16300; int r = 0;
  for (int i = 0; i < 6; i++) { a = nowy(); minie(a, 7200); r += restartow; }
  ma(r == 3, "bez awaryjnego i pamieci: najwyzej 3 restarty");
  najwiekszy_blok = 60000; a->teraz(); restartow = 0; minie(a, 100); ma(jest(C), "klikniecie: od razu");
  { nvs_handle_t h; uint8_t n = 9; nvs_open("kolaj_awar", NVS_READONLY, &h); nvs_get_u8(h, "restarty", &n); ma(n == 0, "licznik restartow wyzerowany"); }
  w_module(A, "1.4"); na_stronie(C, "1.5", true); a = nowy(); minie(a, 500); ma(AwNowy::brak() && dziennik.find("suma") != std::string::npos, "zla suma: nie wpisuje poczatku");
  esp_partition_erase_range(&FACTORY, 0, 4096); na_stronie(C, "1.5"); najwiekszy_blok = 16300; nvs_zepsute = true; spokoj = true; a = nowy(); minie(a, 7200);
  ma(!restartow, "pelna pamiec ustawien: bez restartow w kolko");
}
