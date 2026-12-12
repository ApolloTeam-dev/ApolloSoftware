/*
 * ApolloAMPWeb - ApolloAMP in the web browser
 *
 * The music plays on the Amiga (Tranquillity); this page shows the skinned
 * player and sends commands. The server is the web module of ApolloAMP
 * (web.c / web_gui.c): /api/events (state, live), /api/cmd, /api/skin/...
 *
 * The main window is a port of ApolloAMP's render_main() (skin_render.c)
 * with the same tables (layout.js, made from assets_areas.c by
 * webtools/mklayout.py), so a skin looks as on the Amiga.
 *
 * Plain JavaScript, no framework, no build step.
 */
"use strict";

/* ------------------------------------------------------------------ */
/* setup                                                              */
/* ------------------------------------------------------------------ */

const L = window.AMP_LAYOUT;
const params = new URLSearchParams(location.search);

/* the token is kept in the browser: a start from the home screen has no ?t= */
const TOKEN = (() => {
  let t = params.get("t");
  try {
    if (t !== null) localStorage.setItem("amp.token", t);
    else t = localStorage.getItem("amp.token");
  } catch (e) { /* private mode */ }
  return t || "";
})();
const SKIN_FILES = ["main", "cbuttons", "shufrep", "volume", "balance", "text", "titlebar",
                    "posbar", "playpaus", "numbers", "monoster", "pledit", "eqmain", "pltext",
                    "cover", "coverbig"];             /* cover art of the playing song (first frame) */

function api(path) {
  return path + (TOKEN ? (path.includes("?") ? "&" : "?") + "t=" + encodeURIComponent(TOKEN) : "");
}

/* a text in the language of ApolloAMP (File/Language; lang.js, English without
 * a translation); args go into its %s / %ld. The title strip stays English, as
 * on the Amiga. */
function tr(text, ...args) {
  let s = ((window.AMP_LANG || {})[st.lang] || {})[text] || text;
  /* the name the user sees: the Amiga's program name (ApolloAMP+ in the release; not ApolloAMPWeb) */
  if (st.name) s = s.replace(/ApolloAMP(?![A-Za-z0-9_])/g, () => st.name);
  return args.length ? s.replace(/%(?:s|ld)/g, () => args.shift()) : s;
}

let st = { status: "idle", pos: 0, dur: -1, title: "", num: -1, count: 0, kbps: 0, khz: 0, ch: 0,
           vol: 128, bal: 50, rep: 0, shuf: 0, plv: 0, skinv: 0, video: 0 };
/* what the page may do (tooltypes on the Amiga, from the state): edit / save
 * the playlist, save the equalizer, the view of a phone (both / portrait / landscape) */
let perm = { pledit: false, eqwrite: false, view: "both" };
let stAt = performance.now();           /* when st arrived (position interpolation) */
let online = true;                      /* event stream connected and alive */
let lastEventAt = performance.now();    /* last state / analyzer frame from the Amiga */
let skinv = -1;
const img = {};                         /* skin bitmaps: name -> HTMLImageElement (or null) */

/* skin bitmaps as <img> and the first state as <script>: the page's load
 * event waits for them, so the first frame is complete */
function preloadSkin(v) {
  const box = document.getElementById("preload");
  const loads = [];
  box.textContent = "";                                   /* the bitmaps of the old skin */
  for (const n of SKIN_FILES) {
    const im = document.createElement("img");
    loads.push(new Promise(res => {
      im.onload = () => { img[n] = im; res(); };
      im.onerror = () => { img[n] = null; res(); };
    }));
    im.src = api("api/skin/" + n + ".bmp?v=" + v);
    box.appendChild(im);
  }
  return Promise.all(loads);
}

const firstSkin = preloadSkin(0);
for (const js of ["state.js", "playlist.js", "skininfo.js"]) {
  const s = document.createElement("script");
  s.src = api("api/" + js);
  document.head.appendChild(s);
}

/* ------------------------------------------------------------------ */
/* drawing primitives (skin_render.c)                                 */
/* ------------------------------------------------------------------ */

const cv = document.getElementById("main");
const g = cv.getContext("2d");
g.imageSmoothingEnabled = false;

function A(name) { return L.areas[name]; }                  /* [bmp, x1, y1, x2, y2] */
function W(a) { return a[3] - a[1] + 1; }
function H(a) { return a[4] - a[2] + 1; }

/* part of a skin bitmap to (dx, dy) of a canvas, w x h pixels */
function blitTo(ctx, bmp, sx, sy, w, h, dx, dy) {
  const im = img[bmp];
  if (!im || w <= 0 || h <= 0 || sx < 0 || sy < 0) return;
  /* clip to the bitmap (skins with smaller images) */
  w = Math.min(w, im.naturalWidth - sx);
  h = Math.min(h, im.naturalHeight - sy);
  if (w <= 0 || h <= 0) return;
  ctx.drawImage(im, sx, sy, w, h, dx, dy, w, h);
}

function blit(bmp, sx, sy, w, h, dx, dy) { blitTo(g, bmp, sx, sy, w, h, dx, dy); }

/* skin colors (pledit.txt, viscolor.txt) */
let skinInfo = { plbg: 0, pltext: 0x00ff00, vis: [], balance: 0, eq: 0, anim: 0 };
function loadSkinInfo() {
  return fetch(api("api/skininfo")).then(r => r.json()).then(i => { skinInfo = i; animLoad(); }).catch(() => {});
}
function rgbHex(c) { return "#" + (c & 0xffffff).toString(16).padStart(6, "0"); }

/* render_element(): the sprite at the top left of its area, sprite size */
function element(src) {
  const s = A(src), d = A(L.dst[src]);
  if (!s || !d) return;
  let h = H(s);
  if (src === "POSBAR_BACKGROUND" && img.posbar && img.posbar.naturalHeight < 10) h = img.posbar.naturalHeight;
  blit(s[0], s[1], s[2], W(s), h, d[1], d[2]);
}

/* render_element_dst(): the sprite at dst, area size */
function elementDst(src, dst) {
  const s = A(src), d = A(dst);
  if (!s || !d) return;
  blit(s[0], s[1], s[2], W(d), H(d), d[1], d[2]);
}

/* render_hslider_element(): slider centred on mx within its area */
function hslider(src, mx) {
  const s = A(src), d = A(L.dst[src]);
  if (!s || !d) return;
  const sw = W(s), sw2 = sw >> 1;
  let sh = H(s);
  if ((src === "POSBAR_SLIDER_UP" || src === "POSBAR_SLIDER_DOWN") && img.posbar && img.posbar.naturalHeight < 10)
    sh = img.posbar.naturalHeight;
  let x;
  if (mx < d[1] + sw2) x = d[1];
  else if (mx > d[3] - sw2) x = d[3] - sw;
  else x = mx - sw2;
  blit(s[0], s[1], s[2], sw, sh, x, d[2] + (L.dst[src] === "VOLUME" ? 1 : 0));
}

