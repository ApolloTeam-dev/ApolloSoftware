/*
 * ApolloAMPWeb - the menus of the main window
 *
 * The menu strip of the Amiga window (/api/menu: labels in the language of
 * ApolloAMP, check marks, disabled entries) plus the page's own menu "View":
 * File, View, Audio, Video, Title - a tap opens / closes each of them.
 * Opened by the icon at the left of the main window's title bar, a right
 * click on the player, or a long press (touch). A pick goes to the Amiga (cmd menu) and is done
 * there as for the real menu; Skin and About are the page's own, Quit asks
 * first.
 */
"use strict";

const MENU_SKIN = 1, MENU_SAVE = 2, MENU_ABOUT = 3, MENU_QUIT = 4;
const MENU_AUDIO_AIRPLAY = 71;                               /* menus.h */

/* Audio / "AirPlay ..." (as on the Amiga): the known receiver, or another one */
function airplayPick(active) {
  if (!st.airplay) return airplayChoose(false);
  const other = tr("Other receiver ...");
  return dialog(active ? tr("AirPlay plays on %s.", st.airplay) : tr("Play on the AirPlay receiver %s?", st.airplay),
                active ? [other, tr("Cancel")] : [st.airplay, other, tr("Cancel")])
    .then(res => {
      const b = res.button + (active ? 1 : 0);
      if (res.button < 0) return;
      if (b === 0) cmd("menu", MENU_AUDIO_AIRPLAY);
      else if (b === 1) return airplayChoose(true);
    });
}

/* search: the Amiga searches the network (PlayAir, ~2 s),
 * the page offers what it found (one receiver: taken as it is, as on the
 * Amiga - not when another one is wanted); the choice goes back as "airplay"
 * (its index). Why AirPlay failed comes with the state (amsg, see setState). */
function airplayChoose(other) {
  flash("SEARCHING AIRPLAY RECEIVERS ...");
  drawMain();
  fetch(api("api/airplay")).then(r => r.json()).then(a => {
    const rs = a.receivers || [];
    if (!a.playair) return dialog(tr("PlayAir is missing\n(it belongs in ApolloAMP's drawer)."), [tr("OK")]);
    if (!rs.length) {
      /* none found - or the Amiga cannot search at all (no multicast, e.g. the V4SA) */
      const why = a.multicast === 0
        ? tr("The search for AirPlay receivers needs multicast,\nwhich the Amiga's network does not offer.")
        : tr("No AirPlay receiver found in the network.");
      return dialog(why + "\n\n" + tr("Enter the receiver's address?"), [tr("Enter address..."), tr("Cancel")])
        .then(res => { if (res.button === 0) airplayAddress(a.host || ""); });
    }
    if (rs.length === 1 && !other) { cmd("airplay", 0); flash("AIRPLAY: " + rs[0].name.toUpperCase()); return; }
    const lines = rs.map(r => r.name + "  (" + r.host + (r.model ? ", " + r.model : "") + ")" +
                              (r.name === a.airplay ? "  - " + tr("now") : ""));
    return dialog(tr("Play on which AirPlay receiver?") + "\n\n" + lines.join("\n"), rs.map(r => r.name).concat([tr("Enter address..."), tr("Cancel")]))
      .then(res => {
        if (res.button >= 0 && res.button < rs.length) cmd("airplay", res.button);
        else if (res.button === rs.length) return airplayAddress("");
      });
  }).catch(() => dialog(tr("The Amiga did not answer."), [tr("OK")]));
}
/* the receiver's address: a.b.c.d or a.b.c.d:port (as the Amiga checks it) */
const AIRPLAY_ADDR = /^\s*(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})(?::(\d{1,5}))?\s*$/;
function airplayAddress(value) {
  return dialog(tr("AirPlay: address or address:port"), [tr("OK"), tr("Cancel")], value)
    .then(res => {
      if (res.button !== 0) return;
      const m = AIRPLAY_ADDR.exec(res.value);
      const ok = m && m.slice(1, 5).every(x => +x <= 255) && (m[5] === undefined || (+m[5] >= 1 && +m[5] <= 65535));
      if (!ok) return dialog(tr("Not an address: a.b.c.d or a.b.c.d:port\n(e.g. 192.168.1.20:7000; without a port: 5000)."), [tr("OK")])
        .then(() => airplayAddress(res.value));
      cmd("airplayhost&s=" + encodeURIComponent(res.value.trim()));
      flash("AIRPLAY: " + res.value.trim());
    });
}
let menuEl = null;
let menuSeq = 0;                       /* the last opening wins (a long press may open twice) */

