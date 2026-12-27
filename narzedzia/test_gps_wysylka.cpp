// Wysyłka tras do prawdziwego odbiornika (trasy_odbior.py na tym komputerze) i "gdzie zaparkowałem":
//   g++ -std=c++20 -Wall -fsanitize=address,undefined -I firmware/moduly -I narzedzia/zaslepki_gps narzedzia/test_gps_wysylka.cpp -lcrypto -o /tmp/tw && /tmp/tw narzedzia
#include <csignal>
#include <fstream>
#include <sstream>
#include <sys/wait.h>
#include "gps.h"
#include "gps_wysylka.h"
using namespace gps;
static int ile, zle;
#define SPR(x) (ile++, (x) ? 0 : (zle++, printf("ZLE %d: %s\n", __LINE__, #x)))
static std::string plik(const std::string &p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static bool jest(const std::string &p) { struct stat s; return stat(p.c_str(), &s) == 0; }
static uint32_t ms = 1000;
static Wysylka::Wynik do_wyniku(Wysylka &w, bool wolno = true, int maks = 3000) {
  w.teraz(), w.wynik = Wysylka::NIC;
  for (int i = 0; i < maks; i++) { ms += 20; if (w.tick(ms, wolno)) return w.wynik; if (w.trwa()) usleep(2000); else w.teraz(); }
  return Wysylka::NIC;
}
int main(int, char **a) {
  // ---- parking ----
  { Parking p; Dane d; d.uzyte = 8, d.hdop = 1, d.ruch_ok = true; double dl = 21; time_t t = 1798329600; uint32_t m = 1000; int razy = 0; double postoj = 0;
    auto sek = [&](float v, int n) { for (int i = 0; i < n; i++) { m += 1000, t++; d.predk = v; dl += v / 3.6 / 68155; d.szer = 52.2, d.dlug = dl; razy += p.krok(d, m, t); } };
    sek(0, 60), sek(4, 120); SPR(!razy);  // spacer to nie jazda
    sek(50, 120), sek(5, 8), sek(0, 3), sek(4, 5); SPR(!razy);  // manewry z krótkim zatrzymaniem
    sek(0, 4); postoj = dl; sek(0, 2); SPR(razy == 1 && std::abs(p.a.dlug / 1e6 - postoj) < 1e-5);
    sek(4.5, 600); SPR(razy == 1 && std::abs(p.a.dlug / 1e6 - postoj) < 1e-5);  // spacer z modułem w ręku nie przesuwa auta
    SPR(std::abs(odleglosc(52.2, dl, 52.2, p.a.dlug / 1e6) - 750) < 15); SPR(std::abs(namiar(52.2, dl, 52.2, p.a.dlug / 1e6) - 270) < 1);
    sek(40, 60); d.ruch_ok = false; for (int i = 0; i < 70; i++) m += 1000, razy += p.krok(d, m, 0); SPR(razy == 2);  // garaż podziemny
    d.ruch_ok = true; const double w = p.a.dlug; sek(20, 30), sek(5, 200); SPR(razy == 3 && p.a.dlug > w);  // wysiadka w biegu
    SPR(std::abs(namiar(52, 21, 53, 21)) < 0.1 && std::abs(namiar(52, 21, 51, 21) - 180) < 0.1 && std::abs(namiar(52, 21, 52.01, 21.0162) - 45) < 1); }
  // ---- wysyłka ----
  char kat[] = "/tmp/trasyXXXXXX"; const std::string K = mkdtemp(kat), D = K + "/serwer", T = K + "/trasy"; mkdir(T.c_str(), 0775), mkdir(D.c_str(), 0775);
  Wysylka w; w.katalog = T, w.modul = "Mój moduł 1";
  SPR(do_wyniku(w, true, 200) == Wysylka::NIC);  // bez kodu nic nie robi
  std::ofstream(D + "/kod.txt") << "tajny12345\n"; w.kod = "tajny12345";
  SPR(do_wyniku(w, true, 200) == Wysylka::NIC && w.czeka == 0);  // nie ma tras: o nic nie pyta
  std::string duzy; for (int i = 0; i < 9000; i++) duzy += "<trkpt lat=\"52.2\" lon=\"21." + std::to_string(i) + "\"/>\n";
  auto ustaw = [&] { std::ofstream(T + "/2026-12-27_21-42.gpx", std::ios::binary) << duzy; std::ofstream(T + "/2026-12-28_07-01.gpx") << "druga"; }; ustaw();
  SPR(do_wyniku(w) == Wysylka::BRAK_KOMPUTERA && jest(T + "/2026-12-27_21-42.gpx"));
  const pid_t s = fork();
  if (!s) { freopen((K + "/log").c_str(), "w", stdout); execlp("python3", "python3", "-u", (std::string(a[1]) + "/trasy_odbior.py").c_str(), D.c_str(), nullptr); _exit(1); }
  sleep(1);
  w.kod = "zlykod123"; SPR(do_wyniku(w) == Wysylka::ZLY_KOD && jest(T + "/2026-12-27_21-42.gpx")); w.kod = "tajny12345";
  SPR(do_wyniku(w) == Wysylka::OK); SPR(w.wyslane == 1 && w.czeka == 1);
  SPR(plik(D + "/M__j_modu___1/2026-12-27_21-42.gpx") == duzy && jest(T + "/wyslane/2026-12-27_21-42.gpx") && !jest(T + "/2026-12-27_21-42.gpx"));
  SPR(do_wyniku(w) == Wysylka::OK && w.czeka == 0 && plik(D + "/M__j_modu___1/2026-12-28_07-01.gpx") == "druga");
  SPR(do_wyniku(w, true, 200) == Wysylka::NIC);
  // przerwanie w połowie (ruszył): plik zostaje i idzie jeszcze raz
  ustaw(); w.teraz(); for (int i = 0; i < 60; i++) ms += 20, w.tick(ms, true), usleep(2000); w.tick(ms, false); SPR(!w.trwa() && jest(T + "/2026-12-27_21-42.gpx"));
  SPR(do_wyniku(w) == Wysylka::OK && plik(D + "/M__j_modu___1/2026-12-27_21-42.gpx") == duzy);
  // inna trasa o tej samej nazwie nie kasuje pierwszej
  remove((T + "/2026-12-28_07-01.gpx").c_str()); std::ofstream(T + "/2026-12-28_07-01.gpx") << "inna"; SPR(do_wyniku(w) == Wysylka::OK && plik(D + "/M__j_modu___1/2026-12-28_07-01.gpx") == "druga");
  kill(s, SIGINT); waitpid(s, nullptr, 0); printf("%s", plik(K + "/log").c_str()); system(("rm -rf " + K).c_str());
  printf("%d/%d\n", ile - zle, ile); return zle;
}
