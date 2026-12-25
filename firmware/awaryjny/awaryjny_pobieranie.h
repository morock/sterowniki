// Pobranie programu głównego ze strony projektu (v1.2). Kiedy i ile razy: Awaryjny::pora_pobrac().
#pragma once
#include "esphome/components/http_request/http_request.h"
#include "esphome/components/http_request/ota/ota_http_request.h"
#include "awaryjny_system.h"

namespace kolaj {
inline bool aw_czytaj_manifest(esphome::http_request::HttpRequestComponent *http, const char *adres, AwPlik &plik) {
  auto k = http->get(adres);
  if (!k) return false;
  std::string t;
  if (k->status_code == 200 && k->content_length > 0 && k->content_length < 4096) {
    t.resize(k->content_length);
    const auto w = esphome::http_request::http_read_fully(k.get(), (uint8_t *) &t[0], t.size(), 256, http->get_timeout());
    if (w.status != esphome::http_request::HttpReadStatus::OK) t.clear();
  }
  k->end();
  return aw_manifest(t, adres, plik);
}
// Zajmuje pętlę programu do końca pobierania. Stary program jest kasowany dopiero, gdy serwer zacznie wysyłać nowy.
inline void aw_pobierz(esphome::http_request::HttpRequestComponent *http, esphome::http_request::OtaHttpRequestComponent *ota, const char *adres) {
  AwPlik p;
  const bool reczne = awaryjny.pob_reczne;
  awaryjny.pob_blad.clear();
  awaryjny.blad_wgrywania = false;
  awaryjny.strona = AS_WGRYWANIE, awaryjny.procent = 0;
  if (aw_przerysuj) aw_przerysuj();
  if (!aw_czytaj_manifest(http, adres, p)) {
    ESP_LOGW("awaryjny", "Nie udalo sie odczytac %s", adres);
    return awaryjny.pobrano_zle("Strona projektu nie odpowiada.");
  }
  if (!reczne && awaryjny.fakty.program_ok && p.wersja == awaryjny.nota.wersja) {
    awaryjny.procent = -1, awaryjny.strona = AS_POWOD;
    return awaryjny.juz_najnowsza();
  }
  ESP_LOGI("awaryjny", "Pobieram %s", p.adres.c_str());
  ota->set_md5(p.md5);
  ota->set_url(p.adres);
  ota->flash();  // po udanym wgraniu sam uruchamia moduł ponownie
  if (awaryjny.procent >= 100) return;
  if (awaryjny.fakty.program_ok && !awaryjny.nota.powod) {  // plik cały, ale inny niż w manifeście (strona w trakcie zmiany): to dalej aktualizacja
    awaryjny.nota.powod = AW_AKTUALIZACJA;
    awaryjny.ustal();
  }
  awaryjny.pobrano_zle("Pobieranie przerwane.");
}
}  // namespace kolaj