function menuClose() {
  menuSeq++;
  document.querySelectorAll("#menu").forEach(e => e.remove());
  menuEl = null;
}

function menuPick(item, about) {
  menuClose();
  if (item.id === -5) setPageView("portrait");
  else if (item.id === -6) setPageView("landscape");
  else if (item.id === -4) {                                  /* the first touch switches to fullscreen */
    try { localStorage.setItem("amp.fsStart", autoFullscreen() ? "0" : "1"); } catch (e) { /* private mode */ }
  }
  else if (item.id === -7) awakeToggle();
  else if (item.id === -2) plResizeBy(5);
  else if (item.id === -3) plResizeBy(-5);
  else if (item.id === -1) {
    if (document.fullscreenEnabled) toggleFullscreen();
    else dialog(tr("This browser cannot switch to fullscreen here.\nUse \"Add to Home Screen\" in the browser's menu: started from there, ApolloAMPWeb fills the screen."), [tr("OK")]);
  }
  else if (item.id === MENU_SKIN) openFiles("skin");
  else if (item.id === MENU_ABOUT) dialog(about, [tr("OK")]);
  else if (item.id === MENU_SAVE && !perm.eqwrite) {
    /* the Amiga keeps the equalizer as it was saved (RemoteEqualizerEditAndWrite=NO) */
    cmd("menu", item.id);
    flash("SAVED - EQUALIZER NOT SAVED");
    drawMain();
  }
  else if (item.id === MENU_AUDIO_AIRPLAY) airplayPick(item.chk === 1);
  else if (item.id === MENU_QUIT)
    dialog(tr("Quit ApolloAMP on the Amiga?\n(This page loses its connection.)"), [tr("Quit"), tr("Cancel")])
      .then(r => { if (r.button === 0) cmd("menu", MENU_QUIT); });
  else cmd("menu", item.id);
}

/* the menus open the last time (closed with the menu or by a pick): opened again
 * with the menu (this browser only). A menu is known by the number of its first
 * entry (menus.h, the page's own: < 0), the labels depend on the language. */
let menuPath = [];
try { menuPath = JSON.parse(localStorage.getItem("amp.menuPath") || "[]"); } catch (e) { /* private mode */ }
if (!Array.isArray(menuPath)) menuPath = [];

function menuKey(items) {
  for (const i of items) { const id = i.sub ? menuKey(i.sub) : i.id; if (id) return id; }
  return 0;
}

function menuPathSet(depth, key) {
  menuPath = menuPath.slice(0, depth);
  if (key) menuPath.push(key);
  try { localStorage.setItem("amp.menuPath", JSON.stringify(menuPath)); } catch (e) { /* private mode */ }
}

