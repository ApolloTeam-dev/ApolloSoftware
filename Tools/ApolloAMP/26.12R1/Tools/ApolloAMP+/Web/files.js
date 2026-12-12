/*
 * ApolloAMPWeb - file browser (instead of the ASL requesters of the Amiga)
 *
 * Lists drawers of the Amiga (/api/dir, read only) and hands the chosen
 * names to ApolloAMP as its requesters do:
 *   load    Eject / mini Eject / LIST LOAD: the names (or the whole drawer)
 *           replace the playlist, the first one plays          (cmd plload)
 *   add     ADD FILE: after the selection                       (cmd pladdn)
 *   adddir  ADD DIR: the drawer                                 (cmd pladdn)
 *   save    LIST SAVE: the playlist as M3U                      (cmd plsave)
 *   skin    the lightning: a skin of PROGDIR:Skins (or any drawer) (cmd skin)
 */
"use strict";

const fb = {
  dlg: null, mode: "load", path: "", entries: [], selected: new Set(), parent: null
};

const FB_TITLES = {                                        /* as the Amiga's requesters (translated: fbRender) */
  load: "Load Songs (no selection = whole drawer)",
  add: "Add Files (no selection = whole drawer)",
  adddir: "Add Drawer",
  save: "Save Playlist (M3U)",
  skin: "Load Skin"
};

/* what ApolloAMP plays (is_playable() without the playlists): audio, video, modules */
function isSong(name) {
  return /\.(mp3|wav|aiff?|flac|m4a|ogg|oga|opus|mpe?g|mod|xm|s3m|it)$/i.test(name) || /^mod\./i.test(name);
}

/* the entries as shown: drawers first, then by name (as numbers where they are) */
function fbSorted() {
  return fb.entries.filter(e => !/\.info$/i.test(e[0]))
    .sort((a, b) => (b[1] > 0) - (a[1] > 0) || a[0].localeCompare(b[0], undefined, { sensitivity: "base", numeric: true }));
}

function fbSongs() { return fbSorted().filter(e => !e[1] && isSong(e[0])).map(e => e[0]); }

function joinPath(dir, name) {
  if (!dir) return name;                                   /* a volume ("Music:") */
  return dir + (dir.endsWith(":") || dir.endsWith("/") ? "" : "/") + name;
}

function fbEl(tag, cls, text) {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (text !== undefined) e.textContent = text;
  return e;
}

function fbBuild() {
  if (fb.dlg) return;
  const d = fbEl("dialog");
  d.id = "fb";
  d.innerHTML = '<div class="fb-title"></div>' +
    '<div class="fb-bar"><button type="button" class="fb-up"></button>' +
    '<button type="button" class="fb-vol"></button><span class="fb-path"></span></div>' +
    '<div class="fb-list"></div>' +
    '<div class="fb-name"><input type="text" class="fb-file" value="playlist.m3u"></div>' +
    '<div class="fb-buttons"></div>';
  document.body.appendChild(d);
  fb.dlg = d;
  d.querySelector(".fb-up").onclick = () => { if (fb.parent !== null) fbOpenDir(fb.parent); };
  d.querySelector(".fb-vol").onclick = () => fbOpenDir("");
  d.addEventListener("close", () => { fb.selected.clear(); });
}

function fbButtons() {
  const bar = fb.dlg.querySelector(".fb-buttons");
  bar.textContent = "";
  const add = (label, fn, primary) => {
    const b = fbEl("button", primary ? "primary" : "", label);
    b.type = "button";
    b.onclick = fn;
    bar.appendChild(b);
  };
  const inVolumes = fb.path === "";
  if (fb.mode === "load" || fb.mode === "add") {
    /* all songs of the drawer selected (again: none) */
    const songs = fbSongs();
    const all = songs.length && songs.every(n => fb.selected.has(n));
    add(all ? tr("Select none") : tr("All songs (%s)", songs.length), () => {
      fb.selected = new Set(all ? [] : songs);
      fbRender();
    });
    bar.lastChild.disabled = !songs.length;
  }
  if (fb.mode === "load") {
    add(tr("Play"), () => fbDone(), true);
    add(tr("Add to playlist"), () => fbDone("add"));
    bar.lastChild.disabled = inVolumes;
  }
  else if (fb.mode === "add") add(tr("Add"), () => fbDone(), true);
  else if (fb.mode === "adddir") add(tr("Add this drawer"), () => fbDone(), true);
  else if (fb.mode === "save") add(tr("Save"), () => fbDone(), true);
  else if (fb.mode === "skin") add(tr("Use this drawer"), () => fbDone(), true);
  bar.querySelector(".primary").disabled = inVolumes;
  add(tr("Cancel"), () => fb.dlg.close());
}

