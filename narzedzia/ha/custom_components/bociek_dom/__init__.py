"""Bociek - dom z daleka: moduł poza domem widzi i przełącza tylko to, co jest na liście.

Każdy moduł dostaje własny, losowy adres (webhook). Odpowiedź to kilka krótkich linii tekstu, bo moduł
ma mało pamięci. Adres nie daje dostępu do niczego innego w Home Assistancie.

configuration.yaml:
  bociek_dom:
    odczyty:
      - encja: sensor.salon_temperatura
        nazwa: Salon
    przyciski:
      - encja: light.biurko
        nazwa: Lampa
"""
from __future__ import annotations

from collections import deque
import json
import logging
import re
import secrets
import time
import unicodedata

from aiohttp import web
import voluptuous as vol

from homeassistant.components import webhook
from homeassistant.const import ATTR_UNIT_OF_MEASUREMENT, STATE_UNAVAILABLE, STATE_UNKNOWN
from homeassistant.core import HomeAssistant, ServiceCall
from homeassistant.exceptions import ServiceValidationError
from homeassistant.helpers import config_validation as cv
from homeassistant.helpers.network import NoURLAvailableError, get_url
from homeassistant.helpers.storage import Store

DOMAIN = "bociek_dom"
_LOGGER = logging.getLogger(__name__)

ODCZYTOW, PRZYCISKOW, WIADOMOSCI = 8, 6, 5
MAKS_ZAPYTANIE = 512
# przełączać wolno tylko to; zamki, bramy, ogrzewanie i alarm są odrzucane przy starcie
WOLNO = {
    "light": "toggle",
    "switch": "toggle",
    "input_boolean": "toggle",
    "fan": "toggle",
    "media_player": "media_play_pause",
    "scene": "turn_on",
    "script": "turn_on",
    "input_button": "press",
}
WLACZONE = {"on", "playing", "open", "home"}
NAZWA_MODULU = re.compile(r"^[a-z0-9_-]{1,31}$")


def _przelaczana(encja: str) -> str:
    encja = cv.entity_id(encja)
    if encja.split(".")[0] not in WOLNO:
        raise vol.Invalid(f"{encja}: z daleka wolno przelaczac tylko: {', '.join(WOLNO)}")
    return encja


CONFIG_SCHEMA = vol.Schema(
    {
        DOMAIN: vol.Schema(
            {
                vol.Optional("odczyty", default=[]): vol.All(
                    cv.ensure_list,
                    [{vol.Required("encja"): cv.entity_id, vol.Optional("nazwa"): cv.string}],
                    vol.Length(max=ODCZYTOW),
                ),
                vol.Optional("przyciski", default=[]): vol.All(
                    cv.ensure_list,
                    [{vol.Required("encja"): _przelaczana, vol.Optional("nazwa"): cv.string}],
                    vol.Length(max=PRZYCISKOW),
                ),
            }
        )
    },
    extra=vol.ALLOW_EXTRA,
)


def _tekst(t: object, ile: int) -> str:
    """Bez polskich ogonków, średników i nowych linii: tak rysuje to moduł."""
    t = str(t).translate(str.maketrans({"ł": "l", "Ł": "L", ";": ",", "\n": " ", "µ": "u", "³": "3", "²": "2"}))
    t = "".join(z for z in unicodedata.normalize("NFKD", t.replace("°", "\0")) if not unicodedata.combining(z))
    t = "".join("°" if z == "\0" else z for z in t if z == "\0" or " " <= z <= "~")
    return t[:ile].strip()