/* ------------------------------------------------------------------ */
/* text (text.bmp, 5 pixels per character)                            */
/* ------------------------------------------------------------------ */

const PUNCT = {
  ".": "DOT", ",": "COMMA", ":": "COLON", ";": "COLON", "<": "LPAREN", ">": "RPAREN", "{": "LPAREN",
  "}": "RPAREN", "|": "SLASH", "~": "MINUS", "-": "MINUS", "+": "PLUS", "_": "UNDER", "/": "SLASH",
  "\\": "BSLASH", "=": "EQUAL", "!": "EXCL", "?": "QMARK", "'": "APOST", "\"": "QUOTE", "@": "AT",
  "#": "HASH", "$": "DOLLAR", "%": "PERCENT", "&": "AMP", "*": "STAR", "(": "LPAREN", ")": "RPAREN",
  "[": "LBRACK", "]": "RBRACK", "^": "CARET", " ": "SPACE", "…": "3DOTS",
  "‘": "APOST", "’": "APOST", "‚": "APOST", "`": "APOST", "´": "APOST",
  "“": "QUOTE", "”": "QUOTE", "„": "QUOTE", "–": "MINUS", "—": "MINUS"
};

/* char_to_elem() */
function charElem(c) {
  if (/[A-Za-z]/.test(c)) return "CHAR_" + c.toUpperCase();
  if (/[0-9]/.test(c)) return "CHAR_" + c;
  if (c === "å" || c === "Å") return "CHAR_A_RING";
  if (c === "ä" || c === "Ä") return "CHAR_A_UML";
  if (c === "ö" || c === "Ö") return "CHAR_O_UML";
  if (c === "ß") return "CHAR_B";
  if (PUNCT[c]) return "CHAR_" + PUNCT[c];
  const base = c.normalize("NFD").replace(/[̀-ͯ]/g, "");
  if (base !== c && /^[A-Za-z]$/.test(base)) return "CHAR_" + base.toUpperCase();
  return null;
}

function text(str, x, y) {
  for (const c of str) {
    const e = charElem(c);
    const a = e && A(e);
    if (a) blit("text", a[1], a[2], W(a), H(a), x, y);
    x += 5;
  }
}

/* render_int_as_text(): kbps (3 characters) / kHz (2) */
function intText(i, n) {
  if (!i) return " ".repeat(n);
  if (i < 1000) return String(i).slice(0, n);
  return (i / 1000).toFixed(1).slice(0, n);
}

/* ------------------------------------------------------------------ */
/* values (calc.c)                                                    */
/* ------------------------------------------------------------------ */

const MIN_DB = -40;
function byteToSlider(v) { return v <= 0 ? 0 : Math.max(0, (20 * Math.log10(v / 255) - MIN_DB) / -MIN_DB); }
function sliderToByte(s) { return s <= 0 ? 0 : s >= 1 ? 255 : Math.round(Math.pow(10, (MIN_DB + s * -MIN_DB) / 20) * 255); }

function sliderValue(area, slider, mx) {         /* GetHSliderValue() */
  const b = A(area), s = A(slider);
  const sw = W(s), nw = W(b) - sw;
  const sx = b[1] + (sw >> 1), ex = b[3] - (sw >> 1);
  if (mx >= ex) return 1;
  if (mx <= sx) return 0;
  return (mx - sx) / nw;
}

function balanceToX(v) {                          /* balance2posx() */
  const a = A("BALANCE"), nw = (a[3] - a[1]) - 14;
  const dx = Math.max(0, Math.min(nw, Math.floor(v * nw)));
  return a[1] + dx + 7 + 1;
}

function xToBalance(mx) {                         /* posx2balance() */
  const a = A("BALANCE"), nw = (a[3] - a[1]) - 14;
  const dx = Math.max(0, Math.min(nw, mx - a[1] - 7));
  let v = dx / nw;
  if (v >= 0.475 && v <= 0.525) v = 0.5; else if (v >= 0.99) v = 1;
  return v;
}

/* ------------------------------------------------------------------ */
/* spectrum analyzer (vis.c: the bars come from the Amiga)            */
/* ------------------------------------------------------------------ */

const VIS_X = 24, VIS_Y = 43, VIS_W = 76, VIS_H = 16;
const vis = { on: false, bars: [], peaks: [] };
const visCv = document.createElement("canvas");
visCv.width = VIS_W;
visCv.height = VIS_H;
const visG = visCv.getContext("2d");

function visFrame(data) {
  if (data === "off") vis.on = false;
  else {
    vis.on = true;
    for (let i = 0; i < 19; i++) {
      vis.bars[i] = parseInt(data.substr(i * 2, 2), 16);
      vis.peaks[i] = parseInt(data.substr(38 + i * 2, 2), 16);
    }
  }
  drawMain();
}

/* vis_draw(): bars in the colors of viscolor.txt (2..17 from the top),
 * peak dots (23); background: viscolor 0 / 1 (dots), without viscolor.txt
 * the skin's own pixels */
function drawVis() {
  if (!vis.on) return;
  const id = visG.createImageData(VIS_W, VIS_H), d = id.data, col = skinInfo.vis || [];
  for (let y = 0; y < VIS_H; y++) {
    const level = VIS_H - y;
    for (let x = 0; x < VIS_W; x++) {
      const bar = x >> 2;
      let c = (!(x & 1) && (y & 1)) ? 1 : 0;
      if ((x & 3) < 3) {
        if (vis.bars[bar] >= level) c = 2 + y;
        else if (vis.peaks[bar] === level && level > 0) c = 23;
      }
      if (c <= 1 && !skinInfo.visfile) continue;          /* transparent: the skin */
      const o = (y * VIS_W + x) * 4, v = col[c] || 0;
      d[o] = (v >> 16) & 255; d[o + 1] = (v >> 8) & 255; d[o + 2] = v & 255; d[o + 3] = 255;
    }
  }
  visG.putImageData(id, 0, 0);
  g.drawImage(visCv, VIS_X, VIS_Y);
}

/* ------------------------------------------------------------------ */
/* skin animation (skin_anim.c): AmigaAMP skins with an image "anim"  */
/* (e.g. the spinning boing ball), frames of h x h side by side       */
/* ------------------------------------------------------------------ */

/* as the Amiga: at 247,89 of the main window, 18 frames per second, one
 * frame per step; it runs while the analyzer is on and no video plays and
 * stands still at its frame otherwise. The browser runs it itself (no
 * traffic): only the bitmap comes from the Amiga, when skininfo has frames */
