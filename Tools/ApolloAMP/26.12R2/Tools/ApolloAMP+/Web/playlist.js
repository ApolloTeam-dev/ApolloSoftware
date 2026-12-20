/*
 * ApolloAMPWeb - the playlist window
 *
 * A port of ApolloAMP's playlist window (playlist_render.c, pl_edit.c and
 * the click handling of ApolloAMP.c): frame from pledit.bmp, titles in the
 * skin's playlist font (pltext: normal / selected / playing / both), scroll
 * knob, bottom bar with the mini display and the mini buttons, and the
 * editing buttons ADD / REM / SEL / MISC / LIST with their menus.
 *
 * Titles, without RemotePlaylistEditAndWrite=YES (the default): a tap
 * plays the title, moving the finger (or the mouse with the button held)
 * scrolls the list; the editing menus only offer MISC INFO and LIST LOAD
 * (the server refuses the rest). With RemotePlaylistEditAndWrite=YES the
 * titles are edited as in the Amiga window: click selects (Shift adds,
 * Ctrl toggles), double click plays, dragging moves the selection; the
 * selection is the GUI's (pl_edit.c), so both windows show the same.
 * The menu entries that open an Amiga requester there are dialogs here.
 *
 * Phone in landscape (app.js): the playlist is a view of its own that
 * fills the screen (no cover art header there: no room).
 *
 * Lyrics (Title/Playlist/Lyrics, lyrics.c): while the Amiga shows the lyrics
 * of the playing song, this window shows them too (/api/lyrics), wrapped as
 * there; the finger / the knob scroll them, a tap does nothing.
 */
"use strict";

const pc = document.getElementById("playlist");
const pg = pc.getContext("2d");

const PL_W = 275;
const PL_FRAME = 58;                    /* top (20) + bottom (38) */
const PL_MIN_LINES = 2;
const PL_LINE_CHARS = 48;

const pl = {
  titles: [],                           /* [name, ms, color] */
  selMan: false,                        /* titles selected by hand (pledit_selection_manual) */
  current: -1,
  plv: -1,
  loading: false,
  again: false,
  slider: 0,                            /* 0..1 */
  maxH: 300,                            /* chosen height (bottom right corner) */
  h: 116,
  miniTitle: false,                     /* bottom bar text: title instead of the times */
  miniDx: 0,                            /* its PIXEL scrolling: pixels left of the area */
  menu: -1, hover: -1,                  /* editing menu open while the button is held */
  drag: null,                           /* "knob", "resize", "titles" */
  dragFrom: -1, dragMoved: false, dragY0: 0, dragIs: 0,
  dragEdit: false, dragGap: -1, collapse: false,  /* editing (RemotePlaylistEditAndWrite=YES): moving titles */
  lastClick: -1, lastClickAt: 0,
  resizeOff: 0,
  /* cover art header (cover.c): picture + album / artist / year */
  cover: { on: false, v: -1, album: "", artist: "", year: "", small: null, big: null },
  coverHidden: false, coverBig: false,
  /* lyrics: shown in place of the titles (state "lyr"), version "lyrv" */
  lyr: { v: -1, shown: false, heading: "", title: "", rows: [], loading: false, again: false, titlesSlider: 0 }
};

const COVER_PX = 72, COVER_BIG_PX = 240, COVER_LINES = 10, COVER_X = 14, COVER_Y = 24;
const COVER_TEXT_X = COVER_X + COVER_PX + 8, COVER_TEXT_LINE = 10;
const COVER_TEXT_CHARS = Math.floor((248 - COVER_TEXT_X) / 5) + 1;
const BIG_TEXT_CHARS = Math.floor((248 - COVER_X) / 5) + 1;

try {
  pl.coverHidden = localStorage.getItem("amp.coverHidden") === "1";
  pl.coverBig = localStorage.getItem("amp.coverBig") === "1";
} catch (e) { /* private mode */ }

/* chosen heights (skin pixels): window (maxH) and fullscreen (fsH, 0 = fill the screen) */
pl.fsH = 0;
pl.bigH = 0;                            /* big cover view: its own height (0 = picture + 4 titles) */
try {
  pl.bigH = +localStorage.getItem("amp.plBigH") || 0;
  pl.maxH = Math.max(PL_FRAME + 8 * PL_MIN_LINES, +localStorage.getItem("amp.plMaxH") || 300);
  pl.fsH = +localStorage.getItem("amp.plFsH") || 0;
} catch (e) { /* private mode */ }

const PL_GRIP = 20;                     /* bottom right corner that resizes the window */

/* the editing menus (pl_edit.c): x (< 0: from the right edge), sprite
 * columns normal / selected, bar column, sprite rows top -> bottom */
const PL_MENUS = [
  { x: 14,  n: 0,   s: 23,  bar: 48,  rows: [111, 130, 149] },          /* ADD:  URL DIR FILE */
  { x: 43,  n: 54,  s: 77,  bar: 100, rows: [168, 111, 130, 149] },     /* REM:  MISC ALL CROP SEL */
  { x: 72,  n: 104, s: 127, bar: 150, rows: [111, 130, 149] },          /* SEL:  INV ZERO ALL */
  { x: 101, n: 154, s: 177, bar: 200, rows: [111, 130, 149] },          /* MISC: SORT INFO OPTS */
  { x: -44, n: 204, s: 227, bar: 250, rows: [111, 130, 149] }           /* LIST: NEW SAVE LOAD */
];
const ITEM_W = 22, ITEM_H = 18, BUTTON_BOTTOM = 30;

