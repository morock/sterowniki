# Dziennik prac

Kiedy pracowaliśmy, ile to trwało i co z tego wyszło. Czas polski, liczony od pierwszej do ostatniej
wiadomości w wątku zarządcy (przybliżony, razem z czekaniem na kompilacje). Najnowszy dzień na górze.

| Sesja | Godziny | Czas | Wynik |
|---|---|---|---|
| wt./śr. 22–23.12.2026 | 23:10 – trwa (stan na 1:36) | ok. 2 h 25 min | v0.28 na 4 modułach, v0.29 i v0.30 napisane |

## 22–23.12.2026 (wtorek wieczorem / środa w nocy)

- **23:10–23:45, plan i start.** Przegląd komputerów i wątków, decyzja: jeden program na wszystkie moduły.
  Wspólny katalog `firmware/moduly`; logi ESPHome na INFO, dziennik zdarzeń zostaje.
- **23:45–0:20, porządki.** Miasto i współrzędne przeniesione do secrets.yaml. Kompilacje v0.28 na 2,8", 7" i 4,3".
  Rozpoznane płytki na USB, kopia pamięci sterownika na ESP8266. Przegląd strony i repozytorium.
- **0:35–1:20, testy i bateria.** v0.28 wgrana na PogPraca, PogPiwnica i Webasto. Ochrona baterii z Mobilna1
  przeniesiona do wspólnego programu (v0.29), kompilacja na trzy płytki. Założony notatnik pomysłów.
- **1:20–1:36, potwierdzanie ostrzeżeń (v0.30).** Obraz i dotyk na v0.28 potwierdzone, v0.28 także na pog-st7789.
  Znalezione cztery przyczyny, dla których „Rozumiem” nie uciszało wszystkich modułów; poprawka napisana,
  17 testów logiki przechodzi.

**Otwarte:** wgranie v0.29 na PogPraca, kompilacja i test v0.30, próg 3,2 V na Mobilna1.