const ANIM_X = 247, ANIM_Y = 89, ANIM_MS = 1000 / 18;
const anim = { frame: 0, at: 0, v: -1 };

function animLoad() {
  const v = Math.max(skinv, 0);
  if (!skinInfo.anim) { img.anim = null; anim.v = -1; return; }
  if (anim.v === v && img.anim) return;
  anim.v = v;
  anim.frame = 0;                                         /* a new skin starts at frame 0 */
  const im = new Image();
  im.onload = () => { if (anim.v === v) { img.anim = im; drawMain(); } };
  im.onerror = () => { if (anim.v === v) img.anim = null; };
  im.src = api("api/skin/anim.bmp?v=" + v);
}

function animFrames() {
  const im = img.anim;
  if (!im || !skinInfo.anim || !im.naturalHeight) return 0;
  return Math.min(skinInfo.anim, Math.floor(im.naturalWidth / im.naturalHeight));
}

function drawAnim() {
  const n = animFrames();
  if (!n) return;
  const h = img.anim.naturalHeight;
  if (anim.frame >= n) anim.frame = 0;
  g.drawImage(img.anim, anim.frame * h, 0, h, h, ANIM_X, ANIM_Y, h, h);
}

function animTick(now) {
  if (animFrames() > 1 && st.vis && !st.video && img.main && !document.hidden) {
    if (now - anim.at >= ANIM_MS) {
      anim.frame = (anim.frame + 1) % animFrames();
      /* steady 18 per second; after a pause (hidden tab) start from now */
      anim.at = (now - anim.at > 4 * ANIM_MS) ? now : anim.at + ANIM_MS;
      drawAnim();
    }
  } else anim.at = now;
  requestAnimationFrame(animTick);
}
requestAnimationFrame(animTick);

/* ------------------------------------------------------------------ */
/* the main window (render_main)                                      */
/* ------------------------------------------------------------------ */

const ui = {
  pressed: null,           /* area pressed with the mouse */
  drag: null,              /* "SEEKBAR" / "VOLUME" / "BALANCE" while dragging */
  dragX: 0,
  timeMode: 0,             /* 0 elapsed, 1 remaining, 2 duration (TIME_DISPLAY click) */
  plOpen: false,
  eqOpen: false,
  vol: null, bal: null,    /* while dragging */
  message: null, messageUntil: 0
};

/* the position runs on between the states, but only while the Amiga is heard */
function position() {
  if (online && st.status === "playing" && st.dur > 0) return Math.min(st.dur, st.pos + (performance.now() - stAt));
  return st.pos;
}

function shownTitle() {
  if (ui.message && performance.now() < ui.messageUntil) return ui.message;
  if (!st.count && !st.title) return (st.name || "ApolloAMP") + " (" + (st.version || "") + ")";
  return numberPrefix() + (st.title || "");
}

/* the number in front as the Amiga's main window shows it, playlist_number_prefix():
 * "02. " with as many digits as the playlist's count needs (st.num -1: none) */
function numberPrefix() {
  const n = st.count | 0, i = st.num | 0;
  if (i < 0 || i >= n) return "";
  const digits = n < 10 ? 1 : n < 100 ? 2 : n < 1000 ? 3 : n < 10000 ? 4 : 5;
  return String(i + 1).padStart(digits, "0") + ". ";
}

function drawDigits() {
  const a = A("TIME_DISPLAY");
  const showTime = st.status === "playing" || st.status === "paused" || st.status === "loading" ||
                   st.status === "buffering";
  let digits = ["DIGIT_BLANK", "DIGIT_BLANK", "DIGIT_BLANK", "DIGIT_BLANK"];
  if (showTime) {
    const pos = position();
    let t = pos;
    if (ui.timeMode === 1 && st.dur > 0) t = Math.max(0, st.dur - pos);
    else if (ui.timeMode === 2 && st.dur > 0) t = st.dur;
    const s = Math.floor(t / 1000), m = Math.floor(s / 60) % 100, r = s % 60;
    digits = [m / 10 | 0, m % 10, r / 10 | 0, r % 10].map(d => "DIGIT_" + d);
  }
  digits.forEach((d, i) => {
    const s = A(d);
    if (s) blit(s[0], s[1], s[2], W(s), H(s), a[1] + i * 12 + (i >> 1) * 6, a[2]);
  });
}

function statusSprite() {
  switch (st.status) {
    case "playing": return "STATUS_PLAYING";
    case "paused": return "STATUS_PAUSED";
    case "loading": return "STATUS_LOADING";
    case "buffering": return "STATUS_BUFFERING";
    default: return "STATUS_STOPPED";
  }
}

/* a title in n characters as the Amiga scrolls it (Title menu, TITLESCROLL:
 * st.tscroll 0 CHAR = one character per 32 frames (PAL), 1 PIXEL = st.tspeed
 * pixels per second, 2 OFF = the first n characters). s: the characters to
 * draw from dx pixels left of the area (PIXEL: one more, clipped) */
function titleScroll(t, n) {
  const mode = st.tscroll | 0;
  if (t.length <= n || mode === 2) return { s: t.slice(0, n), dx: 0 };
  const loop = t + " --- " + t;
  if (mode === 1) {
    const px = Math.floor(performance.now() / 1000 * (st.tspeed || 20)) % ((t.length + 5) * 5);
    return { s: loop.substr(Math.floor(px / 5), n + 1), dx: px % 5 };
  }
  return { s: loop.substr(Math.floor(performance.now() / 640) % (t.length + 5), n), dx: 0 };
}

function drawTitle() {
  const t = shownTitle();
  if (ui.message || t.length <= 29) { text(t.slice(0, 29), 112, 27); return; }
  const v = titleScroll(t, 29);
  g.save();
  g.beginPath();
  g.rect(112, 27, 29 * 5, 6);
  g.clip();
  text(v.s, 112 - v.dx, 27);
  g.restore();
}

/* PIXEL scrolling: the title strip every frame (drawMain runs 10 times a second) */
function titleFrame() {
  if ((st.tscroll | 0) === 1 && img.main && !document.hidden && !ui.message && shownTitle().length > 29) {
    g.drawImage(img.main, 112, 27, 29 * 5, 6, 112, 27, 29 * 5, 6);
    drawTitle();
  }
  requestAnimationFrame(titleFrame);
}
requestAnimationFrame(titleFrame);