/* ------------------------------------------------------------------ */
/* data                                                               */
/* ------------------------------------------------------------------ */

function plLoad() {
  if (pl.loading) { pl.again = true; return Promise.resolve(); }
  pl.loading = true;
  return fetch(api("api/playlist")).then(r => r.json()).then(plSet).catch(() => {}).finally(() => {
    pl.loading = false;
    if (pl.again) { pl.again = false; plLoad(); }
  });
}

function plSet(p) {
  const first = pl.plv < 0;
  pl.titles = p.titles;
  pl.current = p.current;
  pl.selMan = !!p.selman;
  pl.plv = p.plv;
  plLayout();
  if (first) plShow(pl.current);
  plDraw();
}

/* ------------------------------------------------------------------ */
/* lyrics                                                             */
/* ------------------------------------------------------------------ */

/* wrap into lines of PL_LINE_CHARS characters at spaces (lyrics.c wrap) */
function lyrWrap(text) {
  const rows = [];
  for (const src of text.split("\n")) {
    if (src === "") { rows.push(""); continue; }
    let p = src;
    while (p.length) {
      let cut = p.length;
      if (p.length > PL_LINE_CHARS) {
        cut = PL_LINE_CHARS;
        while (cut > PL_LINE_CHARS / 2 && p[cut] !== " ") cut--;
        if (p[cut] !== " ") cut = PL_LINE_CHARS;
      }
      rows.push(p.slice(0, cut));
      p = p.slice(cut).replace(/^ +/, "");
    }
  }
  return rows;
}

function plLyrShown() { return pl.lyr.shown && pl.lyr.rows.length > 0; }

/* the lines: the title (beside the cover) or "Artist - Title" (no cover), a blank line, the lyrics */
function plLyrLine(i) {
  if (i < 2) return [i === 0 ? (plCoverShown() ? pl.lyr.title : pl.lyr.heading) : "", i === 0 ? 2 : 0];
  return [pl.lyr.rows[i - 2] || "", 0];
}

/* lines of the list: the titles, or the lyrics */
function plCount() { return plLyrShown() ? pl.lyr.rows.length + 2 : pl.titles.length; }

function plLyrLoad() {
  const L = pl.lyr;
  if (L.loading) { L.again = true; return; }
  L.loading = true;
  fetch(api("api/lyrics")).then(r => r.json()).then(j => {
    const was = plLyrShown();
    L.heading = j.heading || "";
    L.title = j.title || L.heading;
    L.rows = j.text ? lyrWrap(j.text) : [];
    L.shown = !!j.shown;
    const now = plLyrShown();
    if (now && !was) { L.titlesSlider = pl.slider; pl.slider = 0; }
    else if (!now && was) { pl.slider = L.titlesSlider; plLayout(); plShow(pl.current); }
    else if (now) pl.slider = 0;                         /* new text: from its start */
    plLayout();
    plDraw();
  }).catch(() => {}).finally(() => {
    L.loading = false;
    if (L.again) { L.again = false; plLyrLoad(); }
  });
}

/* the cover art of the playing song (picture from /api/skin/cover(big).bmp) */
function plCover(s) {
  const c = pl.cover;
  if (s.covv === c.v) return;
  c.v = s.covv;
  c.album = s.album || ""; c.artist = s.artist || ""; c.year = s.year || "";
  const first = c.small === null && c.big === null && c.v >= 0 && !c.loaded;
  c.on = !!s.cover;
  if (!c.on) { c.small = c.big = null; layoutChanged(); return; }
  if (first) {
    /* the first one was preloaded with the skin (the first frame waited for it) */
    c.loaded = true;
    if (img.cover) { c.small = img.cover; c.big = img.coverbig || null; layoutChanged(); return; }
  }
  c.loaded = true;
  let n = 0;
  const done = () => { if (++n === 2) layoutChanged(); };
  for (const k of ["small", "big"]) {
    const im = new Image();
    im.onload = () => { c[k] = im; done(); };
    im.onerror = () => { c[k] = null; done(); };
    im.src = api("api/skin/" + (k === "big" ? "coverbig" : "cover") + ".bmp?v=" + c.v);
  }
}

/* wrap str into lines of at most chars characters (draw_wrapped) */
function wrapLines(str, maxlines, chars) {
  const out = [];
  while (str && out.length < maxlines) {
    let cut = str.length;
    if (str.length > chars) {
      cut = chars;
      while (cut > chars / 2 && str[cut] !== " ") cut--;
      if (str[cut] !== " ") cut = chars;
      if (out.length === maxlines - 1) cut = chars;
    }
    out.push(str.slice(0, cut));
    str = str.slice(cut).replace(/^ +/, "");
  }
  return out;
}