function fbRender() {
  const d = fb.dlg, list = d.querySelector(".fb-list");
  d.querySelector(".fb-title").textContent = tr(FB_TITLES[fb.mode]);
  d.querySelector(".fb-up").textContent = "\u2191 " + tr("Parent");
  d.querySelector(".fb-vol").textContent = tr("Volumes");
  d.querySelector(".fb-path").textContent = fb.path || tr("Volumes");
  d.querySelector(".fb-up").disabled = fb.parent === null;
  d.querySelector(".fb-name").hidden = fb.mode !== "save";
  list.textContent = "";

  const ents = fbSorted();
  if (!ents.length) list.appendChild(fbEl("div", "fb-empty", tr("(empty)")));

  for (const e of ents) {
    const [name, kind, size] = e;
    const isDir = kind > 0;
    const row = fbEl("div", "fb-row" + (isDir ? " dir" : "") + (fb.selected.has(name) ? " sel" : ""));
    row.appendChild(fbEl("span", "fb-icon", kind === 2 ? "\u{1F5B4}" : kind === 3 ? "\u{1F517}" : isDir ? "\u{1F4C1}" : "♪"));
    row.appendChild(fbEl("span", "fb-n", name));
    row.appendChild(fbEl("span", "fb-s", isDir ? "" : size > 1048576 ? (size / 1048576).toFixed(1) + " MB" : Math.ceil(size / 1024) + " KB"));
    row.onclick = ev => {
      if (isDir) { fbOpenDir(fb.path === "" ? name : joinPath(fb.path, name)); return; }
      if (fb.mode === "save") { d.querySelector(".fb-file").value = name; return; }
      if (fb.mode !== "load" && fb.mode !== "add") return;
      if (!(ev.ctrlKey || ev.metaKey || ev.shiftKey)) { if (fb.mode === "load") { fb.selected = new Set([name]); fbDone(); return; } }
      if (fb.selected.has(name)) fb.selected.delete(name); else fb.selected.add(name);
      fbRender();
    };
    /* touch / mouse: a long press or the checkbox area selects several */
    if (!isDir && (fb.mode === "load" || fb.mode === "add")) {
      const cb = fbEl("input");
      cb.type = "checkbox";
      cb.checked = fb.selected.has(name);
      cb.onclick = ev => {
        ev.stopPropagation();
        if (cb.checked) fb.selected.add(name); else fb.selected.delete(name);
        row.classList.toggle("sel", cb.checked);
      };
      row.insertBefore(cb, row.firstChild);
    }
    list.appendChild(row);
  }
  fbButtons();
}

function fbOpenDir(path) {
  return fetch(api("api/dir?path=" + encodeURIComponent(path))).then(r => {
    if (!r.ok) throw new Error(r.status);
    return r.json();
  }).then(j => {
    fb.path = j.path;
    fb.parent = j.parent;
    fb.entries = j.entries;
    fb.selected.clear();
    fbRender();
  }).catch(() => {
    if (path) return fbOpenDir("");                       /* drawer gone: the volumes */
  });
}

function openFiles(mode) {
  fbBuild();
  fb.mode = mode;
  let start = mode === "skin" ? "SKINS:" : (st.dir || "");
  fb.dlg.querySelector(".fb-file").value = "playlist.m3u";
  fbOpenDir(start).then(() => { if (!fb.dlg.open) fb.dlg.showModal(); });
}

function postNames(c, names, dir) {
  return fetch(api("api/cmd?c=" + c + "&d=" + encodeURIComponent(dir)), {
    method: "POST", headers: { "Content-Type": "text/plain; charset=utf-8" }, body: names.join("\n")
  }).catch(() => {});
}

function fbDone(variant) {
  const path = fb.path;
  if (!path) return;
  /* in the order of the list as shown */
  const order = fbSorted().map(e => e[0]);
  const files = [...fb.selected].sort((a, b) => order.indexOf(a) - order.indexOf(b)).map(n => joinPath(path, n));
  switch (variant === "add" ? "add" : fb.mode) {
    case "load":
      postNames("plload", files.length ? files : [path], path);
      break;
    case "add":
      postNames("pladdn", files.length ? files : [path], path);
      break;
    case "adddir":
      postNames("pladdn", [path], path);
      break;
    case "save": {
      const name = fb.dlg.querySelector(".fb-file").value.trim();
      if (!name || /[:/]/.test(name)) return;
      cmd("plsave&s=" + encodeURIComponent(joinPath(path, name)));
      break;
    }
    case "skin":
      cmd("skin&s=" + encodeURIComponent(path));
      break;
  }
  fb.dlg.close();
}

/* tests (?selftest=FB:load:MyFiles:Music/MP3|Queen-BohemianRhapsody.mp3): open
 * the browser in mode, go to path, click the entry name (or the main button);
 * "|*ALL" / "|*ALLADD": All songs, then Play / Add to playlist */
function fbSelftest(spec) {
  const m = spec.match(/^FB:(\w+):(.*?)(?:\|(.*))?$/);
  if (m && m[3] && m[3].startsWith("*ALL")) {
    fbBuild();
    fb.mode = m[1];
    return fbOpenDir(m[2]).then(() => {
      if (!fb.dlg.open) fb.dlg.showModal();
      fb.selected = new Set(fbSongs());
      fbDone(m[3] === "*ALLADD" ? "add" : undefined);
    });
  }
  if (!m) return Promise.resolve();
  fbBuild();
  fb.mode = m[1];
  return fbOpenDir(m[2]).then(() => {
    if (!fb.dlg.open) fb.dlg.showModal();
    if (m[3]) {
      const row = [...fb.dlg.querySelectorAll(".fb-row")].find(r => r.querySelector(".fb-n").textContent === m[3]);
      if (row) row.click();
    } else fb.dlg.querySelector(".fb-buttons button").click();
  });
}
