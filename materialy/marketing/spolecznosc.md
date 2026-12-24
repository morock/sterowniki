# Społeczność: GitHub Discussions i Discord

Podział: **problem do rozwiązania → Discussions** (zostaje, da się wyszukać), **pogawędka → Discord**, **potwierdzony błąd → Issues** (formularze już są).

## 1. GitHub Discussions (najpierw)
1. github.com/morock/sterowniki → **Settings** → **General** → **Features** → zaznacz **Discussions**.
2. Zakładka **Discussions** → ołówek przy **Categories**. Usuń zbędne i ustaw:

| Nazwa | Format | Do czego |
|---|---|---|
| Ogłoszenia | Announcement | nowe wersje |
| Problemy | Question and Answer | coś nie działa |
| Pytania | Question and Answer | jak zrobić, co kupić |
| Pomysły | Open-ended discussion | nowe funkcje |
| Pokaż swoją instalację | Open-ended discussion | zdjęcia |

3. **New discussion** → Ogłoszenia → wklej powitanie i przypnij (**Pin discussion**):
> Cześć! Tu pomagamy sobie z Boćkiem. Coś nie działa? Kategoria **Problemy**: podaj płytkę, wersję i log. Przed wklejeniem usuń hasła, nazwę Wi-Fi i adresy. Projekt jest hobbystyczny i powstaje po godzinach, więc odpowiedź może chwilę potrwać.

4. Szablon zgłoszenia: **Add file** → **Create new file** → `.github/DISCUSSION_TEMPLATE/problemy.yml` na gałęzi `main` (uwaga: push do `main` publikuje stronę i wersję testową). Nazwa pliku musi zgadzać się z końcówką adresu kategorii (`/categories/problemy`).

```yaml
body:
  - type: input
    attributes:
      label: Płytka
      placeholder: 'np. CYD 2,8" ESP32-2432S028'
    validations:
      required: true
  - type: input
    attributes:
      label: Wersja
      description: Widać ją na ekranie, w panelu WWW albo w Home Assistancie. Dopisz „testowa”, jeśli to ona.
      placeholder: np. 0.33
    validations:
      required: true
  - type: textarea
    attributes:
      label: Co się dzieje i czego się spodziewałeś?
    validations:
      required: true
  - type: textarea
    attributes:
      label: Log
      description: Usuń hasła, nazwy sieci i adresy.
      render: text
  - type: checkboxes
    attributes:
      label: Prywatność
      options:
        - label: W tekście i na zdjęciach nie ma haseł, nazwy Wi-Fi ani adresów.
          required: true
```

## 2. Discord (później)
1. Aplikacja Discord → **+** przy liście serwerów → **Stwórz własny** → **Dla klubu lub społeczności**. Nazwa: **Bociek – sterowniki dla domu**.
2. **Ustawienia serwera** → **Włącz społeczność** (kreator wymaga zweryfikowanego e-maila członków, filtra treści i kanału regulaminu).
3. Włącz sobie uwierzytelnianie dwuskładnikowe.
4. Utwórz kanały (poniżej) i ustaw `#regulamin` oraz `#ogłoszenia` tylko do odczytu.
5. **Zaproś** → edytuj link → wygasa **nigdy**. Link można potem dodać na stronę.

**Opis serwera:**
> Darmowe, otwarte sterowniki dla domu na ESP32 i ESP8266. Pomoc, testy, pomysły i zdjęcia instalacji.

| Kanał | Po co |
|---|---|
| #regulamin | zasady i linki |
| #ogłoszenia | nowe wersje |
| #przywitaj-się | kto, jaka płytka |
| #rozmowy | wszystko o projekcie |
| #pomoc | szybkie pytania; dłuższe sprawy do Discussions |
| #testy | wersje testowe |
| #nasze-instalacje | zdjęcia |
| #pomysły | propozycje |

**Regulamin:**
1. Bądź życzliwy, każdy kiedyś zaczynał.
2. Nie wklejaj haseł, kluczy, nazw Wi-Fi ani adresów, sprawdź też zdjęcia.
3. Do problemu podaj płytkę, wersję i log.
4. Bez spamu i reklam.
5. 230 V, kotły i wentylacja na własną odpowiedzialność. Rady z czatu nie zastępują fachowca ani zabezpieczeń.
6. Projekt powstaje po godzinach, nie ma gwarancji czasu odpowiedzi.