/* album (2 lines, highlighted), artist (2), year (1); returns the y below (draw_texts) */
function coverTexts(x, y, chars, limit, draw) {
  const fit = n => limit ? Math.min(n, Math.floor((limit - y) / COVER_TEXT_LINE)) : n;
  const parts = [[pl.cover.album, 2, 2, 4], [pl.cover.artist, 2, 0, 4], [pl.cover.year, 1, 0, 0]];
  for (const [t, max, color, gap] of parts) {
    const m = fit(max);
    if (!t || m <= 0) continue;
    const lines = wrapLines(t, m, chars);
    if (draw) lines.forEach((l, i) => ptext(l.slice(0, chars), x, y + i * COVER_TEXT_LINE, color));
    y += lines.length * COVER_TEXT_LINE + gap;
  }
  return y;
}

/* the cover art header is shown: a picture, not hidden, and not in the
 * landscape view of a phone (no room there; titles only) */
function plCoverShown() { return pl.cover.on && !pl.coverHidden && !isLandscapePhone(); }

/* playlist lines the header takes (cover_header_lines) */
function plHeader() {
  if (!plCoverShown()) return 0;
  if (!pl.coverBig) return COVER_LINES;
  const bottom = coverTexts(COVER_X, COVER_Y + COVER_BIG_PX + 6, BIG_TEXT_CHARS, 0, false);
  return Math.floor((bottom + 2 - 21 + 7) / 8);
}

function plDrawCover() {
  if (!plCoverShown()) return;
  const big = pl.coverBig, px = big ? COVER_BIG_PX : COVER_PX, im = big ? pl.cover.big : pl.cover.small;
  const limit = pl.h - 41, ph = Math.min(px, limit - COVER_Y);
  if (ph <= 0) return;
  if (im) pg.drawImage(im, 0, 0, px, ph, COVER_X, COVER_Y, px, ph);
  if (big) coverTexts(COVER_X, COVER_Y + COVER_BIG_PX + 6, BIG_TEXT_CHARS, limit, true);
  else coverTexts(COVER_TEXT_X, COVER_Y + 2, COVER_TEXT_CHARS, limit, true);
}

let plLastCurrent = -2;
function plState(s) {
  plCover(s);
  if (s.lyrv !== undefined && s.lyrv !== pl.lyr.v) { pl.lyr.v = s.lyrv; plLyrLoad(); }
  if (s.plv !== pl.plv && pl.plv >= 0) plLoad();
  if (s.num !== plLastCurrent) {
    plLastCurrent = s.num;
    if (s.num >= 0 && s.num < pl.titles.length) {
      /* playing title: its color moves along (the list follows) */
      pl.titles.forEach((t, i) => { t[2] = (t[2] & 1) | (i === s.num ? 2 : 0); });
      pl.current = s.num;
      plShow(s.num);
    }
  }
  plDraw();
}

/* ------------------------------------------------------------------ */
/* geometry                                                           */
/* ------------------------------------------------------------------ */

function plMaxLines() { return Math.max(0, Math.floor((pl.h - 38 - 20) / 8) - plHeader()); }

function plIstart() {
  const missing = plCount() - plMaxLines();
  return missing > 0 ? Math.floor(pl.slider * missing) : 0;
}

/* scroll as little as possible so that title t is shown (playlist_show_title) */
function plShow(t) {
  const n = pl.titles.length, lines = plMaxLines(), missing = n - lines;
  if (t < 0 || t >= n || missing <= 0 || plLyrShown()) return;
  let is = plIstart();
  if (t < is) is = t;
  else if (t >= is + lines) is = t - lines + 1;
  pl.slider = Math.max(0, Math.min(1, is / missing));
}

function plScrollLines(d) {
  const missing = plCount() - plMaxLines();
  if (missing <= 0) return;
  pl.slider = Math.max(0, Math.min(1, (plIstart() + d) / missing));
  plDraw();
}

/* height: just enough for the titles, at most the chosen height (playlist_desired_height) */
function plLayout() {
  pc.hidden = !ui.plOpen;
  const header = plHeader();
  let h;
  if (isLandscapePhone()) {
    /* phone in landscape: the playlist view fills the screen (as many titles as fit) */
    h = PL_FRAME + Math.max(PL_MIN_LINES, Math.floor((viewH() / plScale() - PL_FRAME) / 8)) * 8;
  } else if (header && pl.coverBig) {
    /* big picture (playlist_desired_height): the height the user chose (big_max_height),
     * else the picture and up to 4 titles; never more than everything, never less than
     * the picture; in fullscreen not more than the screen */
    const picLines = Math.floor((COVER_Y + COVER_BIG_PX + 2 - 21 + 7) / 8);
    let want = pl.bigH ? Math.floor((pl.bigH - PL_FRAME) / 8)
                       : header + Math.max(1, Math.min(4, plCount()));
    want = Math.max(picLines, Math.min(want, plCount() + header));
    h = PL_FRAME + want * 8;
    const avail = plAvailHeight();
    if (avail > PL_FRAME && h > avail) h = PL_FRAME + Math.floor((avail - PL_FRAME) / 8) * 8;
  } else if (plAvailHeight() > PL_FRAME + 8 * PL_MIN_LINES) {
    /* fullscreen: the height that is left, or less if the user made it smaller */
    const avail = plAvailHeight(), want = pl.fsH ? Math.min(avail, pl.fsH) : avail;
    h = PL_FRAME + Math.max(PL_MIN_LINES + header, Math.floor((want - PL_FRAME) / 8)) * 8;
    if (h > avail) h = PL_FRAME + Math.floor((avail - PL_FRAME) / 8) * 8;
  } else {
    const maxLines = Math.max(PL_MIN_LINES + header, Math.floor((pl.maxH - PL_FRAME) / 8));
    const lines = Math.max(PL_MIN_LINES + (header ? 1 : 0), Math.min(plCount() + header, maxLines));
    h = PL_FRAME + lines * 8;
  }
  if (h !== pl.h || pc.height !== h) {
    pl.h = h;
    pc.height = h;
    pg.imageSmoothingEnabled = false;
  }
  const k = plScale();
  pc.style.height = (h * k) + "px";
  pc.style.width = (PL_W * k) + "px";
}

