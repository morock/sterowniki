# Dom z daleka: moduł w podróży widzi wybrane rzeczy z Home Assistanta

Moduł (od wersji 0.49) łączy się przez internet z telefonu z Twoim Home Assistantem. Pokazuje do 8 odczytów i ma do 6 przycisków.
Widzi tylko to, co wpiszesz na listę. Nie przyjmie zamka, bramy, ogrzewania, alarmu ani automatyzacji.

**Uwaga:** przełącznik (`switch.`), scena i skrypt mogą sterować czymkolwiek. Nie wpisuj na listę takich, które ruszają bramę, zamek, piec albo grzejnik.

## Czego potrzeba

Home Assistant musi być dostępny spoza domu przez **https**, np. przez Nabu Casa, Cloudflare albo DuckDNS z certyfikatem.
Sprawdzenie: wyłącz w telefonie Wi-Fi i otwórz aplikację Home Assistant. Samo Tailscale nie wystarczy, bo moduł nie jest w tej sieci.

## Instalacja (raz)

1. Skopiuj folder `custom_components/bociek_dom` do folderu `config/custom_components` w Home Assistancie (np. dodatkiem Samba albo Studio Code Server).
2. Dopisz do `configuration.yaml` swoją listę:

   ```yaml
   bociek_dom:
     odczyty:
       - encja: sensor.salon_temperatura
         nazwa: Salon
       - encja: binary_sensor.okno_kuchnia
         nazwa: Okno w kuchni
     przyciski:
       - encja: light.biurko
         nazwa: Lampa biurko
   ```

3. Uruchom Home Assistanta ponownie.
4. Gdy moduł jest w domu i działa: Narzędzia deweloperskie → Akcje → **Bociek - dom z daleka: Połącz moduł**, wpisz nazwę, np. `mobilna1`.
   Jeśli Home Assistant nie zna swojego adresu z internetu, wpisz go w polu „Adres Home Assistanta”.
   Na module pojawi się „Dom z daleka: adres zapisany”.

## W podróży

1. Włącz w telefonie hotspot w paśmie **2,4 GHz** (iPhone: „Maksymalizuj zgodność”).
2. W module: Menu → Ustawienia → Siec Wi-Fi, wybierz hotspot i wpisz hasło. Następnym razem połączy się sam.
3. Menu → **Dom z daleka**.

Ustawienia w module (Ustawienia → Dom z daleka): wyłączony / poza domem / zawsze, jak często odświeżać, zapomnij adres.
Moduł łączy się tylko przy zapalonym ekranie, żeby oszczędzać baterię i internet.

## Dodatkowo

- **Wiadomość na moduł:** akcja „Wiadomość na moduł poza domem”. Pojawi się przy następnym odświeżeniu.
- **Bateria modułu:** encja `sensor.bociek_mobilna1_z_daleka`.
- **Zgubiony moduł:** akcja „Odłącz moduł”. Jego adres przestaje działać od razu.

Adres modułu jest tajny jak hasło: nie wklejaj go nigdzie. Każdy moduł ma inny.
