"""Test integracji na prawdziwym Home Assistancie (pytest-homeassistant-custom-component).

  pip install pytest-homeassistant-custom-component
  cd narzedzia/ha && pytest -q test_bociek_dom.py
"""
import pytest
import voluptuous as vol
from homeassistant.exceptions import ServiceValidationError
from homeassistant.setup import async_setup_component
from pytest_homeassistant_custom_component.common import async_mock_service

from custom_components.bociek_dom import CONFIG_SCHEMA

KONF = {"bociek_dom": {
    "odczyty": [{"encja": "sensor.salon", "nazwa": "Salon"}, {"encja": "binary_sensor.okno", "nazwa": "Okno łazienki; duże"}, {"encja": "sensor.brak"}],
    "przyciski": [{"encja": "light.biurko", "nazwa": "Lampa"}, {"encja": "script.noc"}]}}


@pytest.fixture(autouse=True)
def wlacz(enable_custom_integrations):
    yield


@pytest.fixture
async def dom(hass, hass_client_no_auth):
    hass.config.external_url = "https://dom.example.com"
    hass.states.async_set("sensor.salon", "21.437", {"unit_of_measurement": "°C"})
    hass.states.async_set("binary_sensor.okno", "off")
    hass.states.async_set("light.biurko", "on")
    esp = async_mock_service(hass, "esphome", "mobilna1_dom_z_daleka")
    swiatlo = async_mock_service(hass, "light", "toggle")
    assert await async_setup_component(hass, "bociek_dom", KONF)
    await hass.services.async_call("bociek_dom", "polacz", {"modul": "mobilna1"}, blocking=True)
    adres = esp[0].data["adres"]
    assert adres.startswith("https://dom.example.com/api/webhook/") and len(adres) < 36 + 65
    return hass, await hass_client_no_auth(), adres.removeprefix("https://dom.example.com"), swiatlo


async def test_odczyt(dom):
    hass, k, sc, _ = dom
    r = await k.post(sc, json={"m": "x", "bat": 84, "lad": 0, "wifi": -61})
    t = (await r.text()).split("\n")
    assert r.status == 200 and t[0].startswith("BOCIEK1;") and t[0].endswith(";0")
    assert t[1:4] == ["O;Salon;21.4 °C", "O;Okno lazienki, duze;NIE", "O;sensor.brak;--"]
    assert t[4] == "P;Lampa;1" and t[5].endswith(";2") and t[-2:] == ["K", ""]
    assert hass.states.get("sensor.bociek_mobilna1_z_daleka").state == "84"


async def test_przycisk_raz(dom):
    _, k, sc, swiatlo = dom
    for _ in range(2):  # powtórzone zapytanie nie przełącza drugi raz
        r = await k.post(sc, json={"p": 0, "nr": 77})
        assert (await r.text()).split("\n")[0].endswith(";1")
    assert len(swiatlo) == 1 and swiatlo[0].data["entity_id"] == "light.biurko"
    for zle in ({"p": 9, "nr": 1}, {"p": -1, "nr": 2}, {"p": True, "nr": 3}, {"p": "0", "nr": 4}, {"p": 0}):
        assert (await (await k.post(sc, json=zle)).text()).split("\n")[0].endswith(";2")
    assert len(swiatlo) == 1


async def test_smieci(dom):
    _, k, sc, swiatlo = dom
    for d in (b"", b"[1]", b"{", b"\xff\xfe", b"x" * 5000):
        assert (await k.post(sc, data=d)).status == 400
    assert (await k.get(sc)).status == 405 and not swiatlo


async def test_wiadomosc(dom):
    hass, k, sc, _ = dom
    await hass.services.async_call("bociek_dom", "wiadomosc", {"tekst": "Obiad; już\ngotowy"}, blocking=True)
    w = [x for x in (await (await k.post(sc, json={})).text()).split("\n") if x.startswith("W;")]
    assert len(w) == 1 and w[0].endswith(";Obiad, juz gotowy")
    t = await (await k.post(sc, json={"mam": int(w[0].split(";")[1])})).text()
    assert "W;" not in t


async def test_odlacz_i_nowy_adres(dom):
    hass, k, sc, _ = dom
    await hass.services.async_call("bociek_dom", "odlacz", {"modul": "mobilna1"}, blocking=True)
    r = await k.post(sc, json={})
    assert await r.text() == ""  # nieznany adres: pusta odpowiedź
    with pytest.raises(ServiceValidationError):
        await hass.services.async_call("bociek_dom", "polacz", {"modul": "nieznany"}, blocking=True)
    with pytest.raises(ServiceValidationError):
        await hass.services.async_call("bociek_dom", "polacz", {"modul": "mobilna1", "adres": "http://dom"}, blocking=True)


async def test_zakazane_encje():
    for e in ("lock.drzwi", "cover.brama", "climate.kociol", "alarm_control_panel.dom", "automation.x"):
        with pytest.raises(vol.Invalid):
            CONFIG_SCHEMA({"bociek_dom": {"przyciski": [{"encja": e}]}})