/* scale of the playlist window: the main window's, the whole width in the landscape view */
function plScale() { return isLandscapePhone() ? viewW() / PL_W : uiScale; }

/* ------------------------------------------------------------------ */
/* drawing                                                            */
/* ------------------------------------------------------------------ */

function pblit(bmp, sx, sy, w, h, dx, dy) { blitTo(pg, bmp, sx, sy, w, h, dx, dy); }

function passet(name, dx, dy) {                    /* pl_blit_asset() */
  const a = A(name);
  if (a) pblit("pledit", a[1], a[2], W(a), H(a), dx, dy);
}

/* text in the playlist font: color 0 normal, 1 selected, 2 playing, 3 both
 * (pltext rows: color * 18, + 2 separating lines for 2 / 3) */
function ptext(str, x, y, color, maxX, useText) {
  const font = (!useText && img.pltext) ? "pltext" : "text";
  const off = (font === "pltext" && color) ? color * 18 + (color > 1 ? 2 : 0) : 0;
  for (const c of str) {
    const a = A(charElem(c) || "CHAR_SPACE") || A("CHAR_SPACE");
    if (a) pblit(font, a[1], a[2] + off, W(a), H(a), x, y);
    x += 5;
    if (maxX && x > maxX) break;
  }
}

/* background of a font variant (0 normal, 1 selected, 2 playing, 3 both):
 * the most common colour of its 18 rows (the cells around the letters), as
 * font_variant_bg() on the Amiga; null without the playlist font */
let plVariantCache = { im: null, c: [] };
function plVariantBg(color) {
  const im = img.pltext;
  if (!im || !im.naturalWidth || im.naturalHeight < 4 * 18 + 2) return null;
  if (plVariantCache.im !== im) {
    const t = document.createElement("canvas");
    t.width = im.naturalWidth;
    t.height = im.naturalHeight;
    const tg = t.getContext("2d");
    tg.drawImage(im, 0, 0);
    plVariantCache = { im, c: [0, 1, 2, 3].map(v => {
      const d = tg.getImageData(0, v * 18 + (v > 1 ? 2 : 0), t.width, 18).data, count = new Map();
      let best = 0, bestN = 0;
      for (let o = 0; o < d.length; o += 4) {
        const c = (d[o] << 16) | (d[o + 1] << 8) | d[o + 2], k = (count.get(c) || 0) + 1;
        count.set(c, k);
        if (k > bestN) { bestN = k; best = c; }
      }
      return best;
    }) };
  }
  return plVariantCache.c[color];
}

/* selected / playing title: the colour of its line also on the pixel row
 * above and below the letters (6 of the 8 pixels per line), so that selected
 * titles one below the other make one bar without gaps and no line of the
 * list background stays at the playing title; the playing title only if the
 * skin's font gives it its own background (as playlist_line_bg() on the Amiga) */
function plSelBar(y, color) {
  const c = plVariantBg(color), c0 = plVariantBg(0), a = A("CHAR_SPACE");
  if (c === null || c0 === null || (!(color & 1) && c === c0)) return;
  pg.fillStyle = rgbHex(c);
  pg.fillRect(13, y - 1, PL_LINE_CHARS * 5, 1);
  pg.fillRect(13, y + H(a), PL_LINE_CHARS * 5, 1);
}

function fmtTime(ms) {                             /* "m:ss", "mm:ss", "h:mm:ss" */
  const s = Math.floor(ms / 1000), h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, r = s % 60;
  return (h ? h + ":" + String(m).padStart(2, "0") : String(m)) + ":" + String(r).padStart(2, "0");
}

/* make_playlist_line(): "07. Name ...            3:45" in 48 characters */
function plLine(i) {
  const t = pl.titles[i], n = pl.titles.length;
  const digits = n < 10 ? 1 : n < 100 ? 2 : n < 1000 ? 3 : n < 10000 ? 4 : 5;
  const dur = t[1] >= 0 ? fmtTime(t[1]) : "";
  const max = dur ? PL_LINE_CHARS - dur.length - 1 : PL_LINE_CHARS;
  let s = String(i + 1).padStart(digits, "0") + ". ";
  s = (s + t[0]).slice(0, max);
  if (dur) s = s.padEnd(PL_LINE_CHARS - dur.length) + dur;
  return s.padEnd(PL_LINE_CHARS);
}

