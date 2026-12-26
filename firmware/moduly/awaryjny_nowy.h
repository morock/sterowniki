// =====================================================================
//  Program główny sam aktualizuje program awaryjny (v0.65)
//
//  Tylko moduł przenośny ze strony (generuj_moduly.py 28p). Obok manifest.json leży awaryjny.json: plik, MD5 i początek
//  sumy SHA-256 z nagłówka programu. Inny numer wersji niż w module = jest nowszy. Sama suma nie wystarcza: zmienia się przy
//  każdym budowaniu, więc do v0.67 każda publikacja wymieniała ten sam program, a główny nie mógł się wtedy zaktualizować.
//  Program awaryjny jest jeden, więc w czasie zapisu (ok. minuty) modułu nie ma co ratować. Dlatego:
//  - pierwszy sektor jest kasowany na początku, a zapisywany na końcu, po sprawdzeniu MD5: przerwany zapis nie udaje
//    dobrego programu, a moduł po restarcie zaczyna od nowa;
//  - zaczyna dopiero po 5 minutach dobrej pracy i minucie bez dotykania ekranu, nie na słabej baterii.
//  Pobiera po kawałku w pętli programu, więc ekran działa dalej.
// =====================================================================
#pragma once
#include <memory>
#include <string>
#include "awaryjny_wspolny.h"
#include "esp_heap_caps.h"
#include "esp_image_format.h"
#include "esphome/components/http_request/http_request.h"
#include "esphome/components/md5/md5.h"

namespace kolaj {

struct AwNowyPlik {
  std::string wersja, plik, md5, sha;
};
inline bool aw_nowy_opis(const std::string &j, AwNowyPlik &p) {
  auto pole = [&](const char *nazwa) -> std::string {
    size_t a = j.find(std::string("\"") + nazwa + "\"");
    if (a == std::string::npos || (a = j.find(':', a)) == std::string::npos || (a = j.find('"', a)) == std::string::npos) return "";
    const size_t b = j.find('"', a + 1);
    return b == std::string::npos ? "" : j.substr(a + 1, b - a - 1);
  };
  p = {pole("wersja"), pole("plik"), pole("md5"), pole("sha")};
  return !p.wersja.empty() && !p.plik.empty() && p.plik.find('/') == std::string::npos && p.md5.size() == 32 && p.sha.size() == 16;
}

class AwNowy {
 public:
  const char *adres = "";           // .../awaryjny.json
  esphome::http_request::HttpRequestComponent *http = nullptr;
  bool (*wolno)() = nullptr;        // automat włączony, jest sieć, bateria nie jest słaba, nikt nie dotyka ekranu
  void (*log)(const std::string &) = nullptr;
  uint32_t po_starcie = 300000;

