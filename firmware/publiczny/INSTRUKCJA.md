# Bociek – pierwsze uruchomienie i zdalny dostęp

## 1. Instalacja (przez USB, raz)
1. Otwórz https://morock.github.io/sterowniki/instalacja.html w Chrome lub Edge.
2. Podłącz płytkę kablem USB-C, kliknij **Zainstaluj Bocieka** i wybierz port.
   Nowa płytka nie pojawia się na liście? Przytrzymaj **BOOT**, podłącz kabel, puść.
3. Po instalacji wpisz nazwę i hasło swojej sieci Wi-Fi.

Bez komputera: moduł bez Wi-Fi tworzy sieć awaryjną
**Bociek** z hasłem **`Bociek-sqvfdj`**. Połącz się z nią telefonem,
a otworzy się strona wyboru sieci Wi-Fi.

## 2. Panel WWW
Adres modułu jest na ekranie **Informacje**. Otwórz go w przeglądarce telefonu.
Na początku panel jest **bez hasła**: ustaw je od razu w grupie
**Zdalny dostęp → Panel WWW – hasło** (login: `admin`).
Hasło zapisuje się w module i przetrwa aktualizacje.
Zapomniane hasło: na ekranie modułu **Ustawienia → ZDALNY DOSTEP → Usun**
(przytrzymaj) albo w Home Assistant przycisk **Panel WWW – usuń hasło**.

## 3. Home Assistant w tej samej sieci
HA sam wykryje moduł (ESPHome). Przy dodawaniu HA ustawia klucz szyfrowania
i zapisuje go w module. Od tej chwili połączenie jest zawsze szyfrowane.

## 4. Home Assistant poza siecią modułu (MQTT)
Gdy moduł stoi w innym miejscu niż HA:
1. Załóż serwer MQTT z szyfrowaniem (np. darmowy HiveMQ Cloud) albo udostępnij
   swój Mosquitto z certyfikatem (port 8883).
2. W HA dodaj integrację **MQTT** z tym samym serwerem.
3. W panelu WWW modułu, grupa **Zdalny dostęp**: wpisz adres serwera, port,
   login i hasło, włącz **MQTT – połącz z serwerem** i naciśnij
   **Uruchom ponownie (zastosuj MQTT)**.
4. Stan połączenia widać na ekranie **Ustawienia → ZDALNY DOSTEP → MQTT**.

Moduł widoczny przez MQTT pojawi się w HA jako osobne urządzenie. Jeśli HA widzi
go też w sieci lokalnej (ESPHome), używaj jednego sposobu, żeby nie mieć
podwójnych encji.

## 5. Aktualizacje
Moduł co 6 godzin sprawdza stronę projektu i sam instaluje nową wersję
(**Aktualizuj automatycznie**, domyślnie włączone). Ręcznie: przycisk
**Sprawdź aktualizację** albo encja aktualizacji w HA. Działa wszędzie, gdzie
moduł ma internet. Ustawienia, hasła i dane kotła zostają.

Program wgrywa się tylko ze strony projektu albo przez USB. Wgrywanie przez
sieć lokalną jest wyłączone, żeby nikt w tej sieci nie podmienił programu.

## 6. Podłączenie – tryb kotła (od v0.15)
Tryb wybierasz w **Ustawienia → TRYB MODULU → Praca jako**. Zmiana trybu restartuje moduł.

| Złącze / pin | GPIO | Podłączenie |
|---|---|---|
| P2 pin 2 | IO6 | DHT22 zewnątrz (DATA) |
| P2 pin 3 | IO7 | DHT22 kotłownia (DATA) |
| P2 pin 4 | IO15 | DHT22 dom (DATA) |
| P2 pin 5 | IO16 | DHT22 nawiew kotłowni (DATA) |
| P2 pin 7 | IO9 | pompa CO – wyjście modułu optoizolacji 230 V |
| P2 pin 8 | IO14 | podajnik (ślimak) – wyjście modułu optoizolacji 230 V |
| F1 pin 3 (RXD) | IO44 | 1-Wire: czujniki DS18B20 równolegle + rezystor 4,7 kΩ DATA–3,3V |
| P3/P4 | 3,3V / GND | zasilanie czujników i modułów (moduły optoizolacji zasilaj z 3,3 V) |
| P3/P4 | IO17 / IO18 | wolne (magistrala I2C) |

Czujniki DS18B20 przypisujesz do miejsc (woda, powrót, spaliny, piwnica) w
**Ustawienia → KOCIOL – CZUJNIKI DS18B20**. DS18B20 mierzy do 125 °C, więc na rurze
spalinowej montuj go w chłodniejszym miejscu. Strona 230 V modułów optoizolacji to
napięcie sieciowe – podłączaj przy wyłączonym kotle albo poproś elektryka.