/* bottom bar text: "playing song/total", with titles selected by hand "selected/total"
 * (a + for unknown durations), or the title */
function plMiniText() {
  pl.miniDx = 0;
  if (pl.miniTitle) {
    const t = shownTitle();
    if (t.length <= 18) return t.padEnd(18);
    const v = titleScroll(t, 18);           /* as the Amiga (Title menu) */
    pl.miniDx = v.dx;
    return v.s;
  }
  let sel = 0, total = 0, unknown = false;
  for (const t of pl.titles) {
    if (t[1] < 0) { unknown = true; continue; }
    total += Math.floor(t[1] / 1000);
    if (t[2] & (pl.selMan ? 1 : 2)) sel += Math.floor(t[1] / 1000);
  }
  return (fmtTime(sel * 1000) + "/" + fmtTime(total * 1000) + (unknown ? "+" : "")).padEnd(18).slice(0, 18);
}

function plDraw() {
  if (pc.hidden || !img.pledit) return;
  const h = pl.h, n = plCount(), lyr = plLyrShown();

  /* background of the titles (pledit.txt NormalBG) */
  pg.fillStyle = rgbHex(skinInfo.plbg);
  pg.fillRect(12, 20, PL_W - 31, h - 58);

  /* cover art header, then the titles below it */
  plDrawCover();
  const is = plIstart(), header = plHeader();
  for (let line = 0; ; line++) {
    const y = (line + header) * 8 + 21, i = is + line;
    if (y > h - 37 - 4 || i >= n) break;
    if (lyr) {                                          /* lyrics in place of the titles */
      const [t, c] = plLyrLine(i);
      if (t) ptext(t, 13, y, c, PL_W - 17 - 10);
      continue;
    }
    if (pl.titles[i][2] & 3) plSelBar(y, pl.titles[i][2] & 3);
    ptext(plLine(i), 13, y, pl.titles[i][2] & 3, PL_W - 17 - 10);
  }

  /* drag & drop: the gap the titles go to */
  if (pl.drag === "titles" && pl.dragEdit && pl.dragMoved && pl.dragGap >= 0) {
    const y = (pl.dragGap - is + header) * 8 + 20;
    if (y >= 20 && y <= h - 38) {
      pg.fillStyle = rgbHex(skinInfo.pltext);
      pg.fillRect(12, y, PL_W - 31, 1);
    }
  }

  /* sides (render_playlist_left_side / right_side) */
  const lb = A("PL_LEFT_BORDER"), rb = A("PL_RIGHT_BORDER");
  const step = lb[4] - lb[2];
  for (let y = 20; y < h - step; y += step) passet("PL_LEFT_BORDER", 0, y);
  for (let y = 20; y < h - 38; y += step) passet("PL_RIGHT_BORDER", PL_W - (rb[3] - rb[1]) - 1, y);

  /* top row: left corner, title, fill, right corner */
  const act = document.hasFocus() ? "ACTIVE" : "INACTIVE";
  const tl = A("PL_TOP_LEFT_" + act), tt = A("PL_TITLE_" + act), tr = A("PL_TOP_RIGHT_" + act);
  let ax = 0;
  passet("PL_TOP_LEFT_" + act, ax, 0); ax += tl[3] - tl[1];
  passet("PL_TITLE_" + act, ax, 0); ax += tt[3] - tt[1];
  const tstep = tr[3] - tr[1], tright = PL_W - tstep - 1;
  for (; ax < tright; ax += tstep) passet("PL_TOP_FILL_" + act, ax, 0);
  passet("PL_TOP_RIGHT_" + act, tright, 0);

  /* bottom: left part, fill, right part */
  const bl = A("PL_BOTTOM_LEFT"), bf = A("PL_BOTTOM_FILL"), br = A("PL_BOTTOM_RIGHT");
  const by = h - 38;
  passet("PL_BOTTOM_LEFT", 0, by);
  ax = bl[3] - bl[1];
  const bright = PL_W - (br[3] - br[1]) - 1;
  for (; ax < bright; ax += bf[3] - bf[1]) passet("PL_BOTTOM_FILL", ax, by);
  passet("PL_BOTTOM_RIGHT", bright, by);

  /* mini display: text line and the time (text.bmp) */
  {
    const mt = plMiniText();
    pg.save();
    pg.beginPath();
    pg.rect(132, h - 28, 18 * 5, 6);
    pg.clip();
    ptext(mt, 132 - pl.miniDx, h - 28, 0, 0, true);
    pg.restore();
  }
  if (st.status === "playing" || st.status === "paused") {
    const s = Math.floor(position() / 1000);
    ptext(String(Math.floor(s / 60) % 100).padStart(2, "0"), 197, h - 15, 0, 0, true);
    ptext(String(s % 60).padStart(2, "0"), 212, h - 15, 0, 0, true);
  }

  /* scroll knob */
  if (n > plMaxLines()) {
    const k = A("PL_SCROLL_KNOB");
    const max = h - 38 - 16, y = Math.max(20, Math.min(max, Math.floor((max - 20) * pl.slider + 20)));
    pblit("pledit", k[1], k[2], W(k), H(k), PL_W - 19 + 4, y);
  }

  /* open editing menu */
  if (pl.menu >= 0 && plMenusOk()) {
    const m = PL_MENUS[pl.menu], x = plMenuX(pl.menu);
    pblit("pledit", m.bar, 111, 3, m.rows.length * ITEM_H, x - 3, plEntryY(pl.menu, 0));
    m.rows.forEach((row, i) => pblit("pledit", i === pl.hover ? m.s : m.n, row, ITEM_W, ITEM_H, x, plEntryY(pl.menu, i)));
  }
}

