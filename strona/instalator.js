// Kreator instalacji Boćka: płytka -> aplikacja -> przycisk ESP Web Tools.
(function () {
  var box = document.getElementById('instalator');
  if (!box) return;
  var lang = document.documentElement.lang === 'en' ? 'en' : 'pl';
  var root = box.dataset.root || '';
  var T = {
    pl: { wkrotce: 'wkrótce', brak: 'Dla tej płytki nie ma jeszcze gotowej aplikacji.', wersja: 'wersja',
          prep: '3. Podłącz czujniki', pin: 'Co gdzie podłączyć na tej płytce →', strona: 'plytki.html',
          bez: 'Na start nic nie musisz podłączać: wystarczy kabel USB.', schemat: 'Schemat podłączenia płytki ',
          tylkoTest: '(na razie tylko wersja testowa)',
          dlSsid: 'Nazwa sieci może mieć najwyżej 32 znaki (polskie litery liczą się podwójnie).',
          dlHaslo: 'Hasło Wi-Fi ma od 8 do 63 znaków. Sieć bez hasła: zostaw pole puste.',
          bezSsid: 'Wpisz też nazwę sieci Wi-Fi.', czekaj: 'Jeszcze chwila, przygotowuję dane dla modułu. Kliknij ponownie.',
          nieDaSie: 'Nie udało się przygotować danych. Wyczyść te pola i ustaw Wi-Fi po instalacji.' },
    en: { wkrotce: 'coming soon', brak: 'No app is available for this board yet.', wersja: 'version',
          prep: '3. Connect the sensors', pin: 'What goes where on this board →', strona: 'boards.html',
          bez: 'You do not need to connect anything to start: a USB cable is enough.', schemat: 'Wiring diagram of the board ',
          tylkoTest: '(testing version only for now)',
          dlSsid: 'The network name can have at most 32 characters (accented letters count twice).',
          dlHaslo: 'A Wi-Fi password has 8 to 63 characters. Open network: leave the field empty.',
          bezSsid: 'Enter the Wi-Fi network name too.', czekaj: 'One moment, preparing the data for the module. Click again.',
          nieDaSie: 'The data could not be prepared. Clear these fields and set Wi-Fi after installing.' }
  }[lang];
  var elPlytki = document.getElementById('wybor-plytki');
  var elAplikacje = document.getElementById('wybor-aplikacji');
  var elWersja = document.getElementById('fw-wersja');
  var elUwaga = document.getElementById('fw-uwaga');
  var przycisk = document.getElementById('instaluj');
  var elPrep = document.getElementById('fw-prep');
  var elTestowa = document.getElementById('kanal-testowy');
  var katalog, plytka, aplikacja, nrRysowania = 0;

  function przyciskWyboru(nazwa, opis, aktywny, wybrany, klik, img) {
    var b = document.createElement('button');
    b.type = 'button';
    b.className = 'choice' + (wybrany ? ' on' : '') + (img ? ' z-foto' : '');
    b.disabled = !aktywny;
    b.setAttribute('aria-pressed', wybrany ? 'true' : 'false');
    b.innerHTML = (img ? '<img alt="" loading="lazy">' : '') + '<b></b><small></small>';
    if (img) b.firstChild.src = root + img;
    b.querySelector('b').textContent = nazwa;
    b.querySelector('small').textContent = opis;
    b.addEventListener('click', klik);
    return b;
  }

  function buildyDla(p) {
    return katalog.buildy.filter(function (b) { return b.plytka === p; });
  }

  // --- nazwa i Wi-Fi wpisane przed instalacją: dodatkowa część manifestu z ustawieniami (nvs.js) ---
  var elStart = document.getElementById('fw-start');
  var elBlad = document.getElementById('start-blad');
  var pola = {};
  ['nazwa', 'ssid', 'haslo'].forEach(function (k) { pola[k] = document.getElementById('start-' + k); });
  var gotowy = null, stan = 'puste', nrDanych = 0, blobManifest = null;  // stan: puste | czeka | gotowe | blad

  function ustawManifest(adres, m) {
    gotowy = { adres: new URL(adres, location.href).href, m: m };
    if (elStart) elStart.hidden = !(m.bociek_start && window.BociekNvs);
    przygotuj();
  }
  function bladPol(d) {
    var b = new TextEncoder();
    if (b.encode(d.ssid).length > 32) return T.dlSsid;
    if (d.haslo && !d.ssid) return T.bezSsid;
    var n = b.encode(d.haslo).length;
    if (n && (n < 8 || n > 64 || (n === 64 && !/^[0-9a-f]{64}$/i.test(d.haslo)))) return T.dlHaslo;
    return '';
  }
  function pokazBlad(t) { elBlad.textContent = t; elBlad.hidden = !t; }
  function tabela(url) {  // tylko tabela partycji i długość pliku, a gdy serwer nie umie po kawałku, cały plik
    return fetch(url, { headers: { Range: 'bytes=32768-35839' } }).then(function (r) {
      if (!r.ok) throw new Error(r.status);
      return r.arrayBuffer().then(function (b) {
        var ile = r.status === 206 && /\/(\d+)$/.exec(r.headers.get('Content-Range') || '');
        if (r.status === 206 && !ile) throw new Error('Content-Range');
        return ile ? { t: b, ile: +ile[1] } : { t: b.slice(0x8000, 0x8C00), ile: b.byteLength };
      });
    });
  }
  function przygotuj() {
    if (!gotowy) return;
    var nr = ++nrDanych, g = gotowy, d = {}, start = {};
    przycisk.setAttribute('manifest', g.adres);
    stan = 'puste';
    if (!elStart) return;
    pokazBlad('');
    if (elStart.hidden) return;
    d.nazwa = pola.nazwa.value.trim(); d.ssid = pola.ssid.value; d.haslo = pola.haslo.value;
    if (!d.nazwa && !d.ssid && !d.haslo) return;
    if (bladPol(d)) { stan = 'blad'; return; }
    ['nazwa', 'ssid', 'haslo'].forEach(function (k) { if (d[k]) start[k] = d[k]; });
    stan = 'czeka';
    Promise.all(g.m.builds.map(function (b) {
      var czesci = b.parts.map(function (p) { return { path: new URL(p.path, g.adres).href, offset: p.offset }; });
      var glowna = czesci.filter(function (p) { return p.offset === 0; })[0];
      if (!glowna) throw new Error('offset');
      return tabela(glowna.path).then(function (x) {
        var n = window.BociekNvs.miejsce(x.t, x.ile);
        if (!n) throw new Error('nvs');
        var plik = new Blob([window.BociekNvs.partycja(n.rozmiar, 'kolaj_start', start)]);
        czesci.push({ path: URL.createObjectURL(plik), offset: n.adres });
        return Object.assign({}, b, { parts: czesci });
      });
    })).then(function (builds) {
      if (nr !== nrDanych) return;
      if (blobManifest) URL.revokeObjectURL(blobManifest);
      blobManifest = URL.createObjectURL(new Blob([JSON.stringify(Object.assign({}, g.m, { builds: builds }))], { type: 'application/json' }));
      przycisk.setAttribute('manifest', blobManifest);
      stan = 'gotowe';
      pokazBlad('');
    }).catch(function () { if (nr === nrDanych) stan = 'nie'; });
  }
  if (elStart) {
    Object.keys(pola).forEach(function (k) { pola[k].addEventListener('input', przygotuj); });
    document.getElementById('start-pokaz').addEventListener('change', function () { pola.haslo.type = this.checked ? 'text' : 'password'; });
  }
  // wpisane dane muszą trafić do modułu: z błędem albo przed ich przygotowaniem instalacja nie rusza
  przycisk.addEventListener('click', function (e) {
    if (stan === 'puste' || stan === 'gotowe') return;
    e.preventDefault(); e.stopImmediatePropagation();
    pokazBlad(stan === 'czeka' ? T.czekaj : stan === 'nie' ? T.nieDaSie
      : bladPol({ ssid: pola.ssid.value, haslo: pola.haslo.value }));
  }, true);

  function rysuj() {
    elPlytki.innerHTML = '';
    katalog.plytki.forEach(function (p) {
      var ma = buildyDla(p.id).length > 0;
      elPlytki.appendChild(przyciskWyboru(p[lang], ma ? (p['model_' + lang] || p.model) : T.wkrotce, ma, p.id === plytka,
        function () { plytka = p.id; aplikacja = null; rysuj(); }, p.img));
    });
    elAplikacje.innerHTML = '';
    var buildy = buildyDla(plytka);
    if (!aplikacja && buildy.length) aplikacja = buildy[0].aplikacja;
    buildy.forEach(function (b) {
      var a = katalog.aplikacje[b.aplikacja];
      elAplikacje.appendChild(przyciskWyboru(a[lang], '', true, b.aplikacja === aplikacja,
        function () { aplikacja = b.aplikacja; rysuj(); }));
    });
    var build = buildy.filter(function (b) { return b.aplikacja === aplikacja; })[0];
    rysujPrep(build);
    box.classList.toggle('brak', !build);
    elUwaga.textContent = build ? (build['uwaga_' + lang] || katalog.aplikacje[aplikacja]['uwaga_' + lang] || '') : T.brak;
    if (!build) return;
    // kanał testowy: te same ścieżki pod beta/ (budowane z każdej zmiany w main).
    // Aplikacja dodana po ostatnim wydaniu stabilnym ma tylko wersję testową: wtedy ją.
    var wybrana = !!(elTestowa && elTestowa.checked);
    var nr = ++nrRysowania;
    function adres(beta) { return root + (beta ? 'beta/' : '') + build.manifest + '?v=' + (box.dataset.v || 'dev'); }
    function pobierz(beta) {
      return fetch(adres(beta)).then(function (r) { return r.ok ? r.json() : Promise.reject(); })
        .then(function (m) { return { m: m, beta: beta }; });
    }
    gotowy = null; nrDanych++; stan = 'puste';
    if (elStart) { elStart.hidden = true; pokazBlad(''); }
    przycisk.setAttribute('manifest', adres(wybrana));
    elWersja.textContent = '…';
    (wybrana ? pobierz(true) : pobierz(false).catch(function () { return pobierz(true); }))
      .then(function (w) {
        if (nr !== nrRysowania) return;
        ustawManifest(adres(w.beta), w.m);
        elWersja.textContent = w.m.version + (w.beta && !wybrana ? ' ' + T.tylkoTest : '');
      })
      .catch(function () { if (nr === nrRysowania) elWersja.textContent = T.wkrotce; });
  }

  // Panel „Podłącz czujniki”: schemat płytki (jeśli jest) i link do rozpiski pinów
  function rysujPrep(build) {
    if (!elPrep) return;
    var p = katalog.plytki.filter(function (x) { return x.id === plytka; })[0];
    elPrep.hidden = !build || !p;
    if (elPrep.hidden) return;
    elPrep.innerHTML = '<p class="install-label"></p>';
    elPrep.firstChild.textContent = T.prep;
    if (p.pinout) {
      var svg = root + 'img/pinout-' + p.pinout + (lang === 'en' ? '-en' : '') + '.svg';
      var a = document.createElement('a');
      a.href = svg; a.className = 'prep-schemat';
      a.innerHTML = '<img loading="lazy">';
      a.firstChild.src = svg; a.firstChild.alt = T.schemat + p[lang];
      elPrep.appendChild(a);
    }
    var t = document.createElement('p');
    t.className = 'small';
    t.textContent = T.bez + ' ';
    if (p.pin) {
      var l = document.createElement('a');
      l.href = T.strona + '#pin-' + p.pin; l.textContent = T.pin;
      t.appendChild(l);
    }
    elPrep.appendChild(t);
  }
  // licznik instalacji (gdy na stronie jest GoatCounter): ile osób kliknęło „Zainstaluj”
  przycisk.addEventListener('click', function () {
    if (window.goatcounter && window.goatcounter.count) {
      window.goatcounter.count({ path: 'instalacja/' + plytka + '/' + aplikacja +
        (elTestowa && elTestowa.checked ? '/beta' : ''), title: 'Instalacja', event: true });
    }
  }, true);

  if (elTestowa) elTestowa.addEventListener('change', function () { if (katalog) rysuj(); });

  fetch(root + 'katalog.json?v=' + (box.dataset.v || 'dev'))
    .then(function (r) { return r.json(); })
    .then(function (k) {
      katalog = k;
      var pierwsza = k.plytki.filter(function (p) { return buildyDla(p.id).length; })[0];
      plytka = pierwsza ? pierwsza.id : k.plytki[0].id;
      // Gotowy wybór z adresu, np. instalacja.html?plytka=jc3248w535&aplikacja=radio
      var q = new URLSearchParams(location.search);
      if (buildyDla(q.get('plytka')).length) {
        plytka = q.get('plytka');
        var chce = q.get('aplikacja');
        if (chce === 'modul28') chce = 'modul28p';  // stare linki: zwykła wersja 2,8" wycofana 30.12.2026
        if (buildyDla(plytka).some(function (b) { return b.aplikacja === chce; })) aplikacja = chce;
      }
      rysuj();
    });
})();