  bool zajety() const { return stan_ != CZEKA; }
  // co 200 ms
  void tick(uint32_t ms) {
    using namespace esphome::http_request;
    switch (stan_) {
      case CZEKA:
        if (ms < (brak() ? 30000 : po_starcie) || (pytane_ && ms - pytane_ < przerwa_) || !wolno || !wolno()) return;
        pytane_ = ms | 1;
        przerwa_ = 6 * 3600000u;
        if (!aw_partycja(true)) return;
        if (polacz_(adres)) stan_ = OPIS;
        return;
      case OPIS: {
        const auto w = http_->poll();
        if (w == HttpRequestProgress::HTTP_REQUEST_PROGRESS_PENDING) return;
        AwNowyPlik p;
        bool ok = false;
        if (w == HttpRequestProgress::HTTP_REQUEST_PROGRESS_DONE && http_->status_code == 200 && http_->content_length > 0 && http_->content_length < 1024) {
          std::string t(http_->content_length, 0);
          ok = http_read_fully(http_.get(), (uint8_t *) &t[0], t.size(), 256, 5000).status == HttpReadStatus::OK && aw_nowy_opis(t, p);
        }
        rozlacz_();
        stan_ = CZEKA;
        if (!ok) {
          przerwa_ = 1800000;
          return;
        }
        if (p.sha == aw_suma()) return aw_wersja_zapisz(p.wersja);
        if (aw_wersja() == "v" + p.wersja) return;  // ta sama wersja, tylko zbudowana jeszcze raz
        plik_ = p;
        ile_ = 0;
        // szyfrowane dane przychodzą w kawałkach po 16 kB: gdy pamięć jest pocięta, nie ruszać działającego programu (Mobilna1, 0.66)
        if (!brak() && heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 28 * 1024) {
          przerwa_ = 1800000;
          return;
        }
        // miejsce na dane przed połączeniem: brak pamięci ma wyjść, zanim cokolwiek zostanie skasowane
        bufor_.reset(new (std::nothrow) uint8_t[2 * SEKTOR]);
        if (!bufor_) return koniec_("RAM");
        std::string u = adres;
        if (polacz_(u.substr(0, u.rfind('/') + 1) + p.plik)) stan_ = LACZY;
        else bufor_.reset();
        return;
      }
      case LACZY: {
        const auto w = http_->poll();
        if (w == HttpRequestProgress::HTTP_REQUEST_PROGRESS_PENDING) return;
        cel_ = aw_partycja(true);
        rozmiar_ = http_->content_length;
        if (w != HttpRequestProgress::HTTP_REQUEST_PROGRESS_DONE || http_->status_code != 200 || rozmiar_ < 65536 || rozmiar_ > cel_->size) return koniec_("polaczenie");
        ile_ = w_buforze_ = 0;
        dane_ms_ = ms;
        md5_.init();
        stan_ = POBIERA;
        return;
      }
      case POBIERA: {
        const uint32_t od = esphome::millis();
        while (ile_ < rozmiar_ && esphome::millis() - od < 60) {
          uint8_t *b = bufor_.get() + (ile_ - w_buforze_ ? SEKTOR : 0);
          const int n = http_->read_available(b + w_buforze_, std::min<size_t>(1024, SEKTOR - w_buforze_));
          if (n < 0) return koniec_("siec");
          if (!n) break;
          md5_.add(b + w_buforze_, n);
          ile_ += n, w_buforze_ += n;
          dane_ms_ = esphome::millis();
          if (w_buforze_ < SEKTOR && ile_ < rozmiar_) continue;
          const size_t poczatek = ile_ - w_buforze_;
          // pierwszy sektor czeka w pamięci do końca; stary program przestaje być ważny dopiero, gdy są już dane nowego
          if (poczatek == SEKTOR && esp_partition_erase_range(cel_, 0, SEKTOR) != ESP_OK) return koniec_("zapis");
          if (poczatek && !zapisz_(poczatek, b, w_buforze_)) return koniec_("zapis");
          w_buforze_ = 0;
        }
        if (ile_ < rozmiar_) {
          if (esphome::millis() - dane_ms_ > 30000) koniec_("cisza");
          return;
        }
        char suma[33] = "";
        md5_.calculate();
        md5_.get_hex(suma);
        if (plik_.md5 != std::string(suma, 32)) return koniec_("suma");
        rozlacz_();  // oddaje RAM przed sprawdzaniem
        if (esp_partition_write(cel_, 0, bufor_.get(), SEKTOR) != ESP_OK) return koniec_("zapis");
        const esp_partition_pos_t m = {cel_->address, cel_->size};
        esp_image_metadata_t d = {};
        const bool ok = esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &m, &d) == ESP_OK && aw_suma() == plik_.sha;
        if (!ok) esp_partition_erase_range(cel_, 0, SEKTOR);
        return koniec_(ok ? "" : "obraz");
      }
    }
  }
  // program awaryjny niecały (przerwany zapis): nie czekać na wolną chwilę
  static bool brak() { return aw_suma().empty(); }
  // ktoś klika aktualizację, a awaryjnego nie ma: pobrać go od razu, bez niego główny się nie zaktualizuje
  void teraz() {
    if (stan_ == CZEKA && brak()) pytane_ = 0;
  }

 private:
  static constexpr size_t SEKTOR = 4096;
  enum Stan : uint8_t { CZEKA, OPIS, LACZY, POBIERA };
  bool polacz_(const std::string &u) {
    http_ = http ? http->begin(u.c_str(), "GET", std::string(), {}, {}, 30000) : nullptr;
    if (!http_) przerwa_ = 1800000;
    return http_ != nullptr;
  }
  void rozlacz_() {
    if (http_) http_->end();
    http_.reset();
  }
  bool zapisz_(size_t od, uint8_t *b, size_t n) {
    while (n % 16) b[n++] = 0xFF;
    return esp_partition_erase_range(cel_, od, SEKTOR) == ESP_OK && esp_partition_write(cel_, od, b, n) == ESP_OK;
  }
  // blad: krótki powód do dziennika, "" = udało się
  void koniec_(const char *blad) {
    const bool ok = !*blad;
    const size_t ram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), blok = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    rozlacz_();
    bufor_.reset();
    stan_ = CZEKA;
    przerwa_ = ok ? 6 * 3600000u : brak() ? 120000 : 600000;
    if (ok) aw_wersja_zapisz(plik_.wersja);
    ESP_LOGI("awaryjny", "Program awaryjny %s: %s (%u B)", plik_.wersja.c_str(), ok ? "wgrany" : blad, (unsigned) ile_);
    if (log) log(std::string(ok ? TL("Nowy program awaryjny ") : TL("Nieudana aktualizacja awaryjnego ")) + plik_.wersja +
                 (ok ? "" : esphome::str_sprintf(": %s, %u kB, RAM %u/%u", blad, (unsigned) (ile_ / 1024), (unsigned) (ram / 1024), (unsigned) (blok / 1024))));
  }
  std::shared_ptr<esphome::http_request::HttpContainer> http_;
  std::unique_ptr<uint8_t[]> bufor_;
  esphome::md5::MD5Digest md5_;
  AwNowyPlik plik_;
  const esp_partition_t *cel_ = nullptr;
  size_t ile_ = 0, rozmiar_ = 0, w_buforze_ = 0;
  uint32_t pytane_ = 0, przerwa_ = 0, dane_ms_ = 0;
  Stan stan_ = CZEKA;
};
inline AwNowy aw_nowy;

}  // namespace kolaj