let plLastMini = "";
function plTick() {                     /* 10 times a second: the mini display */
  if (pc.hidden) return;
  const m = plMiniText() + "|" + pl.miniDx + "|" + (st.status === "playing" ? Math.floor(position() / 1000) : "");
  if (m !== plLastMini) { plLastMini = m; plDraw(); }
}

/* ------------------------------------------------------------------ */
/* editing menus                                                      */
/* ------------------------------------------------------------------ */

function plMenusOk() { return img.pledit && img.pledit.naturalWidth >= 280 && img.pledit.naturalHeight >= 186; }
function plMenuX(m) { return PL_MENUS[m].x >= 0 ? PL_MENUS[m].x : PL_W + PL_MENUS[m].x; }
function plEntryY(m, i) { return pl.h - BUTTON_BOTTOM - (PL_MENUS[m].rows.length - 1 - i) * ITEM_H; }

function plEntryAt(m, x, y) {
  const mx = plMenuX(m);
  if (x < mx || x >= mx + ITEM_W) return -1;
  for (let i = 0; i < PL_MENUS[m].rows.length; i++) {
    const ey = plEntryY(m, i);
    if (y >= ey && y < ey + ITEM_H) return i;
  }
  return -1;
}

function firstSelected() {
  const i = pl.titles.findIndex(t => t[2] & 1);
  return i >= 0 ? i : pl.current;
}

/* RemotePlaylistEditAndWrite=NO: only MISC INFO and LIST LOAD (no editing, no saving) */
function plMenuAllowed(m, e) { return perm.pledit || (m === 3 && e === 1) || (m === 4 && e === 2); }

function plMenuAction(m, e) {
  if (e < 0) return;
  if (!plMenuAllowed(m, e)) {
    dialog(tr("Editing and saving the playlist from the web page is switched off.\nOn the Amiga, the tooltype RemotePlaylistEditAndWrite=YES allows it."), [tr("OK")]);
    return;
  }
  switch (m) {
    case 0:                                         /* ADD */
      if (e === 0) dialog(tr("Add URL (http:// or https://)"), [tr("OK"), tr("Cancel")], "http://").then(r => {
        if (r.button === 0 && /^https?:\/\/./i.test(r.value.trim())) cmd("pladd&s=" + encodeURIComponent(r.value.trim()));
      });
      else openFiles(e === 1 ? "adddir" : "add");
      break;
    case 1: cmd("plact", 10 + e); break;            /* REM: MISC ALL CROP SEL */
    case 2: cmd("plact", 20 + e); break;            /* SEL: INV ZERO ALL */
    case 3:                                         /* MISC */
      if (e === 0) cmd("plact", 30);                /* SORT (by title) */
      else if (e === 1) {                           /* INFO */
        const i = firstSelected();
        if (i >= 0 && i < pl.titles.length) {
          /* the Amiga's text without its "File:" paragraph */
          const p = tr("Title %ld of %ld:\n%s\n\nFile:\n%s\n\nLength: %s").split("\n\n");
          const v = [i + 1, pl.titles.length, pl.titles[i][0], pl.titles[i][1] >= 0 ? fmtTime(pl.titles[i][1]) : tr("unknown")];
          dialog((p[0] + "\n\n" + p[2]).replace(/%(?:s|ld)/g, () => v.shift()), [tr("OK")]);
        }
      } else dialog(tr("Sort the playlist:"), tr("By title|By path|Reverse|Randomize|Cancel").split("|")).then(r => {
        if (r.button >= 0 && r.button <= 3) cmd("plsort", r.button);
      });
      break;
    case 4:                                         /* LIST */
      if (e === 0) cmd("plact", 40);                /* NEW */
      else openFiles(e === 1 ? "save" : "load");    /* SAVE / LOAD */
      break;
  }
}

/* ------------------------------------------------------------------ */
/* dialogs (instead of the Amiga requesters)                          */
/* ------------------------------------------------------------------ */

