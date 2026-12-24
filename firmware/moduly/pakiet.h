#pragma once
// =====================================================================
//  EspTool 2,8" - pakiet diagnostyczny (v0.51)
//
//  Jeden plik /sd/.../pakiet.txt ze stanem modułu: wersja, układ, pamięć, partycje, starty, Wi-Fi, bateria,
//  ustawienia liczbowe i dziennik. Do wysłania, gdy ktoś prosi o pomoc; moduł sam nigdzie go nie wysyła.
//  Bez haseł, kluczy i adresów (nie są tu w ogóle czytane), a nazwy sieci, modułów, osób, czujników i miasta
//  zastępuje *** (zamaz.h). Dziennik to wolny tekst, dlatego w pliku jest prośba, żeby go przejrzeć.
// =====================================================================
#include <cstdio>
#include <memory>
#include <string>
#include <sys/stat.h>
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "nvs.h"
#include "awaryjny_wspolny.h"
#include "ekrany.h"
#include "zamaz.h"

namespace kolaj {

inline Zamaz pakiet_nazwy() {
  Zamaz z;
  auto dodaj = [&z](const std::string &s) {
    z.dodaj(s);
    z.dodaj(pogoda::bez_ogonkow(s));
  };
  const EkrUst &u = uklad.u;
  dodaj(kui.ssid);
  for (const auto &s : uklad.sieci) dodaj(s.ssid);
  for (int i = 0; i < 2 && wifi_stale; i++) dodaj(wifi_stale[i]);
  for (int i = 0; i < wifi_ile; i++) dodaj(wifi_lista[i].ssid);
  dodaj(u.nazwa), dodaj(u.opis), dodaj(u.miasto), dodaj(u.zrodlo);
  for (const auto &c : u.cz) dodaj(c);
  dodaj(sync_modul.nazwa);
  for (const auto &m : sync_modul.moduly)
    if (m.ost) dodaj(m.nazwa), dodaj(m.wysw), dodaj(m.opis2);
  for (const auto &o : domownicy.u.o) dodaj(o.imie);
  dodaj(zdalny.u.host);
  return z;
}

inline bool pakiet_zapisz() {
  using esphome::str_sprintf;
  if (!pogoda::sd.ok()) return false;
  mkdir(pogoda::SD_KATALOG, 0775);
  const std::string cel = std::string(pogoda::SD_KATALOG) + "/pakiet.txt", tmp = cel + ".nowy";
  FILE *f = fopen(tmp.c_str(), "w");
  if (!f) return false;
  const Zamaz z = pakiet_nazwy();
  auto pisz = [&](const std::string &t) { fprintf(f, "%s\n", z.zrob(t).c_str()); };
  auto dzial = [&](const char *n) { fprintf(f, "\n[%s]\n", n); };

  fprintf(f, "# Bociek, pakiet diagnostyczny 1\n# Bez hasel i adresow, nazwy zastapione ***. Przejrzyj plik, zanim go wyslesz.\n");
  dzial("modul");
  fprintf(f, "wersja=%s\nkompilacja=%s\n", kui.wersja, pogoda::data_kompilacji().c_str());  // stałe z programu
  pisz("funkcja=" + std::string(FUNKCJA_TXT[sync_modul.rola % M_ROL]));
  pisz("uklad=" + pogoda::opis_ukladu() + ", " + pogoda::opis_pamieci());
  pisz("czas_pracy=" + pogoda::czas_trwania(esphome::millis() / 1000));
  pisz("start=" + std::string(pogoda::przyczyna_startu()));
  pisz("ram=" + pogoda::opis_ram());
  pisz("sd=" + pogoda::sd.opis_karty() + str_sprintf(", wolne %u MB", (unsigned) pogoda::sd.wolne_mb()));
  nvs_stats_t n = {};
  if (nvs_get_stats(nullptr, &n) == ESP_OK) pisz(str_sprintf("nvs=%u z %u wpisow", (unsigned) n.used_entries, (unsigned) n.total_entries));

  dzial("partycje");
  const esp_partition_t *teraz = esp_ota_get_running_partition();
  for (auto it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr); it; it = esp_partition_next(it)) {
    const esp_partition_t *p = esp_partition_get(it);
    fprintf(f, "%s=0x%x,%u kB%s\n", p->label, (unsigned) p->address, (unsigned) (p->size / 1024), p == teraz ? ",dziala" : "");
  }
  AwNota a{};
  if (aw_czytaj(a)) {
    std::string s = "starty=";
    for (int i = 0; i < a.ile && i < AwNota::STARTOW; i++) s += str_sprintf("%s%u%s", i ? "," : "", a.starty[i] & 0x7F, a.starty[i] & 0x80 ? "!" : "");
    pisz(s);  // esp_reset_reason(); ! = poprzednia praca krótsza niż minuta
  }

  dzial("wifi");
  pisz(kui.ssid.empty() ? "polaczone=nie" : "polaczone=tak");
  pisz(wnioski_txt());
  int widac = 0;
  for (const auto &m : sync_modul.moduly) widac += sync_modul.obecny(m);
  pisz(str_sprintf("modulow_w_sieci=%d", widac));

  dzial("bateria");
  if (!bateria.jest()) pisz("brak miernika");
  else if (bateria.adc) pisz("miernik=samo napiecie");
  else pisz(bateria_poznana());

  dzial("ustawienia");
  const char *g = "";
  for (int i = 0; i < kui.ile_poz; i++) {
    const Pozycja &p = kui.poz[i];
    if (p.naglowek()) g = p.nazwa;
    else if (p.liczba) pisz(str_sprintf("%s/%s=%g", g, p.nazwa, p.liczba->state));
    else if (p.wybor) pisz(str_sprintf("%s/%s=%s", g, p.nazwa, std::string(p.wybor->current_option().c_str()).c_str()));
    else if (p.wl) pisz(str_sprintf("%s/%s=%d", g, p.nazwa, (int) p.wl->state));
    else if (p.u) pisz(str_sprintf("%s/%s=%g", g, p.nazwa, p.u->get()));
  }

  dzial("dziennik, od najnowszych");
  pogoda::dziennik.kazdy([&](const pogoda::Wpis &w) {
    char t[24] = "?";
    if (w.czas > pogoda::Strony::NIEZNANY) {
      struct tm c;
      localtime_r(&w.czas, &c);
      strftime(t, sizeof(t), "%Y-%m-%d %H:%M:%S", &c);
    }
    fprintf(f, "%s;%s;%s\n", t, pogoda::KAT_TXT[w.kat % 5], z.zrob(w.tekst).c_str());
  });
  const bool ok = !ferror(f);
  if (fclose(f) != 0 || !ok) {
    remove(tmp.c_str());
    return false;
  }
  remove(cel.c_str());  // FAT nie zamienia istniejącego pliku
  return rename(tmp.c_str(), cel.c_str()) == 0;
}

}  // namespace kolaj
