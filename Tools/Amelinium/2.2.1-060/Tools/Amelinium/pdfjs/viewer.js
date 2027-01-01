/* Amelinium: przegladarka PDF w stylu Firefoksa (T-205).
   Dokument tworzy gui.c (`show_pdf_page`): pasek #bar i pojemnik #pages.
   Bajty pliku oddaje natyw `__amel_pdf_data()`, rysuje pdf.js 3.11
   (Mozilla, Apache 2.0 - patrz LICENSE w tym katalogu) w trybie "fake
   worker", bo pdf.worker.min.js jest wczytany obok jako zwykly skrypt.
   Strona rysuje sie do <canvas>, a na ekran trafia jako <img> z
   toDataURL() - plotno nie jest u nas widoczne na ekranie.
   Kazda strona rysuje sie LENIWIE, gdy wjedzie w widok (sprawdzane co
   250 ms, bo przewijanie nie wysyla zdarzenia `scroll`), a obrazy stron
   dalekich od biezacej sa zwalniane. */
(function () {
  "use strict";
  var D = document, W = window;
  var CSS_UNITS = 96 / 72;          /* pdf.js: punkt PDF to 1/72 cala, piksel CSS 1/96 */
  var MAX_AUTO = 1.25;              /* Firefox: "Automatic Zoom" nie powieksza ponad 125% */
  var LEVELS = [0.25, 0.33, 0.5, 0.67, 0.75, 0.8, 0.9, 1, 1.1, 1.25, 1.5, 1.75, 2, 2.5, 3, 4];
  var GAP = 10, BORDER = 1, KEEP = 4;

  var box = D.getElementById("pages"), msg = D.getElementById("msg");
  var numEl = D.getElementById("num"), cntEl = D.getElementById("cnt");
  var zoomEl = D.getElementById("zoom");
  var doc = null, pages = [], zoom = 1, base = null, busy = false, cur = 0, ready = false;

  function say(t) { if (msg) msg.textContent = t; }
  function txt(el, t) { if (el && el.textContent !== t) el.textContent = t; }

  var data = null;
  try { data = W.__amel_pdf_data ? W.__amel_pdf_data() : null; } catch (e) { data = null; }
  if (!data || !data.length) { say("No PDF data."); return; }
  if (typeof pdfjsLib === "undefined") { say("The PDF viewer could not be loaded."); return; }
  pdfjsLib.GlobalWorkerOptions.workerSrc = "PROGDIR:pdfjs/pdf.worker.min.js";

  function viewW() {
    var w = D.documentElement.clientWidth || W.innerWidth || 640;
    return w;
  }
  function autoZoom() {
    var z = (viewW() - 2 * GAP - 2 * BORDER - 4) / (base.w * CSS_UNITS);
    if (z > MAX_AUTO) z = MAX_AUTO;
    if (z < LEVELS[0]) z = LEVELS[0];
    return Math.floor(z * 100) / 100;
  }
  function showZoom() { txt(zoomEl, Math.round(zoom * 100) + "%"); }

  /* Kartki o rozmiarze strony 1, dopoki strona nie zostanie wczytana. */
  function build() {
    var i, s = zoom * CSS_UNITS;
    box.textContent = "";
    msg = null;
    for (i = 0; i < pages.length; i++) {
      var P = pages[i], el = D.createElement("div");
      var vw = P.vw || base.w, vh = P.vh || base.h;
      P.w = Math.floor(vw * s);
      P.h = Math.floor(vh * s);
      P.done = false;
      P.token++;
      el.className = "pg";
      el.style.width = P.w + "px";
      el.style.height = P.h + "px";
      box.appendChild(el);
      P.el = el;
    }
    showZoom();
  }

  /* Pozycje kartek liczymy sami (padding pojemnika, ramka, odstep), zamiast
     pytac uklad o offsetTop kazdej kartki co 250 ms. */
  function tops() {
    var t = box.offsetTop + GAP, r = [], i;
    for (i = 0; i < pages.length; i++) {
      r.push(t);
      t += pages[i].h + 2 * BORDER + GAP;
    }
    return r;
  }

  function render(i) {
    var P = pages[i], tok = P.token, z = zoom;
    busy = true;
    P.done = true;
    var gp = P.page ? Promise.resolve(P.page) : doc.getPage(i + 1);
    gp.then(function (pg) {
      P.page = pg;
      var v1 = pg.getViewport({ scale: 1 });
      P.vw = v1.width; P.vh = v1.height;
      if (tok !== P.token) return null;
      var v = pg.getViewport({ scale: z * CSS_UNITS });
      var w = Math.floor(v.width), h = Math.floor(v.height);
      if (w !== P.w || h !== P.h) {
        P.w = w; P.h = h;
        P.el.style.width = w + "px";
        P.el.style.height = h + "px";
      }
      var cv = D.createElement("canvas");
      cv.width = w; cv.height = h;
      var cx = cv.getContext("2d");
      cx.fillStyle = "#ffffff";
      cx.fillRect(0, 0, w, h);
      return pg.render({ canvasContext: cx, viewport: v }).promise.then(function () {
        if (tok !== P.token) return;
        var im = D.createElement("img");
        im.width = w; im.height = h; im.alt = "";
        im.src = cv.toDataURL();
        P.el.textContent = "";
        P.el.appendChild(im);
      });
    }).catch(function (e) {
      if (tok === P.token) P.el.textContent = "Error: " + (e && e.message ? e.message : e);
    }).then(function () {
      busy = false;
      setTimeout(tick, 0);
    });
  }

  function release(i) {
    var P = pages[i];
    if (!P.done || !P.el) return;
    P.done = false;
    P.token++;
    P.el.textContent = "";
  }

  function tick() {
    if (!ready) return;
    var sy = W.scrollY || W.pageYOffset || 0, vh = W.innerHeight || 400;
    var t = tops(), i, n = pages.length, c = 0, first = -1;
    for (i = 0; i < n; i++) if (t[i] <= sy + vh / 3) c = i;
    if (c !== cur || numEl.textContent === "-") { cur = c; txt(numEl, String(c + 1)); }
    for (i = 0; i < n; i++)
      if (Math.abs(i - cur) > KEEP) release(i);
    if (busy) return;
    for (i = 0; i < n; i++) {
      var top = t[i], bot = t[i] + pages[i].h + 2 * BORDER;
      if (bot > sy && top < sy + vh && !pages[i].done) { first = i; break; }
    }
    if (first < 0 && cur + 1 < n && !pages[cur + 1].done) first = cur + 1;   /* nastepna na zapas */
    if (first >= 0) render(first);
  }

  function goTo(i) {
    if (!ready) return;
    if (i < 0) i = 0;
    if (i >= pages.length) i = pages.length - 1;
    /* pasek jest przyklejony (sticky), wiec strona staje POD nim; pierwsza
       strona - na samej gorze dokumentu */
    var bar = D.getElementById("bar"), bh = bar ? bar.offsetHeight : 0;
    W.scrollTo(0, i === 0 ? 0 : tops()[i] - GAP - bh);
    cur = i;
    txt(numEl, String(i + 1));
    setTimeout(tick, 0);
  }

  function setZoom(z) {
    if (!ready || z === zoom) return;
    var keep = cur;
    zoom = z;
    build();
    goTo(keep);
  }
  function zoomStep(dir) {
    var i;
    if (dir > 0) { for (i = 0; i < LEVELS.length; i++) if (LEVELS[i] > zoom + 0.001) return setZoom(LEVELS[i]); }
    else { for (i = LEVELS.length - 1; i >= 0; i--) if (LEVELS[i] < zoom - 0.001) return setZoom(LEVELS[i]); }
  }

  function on(id, f) { var b = D.getElementById(id); if (b) b.addEventListener("click", f); }
  on("prev", function () { goTo(cur - 1); });
  on("next", function () { goTo(cur + 1); });
  on("zout", function () { zoomStep(-1); });
  on("zin", function () { zoomStep(1); });
  on("save", function () { if (W.__amel_pdf_save) W.__amel_pdf_save(); });

  say("Loading PDF...");
  var task = pdfjsLib.getDocument({ data: data, disableFontFace: true, isEvalSupported: false, useSystemFonts: false });
  task.promise.then(function (d) {
    doc = d;
    txt(cntEl, String(d.numPages));
    d.getMetadata().then(function (m) {
      var t = m && m.info && m.info.Title;
      if (t && typeof t === "string" && t.replace(/\s+/g, "")) D.title = t;
    }).catch(function () {});
    return d.getPage(1);
  }).then(function (pg) {
    var v = pg.getViewport({ scale: 1 }), i;
    base = { w: v.width, h: v.height };
    /* T-2709: kroj bez osadzonego pliku (Helvetica, Times w starych PDF-ach) nie ma konturow, wiec z disableFontFace jego tekst znikal.
       Taki kroj, i tylko taki, idzie zwyklym fillText krojem zastepczym. */
    var co = pg.commonObjs, res = co && co.resolve;
    if (res) co.resolve = function (id, o) {
      if (o && o.missingFile && o.disableFontFace) o.disableFontFace = false;
      return res.apply(this, arguments);
    };
    for (i = 0; i < doc.numPages; i++) pages.push({ el: null, w: 0, h: 0, vw: 0, vh: 0, done: false, page: null, token: 0 });
    pages[0].page = pg; pages[0].vw = v.width; pages[0].vh = v.height;
    zoom = autoZoom();
    build();
    ready = true;
    tick();
    setInterval(tick, 250);
  }).catch(function (e) {
    say("This PDF could not be opened: " + (e && e.message ? e.message : e));
  });
})();
