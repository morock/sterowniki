// Nazwa i sieć wpisane na stronie przed instalacją (uklad.h, "kolaj_start").
// mkdir -p /tmp/u && sed "/^inline Uklad uklad;/q" firmware/moduly/uklad.h > /tmp/u/uklad.h && echo "}" >> /tmp/u/uklad.h
// g++ -std=c++17 -w -I narzedzia/zaslepki_uklad -I narzedzia/zaslepki -I /tmp/u narzedzia/test_instalacja.cpp -o /tmp/t && /tmp/t
#include <cstdio>
#include "uklad.h"
using namespace kolaj;
static int zle = 0, ile_t = 0;
#define SPR(w) do { ile_t++; if (!(w)) zle++, printf("ZLE %d: %s\n", __LINE__, #w); } while (0)
static void daj(const char *k, const char *v) { nvs_handle_t h; nvs_open("kolaj_start", NVS_READWRITE, &h); nvs_set_str(h, k, v); nvs_close(h); }
static void start(Uklad &u) { u.wczytaj_sieci(); u.init("Bociek", G_WLASNY, 0, "", 0, 0); }

int main() {
  { Uklad u; start(u); SPR(!strcmp(u.u.nazwa, "Bociek")); SPR(!u.sieci[0].ssid[0]); }
  nvs_dane.clear();
  const std::string h64(64, 'a');
  daj("nazwa", "  Łazienka górna "); daj("ssid", "Dom Żółty 5"); daj("haslo", h64.c_str());
  {
    Uklad u;
    SPR(u.wczytaj_sieci() == 1);  // od razu w tym samym starcie, przed Wi-Fi
    SPR(!strcmp(u.sieci[0].ssid, "Dom Żółty 5") && h64 == u.sieci[0].haslo);
    u.init("Bociek", G_WLASNY, 0, "", 0, 0);
    SPR(!strcmp(u.u.nazwa, "Lazienka gorna"));
    SPR(nvs_dane["kolaj_start"].empty());  // hasło nie zostaje drugi raz we flashu
  }
  { Uklad u; start(u); SPR(!strcmp(u.u.nazwa, "Lazienka gorna")); SPR(!strcmp(u.sieci[0].ssid, "Dom Żółty 5")); }
  {  // tylko nazwa; sieć bez hasła
    Uklad u; daj("nazwa", "Garaz"); start(u); SPR(!strcmp(u.u.nazwa, "Garaz")); SPR(h64 == u.sieci[0].haslo);
    daj("ssid", "Gosc"); SPR(u.wczytaj_sieci() == 2); SPR(!strcmp(u.sieci[0].ssid, "Gosc") && !u.sieci[0].haslo[0]);
  }
  {  // panel WWW
    Uklad u; start(u);
    SPR(!u.zmien_nazwe("  ") && !u.zmien_nazwe("漢字") && !strcmp(u.u.nazwa, "Garaz"));
    SPR(u.zmien_nazwe("Bardzo dluga nazwa modulu") && std::string(u.u.nazwa) == "Bardzo dluga nazwa");
    SPR(u.zmien_nazwe("a\nb") && !strcmp(u.u.nazwa, "ab"));
  }
  {  // pełna pamięć: dane zostają na następny start
    nvs_dane.clear(); daj("ssid", "Dom"); daj("haslo", "12345678"); nvs_zepsute = true;
    Uklad u; u.wczytaj_sieci(); nvs_zepsute = false; SPR(nvs_dane["kolaj_start"].size() == 2);
  }
  printf("%d/%d\n", ile_t - zle, ile_t);
  return zle != 0;
}
