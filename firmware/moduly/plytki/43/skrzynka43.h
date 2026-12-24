// =====================================================================
//  Czarna skrzynka 4,3" (43.05): gdy główna pętla stoi dłużej niż 6 s, wypisuje na USB, na czym stoją zadania.
//  Strażnik (15 s) pokazuje przy restarcie tylko stos bezczynnego rdzenia, więc z jego zapisu nic nie wynika.
//  Adresy: riscv32-esp-elf-addr2line -pfiaC -e firmware.elf <adresy>  (plik z tej samej kompilacji)
//  Pisze przez esp_rom_printf, bo zwykły log czeka na pętlę, która właśnie stoi.
// =====================================================================
#pragma once
#include <cstdint>
#include <cstring>
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_private/freertos_debug.h"

extern "C" int _text_start, _text_end, _iram_text_start, _iram_text_end;

namespace kolaj {

class Skrzynka43 {
 public:
  // co sekundę z głównej pętli
  void zyje() {
    ost_ = (uint32_t) (esp_timer_get_time() / 1000);
    if (!start_) start_ = xTaskCreate(zadanie_, "skrzynka", 4096, this, 20, nullptr) == pdPASS;
  }

 private:
  static const uint32_t LIMIT_MS = 6000;

  static bool kod_(uint32_t a) {
    return (a >= (uint32_t) &_text_start && a < (uint32_t) &_text_end) ||
           (a >= (uint32_t) &_iram_text_start && a < (uint32_t) &_iram_text_end);
  }
  static void zadanie_(void *arg) {
    auto *s = (Skrzynka43 *) arg;
    bool wypisane = false;
    while (true) {
      vTaskDelay(pdMS_TO_TICKS(500));
      const uint32_t stoi = (uint32_t) (esp_timer_get_time() / 1000) - s->ost_;
      if ((int32_t) stoi < (int32_t) LIMIT_MS) {
        if (wypisane) esp_rom_printf("SKRZYNKA petla ruszyla\n");
        wypisane = false;
      } else if (!wypisane) {
        wypisane = true;
        esp_rom_printf("\nSKRZYNKA START petla stoi %u ms\n", (unsigned) stoi);
        wypisz_();
        esp_rom_printf("SKRZYNKA KONIEC\n");
      }
    }
  }
  static void wypisz_() {
    TaskIterator_t it = {};
    for (int i = 0; i < 60 && xTaskGetNext(&it) != -1; i++) {
      TaskHandle_t t = it.pxTaskHandle;
      TaskSnapshot_t z = {};
      if (!t || t == xTaskGetCurrentTaskHandle() || vTaskGetSnapshot(t, &z) != pdTRUE) continue;
      const char *nazwa = pcTaskGetName(t);
      const eTaskState stan = eTaskGetState(t);
      esp_rom_printf("SKRZYNKA %s stan %d prio %u:", nazwa, (int) stan, (unsigned) uxTaskPriorityGet(t));
      // zadanie, które teraz pracuje, ma na stosie stare dane
      const int limit = strcmp(nazwa, "loopTask") == 0 ? 60 : 14;
      int ile = 0;
      if (stan != eRunning)
        for (uint32_t *p = (uint32_t *) z.pxTopOfStack; p < (uint32_t *) z.pxEndOfStack && ile < limit; p++)
          if (kod_(*p)) {
            if (ile && ile % 14 == 0) esp_rom_printf("\nSKRZYNKA  ");
            esp_rom_printf(" 0x%08x", (unsigned) *p);
            ile++;
          }
      esp_rom_printf("\n");
      vTaskDelay(pdMS_TO_TICKS(5));  // bufor USB
    }
  }
  volatile uint32_t ost_ = 0;
  bool start_ = false;
};
inline Skrzynka43 skrzynka43;

}  // namespace kolaj

// v43.06: sterownik LVGL z ESPHome czeka na układ PPA bez limitu czasu, a ten czasem nie zgłasza końca obracania.
// Gdy rejestracja PPA się nie uda, ESPHome sam przechodzi na obracanie procesorem - i o to tu chodzi (--wrap w przygotuj43.py).
#include "driver/ppa.h"
extern "C" esp_err_t __wrap_ppa_register_client(const ppa_client_config_t *, ppa_client_handle_t *klient) {
  *klient = nullptr;
  return ESP_ERR_NOT_SUPPORTED;
}