function drawMain() {
  if (!img.main) return;
  g.drawImage(img.main, 0, 0);

  drawAnim();
  drawVis();
  drawDigits();
  element(document.hasFocus() ? "TITLEBAR_ACTIVE_NORMAL" : "TITLEBAR_INACTIVE_NORMAL");
  element(statusSprite());
  drawTitle();
  if (st.kbps) text(intText(st.kbps, 3), 111, 43);
  if (st.khz) text(intText(st.khz, 2), 156, 43);

  /* volume: background by the slider value, then the slider */
  const vol = ui.vol !== null ? ui.vol : st.vol;
  const v = byteToSlider(vol);
  elementDst("VOLUME_BAR_" + String(Math.min(27, 1 + Math.floor(27 * v))).padStart(2, "0"), "VOLUME");
  const volH = img.volume ? img.volume.naturalHeight : 0;
  if (volH >= 433) {
    const b = A("VOLUME"), sw = W(A("VOLUME_SLIDER_UP"));
    const posx = Math.floor((W(b) - sw) * v + b[1]);
    hslider(ui.drag === "VOLUME" ? "VOLUME_SLIDER_DOWN" : "VOLUME_SLIDER_UP", posx + 7);
  }

  /* balance: volume.bmp row 0 or balance.bmp, then the slider */
  const bal = (ui.bal !== null ? ui.bal : st.bal) / 100;
  if (!img.balance) elementDst("VOLUME_BAR_00", "BALANCE");
  else elementDst("BALANCE_BAR_" + String(Math.min(27, Math.floor(27 * bal))).padStart(2, "0"), "BALANCE");
  if (volH >= 433 && !(img.balance && img.balance.naturalHeight < 433)) {
    const s = A(ui.drag === "BALANCE" ? "VOLUME_SLIDER_DOWN" : "VOLUME_SLIDER_UP"), d = A("BALANCE");
    let x = balanceToX(bal) - (W(s) >> 1);
    x = Math.max(d[1], Math.min(d[1] + W(d) - W(s), x));
    blit(s[0], s[1], s[2], W(s), H(s), x, d[2] + 1);
  }

  element(ui.eqOpen ? (ui.pressed === "EQ" ? "EQ_ON_DOWN" : "EQ_ON_UP") : (ui.pressed === "EQ" ? "EQ_OFF_DOWN" : "EQ_OFF_UP"));
  element(ui.plOpen ? (ui.pressed === "PL" ? "PL_ON_DOWN" : "PL_ON_UP") : (ui.pressed === "PL" ? "PL_OFF_DOWN" : "PL_OFF_UP"));

  /* seek bar */
  element("POSBAR_BACKGROUND");
  const sb = A("SEEKBAR");
  let mx;
  if (ui.drag === "SEEKBAR") mx = ui.dragX;
  else mx = (st.dur > 0) ? Math.floor((sb[3] - sb[1] - 22) / st.dur * position()) + sb[1] + 11 : sb[1] + 11;
  hslider(ui.drag === "SEEKBAR" ? "POSBAR_SLIDER_DOWN" : "POSBAR_SLIDER_UP", mx);

  element((st.rep ? "REPEAT_ON_" : "REPEAT_OFF_") + (ui.pressed === "REPEAT" ? "DOWN" : "UP"));
  element((st.shuf ? "SHUFFLE_ON_" : "SHUFFLE_OFF_") + (ui.pressed === "SHUFFLE" ? "DOWN" : "UP"));

  elementDst(st.ch === 1 ? "MONO_ON" : "MONO_OFF", "MONO");
  elementDst(st.ch === 2 ? "STEREO_ON" : "STEREO_OFF", "STEREO");

  for (const b of ["PREV", "PLAY", "PAUSE", "STOP", "NEXT", "EJECT"])
    element(b + (ui.pressed === b ? "_DOWN" : "_UP"));
}

/* ------------------------------------------------------------------ */
/* commands and input                                                 */
/* ------------------------------------------------------------------ */

/* fire and forget: sendBeacon() is delivered even when the page closes */
function cmd(c, v) {
  const url = api("api/cmd?c=" + c + (v !== undefined ? "&v=" + Math.round(v) : ""));
  if (navigator.sendBeacon && navigator.sendBeacon(url, "")) return;
  fetch(url, { method: "POST" }).catch(() => {});
}

function flash(msg) {
  ui.message = msg;
  ui.messageUntil = performance.now() + 1500;
}

const MAIN_HIT = L.order.main.filter(n => !["MINIMIZE", "CLOSE_AMI", "CLOSE_WIN"].includes(n))
                             .sort((a, b) => L.ids[a] - L.ids[b]);

function hit(x, y) {                     /* get_clicked_area() */
  for (const n of MAIN_HIT) {
    const a = A(n);
    if (x >= a[1] && x <= a[3] && y >= a[2] && y <= a[4]) return n;
  }
  return null;
}

/* the pointer in canvas pixels; the player may be turned by 90 degrees (RemoteView, see fitScale) */
function evXY(c, e) {
  const r = c.getBoundingClientRect();
  let fx, fy;
  if (lm.rot === 1) { fx = (e.clientY - r.top) / r.height; fy = (r.right - e.clientX) / r.width; }
  else if (lm.rot === -1) { fx = (r.bottom - e.clientY) / r.height; fy = (e.clientX - r.left) / r.width; }
  else { fx = (e.clientX - r.left) / r.width; fy = (e.clientY - r.top) / r.height; }
  return [Math.floor(fx * c.width), Math.floor(fy * c.height)];
}

function canvasXY(e) { return evXY(cv, e); }

