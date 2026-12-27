/*
 * ApolloAMPWeb - the equalizer window
 *
 * A port of ApolloAMP's eq_window.c (WinAMP classic eqmain.bmp): title
 * bar, ON / AUTO / PRESETS, the curve (natural cubic spline through the 10
 * bands) with the preamp line, 11 sliders (preamp + 10 bands, -12 .. +12 dB
 * in tenths). Changes go to the Amiga as the EQ tooltype string (eq_parse_
 * tooltype there), so Tranquillity filters the sound and the Workbench
 * equalizer window shows the same.
 *
 * The browser always edits the equalizer; it is saved (File/Save, the EQ
 * tooltype) only with RemoteEqualizerEditAndWrite=YES on the Amiga.
 */
"use strict";

const ec = document.getElementById("eq");
const eg = ec.getContext("2d");

const EQ_W = 275, EQ_H = 116, EQ_BANDS = 10, EQ_DB_MAX = 120;
const EQ_SLIDER_Y = 38, EQ_SLIDER_W = 14, EQ_SLIDER_H = 63, EQ_FRAMES = 28;
const EQ_KNOB = 11, EQ_TRAVEL = 50;
const EQ_GRAPH_X = 86, EQ_GRAPH_Y = 17, EQ_GRAPH_W = 113, EQ_GRAPH_H = 19;
const EQ_NAMES = ["PREAMP", "60HZ", "170HZ", "310HZ", "600HZ", "1KHZ", "3KHZ", "6KHZ", "12KHZ", "14KHZ", "16KHZ"];
const EQ_BTN = { ON: [14, 18, 26, 12], AUTO: [40, 18, 32, 12], PRESETS: [217, 18, 44, 12], CLOSE: [264, 3, 9, 9] };

const eq = { on: false, auto: false, v: new Array(11).fill(0), pressed: null, drag: -1, sentAt: 0, local: 0, fromState: "" };

function eqParse(s) {                        /* eq_parse_tooltype() */
  if (!s) return;
  const p = s.split(",");
  eq.on = p[0].toUpperCase() === "ON";
  let i = 1;
  eq.auto = (p[1] || "").toUpperCase() === "AUTO";
  if (eq.auto) i++;
  for (let k = 0; k < 11 && i < p.length; k++, i++) eq.v[k] = Math.max(-EQ_DB_MAX, Math.min(EQ_DB_MAX, parseInt(p[i], 10) || 0));
}

function eqFormat() { return (eq.on ? "ON" : "OFF") + "," + (eq.auto ? "AUTO," : "") + eq.v.join(","); }

function eqSend(force) {
  const now = performance.now();
  if (!force && now - eq.sentAt < 150) return;          /* while dragging: at most ~7 per second */
  eq.sentAt = now;
  eq.local = now;
  cmd("eq&s=" + encodeURIComponent(eqFormat()));
}

/* the state from the Amiga (not while the user changes it here) */
function eqState(s) {
  if (s.eq === eq.fromState) return;
  eq.fromState = s.eq;
  if (eq.drag < 0 && performance.now() - eq.local > 1000) { eqParse(s.eq); eqDraw(); }
}

/* ------------------------------------------------------------------ */
/* drawing (draw_all)                                                 */
/* ------------------------------------------------------------------ */

function eblit(sx, sy, w, h, dx, dy) { blitTo(eg, "eqmain", sx, sy, w, h, dx, dy); }

function sliderX(i) { return i === 0 ? 21 : 78 + (i - 1) * 18; }
function knobY(v) { return Math.floor(((EQ_DB_MAX - v) * EQ_TRAVEL + EQ_DB_MAX) / (2 * EQ_DB_MAX)); }
function graphRow(v) { return Math.max(0, Math.min(EQ_GRAPH_H - 1, Math.trunc(9 - v * 9 / EQ_DB_MAX + 0.5))); }

function eqDrawGraph() {
  if (!img.eqmain || img.eqmain.naturalHeight < 313) return;
  eblit(0, 294, EQ_GRAPH_W, EQ_GRAPH_H, EQ_GRAPH_X, EQ_GRAPH_Y);
  eblit(0, 314, EQ_GRAPH_W, 1, EQ_GRAPH_X, EQ_GRAPH_Y + graphRow(eq.v[0]));

  /* natural cubic spline through the 10 bands */
  const b = eq.v.slice(1), xs = [], y2 = new Array(EQ_BANDS).fill(0), u = new Array(EQ_BANDS).fill(0);
  for (let i = 0; i < EQ_BANDS; i++) xs[i] = i * (EQ_GRAPH_W - 1) / (EQ_BANDS - 1);
  for (let i = 1; i < EQ_BANDS - 1; i++) {
    const sig = (xs[i] - xs[i - 1]) / (xs[i + 1] - xs[i - 1]);
    const p = sig * y2[i - 1] + 2;
    const d = (b[i + 1] - b[i]) / (xs[i + 1] - xs[i]) - (b[i] - b[i - 1]) / (xs[i] - xs[i - 1]);
    y2[i] = (sig - 1) / p;
    u[i] = (6 * d / (xs[i + 1] - xs[i - 1]) - sig * u[i - 1]) / p;
  }
  y2[EQ_BANDS - 1] = 0;
  for (let i = EQ_BANDS - 2; i >= 0; i--) y2[i] = y2[i] * y2[i + 1] + u[i];

  let prev = -1;
  for (let x = 0; x < EQ_GRAPH_W; x++) {
    let k = 0;
    while (k < EQ_BANDS - 2 && x > xs[k + 1]) k++;
    const h = xs[k + 1] - xs[k], a = (xs[k + 1] - x) / h, c = (x - xs[k]) / h;
    const v = a * b[k] + c * b[k + 1] + ((a * a * a - a) * y2[k] + (c * c * c - c) * y2[k + 1]) * (h * h) / 6;
    const row = graphRow(v);
    let r1 = row, r2 = row;
    if (prev >= 0) { if (prev < row) r1 = prev + 1; else if (prev > row) r2 = prev - 1; }
    for (let r = r1; r <= r2; r++) eblit(115, 294 + r, 1, 1, EQ_GRAPH_X + x, EQ_GRAPH_Y + r);
    prev = row;
  }
}

