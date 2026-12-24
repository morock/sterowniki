#pragma once
// =====================================================================
//  Okno "Trwa aktualizacja" (v0.36)
//
//  Podczas wgrywania przez Wi-Fi program zapisuje pamięć i nie obsługuje ekranu, więc obraz stoi,
//  a dotyk nie działa. Okno jest rysowane od razu, zanim zacznie się kasowanie pamięci.
//  Działa dla wgrywania z komputera i dla aktualizacji ze strony. Po błędzie znika i moduł pracuje dalej.
//  Wygaszonego ekranu nie zapala (aktualizacja ze strony może przyjść w nocy).
// =====================================================================
#include "esp_heap_caps.h"

namespace kolaj {

class OknoAktualizacji {
 public:
  void pokaz() {
    if (okno_) return;
    style_przygotuj();
    lv_obj_t *o = okno_ = u_pole(lv_layer_top(), &st_karta);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_set_size(o, 320, 240);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_border_width(o, 4, 0);
    lv_obj_set_style_border_color(o, barwa(0xFFD166), 0);
    lv_obj_align(u_napis(o, "Trwa aktualizacja", &lv_font_montserrat_20, 0xFFD166), LV_ALIGN_CENTER, 0, -56);
    lv_obj_align(u_napis(o, "Nie wylaczaj urzadzenia", &lv_font_montserrat_20, 0xFFFFFF), LV_ALIGN_CENTER, 0, -22);
    pasek_ = lv_bar_create(o);
    lv_obj_set_size(pasek_, 260, 14);
    lv_obj_align(pasek_, LV_ALIGN_CENTER, 0, 18);
    lv_obj_set_style_bg_color(pasek_, barwa(0x37474F), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(pasek_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(pasek_, barwa(0x43A047), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(pasek_, LV_OPA_COVER, LV_PART_INDICATOR);
    opis_ = u_napis(o, "Ekran i dotyk chwilowo nie dzialaja", &lv_font_montserrat_16, 0xC8D0D8);
    lv_obj_align(opis_, LV_ALIGN_CENTER, 0, 52);
    ost_ = 0;
    lv_refr_now(nullptr);  // pętla programu zaraz stanie
  }
  void postep(float proc) {
    const int p = (int) proc;
    if (!okno_ || p < ost_ + 2) return;  // rzadko, żeby nie spowalniać wgrywania
    ost_ = p;
    lv_bar_set_value(pasek_, p, LV_ANIM_OFF);
    lv_refr_now(nullptr);
  }
  void gotowe() {
    if (!okno_) return;
    lv_bar_set_value(pasek_, 100, LV_ANIM_OFF);
    lv_label_set_text(opis_, "Gotowe, uruchamiam ponownie");
    lv_obj_align(opis_, LV_ALIGN_CENTER, 0, 52);
    lv_refr_now(nullptr);
  }
  void zamknij() {
    if (okno_) lv_obj_delete(okno_);
    okno_ = pasek_ = opis_ = nullptr;
  }

 private:
  lv_obj_t *okno_ = nullptr, *pasek_ = nullptr, *opis_ = nullptr;
  int ost_ = 0;
};
inline OknoAktualizacji okno_akt;

#ifdef USE_OTA_STATE_LISTENER
class SluchaczAktualizacji : public esphome::ota::OTAGlobalStateListener {
 public:
  void on_ota_global_state(esphome::ota::OTAState stan, float proc, uint8_t blad, esphome::ota::OTAComponent *) override {
    switch (stan) {
      case esphome::ota::OTA_STARTED:
        pogoda::historia.zwolnij_teraz();
        sync_modul.wstrzymaj();
        proc_ = 0;
        najmniej_ = wolne_();
        ESP_LOGI("aktualizacja", "Start, wolny RAM %d kB", najmniej_);
        return okno_akt.pokaz();
      case esphome::ota::OTA_IN_PROGRESS:
        proc_ = proc;
        najmniej_ = std::min(najmniej_, wolne_());
        return okno_akt.postep(proc);
      case esphome::ota::OTA_COMPLETED: return okno_akt.gotowe();
      case esphome::ota::OTA_ERROR:  // podczas wgrywania nikt nie czyta logu, więc przyczyna idzie do dziennika
        pogoda::loguj(pogoda::K_UWAGA, esphome::str_sprintf("Aktualizacja przerwana: %d%%, blad %d, RAM najmniej %d kB", (int) proc_, blad,
                      std::min(najmniej_, wolne_())), koc.czas_ok ? koc.teraz : 0);
        return okno_akt.zamknij();
      default: return okno_akt.zamknij();
    }
  }

 private:
  static int wolne_() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024; }
  float proc_ = 0;
  int najmniej_ = 0;
};
inline SluchaczAktualizacji sluchacz_akt;
#endif

}  // namespace kolaj
