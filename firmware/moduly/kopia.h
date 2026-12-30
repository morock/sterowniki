// =====================================================================
//  EspTool 2,8" - kopia ustawień na karcie SD
//
//  Plik /sd/ustawienia/<nazwa sieciowa modułu>.txt, po jednym ustawieniu w wierszu:
//      EKRAN/Motyw=Zielony
//      @budzik0=1,6,30,31
//  Lista bierze się wprost z ekranu Ustawienia, więc nowe opcje trafiają do kopii same.
//  Wczytywanie:
//    wspólne   - wygląd, dźwięk, budziki, miasto (do przeniesienia na inny moduł),
//    wszystko  - także nazwy, korekty czujników i ustawienia funkcji (zamiana płytki).
//  Nie ma tu haseł Wi-Fi, funkcji modułu ani liczników pieca (węgiel, historia).
// =====================================================================
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include "ekrany.h"

namespace kolaj {

static const char *const KOPIA_KATALOG = "/sd/ustawienia";

inline bool kopia_grupa_wspolna(const char *g) {
  return strcmp(g, "EKRAN") == 0 || strcmp(g, "DZWIEK") == 0 || strcmp(g, "DZWIEK OSTRZEZEN") == 0;
}

inline bool kopia_zapisz() {
  if (!pogoda::sd.ok()) return false;
  mkdir(KOPIA_KATALOG, 0775);
  const std::string cel = std::string(KOPIA_KATALOG) + "/" + sync_modul.nazwa + ".txt", tmp = cel + ".nowy";
  FILE *f = fopen(tmp.c_str(), "w");
  if (!f) return false;
  const EkrUst &u = uklad.u;
  fprintf(f, "# EspTool %s, modul %s (%s)\n", kui.wersja, u.nazwa, FUNKCJA_TXT[sync_modul.rola % M_ROL]);
  const char *g = "";
  for (int i = 0; i < kui.spis(); i++) {
    const Pozycja &p = kui.poz[i];
    if (p.naglowek()) g = p.nazwa;
    else if (p.liczba) fprintf(f, "%s/%s=%g\n", g, p.nazwa, p.liczba->state);
    else if (p.wybor) fprintf(f, "%s/%s=%s\n", g, p.nazwa, std::string(p.wybor->current_option().c_str()).c_str());
    else if (p.wl) fprintf(f, "%s/%s=%d\n", g, p.nazwa, (int) p.wl->state);
    else if (p.u) fprintf(f, "%s/%s=%g\n", g, p.nazwa, p.u->get());
  }
  for (int i = 0; i < BUDZIKOW; i++) fprintf(f, "@budzik%d=%d,%d,%d,%d\n", i, u.bud[i].wl, u.bud[i].g, u.bud[i].m, u.bud[i].dni);
  fprintf(f, "@budzik_glosnosc=%d\n@budzik_melodia=%d\n@drzemka=%d\n@obok_zegara=%d\n", u.bud_glos, u.bud_mel, uklad.drzemka_min(), u.prawa);
  fprintf(f, "@miasto=%s\n@szerokosc=%.4f\n@dlugosc=%.4f\n", u.miasto, u.lat, u.lon);
  fprintf(f, "@nazwa=%s\n@opis=%s\n@ekran_glowny=%d\n@odczyt=%d\n@zrodlo=%s\n@czujnik=%d\n", u.nazwa, u.opis, u.glowny, u.odczyt, u.zrodlo, u.czujnik);
  #ifdef Z_REK_OT
  if (kafle.wlasny()) fprintf(f, "@kafelki=%s\n", kafle.tekst().c_str());
  #endif
  #ifdef Z_LICZNIK
  fprintf(f, "@kanaly_ina=%d,%d,%d,%g,%g,%g\n", bateria.kan.urz[0], bateria.kan.urz[1], bateria.kan.urz[2], bateria.kan.bocz[0], bateria.kan.bocz[1], bateria.kan.bocz[2]);
  for (int i = 0; i < LICZNIKOW; i++) fprintf(f, "@licznik%d=%s\n", i, liczniki[i].tekst().c_str());
  #endif
  for (int i = 0; i < pogoda::CZUJNIKI; i++) fprintf(f, "@nazwa_czujnika%d=%s\n", i, u.cz[i]);
  const bool ok = !ferror(f);
  if (fclose(f) != 0 || !ok) {
    remove(tmp.c_str());
    return false;
  }
  remove(cel.c_str());  // FAT nie zamienia istniejącego pliku
  return rename(tmp.c_str(), cel.c_str()) == 0;
}

// jeden wiersz pliku; true = coś ustawiono
inline bool kopia_wiersz(const char *klucz, const char *w, bool wszystko) {
  EkrUst &u = uklad.u;
  if (klucz[0] == '@') {
    const char *k = klucz + 1;
    const int n = atoi(w);
    if (strncmp(k, "budzik", 6) == 0 && isdigit((uint8_t) k[6])) {
      int a, b, c, d;
      if (k[6] - '0' >= BUDZIKOW || sscanf(w, "%d,%d,%d,%d", &a, &b, &c, &d) != 4 || b < 0 || b > 23 || c < 0 || c > 59) return false;
      u.bud[k[6] - '0'] = {(uint8_t) (a != 0), (uint8_t) b, (uint8_t) c, (uint8_t) (d & 0x7F)};
      return true;
    }
    if (strcmp(k, "budzik_glosnosc") == 0) return u.bud_glos = std::min(100, std::max(1, n)), true;
    if (strcmp(k, "budzik_melodia") == 0) return u.bud_mel = n % MELODII, true;
    if (strcmp(k, "drzemka") == 0) return u.drzemka = std::min(60, std::max(1, n)), true;
    if (strcmp(k, "obok_zegara") == 0) return u.prawa = n % Z_ILE, true;
    if (strcmp(k, "miasto") == 0) return Uklad::ustaw(u.miasto, sizeof(u.miasto), w), true;
    if (strcmp(k, "szerokosc") == 0) return u.lat = strtof(w, nullptr), true;
    if (strcmp(k, "dlugosc") == 0) return u.lon = strtof(w, nullptr), true;
    if (!wszystko) return false;
    if (strcmp(k, "nazwa") == 0 && *w) return Uklad::ustaw(u.nazwa, sizeof(u.nazwa), w), true;
    if (strcmp(k, "opis") == 0) return Uklad::ustaw(u.opis, sizeof(u.opis), w), true;
    if (strcmp(k, "ekran_glowny") == 0) return u.glowny = n % 3, true;
    if (strcmp(k, "odczyt") == 0) return u.odczyt = n % M_ROL, true;
    if (strcmp(k, "zrodlo") == 0) return Uklad::ustaw(u.zrodlo, sizeof(u.zrodlo), w), true;
    if (strcmp(k, "czujnik") == 0) return u.czujnik = n, true;
    #ifdef Z_REK_OT
    if (strcmp(k, "kafelki") == 0) return kafle.z_tekstu(w) && (kafle.zapisz(), true);
    #endif
    #ifdef Z_LICZNIK
    if (strcmp(k, "kanaly_ina") == 0) {
      int z[3];
      float b[3];
      if (sscanf(w, "%d,%d,%d,%f,%f,%f", z, z + 1, z + 2, b, b + 1, b + 2) != 6) return false;
      bool ok = true;
      for (int i = 0; i < 3; i++) ok = bateria.ustaw_kanal(i, z[i] != 0, b[i]) && ok;
      return ok;
    }
    if (strncmp(k, "licznik", 7) == 0 && (k[7] == '0' || k[7] == '1')) {  // same ustawienia, stan licznika zostaje
      const int i = k[7] - '0', jm = liczniki[i].u.jm;
      if (!liczniki[i].z_tekstu(w)) return false;
      if (liczniki[i].u.jm != jm) liczniki[i].s = LicStan{};
      lic_we.przelacz(i);
      lic_we.zapisz(i, true);
      return true;
    }
    #endif
    if (strncmp(k, "nazwa_czujnika", 14) == 0 && k[14] >= '0' && k[14] < '0' + pogoda::CZUJNIKI)
      return Uklad::ustaw(u.cz[k[14] - '0'], sizeof(u.cz[0]), w), true;
    return false;
  }
  const char *g = "";
  for (int i = 0; i < kui.spis(); i++) {
    Pozycja &p = kui.poz[i];
    if (p.naglowek()) {
      g = p.nazwa;
      continue;
    }
    const size_t dl = strlen(g);
    if (strncmp(klucz, g, dl) != 0 || klucz[dl] != '/' || strcmp(klucz + dl + 1, p.nazwa) != 0) continue;
    if (!wszystko && !kopia_grupa_wspolna(g)) return false;
    const float v = strtof(w, nullptr);
    if (p.liczba) {
      p.liczba->make_call().set_value(std::min(p.liczba->traits.get_max_value(), std::max(p.liczba->traits.get_min_value(), v))).perform();
    } else if (p.wybor) {
      p.wybor->make_call().set_option(w).perform();
    } else if (p.wl) {
      if (p.wl->state != (v != 0)) p.wl->toggle();
    } else if (p.u) {
      p.u->set(std::min(p.u->max, std::max(p.u->min, v)));
    } else {
      return false;
    }
    return true;
  }
  return false;
}

// zwraca liczbę wczytanych ustawień, -1 = nie da się przeczytać pliku
inline int kopia_wczytaj(const std::string &nazwa, bool wszystko) {
  if (!pogoda::sd.ok()) return -1;
  FILE *f = fopen((std::string(KOPIA_KATALOG) + "/" + nazwa + ".txt").c_str(), "r");
  if (!f) return -1;
  char l[120];
  int n = 0;
  while (fgets(l, sizeof(l), f)) {
    l[strcspn(l, "\r\n")] = 0;
    char *r = strchr(l, '=');
    if (l[0] == '#' || !r) continue;
    *r = 0;
    n += kopia_wiersz(l, r + 1, wszystko);
  }
  fclose(f);
  uklad.nazwy_czujnikow();
  uklad.zapisz();
  dzwieki.zmien();
  if (sync_modul.rola == M_AKWARIUM) akw.zmien();
  if (sync_modul.rola == M_REKUPERACJA) rek.zmien();
  Uklad::ustaw(sync_modul.wybrany, sizeof(sync_modul.wybrany), uklad.u.zrodlo);
  internet.od_nowa();
  return n;
}

// lista kopii na karcie
inline std::string kopie[8];
inline int kopii = 0;
inline void kopie_szukaj() {
  kopii = 0;
  DIR *d = pogoda::sd.ok() ? opendir(KOPIA_KATALOG) : nullptr;
  if (!d) return;
  while (dirent *e = readdir(d)) {
    std::string n = e->d_name;
    if (n.size() < 5 || n.substr(n.size() - 4) != ".txt" || kopii == 8) continue;
    kopie[kopii++] = n.substr(0, n.size() - 4);
  }
  closedir(d);
}
inline void buduj_kopie(lv_obj_t *l) {
  kopie_szukaj();
  const lv_font_t *F12 = &lv_font_montserrat_12;
  u_opis(l, !pogoda::sd.ok() ? "Brak karty SD." : kopii ? "Przytrzymaj przycisk przy wybranej kopii:" : "Na karcie nie ma jeszcze zadnej kopii ustawien.", 0xC8D0D8);
  for (int i = 0; i < kopii; i++) {
    lv_obj_t *r = u_rzad(l, 32, &st_wiersz), *n = u_napis(r, kopie[i].c_str(), &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_set_width(n, 10);
    lv_obj_set_flex_grow(n, 1);
    lv_label_set_long_mode(n, LV_LABEL_LONG_CLIP);
    lv_obj_set_size(u_przycisk(r, "Wspolne", akcja_cb, LV_EVENT_LONG_PRESSED, A_KOP_WSP0 + i, 0x1E88E5, F12), 76, 27);
    lv_obj_set_size(u_przycisk(r, "Wszystko", akcja_cb, LV_EVENT_LONG_PRESSED, A_KOP_WSZ0 + i, 0xB23A3A, F12), 76, 27);
  }
  u_opis(l, "Wspolne: motyw, jasnosc, dzwiek, budziki i miasto - na inny modul.\nWszystko: takze nazwy, korekty i ustawienia funkcji - gdy wymieniasz plytke.\n"
            "Kopia nie zawiera hasel Wi-Fi, funkcji modulu ani licznikow pieca.");
}

}  // namespace kolaj