function menuRow(item, about, depth, onPath) {
  const row = document.createElement("div");
  if (!item.label && !item.sub) {                    /* a bar between entries (NM_BARLABEL) */
    row.className = "msep";
    row.style.marginLeft = (12 + depth * 18) + "px";
    return row;
  }
  row.className = "mi" + (item.en ? "" : " off") + (item.sub ? " has-sub" : "");
  row.style.paddingLeft = (12 + depth * 18) + "px";
  const chk = document.createElement("span");
  chk.className = "mchk";
  chk.textContent = item.chk === 1 ? "✓" : "";
  const lab = document.createElement("span");
  lab.className = "mlab";
  lab.textContent = item.label;
  row.append(chk, lab);
  if (item.sub) {
    const arrow = document.createElement("span");
    arrow.className = "marr";
    arrow.textContent = "▸";
    row.appendChild(arrow);
  }
  const frag = document.createDocumentFragment();
  frag.appendChild(row);
  if (!item.en) return frag;
  if (item.sub) {
    const box = document.createElement("div");
    box.className = "msub";
    const key = menuKey(item.sub);
    const open = !!onPath && key !== 0 && menuPath[depth] === key;     /* open the last time */
    box.hidden = !open;
    row.classList.toggle("open", open);
    for (const s of item.sub) box.appendChild(menuRow(s, about, depth + 1, open));
    frag.appendChild(box);
    row.onclick = ev => {
      ev.stopPropagation();
      /* one open at a time (little room on a phone): the others next to it close */
      for (const r of row.parentNode.children)
        if (r !== row && r.classList.contains("open")) { r.classList.remove("open"); r.nextElementSibling.hidden = true; }
      box.hidden = !box.hidden;
      row.classList.toggle("open", !box.hidden);
      menuPathSet(depth, box.hidden ? 0 : key);
      menuFit();
    };
  } else row.onclick = ev => { ev.stopPropagation(); menuPick(item, about); };
  return frag;
}

/* keep the menu inside the window */
function menuFit() {
  if (!menuEl) return;
  const r = menuEl.getBoundingClientRect();
  let x = parseFloat(menuEl.style.left), y = parseFloat(menuEl.style.top);
  if (r.right > window.innerWidth - 8) x = Math.max(8, window.innerWidth - 8 - r.width);
  if (r.bottom > window.innerHeight - 8) y = Math.max(8, window.innerHeight - 8 - r.height);
  menuEl.style.left = x + "px";
  menuEl.style.top = y + "px";
}

/* the page's own menu: fullscreen (Fullscreen API; iPhone: Add to Home Screen), ... */
function menuView() {
  const items = [{ label: document.fullscreenElement ? tr("Exit fullscreen") : tr("Fullscreen"), id: -1, chk: -1, en: 1 }];
  if (isPhone() && document.fullscreenEnabled)
    items.push({ label: tr("Fullscreen at start"), id: -4, chk: autoFullscreen() ? 1 : 0, en: 1 });
  if (awakeDevice()) items.push({ label: tr("Keep screen on"), id: -7, chk: awakeOn() ? 1 : 0, en: 1 });
  if (isPhone()) {
    /* this browser only; off while RemoteView on the Amiga keeps a view */
    const free = perm.view === "both" ? 1 : 0, v = shownView();
    items.push({ label: tr("Keep portrait"), id: -5, chk: v === "portrait" ? 1 : 0, en: free });
    items.push({ label: tr("Keep landscape"), id: -6, chk: v === "landscape" ? 1 : 0, en: free });
  }
  if (ui.plOpen && !isLandscapePhone()) {
    items.push({ label: tr("Playlist taller"), id: -2, chk: -1, en: 1 });
    items.push({ label: tr("Playlist shorter"), id: -3, chk: -1, en: 1 });
  }
  return { label: tr("View"), items };
}

/* File, View, Audio, Video, Title (the Amiga: File, Video, Title, Audio). The
 * labels are translated: a menu is known by its first entry's number (menus.h) */
function menuTops(menus) {
  const first = items => {
    for (const i of items) { const id = i.sub ? first(i.sub) : i.id; if (id > 0) return id; }
    return 0;
  };
  const rank = t => { const id = first(t.items); return id < 10 ? 0 : id >= 70 ? 2 : id < 40 ? 3 : 4; };
  const tops = menus.map(t => ({ rank: rank(t), label: t.label, items: t.items }));
  tops.push(Object.assign({ rank: 1 }, menuView()));
  return tops.sort((a, b) => a.rank - b.rank);
}

