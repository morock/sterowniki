// Strona /can (v0.89): podgląd ramek na żywo w przeglądarce. Chroni ją hasło strony modułu, jak /klucz.
#pragma once
#ifdef Z_CAN
#include "esphome/components/web_server_base/web_server_base.h"
#include "can_sluch.h"

namespace kolaj {

static const char CAN_HTML[] =
    "<!DOCTYPE html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>CAN</title>"
    "<style>body{font:16px sans-serif;background:#111;color:#eee;margin:1em}td{padding:2px 10px;font-family:monospace}b{color:#fd6}"
    "button{font-size:16px;padding:.5em 1em;margin:.3em .3em .3em 0}</style>"
    "<h2>Nasłuch CAN</h2><p id=s><p><button onclick='p(1)' id=z></button><button onclick='p(2)'>Znacznik</button><table id=t></table>"
    "<script>let o={};function p(n){fetch('/can',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'p='+n})}"
    "async function f(){try{let d=await(await fetch('/can?d=1')).json(),h='';s.textContent=d.stan+(d.plik?' | '+d.plik+': '+d.ile+' ramek, znaczników '+d.zn:'');"
    "z.textContent=d.plik?'Koniec zapisu':'Zapis na SD';for(let [i,x,n] of d.r){let q=o[i]||'';h+='<tr><td>'+i+'<td>';"
    "for(let k=0;k<x.length;k+=2){let c=x.substr(k,2);h+=(q&&q.substr(k,2)!=c?'<b>'+c+'</b>':c)+' '}h+='<td>'+n+'/s';o[i]=x}t.innerHTML=h}"
    "catch(e){s.textContent='Brak połączenia z modułem'}setTimeout(f,1000)}f()</script>";

class CanStrona : public esphome::web_server_idf::AsyncWebHandler {
 public:
  void start() {
    auto *b = esphome::web_server_base::global_web_server_base;
    if (b) b->add_handler(this);
  }
  bool canHandle(esphome::web_server_idf::AsyncWebServerRequest *r) const override {
    char b[esphome::web_server_idf::AsyncWebServerRequest::URL_BUF_SIZE];
    return (r->method() == HTTP_GET || r->method() == HTTP_POST) && r->url_to(b) == "/can";
  }
  void handleRequest(esphome::web_server_idf::AsyncWebServerRequest *r) override {
    if (r->method() == HTTP_POST) {
      const std::string p = r->arg("p");
      if (p == "1" || p == "2") can.polecenie = p[0] - '0';  // wykona pętla główna
      return r->send(200, "text/plain", "OK");
    }
    if (!r->hasArg("d")) return r->send(200, "text/html", CAN_HTML);
    std::string j = "{\"stan\":\"" + can.stan() + "\",\"plik\":\"" + (can.zapisuje() ? can.plik() : std::string("")) +
                    esphome::str_sprintf("\",\"ile\":%u,\"zn\":%d,\"r\":[", (unsigned) can.w_pliku, can.znacznik);
    if (can.t && can.wl()) {
      const int n = can.t->n;
      j.reserve(j.size() + n * 40 + 8);
      for (int i = 0; i < n; i++) {
        const CanWpis x = can.t->w[i];
        j += (i ? ",[\"" : "[\"") + can_nr(x.id) + "\",\"";
        char b[4];
        for (int k = 0; k < x.dl; k++) snprintf(b, sizeof(b), "%02X", x.d[k]), j += b;
        j += "\"," + std::to_string(x.hz) + "]";
      }
    }
    auto *o = r->beginResponse(200, "application/json", j + "]}");
    o->addHeader("Cache-Control", "no-store");
    r->send(o);
  }
};
inline CanStrona can_strona;

}  // namespace kolaj
#endif
