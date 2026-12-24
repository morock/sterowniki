# Płytki: informacje sprawdzone w praktyce

Tylko to, co zmierzono albo zaobserwowano na prawdziwych płytkach (stan 2026-12-24).
„Brak danych” znaczy, że nie sprawdzono. Bez adresów, kluczy i nazw sieci.

## Układ i pamięć (odczyt `esptool flash-id`)

| Płytka | Układ | Flash | PSRAM |
|---|---|---|---|
| LilyGO T-Display (2 szt.) | ESP32-D0WDQ6 rev 1.1 | 16 MB | brak danych |
| ESP32 z ekranem 2,8" (CYD) | ESP32-D0WD-V3 | 4 MB | brak danych |
| ESP32-3248S035R 3,5" rezystancyjny | ESP32-D0WD-V3 | 4 MB | brak danych |
| ESP32-8048S070 7" | ESP32-S3 | 16 MB | 8 MB |
| ESP32 DevKit | ESP32-D0WD-V3 | 4 MB | brak danych |
| KinCony KC868-A6 | ESP32-D0WD-V3 | 4 MB | brak danych |
| KinCony KC868-A16 | ESP32-D0WD-V3 | `flash-id`: „Unknown” | brak danych |
| ESP32-C3 z ekranikiem 0,42" | ESP32-C3 | 4 MB (w układzie) | brak |
| Wemos S2 Mini | ESP32-S2FNR2 | 4 MB | 2 MB |
| Wemos D1 R1, D1 mini, NodeMCU | ESP8266EX | 4 MB | brak |

## Praktyczne uwagi

- Linia startowa `SPI Flash Size: 4MB` to ustawienie obrazu programu, nie rozmiar układu (płytka 16 MB też ją pokazuje).
- `flash-id` na zwykłym ESP32 nie mówi nic o zewnętrznej pamięci PSRAM.
- Wemos S2 Mini: tryb wgrywania widać jako USB `303A:0002`. Gdy po wgraniu płytka w nim zostaje, pomaga `esptool --after watchdog-reset`.
- ESPHome, pakiety: `esphome: on_boot:` zapisane w pliku płytki jako słownik (bez `-`) zastępuje listy `on_boot` z pakietów. Na S2 Mini wyłączyło to sieć modułów.
- Numery portów COM zależą od gniazda USB: po zamianie płytki w tym samym gnieździe numer zostaje. Przed wgraniem sprawdź MAC.

## Ekrany i piny (z logu startowego)

- ESP32-C3 0,42": SSD1306 72x40, I2C 0x3C.
- Wemos D1 mini z OLED Shield: SSD1306 64x48, I2C 0x3C, SDA GPIO4, SCL GPIO5.
- Wemos D1 R1 ze wspólnym programem 0.3.0: DHT GPIO14 i GPIO12, DS18B20 GPIO13, przekaźnik GPIO5, wejście GPIO4, dioda GPIO16.

## Rozmiary programu czujników (kompilacja ESPHome 2026.11.2, gałąź v0.41)

| Wariant | RAM | Flash |
|---|---|---|
| c3oled | 35,6% | 67,8% |
| s2mini | 73,8% | 59,2% |
| esp32 | 28,8% | 58,8% |
| esp8266 | 45,6% | 65,7% |
| esp8266-i2c | 48,0% | 68,0% |
| kc868a6 | 36,3% | 65,2% |
| tdisplay | 31,9% | 67,3% |