function eqDraw() {
  if (ec.hidden || !img.eqmain) return;
  eblit(0, 0, EQ_W, EQ_H, 0, 0);
  eblit(0, document.hasFocus() ? 134 : 149, EQ_W, 14, 0, 0);
  if (eq.pressed === "CLOSE") eblit(0, 125, 9, 9, 264, 3);

  const pr = eq.pressed;
  eblit(eq.on ? (pr === "ON" ? 187 : 69) : (pr === "ON" ? 128 : 10), 119, 26, 12, 14, 18);
  eblit(eq.auto ? (pr === "AUTO" ? 213 : 95) : (pr === "AUTO" ? 154 : 36), 119, 32, 12, 40, 18);
  eblit(224, pr === "PRESETS" ? 176 : 164, 44, 12, 217, 18);

  eqDrawGraph();

  for (let i = 0; i < 11; i++) {
    const v = eq.v[i], x = sliderX(i);
    const frame = Math.max(0, Math.min(EQ_FRAMES - 1, Math.floor(((v + EQ_DB_MAX) * (EQ_FRAMES - 1) + EQ_DB_MAX) / (2 * EQ_DB_MAX))));
    eblit(x, EQ_SLIDER_Y, EQ_SLIDER_W, EQ_SLIDER_H, x, EQ_SLIDER_Y);
    eblit(13 + (frame % 14) * 15, 164 + Math.floor(frame / 14) * 65, EQ_SLIDER_W, EQ_SLIDER_H, x, EQ_SLIDER_Y);
    eblit(0, eq.drag === i ? 176 : 164, EQ_KNOB, EQ_KNOB, x + 1, EQ_SLIDER_Y + knobY(v));
  }
}

function eqLayout() {
  ec.hidden = !(ui.eqOpen && img.eqmain);
  ec.style.width = "calc(" + EQ_W + "px * var(--scale))";
  ec.style.height = "calc(" + EQ_H + "px * var(--scale))";
  eg.imageSmoothingEnabled = false;
  eqDraw();
}

/* ------------------------------------------------------------------ */
/* mouse / touch                                                      */
/* ------------------------------------------------------------------ */

function eqXY(e) { return evXY(ec, e); }

function inBtn(b, x, y) { const r = EQ_BTN[b]; return x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3]; }

function eqSliderAt(x, y) {
  if (y < EQ_SLIDER_Y || y >= EQ_SLIDER_Y + EQ_SLIDER_H) return -1;
  for (let i = 0; i < 11; i++) if (x >= sliderX(i) && x < sliderX(i) + EQ_SLIDER_W) return i;
  return -1;
}

function eqSlider(i, y) {                    /* slider_set_from_mouse() */
  const pos = Math.max(0, Math.min(EQ_TRAVEL, y - EQ_SLIDER_Y - (EQ_KNOB >> 1)));
  const v = EQ_DB_MAX - Math.floor((pos * 2 * EQ_DB_MAX + (EQ_TRAVEL >> 1)) / EQ_TRAVEL);
  if (eq.v[i] !== v) { eq.v[i] = v; eqSend(false); }
  flash("EQ: " + EQ_NAMES[i] + ": " + (v < 0 ? "-" : "+") + Math.floor(Math.abs(v) / 10) + "." + Math.abs(v) % 10 + " DB");
  eqDraw();
  drawMain();
}

ec.addEventListener("pointerdown", e => {
  const [x, y] = eqXY(e);
  try { ec.setPointerCapture(e.pointerId); } catch (err) { /* synthetic events (selftest) */ }
  for (const b of Object.keys(EQ_BTN)) if (inBtn(b, x, y)) { eq.pressed = b; eqDraw(); return; }
  const s = eqSliderAt(x, y);
  if (s >= 0) { eq.drag = s; eqSlider(s, y); }
});

ec.addEventListener("pointermove", e => { if (eq.drag >= 0) eqSlider(eq.drag, eqXY(e)[1]); });

ec.addEventListener("pointerup", e => {
  const [x, y] = eqXY(e);
  if (eq.drag >= 0) {
    eqSlider(eq.drag, y);
    eq.drag = -1;
    eqSend(true);
    ui.message = null;
  } else if (eq.pressed) {
    const b = eq.pressed;
    eq.pressed = null;
    if (inBtn(b, x, y)) {
      if (b === "ON") { eq.on = !eq.on; eqSend(true); }
      else if (b === "AUTO") { eq.auto = !eq.auto; eqSend(true); }
      else if (b === "CLOSE") { ui.eqOpen = false; layoutChanged(); }
      else if (b === "PRESETS")
        dialog(tr("The presets are chosen in the equalizer window on the Amiga (PRESETS).\nHere: all sliders to 0 dB?"),
               [tr("Flat"), tr("Cancel")]).then(r => { if (r.button === 0) { eq.v.fill(0); eqSend(true); eqDraw(); } });
    }
  }
  eqDraw();
  drawMain();
});

ec.addEventListener("pointercancel", () => { eq.drag = -1; eq.pressed = null; eqDraw(); });