function dragValue(x) {
  if (ui.drag === "VOLUME") {
    ui.vol = sliderToByte(sliderValue("VOLUME", "VOLUME_SLIDER_UP", x));
    flash("VOLUME: " + Math.round(100 * byteToSlider(ui.vol)) + "%");
  } else if (ui.drag === "BALANCE") {
    const b = xToBalance(x);
    ui.bal = Math.round(b * 100);
    flash("BALANCE: " + (b === 0.5 ? "CENTER" : Math.round(Math.abs(b - 0.5) * 200) + "% " + (b < 0.5 ? "LEFT" : "RIGHT")));
  } else if (ui.drag === "SEEKBAR") {
    ui.dragX = x;
    const a = A("SEEKBAR"), v = Math.max(0, Math.min(1, (x - a[1]) / (a[3] - a[1])));
    if (st.dur > 0) {
      const s = Math.floor(st.dur * v / 1000);
      flash("SEEK TO: " + Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0"));
    }
  }
}

cv.addEventListener("pointerdown", e => {
  const [x, y] = canvasXY(e);
  if (x >= VIS_X && x < VIS_X + VIS_W && y >= VIS_Y && y < VIS_Y + VIS_H) { cmd("vis"); return; }  /* analyzer on / off */
  const a = hit(x, y);
  if (!a) return;
  try { cv.setPointerCapture(e.pointerId); } catch (err) { /* synthetic events (selftest) */ }
  if (a === "SEEKBAR" || a === "VOLUME" || a === "BALANCE") {
    ui.drag = a;
    dragValue(x);
  } else ui.pressed = a;
  drawMain();
});

cv.addEventListener("pointermove", e => {
  if (!ui.drag) return;
  dragValue(canvasXY(e)[0]);
  drawMain();
});

cv.addEventListener("pointerup", e => {
  const [x, y] = canvasXY(e);
  if (ui.drag) {
    dragValue(x);
    if (ui.drag === "VOLUME") { st.vol = ui.vol; cmd("vol", ui.vol); ui.vol = null; }
    else if (ui.drag === "BALANCE") { st.bal = ui.bal; cmd("bal", ui.bal); ui.bal = null; }
    else if (ui.drag === "SEEKBAR" && st.dur > 0) {
      const a = A("SEEKBAR"), v = Math.max(0, Math.min(1, (x - a[1]) / (a[3] - a[1])));
      st.pos = st.dur * v; stAt = performance.now();
      cmd("seek", st.pos);
    }
    ui.drag = null;
    ui.message = null;
  } else if (ui.pressed && hit(x, y) === ui.pressed) {
    action(ui.pressed);
  }
  ui.pressed = null;
  drawMain();
});

cv.addEventListener("pointercancel", () => { ui.pressed = ui.drag = null; ui.vol = ui.bal = null; drawMain(); });

function action(a) {
  switch (a) {
    case "PREV": cmd("prev"); break;
    case "PLAY": cmd("play"); break;
    case "PAUSE": cmd("pause"); break;
    case "STOP": cmd("stop"); break;
    case "NEXT": cmd("next"); break;
    case "EJECT": openFiles("load"); break;                                 /* Load Songs */
    case "LIGHTNING": openFiles("skin"); break;                             /* Load Skin */
    case "REPEAT": st.rep = st.rep ? 0 : 1; cmd("rep", st.rep); break;
    case "SHUFFLE": st.shuf = st.shuf ? 0 : 1; cmd("shuf", st.shuf); break;
    case "TIME_DISPLAY": ui.timeMode = (ui.timeMode + 1) % 3; break;
    case "PL": ui.plOpen = !ui.plOpen; landHint(ui.plOpen); layoutChanged(); break;
    case "EQ": ui.eqOpen = !ui.eqOpen; landHint(ui.eqOpen && img.eqmain); layoutChanged(); break;
  }
}

/* Winamp keys: z x c v b, cursor keys for seek / volume */
document.addEventListener("keydown", e => {
  if (e.target.tagName === "INPUT" || e.ctrlKey || e.metaKey || e.altKey) return;
  const k = e.key.toLowerCase();
  if (k === "z") cmd("prev");
  else if (k === "x") cmd("play");
  else if (k === "c") cmd("pause");
  else if (k === "v") cmd("stop");
  else if (k === "b") cmd("next");
  else if (k === "arrowleft" || k === "arrowright") {
    if (st.dur > 0) {
      st.pos = Math.max(0, Math.min(st.dur - 1000, position() + (k === "arrowleft" ? -5000 : 5000)));
      stAt = performance.now();
      cmd("seek", st.pos);
    }
  } else if (k === "arrowup" || k === "arrowdown") {
    const s = Math.max(0, Math.min(1, byteToSlider(st.vol) + (k === "arrowup" ? 0.05 : -0.05)));
    st.vol = sliderToByte(s);
    flash("VOLUME: " + Math.round(100 * s) + "%");
    cmd("vol", st.vol);
  } else return;
  e.preventDefault();
  drawMain();
});

/* ------------------------------------------------------------------ */
/* layout (more windows follow in the next steps)                     */
/* ------------------------------------------------------------------ */

/* fullscreen (Fullscreen API) or started from the home screen (manifest) */
function isFull() {
  return !!document.fullscreenElement || params.get("fs") === "1" ||           /* ?fs=1: as fullscreen (tests) */ window.matchMedia("(display-mode: fullscreen)").matches ||
         window.matchMedia("(display-mode: standalone)").matches || navigator.standalone === true;
}

/* ------------------------------------------------------------------ */
/* phones: portrait / landscape (RemoteView=Portrait|Landscape|Both)   */
/* ------------------------------------------------------------------ */

/* the current mode (fitScale): land = the landscape views (one window that
 * fills the screen); rot = the player is turned by 90 degrees (1 clockwise,
 * -1 counterclockwise) because RemoteView keeps a view the phone is not held in */
let lm = { land: false, rot: 0 };

function isPhone() {
  return params.get("phone") === "1" ||                             /* ?phone=1: as a phone (tests) */
         (window.matchMedia("(pointer: coarse)").matches && Math.min(window.innerWidth, window.innerHeight) < 600);
}

function layoutMode() {
  if (params.get("land") === "1") return { land: true, rot: 0 };    /* ?land=1: landscape views (tests) */
  if (!isPhone()) return { land: false, rot: 0 };                  /* desktop browsers and tablets: as always */
  const held = window.innerWidth > window.innerHeight;
  const v = params.get("view") || shownView();                       /* ?view=portrait|landscape (tests) */
  const land = v === "landscape" ? true : v === "portrait" ? false : held;
  if (land === held) return { land, rot: 0 };
  /* turned so that it is upright once the phone is held the other way: in
   * landscape the top of the phone is left (angle 90) or right (270) */
  const angle = (screen.orientation && typeof screen.orientation.angle === "number") ? screen.orientation.angle :
                (typeof window.orientation === "number" ? (window.orientation + 360) % 360 : 90);
  return { land, rot: held ? (angle === 270 ? 1 : -1) : 1 };
}

function isLandscapePhone() { return lm.land; }

/* the view chosen in this browser (menu "Keep portrait" / "Keep landscape",
 * "" = as the phone is held); the Amiga is not told. RemoteView=Portrait /
 * Landscape on the Amiga comes first. */
let pageView = "";
try { pageView = localStorage.getItem("amp.view") || ""; } catch (e) { /* private mode */ }
if (pageView !== "portrait" && pageView !== "landscape") pageView = "";

function shownView() { return perm.view !== "both" ? perm.view : (pageView || "both"); }

function setPageView(v) {
  pageView = (v === pageView) ? "" : v;                              /* the same entry again: released */
  try { localStorage.setItem("amp.view", pageView); } catch (e) { /* private mode */ }
  lockOrientation();
  layoutChanged();
}

/* the screen as the player sees it (turned: width and height swap) */
function viewW() { return lm.rot ? window.innerHeight : window.innerWidth; }
function viewH() { return lm.rot ? window.innerWidth : window.innerHeight; }

/* landscape: one window at a time; a swipe with two fingers goes on
 * main -> equalizer (if open) -> playlist (if open) -> main */
ui.landView = "main";
function landViews() {
  const v = ["main"];
  if (ui.eqOpen && img.eqmain) v.push("eq");
  if (ui.plOpen) v.push("pl");
  return v;
}

function landStep(d) {
  const v = landViews();
  if (v.length < 2) { flash("NO EQUALIZER / PLAYLIST OPEN"); drawMain(); return; }
  const i = Math.max(0, v.indexOf(ui.landView));
  ui.landView = v[(i + d + v.length) % v.length];
  layoutChanged();
}

/* landscape: a window was opened with its button - how to get there */
function landHint(opened) { if (lm.land && opened) flash("2 FINGERS SWIPE: NEXT WINDOW"); }

/* RemoteView in fullscreen / the home screen app: the system may keep the
 * orientation itself (Android); else the player is turned (fitScale) */
let lockedView = "";
function lockOrientation() {
  const v = shownView() === "both" ? "" : shownView();
  if (v === lockedView || !isPhone()) return;
  lockedView = v;
  if (!screen.orientation) return;
  if (!v) { if (screen.orientation.unlock) try { screen.orientation.unlock(); } catch (e) { /* not locked */ } return; }
  if (screen.orientation.lock && isFull()) screen.orientation.lock(v).then(layoutChanged).catch(() => { lockedView = ""; });
}

/* size: whole pixels on wide screens (crisp), the full width on phones; in
 * fullscreen also the height counts and the playlist takes the rest */
let uiScale = 2;
function fitScale() {
  const s = params.get("scale"), root = document.documentElement, player = document.getElementById("player");
  lm = layoutMode();
  const land = lm.land;

  /* turned by 90 degrees: the player gets the screen with width and height swapped */
  root.classList.toggle("rot", !!lm.rot);
  root.classList.toggle("rot-cw", lm.rot === 1);
  root.classList.toggle("rot-ccw", lm.rot === -1);
  if (lm.rot) {
    player.style.width = window.innerHeight + "px";
    player.style.height = window.innerWidth + "px";
    player.style.transform = lm.rot === 1 ? "translate(" + window.innerWidth + "px, 0) rotate(90deg)"
                                          : "translate(0, " + window.innerHeight + "px) rotate(-90deg)";
  } else player.style.width = player.style.height = player.style.transform = "";

  root.classList.toggle("land", land);
  if (land) {
    /* one window, as large as width and height allow (main / equalizer:
     * 275 x 116; the playlist takes the whole width and as many titles as fit) */
    if (!landViews().includes(ui.landView)) ui.landView = "main";
    root.classList.toggle("lv-eq", ui.landView === "eq");
    root.classList.toggle("lv-pl", ui.landView === "pl");
    uiScale = Math.max(1, Math.min(viewW() / 275, viewH() / 116));
    root.classList.remove("fs");
    root.style.setProperty("--scale", uiScale);
    return;
  }
  root.classList.remove("lv-eq", "lv-pl");
  const full = isFull();
  root.classList.toggle("fs", full);
  const w = viewW() - (full ? 0 : 32);
  let scale;
  if (s) scale = Math.max(1, Math.min(4, +s));
  else if (full || w < 550) scale = Math.max(1, Math.min(4, w / 275));
  else scale = Math.max(1, Math.min(3, Math.floor(w / 275)));
  if (full) {
    /* main + equalizer + a playlist with a few lines must fit (big cover: the picture too) */
    const plMin = ui.plOpen ? 58 + (plHeader() + 4) * 8 : 0;         /* header (cover art) + 4 titles */
    const need = 116 + (ui.eqOpen && img.eqmain ? 116 : 0) + plMin;
    scale = Math.max(1, Math.min(scale, (viewH() - FS_BOTTOM) / need));
  }
  uiScale = scale;
  document.documentElement.style.setProperty("--scale", scale);
}

/* fullscreen: free space below the player (CSS pixels): the system gestures at the screen edge */
const FS_BOTTOM = 28;

/* fullscreen: the playlist takes the height that is left (in skin pixels) */
function plAvailHeight() {
  if (!isFull() || isLandscapePhone()) return 0;
  return Math.floor((viewH() - FS_BOTTOM) / uiScale) - 116 - (ui.eqOpen && img.eqmain ? 116 : 0);
}

function toggleFullscreen() {
  if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
  else if (document.documentElement.requestFullscreen)
    document.documentElement.requestFullscreen({ navigationUI: "hide" }).catch(() => {});
}
document.addEventListener("fullscreenchange", () => { lockedView = ""; lockOrientation(); layoutChanged(); });

/* phones (and everything started from the home screen): the first touch
 * switches to fullscreen - a browser lets a page do that only on a touch. On a
 * plain http address Android makes no real app of the page, only a link: it
 * opens with the system's bars ("standalone") or in a browser tab, whatever the
 * manifest says. Menu: View / Fullscreen at start (this browser only). */
function autoFullscreen() {
  let v = null;
  try { v = localStorage.getItem("amp.fsStart"); } catch (e) { /* private mode */ }
  if (v !== null) return v === "1";
  return params.get("app") === "1" || isPhone();
}
/* the whole screen, without the system's bars (isFull: also "standalone") */
function reallyFull() {
  return !!document.fullscreenElement || window.matchMedia("(display-mode: fullscreen)").matches;
}
let fsArmed = true;                     /* once per start / return to the page: who leaves fullscreen stays out */
document.addEventListener("visibilitychange", () => { if (document.visibilityState === "visible") fsArmed = true; });
document.addEventListener("pointerup", e => {
  if (!fsArmed || !autoFullscreen() || !document.fullscreenEnabled || reallyFull()) return;
  if (isFull() && !window.matchMedia("(pointer: coarse)").matches) return;      /* app window on a desktop */
  if (e.target.closest && e.target.closest("#menu, dialog")) return;            /* e.g. the menu's own Fullscreen */
  fsArmed = false;
  document.documentElement.requestFullscreen({ navigationUI: "hide" }).catch(() => { fsArmed = true; });
}, true);

/* two fingers (touch): a swipe changes the window in the landscape views;
 * the windows do not see the fingers meanwhile (no taps, no dragging) */
const touches = new Map();
let twoFinger = null;                    /* { x, y, done } while two fingers are down */
function touchCentre() {
  let x = 0, y = 0;
  for (const p of touches.values()) { x += p[0]; y += p[1]; }
  return [x / touches.size, y / touches.size];
}

function cancelPointerGestures() {
  ui.pressed = ui.drag = null; ui.vol = ui.bal = null; ui.message = null;
  pl.drag = null; pl.dragMoved = false; pl.dragEdit = false; pl.menu = pl.hover = -1;
  eq.drag = -1; eq.pressed = null;
  drawMain(); plDraw(); eqDraw();
}

window.addEventListener("pointerdown", e => {
  if (e.pointerType !== "touch") return;
  touches.set(e.pointerId, [e.clientX, e.clientY]);
  if (touches.size === 2 && lm.land) {
    const [x, y] = touchCentre();
    twoFinger = { x, y, done: false };
    cancelPointerGestures();
  }
  if (twoFinger) e.stopPropagation();
}, true);

window.addEventListener("pointermove", e => {
  if (!touches.has(e.pointerId)) return;
  touches.set(e.pointerId, [e.clientX, e.clientY]);
  if (!twoFinger) return;
  e.stopPropagation();
  if (twoFinger.done || touches.size < 2) return;
  const [x, y] = touchCentre();
  let dx = x - twoFinger.x, dy = y - twoFinger.y;
  if (lm.rot === 1) [dx, dy] = [dy, -dx];                         /* as the player sees it */
  else if (lm.rot === -1) [dx, dy] = [-dy, dx];
  if (Math.max(Math.abs(dx), Math.abs(dy)) < 40) return;
  twoFinger.done = true;
  /* to the left / up: the next window, to the right / down: the one before */
  landStep((Math.abs(dx) >= Math.abs(dy) ? dx : dy) < 0 ? 1 : -1);
}, true);

function touchEnd(e) {
  if (!touches.has(e.pointerId)) return;
  touches.delete(e.pointerId);
  if (twoFinger) {
    e.stopPropagation();
    if (!touches.size) twoFinger = null;                          /* the last finger is up */
  }
}
window.addEventListener("pointerup", touchEnd, true);
window.addEventListener("pointercancel", touchEnd, true);

function layoutChanged() {
  try {
    localStorage.setItem("amp.plOpen", ui.plOpen ? "1" : "0");
    localStorage.setItem("amp.eqOpen", ui.eqOpen ? "1" : "0");
  } catch (e) { /* private mode */ }
  fitScale();
  eqLayout();
  plLayout();
  drawMain();
  plDraw();
}

window.addEventListener("resize", layoutChanged);
/* some phones report the new size only a moment after turning */
window.addEventListener("orientationchange", () => { layoutChanged(); setTimeout(layoutChanged, 300); });

/* ------------------------------------------------------------------ */
/* live state                                                         */
/* ------------------------------------------------------------------ */

/* another ApolloAMP version than when the page was loaded (an app on the home
 * screen stays open for days): load the page again, its files changed too */
let pageVersion = "";
function setState(s) {
  if (pageVersion && s.version && s.version !== pageVersion) { location.reload(); return; }
  pageVersion = s.version || pageVersion;
  /* a state that was underway may be a little behind the running clock: keep the
   * clock, else time and slider step back for a moment (a seek is a larger step) */
  const before = position();
  const keep = online && st.status === "playing" && s.status === "playing" && s.num === st.num &&
               s.dur === st.dur && s.pos < before && before - s.pos < 1500;
  st = s;
  stAt = performance.now();
  document.documentElement.lang = s.lang || "en";
  if (keep) st.pos = before;
  const view = s.view || "both";
  if (!!s.pledit !== perm.pledit || !!s.eqwrite !== perm.eqwrite || view !== perm.view) {
    perm = { pledit: !!s.pledit, eqwrite: !!s.eqwrite, view };
    lockOrientation();
    layoutChanged();
  }
  if (s.skinv !== skinv) {
    const first = skinv < 0;
    skinv = s.skinv;
    /* another skin on the Amiga: all windows (the equalizer may come or go) */
    if (!first) preloadSkin(skinv).then(loadSkinInfo).then(() => { layoutChanged(); plDraw(); });
  }
  plState(s);
  eqState(s);
  /* AirPlay failed (chosen in the browser): the Amiga sends why */
  if (s.amsgn !== undefined) {
    if (amsgn >= 0 && s.amsgn !== amsgn && s.amsg) dialog(s.amsg, [tr("OK")]);
    amsgn = s.amsgn;
  }
  smsgState(s);
  drawMain();
}
let amsgn = -1;                         /* the AirPlay message seen last (-1: none yet) */

/* the audio server's message (Tranquillity, AirPlay chosen on the Amiga): the
 * Amiga shows it in a requester, the page too; OK in either place closes both
 * (26.12 A46 - before, the requester blocked ApolloAMP and with it this page) */
let smsgOpen = -1;                      /* number of the message in the dialog now (-1: none) */
function smsgState(s) {
  const d = document.getElementById("dlg");
  if (smsgOpen >= 0 && (s.smsgn !== smsgOpen || !s.smsg)) {
    /* OK on the Amiga (or a newer message): close it here too */
    if (d.open && d.dataset.smsg === String(smsgOpen)) d.close("");
    smsgOpen = -1;
  }
  if (s.smsg && smsgOpen < 0 && !d.open) {
    const n = s.smsgn;
    smsgOpen = n;
    dialog(s.smsg, [tr("OK")]).then(() => {
      if (smsgOpen !== n) return;       /* closed because the Amiga closed it */
      smsgOpen = -1;
      cmd("msgok", n);
    });
    d.dataset.smsg = String(n);
  }
}

function offline(on) {
  if (on && online) {
    /* freeze where it was: no running clock, no analyzer */
    st.pos = position();
    stAt = performance.now();
    online = false;
    vis.on = false;
    drawMain();
  } else if (!on) online = true;
  let el = document.getElementById("offline");
  if (on && !el) {
    el = document.createElement("div");
    el.id = "offline";
    el.textContent = tr("No connection to ApolloAMP - retrying ...");
    document.body.appendChild(el);
  } else if (!on && el) el.remove();
}

/* tests: the page's state from outside (read only) */
window.ampDebug = () => ({ status: st.status, pos: Math.round(position()), online,
                           banner: !!document.getElementById("offline"), menus: document.querySelectorAll("#menu").length,
                           plH: pl.h, plMaxH: pl.maxH, plFsH: pl.fsH, plMenu: pl.menu, plFirst: plIstart(), scale: uiScale, plRect: document.getElementById("playlist").getBoundingClientRect().toJSON(),
                           perm, land: lm.land, rot: lm.rot, landView: ui.landView,
                           shown: ["main", "eq", "playlist"].filter(id => getComputedStyle(document.getElementById(id)).display !== "none"),
                           mainRect: cv.getBoundingClientRect().toJSON(), eqRect: document.getElementById("eq").getBoundingClientRect().toJSON(),
                           sel: pl.titles.map((t, i) => t[2] & 1 ? i : -1).filter(i => i >= 0) });
window.ampDebugSilence = () => { if (es) es.close(); };    /* tests: the stream stops without an error */

let es = null;
function connect() {
  if (es) es.close();
  es = new EventSource(api("api/events"));
  lastEventAt = performance.now();
  es.addEventListener("state", e => { lastEventAt = performance.now(); offline(false); setState(JSON.parse(e.data)); });
  es.addEventListener("vis", e => { lastEventAt = performance.now(); visFrame(e.data); });
  /* every 2 s from the Amiga: the connection is there even when nothing changes (between songs) */
  es.addEventListener("alive", () => { lastEventAt = performance.now(); });
  es.onerror = () => offline(true);
}

/* while it plays, the Amiga sends states every second: silence for 4 s =
 * the connection is gone without being closed (network, Amiga stopped) */
function watchdog() {
  if (online && st.status === "playing" && performance.now() - lastEventAt > 4000) {
    offline(true);
    connect();                          /* a new stream (the old one may hang) */
  }
}

/* ?selftest=PAUSE,VOLUME@150,P:20.30,PD:20.30>20.60,...: presses (or drags
 * to x) on main window areas, "P:x.y" clicks / "PD:x.y>x.y" drags /
 * "PDBL:x.y" double clicks in the playlist window, right after loading,
 * through the real pointer handlers (tests) */
function pointerAt(canvas, x, y, id, type) {
  const r = canvas.getBoundingClientRect(), fx = (x + 0.5) / canvas.width, fy = (y + 0.5) / canvas.height;
  let cx, cy;
  if (lm.rot === 1) { cx = r.right - fy * r.width; cy = r.top + fx * r.height; }
  else if (lm.rot === -1) { cx = r.left + fy * r.width; cy = r.bottom - fx * r.height; }
  else { cx = r.left + fx * r.width; cy = r.top + fy * r.height; }
  return { clientX: cx, clientY: cy, pointerId: id || 1, pointerType: type || "mouse", bubbles: true };
}

/* tests: "TF:dx.dy" swipes with two fingers (touch) on the shown window by dx / dy screen pixels */
function twoFingerSelftest(item) {
  const [dx, dy] = item.slice(3).split(".").map(Number);
  const c = ["main", "eq", "playlist"].map(id => document.getElementById(id))
              .find(el => getComputedStyle(el).display !== "none");
  const r = c.getBoundingClientRect(), x0 = r.left + r.width / 2, y0 = r.top + r.height / 2;
  const ev = (type, id, x, y) => c.dispatchEvent(new PointerEvent(type, { clientX: x, clientY: y, pointerId: id, pointerType: "touch", bubbles: true }));
  ev("pointerdown", 11, x0 - 20, y0);
  ev("pointerdown", 12, x0 + 20, y0);
  for (let k = 1; k <= 4; k++) { ev("pointermove", 11, x0 - 20 + dx * k / 4, y0 + dy * k / 4); ev("pointermove", 12, x0 + 20 + dx * k / 4, y0 + dy * k / 4); }
  ev("pointerup", 11, x0 - 20 + dx, y0 + dy);
  ev("pointerup", 12, x0 + 20 + dx, y0 + dy);
}

function selftest(list) {
  for (const item of list.split(",")) {
    if (item.startsWith("FB:")) { fbSelftest(item); continue; }
    if (item.startsWith("MENU:")) { menuSelftest(item); continue; }
    if (item.startsWith("TF:")) { twoFingerSelftest(item); continue; }
    if (/^(P|PD|PDBL|E|ED|M):/.test(item)) {
      const [from, to] = item.slice(item.indexOf(":") + 1).split(">").map(p => p.split(".").map(Number));
      const pc = document.getElementById(item[0] === "E" ? "eq" : item[0] === "M" ? "main" : "playlist");
      const times = item.startsWith("PDBL:") ? 2 : 1;
      for (let i = 0; i < times; i++) {
        pc.dispatchEvent(new PointerEvent("pointerdown", pointerAt(pc, from[0], from[1])));
        if (to) pc.dispatchEvent(new PointerEvent("pointermove", pointerAt(pc, to[0], to[1])));
        pc.dispatchEvent(new PointerEvent("pointerup", pointerAt(pc, (to || from)[0], (to || from)[1])));
      }
      continue;
    }
    const [name, xs] = item.split("@");
    const a = A(name);
    if (!a) continue;
    const cx = xs !== undefined ? +xs : (a[1] + a[3]) / 2, cy = (a[2] + a[4]) / 2;
    const at = x => pointerAt(cv, x, cy);
    cv.dispatchEvent(new PointerEvent("pointerdown", at(xs !== undefined ? (a[1] + a[3]) / 2 : cx)));
    if (xs !== undefined) cv.dispatchEvent(new PointerEvent("pointermove", at(cx)));
    cv.dispatchEvent(new PointerEvent("pointerup", at(cx)));
  }
}

window.addEventListener("load", () => {
  fitScale();
  try { ui.plOpen = localStorage.getItem("amp.plOpen") !== "0"; } catch (e) { ui.plOpen = true; }
  try { ui.eqOpen = localStorage.getItem("amp.eqOpen") === "1"; } catch (e) { ui.eqOpen = false; }
  if (params.get("pl")) ui.plOpen = params.get("pl") === "1";
  if (params.get("eq")) ui.eqOpen = params.get("eq") === "1";
  eqLayout();
  plLayout();
  if (window.AMP_STATE) { skinv = window.AMP_STATE.skinv; setState(window.AMP_STATE); }
  lockOrientation();                     /* a view kept in this browser (menu), in fullscreen / the app */
  firstSkin.then(drawMain);
  drawMain();
  /* the first playlist / colors came with <script> (load waited for them) */
  if (window.AMP_SKININFO) { skinInfo = window.AMP_SKININFO; animLoad(); }
  if (window.AMP_PLAYLIST) plSet(window.AMP_PLAYLIST);
  if (window.AMP_STATE) { eqParse(window.AMP_STATE.eq); eq.fromState = window.AMP_STATE.eq; }
  eqLayout();
  plDraw();
  Promise.all([window.AMP_SKININFO ? null : loadSkinInfo(), window.AMP_PLAYLIST ? null : plLoad()]).then(() => {
    plDraw();
    if (params.get("selftest")) selftest(params.get("selftest"));
  });
  connect();
  setInterval(() => { watchdog(); drawMain(); plTick(); }, 100);           /* position, title scrolling */
});
window.addEventListener("focus", drawMain);
window.addEventListener("blur", drawMain);