function menuOpen(clientX, clientY) {
  menuClose();
  const seq = menuSeq;
  return fetch(api("api/menu")).then(r => r.json()).then(m => {
    if (seq !== menuSeq) return;                         /* closed or opened again meanwhile */
    menuEl = document.createElement("div");
    menuEl.id = "menu";
    /* close button (on a phone there is little room outside the menu) */
    const x = document.createElement("div");
    x.className = "mclose";
    x.textContent = "\u2715";
    x.title = tr("Close");
    x.onclick = ev => { ev.stopPropagation(); menuClose(); };
    menuEl.appendChild(x);
    for (const top of menuTops(m.menus)) {
      const f = menuRow({ label: top.label, id: 0, chk: -1, en: 1, sub: top.items }, m.about, 0, true);
      f.firstChild.classList.add("mh");
      menuEl.appendChild(f);
    }
    menuEl.style.left = (clientX + window.scrollX) + "px";
    menuEl.style.top = (clientY + window.scrollY) + "px";
    document.body.appendChild(menuEl);
    menuFit();
    /* the menu opened again: its last entry visible (a long menu scrolls) */
    const opened = menuEl.querySelectorAll(".mi.open");
    if (opened.length) {
      const box = opened[opened.length - 1].nextElementSibling;
      (box.lastElementChild || box).scrollIntoView({ block: "nearest" });
      opened[opened.length - 1].scrollIntoView({ block: "nearest" });
    }
  }).catch(() => {});
}

/* the icon at the left of the title bar (WinAMP: the main menu) */
cv.addEventListener("pointerdown", e => {
  const [x, y] = canvasXY(e);
  if (x < 22 && y < 14) { e.stopImmediatePropagation(); menuOpen(e.clientX, e.clientY); }
}, true);

/* right click / long press on the player */
document.getElementById("player").addEventListener("contextmenu", e => {
  e.preventDefault();
  /* a long press while something is dragged (playlist corner, sliders) is part of the drag */
  if (pl.drag || ui.drag || eq.drag >= 0 || pl.menu >= 0 || twoFinger) return;
  menuOpen(e.clientX, e.clientY);
});

/* playlist height in steps of 5 lines (phones: no need to hit the corner) */
function plResizeBy(lines) {
  const d = lines * 8, min = PL_FRAME + 8 * PL_MIN_LINES;
  if (plHeader() && pl.coverBig) pl.bigH = Math.max(min, pl.h + d);         /* big cover view: its own height */
  else if (plAvailHeight() > 0) {
    const nh = Math.max(min, pl.h + d);
    pl.fsH = nh >= plAvailHeight() ? 0 : nh;
  } else pl.maxH = Math.max(min, pl.h + d);
  try {
    localStorage.setItem("amp.plMaxH", String(pl.maxH));
    localStorage.setItem("amp.plFsH", String(pl.fsH));
    localStorage.setItem("amp.plBigH", String(pl.bigH));
  } catch (e) { /* private mode */ }
  plLayout();
  plDraw();
}

document.addEventListener("pointerdown", e => {
  if (menuEl && !menuEl.contains(e.target)) { menuClose(); e.stopPropagation(); }
}, true);
document.addEventListener("keydown", e => { if (e.key === "Escape") menuClose(); });

/* tests (?selftest=MENU:<id>): pick a menu entry */
function menuSelftest(spec) {
  const id = +spec.slice(5);
  return fetch(api("api/menu")).then(r => r.json()).then(m => {
    const all = [];
    const walk = items => items.forEach(i => { all.push(i); if (i.sub) walk(i.sub); });
    m.menus.forEach(t => walk(t.items));
    const it = all.find(i => i.id === id);
    if (it && it.en) menuPick(it, m.about);
  });
}
