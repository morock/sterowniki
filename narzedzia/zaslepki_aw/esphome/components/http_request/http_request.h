#pragma once
#include <functional>
#include <list>
#include <memory>
#include <string>
extern std::string opis;
extern std::vector<uint8_t> plik;
namespace esphome::http_request {
enum class HttpRequestProgress { HTTP_REQUEST_PROGRESS_PENDING, HTTP_REQUEST_PROGRESS_DONE, HTTP_REQUEST_PROGRESS_FAILED };
enum class HttpReadStatus { OK, ERROR };
struct HttpReadResult { HttpReadStatus status; };
inline int kod_pliku = 200;        // próby: 404, zerwanie po tylu bajtach, cisza po tylu bajtach
inline size_t zerwij = SIZE_MAX, cisza = SIZE_MAX;
struct HttpContainer {
  int status_code = 200;
  size_t content_length = 0, gdzie = 0;
  const uint8_t *d = nullptr;
  bool to_plik = false;
  HttpRequestProgress poll() { return HttpRequestProgress::HTTP_REQUEST_PROGRESS_DONE; }
  int read_available(uint8_t *b, size_t n) {
    if (to_plik && (gdzie >= zerwij || najwiekszy_blok < 17000)) return -1;  // brak bufora TLS = błąd odczytu, jak na Mobilna1
    if (to_plik && gdzie >= cisza) return 0;
    n = std::min(n, content_length - gdzie);
    if (n > 7) n -= gdzie % 7;  // nierówne porcje
    memcpy(b, d + gdzie, n);
    gdzie += n;
    zegar += 5;
    return n;
  }
  void end() {}
};
inline std::string ostatni_adres;
struct HttpRequestComponent {
  std::shared_ptr<HttpContainer> begin(const char *u, const char *, std::string, std::list<int>, std::list<int>, uint32_t) {
    auto c = std::make_shared<HttpContainer>();
    ostatni_adres = u;
    c->to_plik = ostatni_adres.find(".json") == std::string::npos;
    if (c->to_plik) c->d = plik.data(), c->content_length = plik.size(), c->status_code = kod_pliku;
    else c->d = (const uint8_t *) opis.data(), c->content_length = opis.size();
    return c;
  }
};
inline HttpReadResult http_read_fully(HttpContainer *c, uint8_t *b, size_t n, size_t, uint32_t) { memcpy(b, c->d, n); return {HttpReadStatus::OK}; }
}
