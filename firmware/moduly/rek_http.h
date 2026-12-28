#pragma once

#include <atomic>
#include <cstdint>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "kociol_ui.h"

#ifndef REK_IP
#define REK_IP "192.168.1.55"
#endif

namespace kolaj {

class RekHttp {
 public:
  static const int TRYBOW = 5;
  std::atomic<int> tryb{0};
  bool blad = false;

  void ustaw(int t) {
    tryb.store(t);
    start_(true, t);
    odswiez();
  }

  void odczytaj() { start_(false, 0); }

  void tick() {
    if (stan_.load() == GOTOWE) {
      stan_.store(WOLNE);
      if (!wynik_.load()) blad = true;
      odswiez();
    }
    // tylko gdy ekran jest otwarty: inaczej co 5 s szło na próżno zadanie z 4 kB stosu
    if (status_ && stan_.load() == WOLNE && esphome::millis() - ostatnio_ > 5000) odczytaj();
  }

  void buduj(lv_obj_t *l) {
    status_ = u_napis(l, "", &lv_font_montserrat_16, 0xFFFFFF);
    lv_obj_null_on_delete(&status_);  // po zamknięciu ekranu odswiez() pisało po zwolnionej pamięci
    static const char *const T[TRYBOW] = {"Auto", "Bieg 1", "Bieg 2", "Bieg 3", "OFF"};
    for (int i = 0; i < TRYBOW; i++) {
      lv_obj_t *r = i % 3 == 0 ? u_rzad(l, 34) : nullptr;
      if (!r) r = lv_obj_get_parent(przycisk_[i - 1]);
      przycisk_[i] = u_przycisk(r, T[i], akcja_cb, LV_EVENT_CLICKED, A_REK_HTTP0 + i, 0, &lv_font_montserrat_12);
      lv_obj_set_size(przycisk_[i], 98, 32);
    }
    odczytaj();
    odswiez();
  }

  void odswiez() {
    if (!status_) return;
    if (stan_.load() == PRACUJE) lv_label_set_text(status_, "Laczenie...");
    else if (blad) lv_label_set_text(status_, "Brak polaczenia");
    else lv_label_set_text(status_, tryb_txt(tryb.load()));
    static const char *const T[TRYBOW] = {"Auto", "Bieg 1", "Bieg 2", "Bieg 3", "OFF"};
    for (int i = 0; i < TRYBOW; i++)
      if (przycisk_[i]) lv_obj_set_style_bg_color(przycisk_[i], barwa(i == tryb.load() ? 0x1E88E5 : 0x2C3846), 0);
  }

 private:
  enum Stan : uint8_t { WOLNE, PRACUJE, GOTOWE };
  std::atomic<uint8_t> stan_{WOLNE};
  std::atomic<bool> wynik_{false};
  uint32_t ostatnio_ = 0;
  lv_obj_t *status_ = nullptr, *przycisk_[TRYBOW] = {};
  bool ustaw_ = false;
  int tryb_ = 0;

  static const char *tryb_txt(int t) {
    static const char *const T[TRYBOW] = {"Auto", "Bieg 1", "Bieg 2", "Bieg 3", "OFF"};
    return t >= 0 && t < TRYBOW ? T[t] : "--";
  }

  bool start_(bool ustaw, int t) {
    if (stan_.load() != WOLNE) return false;
    ustaw_ = ustaw;
    tryb_ = t;
    ostatnio_ = esphome::millis();
    blad = false;
    wynik_.store(false);
    stan_.store(PRACUJE);
    if (xTaskCreate(zadanie_, "rek_http", 4096, this, 1, nullptr) == pdPASS) return true;
    stan_.store(WOLNE);
    return false;
  }

  static void zadanie_(void *x) {
    auto *r = static_cast<RekHttp *>(x);
    r->wynik_.store(r->polacz_());
    r->stan_.store(GOTOWE);
    vTaskDelete(nullptr);
  }

  bool polacz_() {
    addrinfo h = {}, *a = nullptr;
    h.ai_family = AF_INET;
    h.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(REK_IP, "80", &h, &a) != 0 || !a) return false;
    int s = ::socket(a->ai_family, a->ai_socktype, 0);
    bool ok = false;
    if (s >= 0) {
      timeval tv = {5, 0};
      ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
      ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
      if (::connect(s, a->ai_addr, a->ai_addrlen) == 0) {
        static const char *const OPCJA[TRYBOW] = {"Auto", "Bieg%201", "Bieg%202", "Bieg%203", "OFF"};
        char zap[256];
        if (ustaw_) {
          snprintf(zap, sizeof(zap),
                   "POST /select/Rekuperacja%%20-%%20tryb/set?option=%s HTTP/1.0\r\n"
                   "Host: %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
                   OPCJA[tryb_], REK_IP);
        } else {
          snprintf(zap, sizeof(zap),
                   "GET /select/Rekuperacja%%20-%%20tryb HTTP/1.0\r\n"
                   "Host: %s\r\nConnection: close\r\n\r\n", REK_IP);
        }
        if (::send(s, zap, strlen(zap), 0) == (int) strlen(zap)) {
          char buf[512] = {};
          int n = 0, r;
          while (n < (int) sizeof(buf) - 1 && (r = ::recv(s, buf + n, sizeof(buf) - 1 - n, 0)) > 0) n += r;
          buf[n] = 0;
          if (strstr(buf, " 200")) {
            ok = true;
            if (!ustaw_) {
              const char *p = strstr(buf, "\"state\":\"");
              if (p) {
                p += 9;
                const char *k = strchr(p, '"');
                if (k) {
                  std::string x(p, k - p);
                  if (x == "Auto") tryb.store(0);
                  else if (x == "Bieg 1") tryb.store(1);
                  else if (x == "Bieg 2") tryb.store(2);
                  else if (x == "Bieg 3") tryb.store(3);
                  else if (x == "OFF") tryb.store(4);
                }
              }
            }
          }
        }
      }
      ::close(s);
    }
    freeaddrinfo(a);
    return ok;
  }
};

inline RekHttp rek_http;

}  // namespace kolaj