class Dom:
    def __init__(self, hass: HomeAssistant, conf: dict) -> None:
        self.hass = hass
        self.odczyty = conf["odczyty"]
        self.przyciski = conf["przyciski"]
        self.store = Store(hass, 1, DOMAIN, private=True)
        self.moduly: dict[str, str] = {}  # nazwa -> adres webhooka
        self.wiadomosci: dict[str, deque] = {}
        self.nacisniete: dict[str, deque] = {}

    async def start(self) -> None:
        self.moduly = (await self.store.async_load()) or {}
        for nazwa, wid in self.moduly.items():
            self._rejestruj(nazwa, wid)

    def _rejestruj(self, nazwa: str, wid: str) -> None:
        async def obsluz(hass, webhook_id, request):
            return await self.zapytanie(nazwa, request)

        webhook.async_register(self.hass, DOMAIN, f"Bociek {nazwa}", wid, obsluz, allowed_methods=["POST"], local_only=False)

    # ---- akcje ----
    async def polacz(self, call: ServiceCall) -> None:
        nazwa = call.data["modul"]
        usluga = f"{nazwa.replace('-', '_')}_dom_z_daleka"
        if not self.hass.services.has_service("esphome", usluga):
            raise ServiceValidationError(f"Nie ma akcji esphome.{usluga}. Modul musi byc wlaczony, w domu i miec program 0.49 lub nowszy.")
        try:
            baza = call.data.get("adres") or get_url(self.hass, allow_internal=False, allow_ip=False, require_ssl=True, prefer_cloud=True)
        except NoURLAvailableError as err:
            raise ServiceValidationError("Home Assistant nie ma adresu https spoza domu (Ustawienia -> System -> Siec).") from err
        if not baza.startswith("https://"):
            raise ServiceValidationError("Adres musi zaczynac sie od https://")
        wid = secrets.token_hex(32)
        await self.hass.services.async_call("esphome", usluga, {"adres": baza.rstrip("/") + webhook.async_generate_path(wid)}, blocking=True)
        if stary := self.moduly.pop(nazwa, None):
            webhook.async_unregister(self.hass, stary)
        self.moduly[nazwa] = wid
        self._rejestruj(nazwa, wid)
        await self.store.async_save(self.moduly)

    async def odlacz(self, call: ServiceCall) -> None:
        """Zgubiony moduł: jego adres przestaje działać od razu."""
        nazwa = call.data["modul"]
        if not (wid := self.moduly.pop(nazwa, None)):
            raise ServiceValidationError(f"Modul {nazwa} nie jest polaczony")
        webhook.async_unregister(self.hass, wid)
        self.wiadomosci.pop(nazwa, None)
        await self.store.async_save(self.moduly)

    async def wiadomosc(self, call: ServiceCall) -> None:
        cele = [call.data["modul"]] if "modul" in call.data else list(self.moduly)
        for nazwa in cele:
            if nazwa not in self.moduly:
                raise ServiceValidationError(f"Modul {nazwa} nie jest polaczony")
            self.wiadomosci.setdefault(nazwa, deque(maxlen=WIADOMOSCI)).append((secrets.randbits(31) | 1, _tekst(call.data["tekst"], 100)))

    # ---- moduł pyta ----
    async def zapytanie(self, nazwa: str, request: web.Request) -> web.Response:
        surowe = await request.content.read(MAKS_ZAPYTANIE + 1)
        try:
            d = json.loads(surowe) if len(surowe) <= MAKS_ZAPYTANIE else None
        except ValueError:
            d = None
        if not isinstance(d, dict):
            return web.Response(status=400)
        self._stan_modulu(nazwa, d)
        # moduł potwierdza wiadomości, które już pokazał; bez tego przyjdą jeszcze raz
        mam = d.get("mam")
        kolejka = self.wiadomosci.get(nazwa)
        if kolejka and isinstance(mam, int):
            self.wiadomosci[nazwa] = kolejka = deque((w for w in kolejka if w[0] != mam), maxlen=WIADOMOSCI)
        wynik = await self._nacisnij(nazwa, d.get("p"), d.get("nr"))
        return web.Response(text=self.odpowiedz(kolejka, wynik), content_type="text/plain")

    async def _nacisnij(self, nazwa: str, p: object, nr: object) -> int:
        """Wynik: 0 = nic nie naciśnięto, 1 = zrobione, 2 = nie udało się."""
        if p is None:
            return 0
        if type(p) is not int or type(nr) is not int or not 0 <= p < len(self.przyciski):
            return 2
        byly = self.nacisniete.setdefault(nazwa, deque(maxlen=20))
        if nr in byly:  # powtórzone po zerwanym połączeniu: drugi raz nie przełączać
            return 1
        byly.append(nr)
        encja = self.przyciski[p]["encja"]
        domena = encja.split(".")[0]
        try:
            await self.hass.services.async_call(domena, WOLNO[domena], {"entity_id": encja}, blocking=domena != "script")
        except Exception:  # noqa: BLE001  - moduł ma dostać odpowiedź, a powód zostaje w logu
            _LOGGER.exception("%s: przycisk %s nie zadzialal", nazwa, encja)
            return 2
        return 1

    def _stan_modulu(self, nazwa: str, d: dict) -> None:
        def liczba(k: str, od: float, do: float):
            x = d.get(k)
            return x if type(x) in (int, float) and od <= x <= do else None

        self.hass.states.async_set(
            f"sensor.bociek_{nazwa.replace('-', '_')}_z_daleka",
            liczba("bat", 0, 100) if liczba("bat", 0, 100) is not None else STATE_UNKNOWN,
            {
                "friendly_name": f"{nazwa}: bateria poza domem",
                "unit_of_measurement": "%",
                "device_class": "battery",
                "laduje": bool(d.get("lad")),
                "wifi_dbm": liczba("wifi", -120, 0),
                "widziany": int(time.time()),
            },
        )

    def _nazwa(self, poz: dict) -> str:
        stan = self.hass.states.get(poz["encja"])
        return _tekst(poz.get("nazwa") or (stan.name if stan else poz["encja"]), 23)

    def odpowiedz(self, kolejka, wynik: int) -> str:
        t = [f"BOCIEK1;{int(time.time())};{wynik}"]
        for poz in self.odczyty:
            stan = self.hass.states.get(poz["encja"])
            if stan is None or stan.state in (STATE_UNAVAILABLE, STATE_UNKNOWN):
                w = "--"
            else:
                w = stan.state
                try:
                    f = float(w)
                    w = f"{f:.0f}" if abs(f) >= 100 or f == int(f) else f"{f:.1f}"
                except (ValueError, OverflowError):
                    w = {"on": "TAK", "off": "NIE", "open": "otwarte", "closed": "zamkniete", "home": "w domu", "not_home": "poza domem"}.get(w, w)
                if j := stan.attributes.get(ATTR_UNIT_OF_MEASUREMENT):
                    w += f" {j}"
            t.append(f"O;{self._nazwa(poz)};{_tekst(w, 15)}")
        for poz in self.przyciski:
            stan = self.hass.states.get(poz["encja"])
            s = 2 if stan is None or stan.state == STATE_UNAVAILABLE else int(stan.state in WLACZONE)
            t.append(f"P;{self._nazwa(poz)};{s}")
        if kolejka:
            t.append(f"W;{kolejka[0][0]};{kolejka[0][1]}")
        return "\n".join(t) + "\nK\n"


async def async_setup(hass: HomeAssistant, config: dict) -> bool:
    if DOMAIN not in config:
        return True
    dom = Dom(hass, config[DOMAIN])
    await dom.start()
    modul = vol.All(cv.string, vol.Match(NAZWA_MODULU))
    hass.services.async_register(DOMAIN, "polacz", dom.polacz, vol.Schema({vol.Required("modul"): modul, vol.Optional("adres"): cv.string}))
    hass.services.async_register(DOMAIN, "odlacz", dom.odlacz, vol.Schema({vol.Required("modul"): modul}))
    hass.services.async_register(DOMAIN, "wiadomosc", dom.wiadomosc, vol.Schema({vol.Required("tekst"): cv.string, vol.Optional("modul"): modul}))
    return True
