// Instrukcje: pokazuje tylko wybraną płytkę. Bez JavaScriptu widać wszystkie, a przyciski są zwykłymi odnośnikami.
(function () {
  var wybor = document.getElementById('wybor-instrukcji');
  var karty = [].slice.call(document.querySelectorAll('.instr'));
  if (!wybor || !karty.length) return;
  function pokaz(id) {
    if (!karty.some(function (k) { return k.id === id; })) id = karty[0].id;
    karty.forEach(function (k) { k.hidden = k.id !== id; });
    [].forEach.call(wybor.children, function (a) {
      var on = a.hash === '#' + id;
      a.classList.toggle('on', on);
      if (on) a.setAttribute('aria-current', 'true'); else a.removeAttribute('aria-current');
    });
    return id;
  }
  // odnośnik do rozdziału, np. instrukcje.html#wifi, otwiera go
  function rozdzial() {
    var r = document.querySelector('#wiecej details[id="' + location.hash.slice(1).replace(/[^a-z]/g, '') + '"]');
    if (r) { r.open = true; r.scrollIntoView(); }
    return !!r;
  }
  var q = new URLSearchParams(location.search).get('plytka');
  pokaz(rozdzial() ? q : location.hash.slice(1) || q);
  rozdzial();  // jeszcze raz, bo ukrycie kart przesunęło stronę
  wybor.addEventListener('click', function (e) {
    var a = e.target.closest('a');
    if (!a) return;
    e.preventDefault();
    history.replaceState(null, '', a.hash);
    pokaz(a.hash.slice(1));
    document.getElementById(a.hash.slice(1)).scrollIntoView({ behavior: 'smooth' });
  });
  window.addEventListener('hashchange', function () { if (!rozdzial()) pokaz(location.hash.slice(1)); });
  document.addEventListener('click', function (e) { if (e.target.closest('.instr-druk')) window.print(); });
})();