function dialog(textBody, buttons, input) {
  const d = document.getElementById("dlg");
  const body = document.getElementById("dlg-body"), bar = document.getElementById("dlg-buttons");
  body.textContent = "";
  bar.textContent = "";
  for (const line of textBody.split("\n")) {
    const p = document.createElement("div");
    p.textContent = line || " ";
    body.appendChild(p);
  }
  let field = null;
  if (input !== undefined) {
    field = document.createElement("input");
    field.type = "text";
    field.value = input;
    body.appendChild(field);
  }
  return new Promise(res => {
    buttons.forEach((b, i) => {
      const btn = document.createElement("button");
      btn.textContent = b;
      btn.value = String(i);
      btn.onclick = ev => { ev.preventDefault(); d.close(String(i)); };
      bar.appendChild(btn);
    });
    d.onclose = () => res({ button: d.returnValue === "" ? -1 : +d.returnValue, value: field ? field.value : "" });
    d.returnValue = "";
    d.showModal();
    if (field) { field.focus(); field.select(); }
  });
}

/* ------------------------------------------------------------------ */
/* mouse / touch (as the IDCMP_MOUSEBUTTONS of the playlist window)   */
/* ------------------------------------------------------------------ */

function plXY(e) { return evXY(pc, e); }

function plTitleAt(y) {
  const line = Math.floor((y - 21) / 8) - plHeader();
  return line < 0 ? -1 : line + plIstart();
}

/* editing: local (immediate) selection change, the GUI's follows with the next playlist */
/* mode: 0 only this, 1 / 2 this one on / off (Shift, Ctrl), 3 none */
function plSelectLocal(i, mode) {
  pl.titles.forEach((t, j) => {
    if (mode === 0 || mode === 3) t[2] = (t[2] & 2) | (mode === 0 && j === i ? 1 : 0);
    else if (j === i) t[2] ^= 1;
  });
  pl.selMan = pl.titles.some(t => t[2] & 1);
}

/* editing (RemotePlaylistEditAndWrite=YES): as the Amiga window */
function plEditDown(e, y) {
  const i = plTitleAt(y);
  if (i < 0 || i >= pl.titles.length) return;
  const now = performance.now();
  if (i === pl.lastClick && now - pl.lastClickAt < 500) {           /* double click: play */
    cmd("playn", i);
    pl.lastClick = -1;
    return;
  }
  pl.lastClick = i;
  pl.lastClickAt = now;
  if (e.shiftKey || e.ctrlKey || e.metaKey || e.altKey) {
    const mode = e.shiftKey ? 1 : 2;
    plSelectLocal(i, mode);
    cmd("plclick&m=" + mode, i);
  } else {
    /* a selected title keeps the selection (it may be dragged); released
     * without moving, no title stays selected */
    pl.collapse = !!(pl.titles[i][2] & 1);
    if (!pl.collapse) { plSelectLocal(i, 0); cmd("plclick&m=0", i); }
    pl.drag = "titles";
    pl.dragEdit = true;
    pl.dragFrom = i;
    pl.dragY0 = y;
    pl.dragMoved = false;
    pl.dragGap = -1;
  }
  plDraw();
}

pc.addEventListener("pointerdown", e => {
  const [x, y] = plXY(e), h = pl.h, n = plCount();
  try { pc.setPointerCapture(e.pointerId); } catch (err) { /* synthetic events (selftest) */ }

  /* resize: the bottom right corner; with a finger also the bottom edge of the frame */
  if ((x >= PL_W - PL_GRIP && y >= h - PL_GRIP) || (e.pointerType === "touch" && y >= h - 5)) {
    pl.drag = "resize";
    pl.resizeOff = h - y;
    return;
  }
  if (x >= 130 && x < 132 + 18 * 5 && y >= h - 30 && y < h - 20) {  /* mini text: times <-> title */
    pl.miniTitle = !pl.miniTitle;
    plDraw();
    return;
  }
  if (plMenusOk()) {                                                /* editing buttons */
    for (let m = 0; m < PL_MENUS.length; m++) {
      const bx = plMenuX(m), byy = h - BUTTON_BOTTOM;
      if (x >= bx && x < bx + ITEM_W && y >= byy && y < byy + ITEM_H) {
        pl.menu = m;
        pl.hover = PL_MENUS[m].rows.length - 1;
        plDraw();
        return;
      }
    }
  }
  if (x >= 260 && x <= 271 && y >= h - 37 && y <= h - 24) {        /* small up / down: hide / show the cover art */
    pl.coverHidden = y <= h - 31;
    try { localStorage.setItem("amp.coverHidden", pl.coverHidden ? "1" : "0"); } catch (err) { /* private mode */ }
    layoutChanged();
    return;
  }
  if (plCoverShown()) {                                             /* click on the picture: small <-> big */
    const px = pl.coverBig ? COVER_BIG_PX : COVER_PX;
    if (x >= COVER_X && x < COVER_X + px && y >= COVER_Y && y < Math.min(COVER_Y + px, h - 41)) {
      pl.coverBig = !pl.coverBig;
      try { localStorage.setItem("amp.coverBig", pl.coverBig ? "1" : "0"); } catch (err) { /* private mode */ }
      layoutChanged(); plShow(pl.current); plDraw();
      return;
    }
  }
  if (x > PL_W - 12 && y > 0 && y < 12) {                           /* close */
    ui.plOpen = false;
    layoutChanged();
    return;
  }
  if (x > 12 && x < PL_W - 17 - 10 && y > 20 && y < h - 38) {       /* titles */
    if (plLyrShown()) {                                             /* lyrics: the finger scrolls, a tap does nothing */
      pl.drag = "titles";
      pl.dragEdit = false;
      pl.dragFrom = -1;
      pl.dragY0 = y;
      pl.dragIs = plIstart();
      pl.dragMoved = false;
      return;
    }
    if (perm.pledit) { plEditDown(e, y); return; }
    /* without editing: a tap plays the title, moving the finger (or the
     * mouse with the button held) scrolls the list */
    pl.drag = "titles";
    pl.dragEdit = false;
    pl.dragFrom = plTitleAt(y);
    pl.dragY0 = y;
    pl.dragIs = plIstart();
    pl.dragMoved = false;
    return;
  }
  if (n > plMaxLines() && x > PL_W - 18 && x < 271 && y > 20 && y < h - 38) {    /* scroll bar */
    pl.drag = "knob";
    plKnobTo(y);
    return;
  }
  if (y >= h - 16 && y <= h - 9 && x >= 130 && x <= 184) {          /* mini buttons */
    switch (Math.floor((x - 130) / 9)) {
      case 0: cmd("prev"); break;
      case 1: cmd("play"); break;
      case 2: cmd("pause"); break;
      case 3: cmd("stop"); break;
      case 4: cmd("next"); break;
      case 5: openFiles("load"); break;           /* load: the file browser */
    }
  }
});

function plKnobTo(y) {
  const span = pl.h - 38 - 20 - 18;
  pl.slider = Math.max(0, Math.min(1, (y - 20 - 9) / span));
  plDraw();
}

pc.addEventListener("pointermove", e => {
  const [x, y] = plXY(e);
  if (pl.menu >= 0) {
    const hv = plEntryAt(pl.menu, x, y);
    if (hv !== pl.hover) { pl.hover = hv; plDraw(); }
  } else if (pl.drag === "knob") plKnobTo(y);
  else if (pl.drag === "resize") {
    const nh = Math.max(PL_FRAME + 8 * PL_MIN_LINES, y + pl.resizeOff);
    if (plHeader() && pl.coverBig) pl.bigH = nh;                            /* big cover view: its own height */
    else if (plAvailHeight() > 0) pl.fsH = nh >= plAvailHeight() ? 0 : nh;  /* down to the bottom: fill again */
    else pl.maxH = nh;
    plLayout();
    plDraw();
  } else if (pl.drag === "titles" && pl.dragEdit) {
    /* editing: the gap the selection goes to (the list scrolls at the edges) */
    if (Math.abs(y - pl.dragY0) > 3) pl.dragMoved = true;
    if (pl.dragMoved) {
      const is = plIstart();
      pl.dragGap = Math.max(0, Math.min(pl.titles.length, Math.round((y - 21) / 8) - plHeader() + is));
      if (y < 21) plScrollLines(-1);
      else if (y > pl.h - 38) plScrollLines(1);
      plDraw();
    }
  } else if (pl.drag === "titles") {
    /* the list follows the finger: 8 pixels = one title */
    if (Math.abs(y - pl.dragY0) > 4) pl.dragMoved = true;
    if (pl.dragMoved) {
      const missing = plCount() - plMaxLines();
      if (missing > 0) {
        const is = Math.max(0, Math.min(missing, pl.dragIs + Math.round((pl.dragY0 - y) / 8)));
        pl.slider = is / missing;
        plDraw();
      }
    }
  }
});

pc.addEventListener("pointerup", e => {
  const [x, y] = plXY(e);
  if (pl.menu >= 0) {
    const m = pl.menu, entry = plEntryAt(m, x, y);
    pl.menu = pl.hover = -1;
    plDraw();
    plMenuAction(m, entry);
  } else if (pl.drag === "resize") {
    try {
      localStorage.setItem("amp.plMaxH", String(pl.maxH));
      localStorage.setItem("amp.plFsH", String(pl.fsH));
      localStorage.setItem("amp.plBigH", String(pl.bigH));
    } catch (err) { /* private mode */ }
  } else if (pl.drag === "titles" && pl.dragEdit) {
    if (pl.dragMoved && pl.dragGap >= 0) cmd("plmove", pl.dragGap);
    else if (pl.collapse) { plSelectLocal(pl.dragFrom, 3); cmd("plclick&m=3", pl.dragFrom); }
  } else if (pl.drag === "titles") {
    /* a tap (no scrolling): play this title */
    if (!pl.dragMoved && pl.dragFrom >= 0 && pl.dragFrom < pl.titles.length) cmd("playn", pl.dragFrom);
  }
  pl.drag = null;
  pl.dragMoved = false;
  pl.dragEdit = false;
  plDraw();
});

pc.addEventListener("pointercancel", () => { pl.drag = null; pl.menu = pl.hover = -1; plDraw(); });

pc.addEventListener("wheel", e => {
  e.preventDefault();
  plScrollLines(e.deltaY > 0 ? 3 : -3);
}, { passive: false });
