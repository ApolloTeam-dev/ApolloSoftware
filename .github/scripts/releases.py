#!/usr/bin/env python3
"""
releases.py - checks the ApolloSoftware (or ApolloSoftware-AVL) layout and
writes the releases table in README.md. Run by .github/workflows/releases.yml
on every push, and by hand from the top of the repository:

    python3 .github/scripts/releases.py --selftest
    python3 .github/scripts/releases.py --check --readme README.md --index ApolloSoftware.index
    python3 .github/scripts/releases.py --avl --public ../ApolloSoftware --check --readme README.md --index ApolloSoftware.index

The same script serves both repositories; --avl selects the rules of
ApolloSoftware-AVL (every Name needs AVL=Bronze|Silver|Gold, the minimum
membership level), and --public points at a checkout of the public
repository to find SYS: files installed by both.

Layout (the contract with the ApolloUpdate client):

    Category / Name / Release / <copied 1:1 to SYS:>
    Cores / Name / Release / file          the FPGA core (both OSes),
                                           flashed by ApolloFlash
    ROM / ROM / Release / ROM + ROM-Modules
                                           the 1MB Kickstart ROM: main
                                           ($F80000) and extended ($E00000)
                                           ROM (ApolloOS, AmigaOS)
    ROM / EXP / Release / EXP + ROM-Modules
                                           the 256KB Expansion ROM
                                           ($F00000; AmigaOS, later ApolloOS)
    ROM and EXP are for every system, as the core: a V4 boots any
        ROM-Modules: the ROM's modules in ROM order (the order matters),
        one Category/Name/Version
        per line - each an existing release whose file(s) are in its
        ROM/ resp. EXP/ drawer. (The EXP header with the
        ROM id and version is made from the version, not listed.)
    Category / Name / Release / ApolloOS-R9.6|ApolloOS-R10|AmigaOS|OtherOS / <to SYS:>
                                           a system drawer: that system
                                           installs only this drawer, the
                                           others what is outside them
    Category / Name / Release / EXP/<module>
    Category / Name / Release / ROM/<module>
                                           a ROM module: never copied to
                                           SYS:, only built into the ROM
    Cores and ROM files are kept in S:ApolloUpdate/Cores, /ROM,
    /EXP (the collision check uses that path).
    Category / Name / Info            KEY=VALUE lines, ";" comments:
        OS.<release>=AmigaOS,OtherOS  the systems of one release, when not
                                      all four; each system gets the
                                      newest release for it. A Name is for
                                      the systems of its releases
        AVL=Bronze|Silver|Gold        ApolloSoftware-AVL only, required there
        MANAGED=Yes|No                Yes: ApolloTeam (or one of its members)
                                      maintains it; who and where is in
                                      ApolloSoftware-Sources
        MINCORE=                      lowest Apollo core it runs on (number)
        MINCORE.<release>=            the same for one release
        DESCRIPTION=                  one line, at most 100 characters
    ApolloSoftware.index              generated from the Info files: what
                                      ApolloUpdate reads (do not edit)
    ApolloOS / ApolloROM              the native ApolloOS updates, nested
                                      by major/minor/patch (see check_os)

"Release" (and with Beta on, the newest version) must be what ApolloUpdate
picks, so version_cmp() below is a
line-by-line port of Repo_VersionCmp() in ApolloUpdate's repo.c, and the
self-test uses the same cases as its hosttest.c. Change both together.
"""

import argparse
import functools
import os
import re
import shutil
import struct
import sys
import time

import romlink                          # .github/scripts/romlink.py: the EXP builder
import webpage                          # .github/scripts/webpage.py
from webpage import kept, min_core, os_notes, rel_oses, release_beta, shown
import textwrap
import unicodedata

OSES = webpage.OS_NAMES   # ApolloOS-R9.6, ApolloOS-R10, AmigaOS, OtherOS (an AmigaOS with its own conventions)
TIERS = ("Bronze", "Silver", "Gold")                  # low to high
KEYS = ("AVL", "MANAGED", "MINCORE", "DESCRIPTION")   # and OS.<release>, MINCORE.<release>
INFO = "Info"
ROM_CATS = {"Cores": "S/ApolloUpdate/Cores", "ROM": "S/ApolloUpdate"}   # flashed: not SYS:
ROMS = {"ROM": (OSES, (1048576, 1048576)),        # the Names in ROM: their systems (every
        "EXP": (OSES, (1, 262144))}               # one: a V4 boots any) and image size min, max
CORE_JIC = (8388828, 8388832)   # bytes of a V4 core (.jic), as ApolloFlash takes it
MODULES = "ROM-Modules"          # a ROM release's module list, in ROM order
INDEX = "ApolloSoftware.index"
MAX_DESC = 100                  # at most (also the Manager's limit) ...
WRAP_DESC = 48                  # ... at this many characters per line
MARK_START = "<!-- releases:start -->"
MARK_END = "<!-- releases:end -->"
MAX_NAME = 100                  # SFS file name limit (sys/L/SFS/fs.h); = the Manager
TOP_FILES = {"README.md", "AGENTS.md", "CLAUDE.md", ".gitattributes", ".gitignore", INDEX}   # AGENTS.md, CLAUDE.md: notes for AI agents
JUNK = re.compile(r"^(\.DS_Store|\._.*|Thumbs\.db|desktop\.ini)$", re.I)


# --------------------------------------------------------------------------
# release order: port of Repo_VersionCmp() (ApolloUpdate repo.c)
# --------------------------------------------------------------------------

def _digit(c):
    return "0" <= c <= "9"


def _alpha(c):
    return ("a" <= c <= "z") or ("A" <= c <= "Z")


BETA = "-beta"              # a release folder ending in it is a beta


def is_beta(rel):
    return rel.endswith(BETA)


RC = re.compile(r"-RC(\d+)$", re.I)     # a release candidate: R9.6-RC06


def split_rc(rel):
    """(rest, candidate number or -1): R9.6-RC06 -> (R9.6, 6)"""
    m = RC.search(rel)
    return (rel[:m.start()], int(m.group(1))) if m else (rel, -1)


def version_cmp(a, b):
    """<0, 0, >0 like strcmp. The -beta suffix is left out, and of two equal
    versions the release is newer than the beta (1.2 > 1.2-beta). A release
    candidate is older than its release, the candidates go by number:
    R9.6-RC05 < R9.6-RC06 < R9.6 (ROM: Rx.y-RCz)."""
    ra, rc_a = split_rc(a[:-len(BETA)] if is_beta(a) else a)
    rb, rc_b = split_rc(b[:-len(BETA)] if is_beta(b) else b)
    c = base_cmp(ra, rb)
    if c:
        return c
    if rc_a != rc_b:
        if rc_a < 0:
            return 1
        if rc_b < 0:
            return -1
        return -1 if rc_a < rc_b else 1
    return (1 if is_beta(b) else 0) - (1 if is_beta(a) else 0)


def base_cmp(a, b):
    """Digit runs compare as numbers, letter runs case-insensitively,
    separators are ignored, more runs = newer, a number against a letter at
    the same place: the number is newer."""
    i = j = 0
    while True:
        while i < len(a) and not _digit(a[i]) and not _alpha(a[i]):
            i += 1
        while j < len(b) and not _digit(b[j]) and not _alpha(b[j]):
            j += 1
        if i >= len(a) or j >= len(b):
            return (1 if i < len(a) else 0) - (1 if j < len(b) else 0)

        if _digit(a[i]) and _digit(b[j]):
            while a[i] == "0" and i + 1 < len(a) and _digit(a[i + 1]):
                i += 1
            while b[j] == "0" and j + 1 < len(b) and _digit(b[j + 1]):
                j += 1
            ea, eb = i, j
            while ea < len(a) and _digit(a[ea]):
                ea += 1
            while eb < len(b) and _digit(b[eb]):
                eb += 1
            if ea - i != eb - j:
                return -1 if ea - i < eb - j else 1
            if a[i:ea] != b[j:eb]:
                return -1 if a[i:ea] < b[j:eb] else 1
            i, j = ea, eb
        elif _alpha(a[i]) and _alpha(b[j]):
            while i < len(a) and j < len(b) and _alpha(a[i]) and _alpha(b[j]):
                ca, cb = a[i].lower(), b[j].lower()
                if ca != cb:
                    return -1 if ca < cb else 1
                i += 1
                j += 1
            if i < len(a) and _alpha(a[i]):
                return 1
            if j < len(b) and _alpha(b[j]):
                return -1
        else:
            return 1 if _digit(a[i]) else -1


def newest_first(releases):
    """The client's order: newest first, equal versions by plain strcmp."""
    def cmp(a, b):
        return -version_cmp(a, b) or ((a > b) - (a < b))
    return sorted(releases, key=functools.cmp_to_key(cmp))


def selftest():
    romlink.selftest()
    cases = [("4.23", "4.18", 1), ("1.60", "1.7", 1), ("26.10", "26.9R1", 1),
             ("26.9R2", "26.9R1", 1), ("1.0e", "1.0", 1), ("1.0.1", "1.0b", 1),
             ("0.63R3", "0.63R10", -1), ("2.30", "2.3", 1), ("01.2", "1.2", 0),
             ("1.4.0", "1.4.0", 0), ("0.1i", "0.1b", 1), ("2.36", "2.99", -1),
             ("12556E-beta", "12001", 1), ("1.2", "1.2-beta", 1), ("1.3-beta", "1.2", 1),
             ("1.2-beta", "1.2-beta", 0), ("R9.56-beta", "R9.55", 1),
             ("R9.6-RC06", "R9.6-RC05", 1), ("R9.6-RC10", "R9.6-RC9", 1), ("R9.6", "R9.6-RC06", 1),
             ("R9.7-RC01", "R9.6", 1), ("R9.6-rc06", "R9.6-RC06", 0),
             ("R9.6-RC06-beta", "R9.6-RC06", -1), ("R9.6-RC07-beta", "R9.6-RC06", 1),
             ("1.2RC", "1.2", 1)]
    bad = 0
    for a, b, want in cases:
        got = version_cmp(a, b)
        got = (got > 0) - (got < 0)
        back = version_cmp(b, a)
        back = (back > 0) - (back < 0)
        if got != want or back != -want:
            print(f"selftest FAIL: {a} vs {b}: {got} (want {want}), reverse {back}")
            bad += 1
    print("selftest: %s" % ("all %d cases passed" % len(cases) if not bad else "%d FAILED" % bad))
    return os_selftest() and bad == 0


# --------------------------------------------------------------------------
# reading the repository
# --------------------------------------------------------------------------

def is_dir(*p):
    return os.path.isdir(os.path.join(*p))


ASCII = {"\u2018": "'", "\u2019": "'", "\u201a": "'", "\u201c": '"', "\u201d": '"',
         "\u201e": '"', "\u2013": "-", "\u2014": "-", "\u2026": "...", "\u00a0": " ",
         "\u00d7": "x", "\u00df": "ss", "\u00e6": "ae", "\u00c6": "AE", "\u00f8": "o",
         "\u00d8": "O", "\u2122": "(TM)", "\u00a9": "(C)", "\u00ae": "(R)"}


def to_ascii(text):
    """Printable ASCII for the Amiga: typographic quotes and dashes become
    plain ones, accents are dropped, anything else is left out."""
    out = []
    for ch in text:
        ch = ASCII.get(ch, ch)
        if len(ch) == 1 and not (32 <= ord(ch) <= 126):
            ch = "".join(c for c in unicodedata.normalize("NFKD", ch) if 32 <= ord(c) <= 126)
        out.append(ch)
    return "".join(out)


def read_info(path, label, releases, avl, errors, warnings):
    """The Info file of a Name -> {KEY: value}, plus {"MINCORE.<rel>": value}
    and {"OS.<rel>": [OS, ...]}"""
    raw = open(path, "rb").read()
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        text = raw.decode("latin-1")        # edited on the Amiga
    info = {}
    for i, line in enumerate(text.splitlines(), 1):
        s = line.strip()
        if not s or s.startswith((";", "#")):
            continue
        if "=" not in s:
            errors.append(f"{label}:{i}: not KEY=VALUE")
            continue
        key, value = s.split("=", 1)
        key, value = key.strip().upper(), value.strip()
        if key.startswith(("MINCORE.", "OS.")):
            base = key.split(".", 1)[0]
            rel = s.split("=", 1)[0].strip()[len(base) + 1:]
            if rel not in releases:
                errors.append(f"{label}:{i}: {base}.{rel}: there is no release {rel}")
                continue
            key = f"{base}.{rel}"
        elif key not in KEYS:
            errors.append(f"{label}:{i}: unknown key {key} (known: {', '.join(KEYS)}, "
                          "OS.<release>, MINCORE.<release>)"
                          + (" - the systems are per release now: OS.<release>" if key == "OS" else ""))
            continue
        if key in info:
            errors.append(f"{label}:{i}: {key} given twice")
        info[key] = value
    for key in ("MINCORE", "DESCRIPTION"):
        info.setdefault(key, "")

    # OS.<release>: the systems of one release (all four without); the
    # Name is for the systems of its releases
    for key in [k for k in info if k.startswith("OS.")]:
        rel_os = [o.strip() for o in info[key].split(",") if o.strip()]
        for o in rel_os:
            if o not in OSES:
                errors.append(f"{label}: {key}: {o}? ({", ".join(OSES)})")
        rel_os = [o for o in OSES if o in rel_os]
        if not rel_os:
            errors.append(f"{label}: {key}= names no system - remove the release instead")
            del info[key]
        elif rel_os == list(OSES):
            warnings.append(f"{label}: {key}={",".join(rel_os)} - all systems, the default: not needed")
            del info[key]
        else:
            info[key] = rel_os
    info["OS"] = [o for o in OSES if any(o in info.get("OS." + r, OSES) for r in releases)]

    tier = info.get("AVL", "")
    if avl:
        match = [t for t in TIERS if t.lower() == tier.lower()]
        if not match:
            errors.append(f"{label}: AVL={tier or '?'} - needs AVL=Bronze, AVL=Silver or AVL=Gold")
        info["AVL"] = match[0] if match else None
    else:
        if tier:
            errors.append(f"{label}: AVL={tier} - AVL entries belong in ApolloSoftware-AVL, "
                          "not in the public repository")
        info["AVL"] = None

    managed = info.get("MANAGED", "")
    match = [v for v in ("Yes", "No") if v.lower() == managed.lower()]
    if not match:
        errors.append(f"{label}: MANAGED={managed or '?'} - needs MANAGED=Yes or MANAGED=No")
    info["MANAGED"] = match[0] if match else "No"

    for key in [k for k in info if k.startswith("MINCORE")]:
        if info[key] and not info[key].isdigit():
            errors.append(f"{label}: {key}={info[key]} is not a core number")
            info[key] = ""

    desc = to_ascii(info.get("DESCRIPTION", ""))
    if desc != info.get("DESCRIPTION", ""):
        warnings.append(f"{label}: DESCRIPTION has characters the Amiga lacks - changed to ASCII")
    desc = desc.replace("\t", " ")
    if len(desc) > MAX_DESC:
        errors.append(f"{label}: DESCRIPTION is {len(desc)} characters - at most {MAX_DESC}")
    if not desc:
        warnings.append(f"{label}: no DESCRIPTION")
    info["DESCRIPTION"] = desc
    return info


def wrap(desc):
    """The description as bubble help lines; "\\n" in the text forces a break."""
    lines = []
    for part in desc.split("\\n"):
        lines += textwrap.wrap(part, WRAP_DESC) or [""]
    return lines


def scan(root, avl=False):
    """[(category, name, {os}, [releases newest first], info)], errors, warnings"""
    errors, warnings, names = [], [], []

    for entry in sorted(os.listdir(root)):
        if entry in TOP_FILES or (entry.startswith(".") and is_dir(root, entry)):
            continue        # .git, .github, .public (the workflow's checkout)
        if not is_dir(root, entry) or entry.startswith("."):
            errors.append(f"{entry}: unexpected file at the top of the repository")

    cats = sorted((c for c in os.listdir(root)
                   if not c.startswith(".") and is_dir(root, c) and c not in OS_TREES), key=str.lower)
    for cat in cats:
        for name in sorted(os.listdir(os.path.join(root, cat)), key=str.lower):
            npath = os.path.join(root, cat, name)
            if not os.path.isdir(npath):
                errors.append(f"{cat}/{name}: a file directly in a category")
                continue
            releases, has_info = [], False
            for e in os.listdir(npath):
                if e == INFO and os.path.isfile(os.path.join(npath, e)):
                    has_info = True
                elif os.path.isdir(os.path.join(npath, e)):
                    releases.append(e)
                elif JUNK.match(e):
                    errors.append(f"{cat}/{name}/{e}: macOS/Windows metadata")
                else:
                    errors.append(f"{cat}/{name}/{e}: only the Info file and release "
                                  "folders belong in a Name folder")
            for rel in releases:        # a beta is exactly <version>-beta
                if "beta" in rel.lower() and (not is_beta(rel) or rel == BETA):
                    errors.append(f"{cat}/{name}/{rel}: a beta is <version>{BETA} "
                                  f"(lower case, at the end)")
            if not releases:
                if not (cat == "ROM" and name in ROMS and has_info):    # a ROM before its first build
                    errors.append(f"{cat}/{name}: no release folder")
                continue
            if has_info:
                info = read_info(os.path.join(npath, INFO), f"{cat}/{name}/{INFO}",
                                 releases, avl, errors, warnings)
            else:
                errors.append(f"{cat}/{name}: no Info file (at least DESCRIPTION="
                              + (" and AVL=Bronze" if avl else "") + ")")
                info = {"OS": list(OSES), "AVL": None, "MANAGED": "No", "MINCORE": "",
                        "DESCRIPTION": ""}
            if cat == "Cores":         # the core itself: for every system, no minimal core
                for key in [k for k in info if k.startswith("MINCORE") and info[k]]:
                    errors.append(f"{cat}/{name}/{INFO}: {key}={info[key]} - a core has no minimal core")
            if cat in ROM_CATS:         # flashed: fixed systems, the same for every release
                for key in [k for k in info if k.startswith("OS.")]:
                    errors.append(f"{cat}/{name}/{INFO}: {key} - {cat} has fixed systems")
                    del info[key]
                info["OS"] = list(ROMS[name][0]) if cat == "ROM" and name in ROMS else list(OSES)
            if cat == "ROM" and name not in ROMS:
                errors.append(f"{cat}/{name}: ROM holds {' and '.join(ROMS)} only")
            names.append((cat, name, set(info["OS"]), newest_first(releases), info))
    return names, errors, warnings


def sys_drawers(root, cat, name, rel):
    """The system drawers of a release (ApolloOS-R9.6/, ApolloOS-R10/, AmigaOS/, OtherOS/): each
    holds what that system installs instead of the rest of the release"""
    if cat in ROM_CATS:
        return []
    return [o for o in OSES if os.path.isdir(os.path.join(root, cat, name, rel, o))]


def release_files(root, cat, name, rel, errors=None, os_name=None):
    """[(path below the release, lower-case path key)] of one release, junk
    left out. The key is the SYS: path - for Cores and ROM the place in
    S:ApolloUpdate, for a module in a ROM/ or EXP/ drawer
    "<drawer>:<file>" (never SYS:), for a file in a system drawer its path
    without the drawer. A ROM release's ROM-Modules is read, not
    installed. With os_name: only what that system installs (its own system
    drawer, else what is outside the system drawers). With errors, one
    that breaks the rules is reported."""
    rpath = os.path.join(root, cat, name, rel)
    out = []
    if cat in ROM_CATS:
        label = f"{cat}/{name}/{rel}"
        ents = sorted(e for e in os.listdir(rpath) if not JUNK.match(e))
        dirs = [e for e in ents if os.path.isdir(os.path.join(rpath, e))]
        files = [e for e in ents if e not in dirs]
        if errors is not None:
            for d in dirs:
                errors.append(f"{label}/{d}: no drawers in a {cat} release, only the "
                              "file(s) to flash")
            if cat == "Cores" and len(files) > 1:
                errors.append(f"{label}: a {cat} release holds exactly one core file "
                              f"(has {len(files)})")
            if cat == "Cores":
                for f in files:
                    size = os.path.getsize(os.path.join(rpath, f))
                    if not f.lower().endswith(".jic"):
                        errors.append(f"{label}/{f}: a core is a .jic file")
                    if not CORE_JIC[0] <= size <= CORE_JIC[1]:
                        errors.append(f"{label}/{f}: {size} bytes - a V4 core has "
                                      f"{CORE_JIC[0]} to {CORE_JIC[1]} bytes")
            if cat == "ROM" and name in ROMS:
                if sorted(files) != sorted([name, MODULES]):
                    errors.append(f"{label}: a {name} release holds the image '{name}' and "
                                  f"'{MODULES}', nothing else (has {', '.join(files) or 'nothing'})")
                if name in files:
                    size = os.path.getsize(os.path.join(rpath, name))
                    lo, hi = ROMS[name][1]
                    if not lo <= size <= hi:
                        errors.append(f"{label}/{name}: {size} bytes - an {name} is "
                                      + (f"{hi} bytes" if lo == hi else f"at most {hi} bytes"))
        if cat == "ROM":
            return [(f, f"s/apolloupdate/{name}/{f}".lower()) for f in files if f != MODULES]
        return [(f, f"{ROM_CATS[cat]}/{f}".lower()) for f in files]
    own = sys_drawers(root, cat, name, rel)
    for dirpath, dirs, fns in os.walk(rpath):
        for fn in fns:
            if not JUNK.match(fn):
                sub = os.path.relpath(os.path.join(dirpath, fn), rpath)
                top = sub.split(os.sep)[0]
                inner = sub
                if top in own and os.sep in sub:            # a system drawer
                    if os_name and top != os_name:
                        continue
                    inner = sub[len(top) + 1:]
                    if errors is not None and inner.split(os.sep)[0] in ROMS:
                        errors.append(f"{cat}/{name}/{rel}/{sub}: a ROM module sits in the release's "
                                      f"own {inner.split(os.sep)[0]}/ drawer, not in a system drawer")
                elif os_name and os_name in own:
                    continue                                # that system has its own drawer
                itop = inner.split(os.sep)[0]
                if itop in ROMS and os.sep in inner and inner == sub:   # a ROM module
                    out.append((sub, f"{itop}:{inner[len(itop) + 1:]}".lower()))
                else:
                    out.append((sub, inner.lower()))
    return out


def sys_paths(root, names):
    """{(os, lower-case SYS path): "Cat/Name"} for every release of every Name"""
    owner = {}
    for cat, name, tags, releases, info in names:
        for rel in releases:
            for o in rel_oses(info, rel):
                for sub, key in release_files(root, cat, name, rel, os_name=o):
                    owner.setdefault((o, key), f"{cat}/{name}")
    return owner


def read_modules(root, cat, name, rel):
    """The ROM-Modules file of a ROM release: [(line, entry)]"""
    path = os.path.join(root, cat, name, rel, MODULES)
    if not os.path.isfile(path):
        return []
    out = []
    for i, line in enumerate(open(path, encoding="latin-1").read().splitlines(), 1):
        s = line.strip()
        if s and not s.startswith((";", "#")):
            out.append((i, s))
    return out


def check_modules(root, names, errors):
    """Every line of a ROM's ROM-Modules file: Category/Name/Version of an
    existing release, its file(s) in the drawer of this ROM (ROM/ or
    EXP/); each module once; order as written. A module's systems do not
    matter: it is only built into the ROM, never installed."""
    rels = {(c.lower(), n.lower()): (c, n, i, r) for c, n, t, r, i in names}
    for cat, name, tags, releases, info in names:
        if cat != "ROM" or name not in ROMS:
            continue
        for rel in releases:
            seen = set()
            for i, entry in read_modules(root, cat, name, rel):
                label = f"{cat}/{name}/{rel}/{MODULES}:{i}"
                parts = entry.split("/")
                if len(parts) != 3 or not all(parts):
                    errors.append(f"{label}: not Category/Name/Version")
                    continue
                key = (parts[0].lower(), parts[1].lower())
                if key in seen:
                    errors.append(f"{label}: {parts[0]}/{parts[1]} is listed twice")
                seen.add(key)
                if parts[0] == "ROM" or key not in rels or parts[2] not in rels[key][3]:
                    errors.append(f"{label}: {entry} is not a release in this repository")
                    continue
                if not is_beta(rel) and is_beta(parts[2]):
                    errors.append(f"{label}: {entry} is a beta - a release ROM holds "
                                  "releases only (a beta ROM may hold betas)")
                mc, mn, mi, mr = rels[key]
                drawer = os.path.join(root, mc, mn, parts[2], name)
                if not os.path.isdir(drawer) or not any(not JUNK.match(f) for f in os.listdir(drawer)):
                    errors.append(f"{label}: {entry} has no {name}/ drawer with the module")


def check_exp(root, names, errors):
    """Every EXP release: its image is exactly what romlink builds from
    its ROM-Modules (the module files in their EXP/ drawers, in that
    order) and its version - as the ApolloSoftware-Manager built it."""
    for cat, name, tags, releases, info in names:
        if cat != "ROM" or name != "EXP":
            continue
        for rel in releases:
            label = f"{cat}/{name}/{rel}"
            modules, ok = [], True
            for i, entry in read_modules(root, cat, name, rel):
                parts = entry.split("/")
                drawer = os.path.join(root, *parts, name) if len(parts) == 3 else ""
                files = sorted(f for f in os.listdir(drawer) if not JUNK.match(f)) if os.path.isdir(drawer) else []
                if len(files) != 1:
                    if files:
                        errors.append(f"{label}/{MODULES}:{i}: {entry} has {len(files)} files in its {name}/ "
                                      "drawer - a ROM module is one file")
                    ok = False          # a missing drawer: check_modules reports it
                    continue
                modules.append((f"{parts[1]} {parts[2]}", open(os.path.join(drawer, files[0]), "rb").read()))
            image = os.path.join(root, cat, name, rel, name)
            if not ok or not os.path.isfile(image):
                continue
            try:
                built, placed = romlink.build(rel, modules)
            except romlink.RomError as e:
                errors.append(f"{label}: {e}")
                continue
            if open(image, "rb").read() != built:
                errors.append(f"{label}/{name}: not the image its {MODULES} builds - build it with the "
                              "ApolloSoftware-Manager (or .github/scripts/romlink.py)")
                continue
            packed = romlink.packed_size(built)
            if packed > romlink.PACKED_MAX:
                errors.append(f"{label}: packed it has {packed} bytes - the flash holds {romlink.PACKED_MAX} "
                              f"($710000-$74FFFF): {packed - romlink.PACKED_MAX} bytes too many")


def check_public(root, names, public, errors):
    """AVL: no SYS: file shared with a public Name, unless it is the same
    Cat/Name (an AVL entry with the name of a public one replaces it)."""
    pub_names, e2, w2 = scan(public)
    pub = sys_paths(public, pub_names)
    mine = sys_paths(root, names)
    for key, who in sorted(mine.items()):
        other = pub.get(key)
        if other and other.lower() != who.lower():
            errors.append(f"SYS:{key[1]} ({key[0]}) is installed by {who} here and by "
                          f"{other} in ApolloSoftware")


# --------------------------------------------------------------------------
# ApolloOS and ApolloROM: the native ApolloOS updates (from 10.0.0 on)
# --------------------------------------------------------------------------
#
#   ApolloOS / Info                          MANAGED, DESCRIPTION, MINCORE.<version>
#   ApolloOS / 10 / <SYS: files>             10.0.0, the complete tree
#   ApolloOS / 10 / 10.0 / 10.0.1 / <files>  a patch of 10.0: changed since 10.0.0
#   ApolloOS / 10 / 10.1 / <files>           a minor: changed since 10.0.0
#   ApolloOS / 10 / 10.1 / 10.1.1 / <files>  a patch of 10.1: changed since 10.1.0
#   ApolloOS / 11 / <files>                  a major: changed since 10.0.0
#   ApolloROM / <the same folders> / ROM + ROM-Modules
#                                            only for a version whose ROM changed
#
# A version holds only the files that changed against its parent, copied
# 1:1 to SYS: (ApolloUpdate never deletes). ApolloUpdate applies the
# versions a V4 lacks oldest first: majors, then minors, then patches;
# numbers that do not exist (withdrawn betas) are skipped. Only the newest
# version may be a beta (folder name ending in -beta). The minor folder
# <major>.0 only holds the patches of <major>.0.0. A file in a version's
# S/ApolloUpdate/ drawer is only its Readme:
# S/ApolloUpdate/10/10.1/10.1.1/Readme-ApolloOS-R10.1.1.txt (and its .info).
# ROM-Modules: one "<module> <version>" line per ROM module in ROM order,
# the version the module last changed in. The ROM's release name ("AOSV" at
# $800A0 of the file) is R<version>, with -beta while it is a beta.

OS_TREE, ROM_TREE = "ApolloOS", "ApolloROM"
OS_TREES = (OS_TREE, ROM_TREE)
# 9 during the R10 alpha: the OS update test runs on 9.0.0 (= tag v0.9.46),
# 9.9.0 (= v0.9.47) and the v9.9.N tags. Back to 10 at v10.0.0-beta.1, when
# ApolloOS/9 and ApolloROM/9 are removed (Willem, 2026-12-17).
OS_FIRST_MAJOR = 9
OS_KEYS = ("MANAGED", "DESCRIPTION", "MINCORE")
V_MAJOR = re.compile(r"^(\d+)(-beta)?$")
V_MINOR = re.compile(r"^(\d+)\.(\d+)(-beta)?$")
V_PATCH = re.compile(r"^(\d+)\.(\d+)\.(\d+)(-beta)?$")
OS_ROM_SIZE = 1048576
OS_ROM_NAME = 0x800A0           # "AOSV" then the release name, NUL-terminated
OS_ROM_SUM = OS_ROM_SIZE - 0x18  # the Kickstart checksum of the main ROM
# the user's own files: only the first version (the full tree) has them
OS_NO_SCRIPTS = ("s/startup-sequence", "s/user-startup", ".backdrop")


def os_ver(t):
    return "%d.%d.%d" % t


def os_scan(root):
    """The versions in ApolloOS and ApolloROM:
    ({(major, minor, patch): {"beta": bool, "os": path or None, "rom": path
    or None}}, errors). Paths relative to root."""
    versions, errors = {}, []

    def add(tree, t, beta, path):
        own = [e for e in os.listdir(os.path.join(root, path))
               if not (V_MINOR.match(e) or V_PATCH.match(e) or V_MAJOR.match(e) or JUNK.match(e))]
        if not own:
            if beta:
                errors.append(f"{path}: a beta with nothing of its own")
            return                  # only a folder for the versions inside it
        v = versions.setdefault(t, {"beta": beta, "os": None, "rom": None, "betas": set()})
        v["betas"].add(beta)
        v["beta"] = v["beta"] or beta
        v["os" if tree == OS_TREE else "rom"] = path

    def entries(path):
        out = []
        for e in sorted(os.listdir(os.path.join(root, path))):
            if JUNK.match(e):
                errors.append(f"{path}/{e}: macOS/Windows metadata")
            else:
                out.append(e)
        return out

    for tree in OS_TREES:
        if not is_dir(root, tree):
            continue
        for e in entries(tree):
            p = f"{tree}/{e}"
            m = V_MAJOR.match(e)
            if e == INFO and os.path.isfile(os.path.join(root, p)):
                continue
            if not m or not is_dir(root, p):
                errors.append(f"{p}: only the Info file and major folders (10, 11, ...) belong in {tree}")
                continue
            major = int(m.group(1))
            if major < OS_FIRST_MAJOR:
                errors.append(f"{p}: the updates start at {OS_FIRST_MAJOR}.0.0")
                continue
            add(tree, (major, 0, 0), bool(m.group(2)), p)
            for e2 in entries(p):
                p2 = f"{p}/{e2}"
                m2 = V_MINOR.match(e2)
                if not m2:
                    if V_PATCH.match(e2) or V_MAJOR.match(e2):
                        errors.append(f"{p2}: a patch belongs in its minor's folder "
                                      f"({major}.<minor>/{e2})")
                    continue                        # a file of the major
                if int(m2.group(1)) != major or m.group(2):
                    errors.append(f"{p2}: not a minor of {e}")
                    continue
                minor = int(m2.group(2))
                if not is_dir(root, p2):
                    errors.append(f"{p2}: a version is a folder")
                    continue
                if minor == 0:
                    if m2.group(3):
                        errors.append(f"{p2}: the folder {major}.0 holds patches, it is no version")
                else:
                    add(tree, (major, minor, 0), bool(m2.group(3)), p2)
                for e3 in entries(p2):
                    p3 = f"{p2}/{e3}"
                    m3 = V_PATCH.match(e3)
                    if not m3:
                        if minor == 0:
                            errors.append(f"{p3}: {major}.0 holds only the patches of {major}.0.0 "
                                          f"(its files are in {tree}/{major})")
                        elif V_MINOR.match(e3) or V_MAJOR.match(e3):
                            errors.append(f"{p3}: not a patch of {major}.{minor}")
                        continue                    # a file of the minor
                    if (int(m3.group(1)), int(m3.group(2))) != (major, minor) or m2.group(3):
                        errors.append(f"{p3}: not a patch of {e2}")
                        continue
                    if int(m3.group(3)) == 0:
                        errors.append(f"{p3}: patches count from 1")
                        continue
                    if not is_dir(root, p3):
                        errors.append(f"{p3}: a version is a folder")
                        continue
                    for e4 in entries(p3):
                        if V_PATCH.match(e4) or V_MINOR.match(e4) or V_MAJOR.match(e4):
                            errors.append(f"{p3}/{e4}: a version inside a patch")
                    add(tree, (major, minor, int(m3.group(3))), bool(m3.group(4)), p3)
    for t, v in versions.items():
        if len(v["betas"]) > 1:
            errors.append(f"{os_ver(t)}: a beta in one tree and a release in the other "
                          f"({v['os']}, {v['rom']})")
    return versions, errors


def os_files(root, path):
    """The SYS: files of one version folder: [(sub, size)], without the
    folders of the versions inside it."""
    out = []
    base = os.path.join(root, path)
    for e in sorted(os.listdir(base)):
        if V_MINOR.match(e) or V_PATCH.match(e) or V_MAJOR.match(e) or JUNK.match(e):
            continue
        p = os.path.join(base, e)
        if os.path.isfile(p):
            out.append((e, os.path.getsize(p)))
            continue
        for dirpath, dirs, fns in os.walk(p):
            for fn in fns:
                full = os.path.join(dirpath, fn)
                out.append((os.path.relpath(full, base).replace(os.sep, "/"), os.path.getsize(full)))
    return sorted(out)


def os_readme_dir(t):
    """S/ApolloUpdate/10/10.1/10.1.1 - where a version's Readme goes"""
    major, minor, patch = t
    d = f"S/ApolloUpdate/{major}"
    if minor or patch:
        d += f"/{major}.{minor}"
    if patch:
        d += f"/{major}.{minor}.{patch}"
    return d


def os_rom_name(data):
    if data[OS_ROM_NAME:OS_ROM_NAME + 4] != b"AOSV":
        return None
    end = data.find(b"\0", OS_ROM_NAME + 4, OS_ROM_NAME + 36)
    return data[OS_ROM_NAME + 4:end if end > 0 else OS_ROM_NAME + 36].decode("latin-1")


def os_rom_body(data):
    """The ROM without its release name and its checksum: what a promotion
    (dropping -beta) must leave as it was."""
    b = bytearray(data)
    b[OS_ROM_NAME + 4:OS_ROM_NAME + 36] = bytes(32)
    b[OS_ROM_SUM:OS_ROM_SUM + 4] = bytes(4)
    return bytes(b)


def read_os_info(root, tree, versions, errors, warnings):
    path = os.path.join(root, tree, INFO)
    label = f"{tree}/{INFO}"
    info = {"MANAGED": "Yes", "DESCRIPTION": ""}
    if not os.path.isfile(path):
        if versions:
            errors.append(f"{label}: missing (MANAGED=Yes and a DESCRIPTION)")
        return info
    names = {os_ver(t) + ("-beta" if v["beta"] else ""): t for t, v in versions.items()}
    for i, line in enumerate(open(path, encoding="latin-1").read().splitlines(), 1):
        s = line.strip()
        if not s or s.startswith((";", "#")):
            continue
        if "=" not in s:
            errors.append(f"{label}:{i}: not KEY=VALUE")
            continue
        key, value = (x.strip() for x in s.split("=", 1))
        base = key.split(".", 1)[0].upper()
        if base not in OS_KEYS:
            errors.append(f"{label}:{i}: unknown key {key} ({', '.join(OS_KEYS)}.<version>)")
            continue
        if base == "MINCORE":
            if "." not in key or key.split(".", 1)[1] not in names:
                errors.append(f"{label}:{i}: {key}: MINCORE.<version> of an existing version")
                continue
            if not value.isdigit():
                errors.append(f"{label}:{i}: {key}={value} is not a core number")
                continue
            key = "MINCORE." + key.split(".", 1)[1]
        elif "." in key:
            errors.append(f"{label}:{i}: {key}: only MINCORE is per version")
            continue
        info[base if base != "MINCORE" else key] = value
    if info["MANAGED"] not in ("Yes", "No"):
        errors.append(f"{label}: MANAGED={info['MANAGED']} - needs MANAGED=Yes or MANAGED=No")
    desc = to_ascii(info["DESCRIPTION"])
    if len(desc) > MAX_DESC:
        errors.append(f"{label}: DESCRIPTION is {len(desc)} characters - at most {MAX_DESC}")
    info["DESCRIPTION"] = desc
    return info


def check_os(root, avl, errors, warnings):
    """The ApolloOS and ApolloROM rules. Returns (versions, info)."""
    if avl:
        for tree in OS_TREES:
            if is_dir(root, tree):
                errors.append(f"{tree}: the ApolloOS updates are public - not in ApolloSoftware-AVL")
        return {}, {}
    versions, errs = os_scan(root)
    errors.extend(errs)
    info = read_os_info(root, OS_TREE, versions, errors, warnings)
    if versions or is_dir(root, ROM_TREE):
        read_os_info(root, ROM_TREE, {t: v for t, v in versions.items() if v["rom"]}, errors, warnings)
    if not versions:
        return versions, info
    order = sorted(versions)
    newest = order[-1]
    for t in order:
        v = versions[t]
        if v["beta"] and t != newest:
            errors.append(f"{os_ver(t)}-beta: only the newest version ({os_ver(newest)}) may be a beta")
        if not v["os"] and not v["rom"]:
            continue
        name = os_ver(t)
        if v["os"]:
            files = os_files(root, v["os"])
            if not files and not v["rom"]:
                errors.append(f"{v['os']}: an empty version")
            readme = os_readme_dir(t) + "/Readme-ApolloOS-R" + name + ".txt"
            for sub, size in files:
                low = sub.lower()
                label = f"{v['os']}/{sub}"
                parts = sub.split("/")
                if any(len(p) > MAX_NAME for p in parts):
                    errors.append(f"{label}: name longer than {MAX_NAME} characters")
                if any(ord(ch) < 32 or ord(ch) > 126 for ch in sub) or any(ch in sub for ch in ':*?"<>|'):
                    errors.append(f"{label}: character that AmigaDOS or GitHub cannot take")
                if any(JUNK.match(p) for p in parts):
                    errors.append(f"{label}: macOS/Windows metadata")
                if low in OS_NO_SCRIPTS and t != order[0]:
                    errors.append(f"{label}: an update never changes SYS:{sub} - "
                                  "tell the user in the Readme")
                if low.startswith("s/apolloupdate/") and sub not in (readme, readme + ".info"):
                    errors.append(f"{label}: S:ApolloUpdate/ holds only the Readme, {readme}")
                if size > 95 * 1024 * 1024:
                    errors.append(f"{label}: {size // (1024 * 1024)} MB - GitHub takes at most 100 MB")
        if v["rom"]:
            got = sorted(e for e in os.listdir(os.path.join(root, v["rom"]))
                         if not (V_MINOR.match(e) or V_PATCH.match(e) or V_MAJOR.match(e)))
            if got != ["ROM", MODULES]:
                errors.append(f"{v['rom']}: holds exactly ROM and {MODULES} (has {', '.join(got) or 'nothing'})")
            rom = os.path.join(root, v["rom"], "ROM")
            if os.path.isfile(rom):
                data = open(rom, "rb").read()
                want = "R" + name + ("-beta" if v["beta"] else "")
                if len(data) != OS_ROM_SIZE:
                    errors.append(f"{v['rom']}/ROM: {len(data)} bytes - the ROM is {OS_ROM_SIZE}")
                elif os_rom_name(data) != want:
                    errors.append(f"{v['rom']}/ROM: release name {os_rom_name(data)!r} - "
                                  f"must be {want!r} (\"AOSV\" at ${OS_ROM_NAME:X})")
            mods = os.path.join(root, v["rom"], MODULES)
            if os.path.isfile(mods):
                seen = set()
                for i, line in enumerate(open(mods, encoding="latin-1").read().splitlines(), 1):
                    s = line.strip()
                    if not s or s.startswith((";", "#")):
                        continue
                    label = f"{v['rom']}/{MODULES}:{i}"
                    parts = s.split()
                    m = V_PATCH.match(parts[-1]) if len(parts) == 2 else None
                    if not m or m.group(4):
                        errors.append(f"{label}: not '<module> <version>' (exec.library 10.1.0)")
                        continue
                    mt = tuple(int(x) for x in m.groups()[:3])
                    if parts[0].lower() in seen:
                        errors.append(f"{label}: {parts[0]} is listed twice")
                    seen.add(parts[0].lower())
                    if mt > t:
                        errors.append(f"{label}: {parts[1]} is newer than this ROM ({name})")
                    elif mt not in versions:
                        errors.append(f"{label}: there is no version {parts[1]}")
                if not seen:
                    errors.append(f"{v['rom']}/{MODULES}: lists no module")
    return versions, info


def os_index(versions, info):
    """The ApolloOS line of ApolloSoftware.index (no Category/Name, so
    ApolloUpdate before the OS updates skips it): every version oldest
    first, the ones with a ROM, and the per-version minimum cores."""
    if not versions:
        return None
    names = [os_ver(t) + ("-beta" if versions[t]["beta"] else "") for t in sorted(versions)]
    f = [OS_TREE, "VERSIONS=" + ",".join(names)]
    roms = [n for t, n in zip(sorted(versions), names) if versions[t]["rom"]]
    if roms:
        f.append("ROMS=" + ",".join(roms))
    f.append("MANAGED=" + info.get("MANAGED", "Yes"))
    for k in sorted(k for k in info if k.startswith("MINCORE.")):
        f.append(f"{k}={info[k]}")
    if info.get("DESCRIPTION"):
        f.append("DESCRIPTION=" + "\\n".join(wrap(info["DESCRIPTION"])))
    return ("; ApolloOS<TAB>VERSIONS=<oldest first>,...<TAB>ROMS=<versions with an ApolloROM>"
            "<TAB>MANAGED=...<TAB>MINCORE.<version>=...<TAB>DESCRIPTION=...\n" + "\t".join(f))


def os_selftest():
    """The ApolloOS/ApolloROM rules on small trees made here."""
    import tempfile

    def rom(name):
        b = bytearray(OS_ROM_SIZE)
        b[OS_ROM_NAME:OS_ROM_NAME + 4] = b"AOSV"
        b[OS_ROM_NAME + 4:OS_ROM_NAME + 4 + len(name)] = name.encode()
        return bytes(b)

    good = {
        "ApolloOS/Info": "MANAGED=Yes\nDESCRIPTION=ApolloOS R10\nMINCORE.10.1.0=12900\n",
        "ApolloOS/10/C/Dir": "x", "ApolloOS/10/S/Startup-Sequence": "x",
        "ApolloOS/10/10.0/10.0.1/Libs/a.library": "y",
        "ApolloOS/10/10.1/Libs/a.library": "z",
        "ApolloOS/10/10.1/S/ApolloUpdate/10/10.1/Readme-ApolloOS-R10.1.0.txt": "read me",
        "ApolloOS/10/10.1/10.1.1-beta/C/Dir": "w",
        "ApolloROM/Info": "MANAGED=Yes\nDESCRIPTION=ApolloOS R10 ROM\n",
        "ApolloROM/10/ROM": rom("R10.0.0"), "ApolloROM/10/ROM-Modules": "exec.library 10.0.0\n",
        "ApolloROM/10/10.1/10.1.1-beta/ROM": rom("R10.1.1-beta"),
        "ApolloROM/10/10.1/10.1.1-beta/ROM-Modules": "exec.library 10.1.1\nlayers.library 10.0.0\n",
    }
    cases = [("good", {}, None, None),
             ("beta not newest", {"ApolloOS/10/10.2/C/Ed": "e"}, None, "only the newest"),
             ("file in 10.0", {"ApolloOS/10/10.0/C/Ed": "e"}, None, "holds only the patches"),
             ("ROM name", {"ApolloROM/10/ROM": rom("R9.9-RC05")}, None, "release name"),
             ("script", {"ApolloOS/10/10.1/S/User-Startup": "s"}, None, "never changes"),
             (".backdrop", {"ApolloOS/10/10.1/.backdrop": ":Personal\n"}, None, "never changes"),
             ("S:ApolloUpdate drawer", {"ApolloOS/10/10.1/S/ApolloUpdate/x": "s"}, None, "only the Readme"),
             ("module too new", {"ApolloROM/10/ROM-Modules": "exec.library 10.1.0\n"}, None, "newer than"),
             ("major below the floor", {"ApolloOS/8/C/Dir": "x"}, None, "start at"),
             ("patch in major", {"ApolloOS/10/10.0.2/C/Dir": "x"}, None, "in its minor"),
             ("beta in one tree", {"ApolloOS/10/10.1/10.1.1-beta/C/Dir": None,
                                   "ApolloOS/10/10.1/10.1.1/C/Dir": "w"}, None, "a beta in one tree"),
             ("AVL", {}, True, "public")]
    bad = 0
    for label, change, avl, want in cases:
        with tempfile.TemporaryDirectory() as d:
            files = dict(good)
            files.update(change)
            for rel, data in files.items():
                if data is None:
                    continue
                path = os.path.join(d, rel)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "wb") as f:
                    f.write(data if isinstance(data, bytes) else data.encode())
            errors, warnings = [], []
            versions, info = check_os(d, bool(avl), errors, warnings)
            hit = [e for e in errors if want and want in e]
            ok = (not errors) if want is None else bool(hit)
            if label == "good" and ok:
                line = os_index(versions, info).splitlines()[1]
                ok = line == ("ApolloOS\tVERSIONS=10.0.0,10.0.1,10.1.0,10.1.1-beta\tROMS=10.0.0,10.1.1-beta"
                              "\tMANAGED=Yes\tMINCORE.10.1.0=12900\tDESCRIPTION=ApolloOS R10")
                if not ok:
                    print("os selftest FAIL: index line", repr(line))
            if not ok:
                print(f"os selftest FAIL: {label}: {errors}")
                bad += 1
    print("os selftest: %s" % ("all %d cases passed" % len(cases) if not bad else "%d FAILED" % bad))
    return bad == 0


def check_files(root, names, errors, warnings):
    """Per file: names, metadata junk, SYS: paths shared between Names."""
    owner = {}          # (os, lower-case SYS path) -> "Cat/Name"
    for cat, name, tags, releases, info in names:
        for rel in releases:
            rpath = os.path.join(root, cat, name, rel)
            files = 0
            mine_os = rel_oses(info, rel)
            own = sys_drawers(root, cat, name, rel)
            for o in own:
                if o not in mine_os:
                    errors.append(f"{cat}/{name}/{rel}/{o}: a system drawer for {o}, but {rel} is not "
                                  f"for {o} (OS.{rel}={','.join(mine_os)})")
                elif not release_files(root, cat, name, rel, os_name=o):
                    errors.append(f"{cat}/{name}/{rel}/{o}: an empty system drawer")
                if os.path.isfile(os.path.join(rpath, o)):
                    errors.append(f"{cat}/{name}/{rel}/{o}: a file named after a system - a system drawer "
                                  "is a drawer")
            shared = [s_ for s_, k in release_files(root, cat, name, rel) if s_.split(os.sep)[0] not in own]
            if own and all(o in own for o in mine_os) and shared:
                warnings.append(f"{cat}/{name}/{rel}: every system has its own drawer - "
                                f"{len(shared)} file(s) outside them are installed by none")
            elif any(o not in own for o in mine_os) and not shared and own:
                errors.append(f"{cat}/{name}/{rel}: nothing for " + ", ".join(o for o in mine_os if o not in own)
                              + " - outside the system drawers the release is empty")
            for dirpath, dirs, fns in os.walk(rpath):
                for d in dirs + fns:
                    if JUNK.match(d):
                        errors.append(f"{os.path.relpath(os.path.join(dirpath, d), root)}: "
                                      "macOS/Windows metadata")
                    if len(d) > MAX_NAME:
                        errors.append(f"{os.path.relpath(os.path.join(dirpath, d), root)}: "
                                      f"name longer than {MAX_NAME} characters")
                    if any(ord(ch) < 32 or ord(ch) > 126 for ch in d) or any(ch in d for ch in ':*?"<>|'):
                        errors.append(f"{os.path.relpath(os.path.join(dirpath, d), root)}: "
                                      "character that AmigaDOS or GitHub cannot take")
            for sub, path in release_files(root, cat, name, rel, errors):
                files += 1
                if cat not in ROM_CATS and os.sep not in path and ":" not in path:
                    warnings.append(f"{cat}/{name}/{rel}/{sub}: lands in the root of SYS:")
            for o in mine_os:
                for sub, path in release_files(root, cat, name, rel, os_name=o):
                    key = (o, path)
                    mine = f"{cat}/{name}"
                    if key in owner and owner[key] != mine:
                        errors.append(f"SYS:{path} ({o}) is installed by both "
                                      f"{owner[key]} and {mine}")
                    owner.setdefault(key, mine)
            if files == 0:
                errors.append(f"{cat}/{name}/{rel}: empty release")
            if cat not in ROM_CATS:
                check_startup(root, cat, name, rel, errors)
                for o in own:
                    check_startup(root, cat, name, os.path.join(rel, o), errors)


STARTUP_SCRIPTS = ("User-Startup", "Startup-Sequence")
STARTUP_MARK = re.compile(r";(BEGIN|END) +(\S.{0,59})$", re.I)


def check_startup(root, cat, name, rel, errors):
    """S/User-Startup/<Name> and S/Startup-Sequence/<Name>: fragments that
    ApolloUpdate merges into the shared scripts (never copied to SYS:).
    Each holds only ;BEGIN <block> ... ;END <block> blocks, a block named
    <Name> or "<Name> <more>"; the scripts themselves are not in a release."""
    label = f"{cat}/{name}/{rel}"
    sdir = next((e for e in os.listdir(os.path.join(root, cat, name, rel))
                 if e.lower() == "s" and is_dir(root, cat, name, rel, e)), None)
    if not sdir:
        return
    spath = os.path.join(root, cat, name, rel, sdir)
    for e in sorted(os.listdir(spath)):
        script = next((x for x in STARTUP_SCRIPTS if x.lower() == e.lower()), None)
        if not script or JUNK.match(e):
            continue
        if not os.path.isdir(os.path.join(spath, e)):
            errors.append(f"{label}/{sdir}/{e}: the shared script itself - a release adds to it "
                          f"with the fragment {sdir}/{script}/{name}")
            continue
        for f in sorted(os.listdir(os.path.join(spath, e))):
            if JUNK.match(f):
                continue
            flabel = f"{label}/{sdir}/{e}/{f}"
            fpath = os.path.join(spath, e, f)
            if os.path.isdir(fpath) or f != name:
                errors.append(f"{flabel}: only the file {name} (the fragment of this Name)")
                continue
            data = open(fpath, "rb").read()
            if any(b > 126 or (b < 32 and b not in (9, 10, 13)) for b in data):
                errors.append(f"{flabel}: not plain ASCII text")
                continue
            block, blocks = None, 0
            for i, raw in enumerate(data.decode("ascii").split("\n"), 1):
                line = raw.strip(" \t\r")
                m = STARTUP_MARK.match(line)
                tag, bname = (m.group(1).upper(), m.group(2).strip()) if m else (None, None)
                if block is None:
                    if tag == "BEGIN":
                        if bname.lower() != name.lower() and not bname.lower().startswith(name.lower() + " "):
                            errors.append(f"{flabel}:{i}: block {bname} - a block is named {name} or "
                                          f"\"{name} <more>\"")
                        block = bname
                    elif line:
                        errors.append(f"{flabel}:{i}: outside a ;BEGIN/;END block")
                elif tag == "BEGIN":
                    errors.append(f"{flabel}:{i}: ;BEGIN {bname} inside block {block}")
                elif tag == "END":
                    if bname.lower() != block.lower():
                        errors.append(f"{flabel}:{i}: ;END {bname} closes block {block}")
                    block, blocks = None, blocks + 1
            if block is not None:
                errors.append(f"{flabel}: block {block} has no ;END {block}")
            elif not blocks:
                errors.append(f"{flabel}: no ;BEGIN {name} ... ;END {name} block")


def create_info(root, avl, warnings):
    """A new Name (release folders, no Info) gets a template
    Info - for all systems and, in ApolloSoftware-AVL, the Bronze level. A
    warning asks to check it. Returns the "Cat/Name" made."""
    made = []
    for cat in sorted(c for c in os.listdir(root)
                      if not c.startswith(".") and is_dir(root, c) and c not in OS_TREES):
        for name in sorted(os.listdir(os.path.join(root, cat)), key=str.lower):
            npath = os.path.join(root, cat, name)
            if not os.path.isdir(npath):
                continue
            ents = os.listdir(npath)
            if INFO in ents:
                continue
            if not any(os.path.isdir(os.path.join(npath, e)) for e in ents):
                continue
            lines = [f"; {cat}/{name} - read by ApolloUpdate, see README.md"]
            if avl:
                lines.append("AVL=" + TIERS[0])
            lines += ["MANAGED=Yes", "MINCORE=", "DESCRIPTION="]
            open(os.path.join(npath, INFO), "w", newline="\n").write("\n".join(lines) + "\n")
            made.append(f"{cat}/{name}")
            warnings.append(f"{cat}/{name}: new Name - made its Info (all systems"
                            + (f", AVL={TIERS[0]}" if avl else "") + ", MANAGED=Yes): check it, fill in DESCRIPTION "
                            "(and the owner in ApolloSoftware-Sources)")
    return made


# --------------------------------------------------------------------------
# README table
# --------------------------------------------------------------------------

def cell(text):
    return text.replace("|", "\\|").replace("\\n", " ")


def table(names, avl=False):
    """The README table: the same columns as the web page (webpage.py)."""
    rows = [MARK_START,
            "<!-- Generated by .github/scripts/releases.py on every push - do not edit by hand. -->",
            "",
            "| Category | Name | Release | Beta | " + " | ".join(OSES) + " |"
            + (" Level |" if avl else "") + " Minimal Core | Description |",
            "|---|---|---|---|" + ":-:|" * len(OSES) + ("---|" if avl else "") + "---|---|"]
    # by category in the priority order of the web page, then by name
    for cat, name, tags, releases, info in sorted(names, key=lambda n: (webpage.cat_rank(n[0]),
                                                                         n[1].lower())):
        rel, beta = release_beta(releases)
        rows.append("| %s | %s | **%s**%s | %s |" % (cat, name, rel, os_notes(releases, info, OSES), beta)
            + "".join(" %s |" % ("✓" if o in tags else "") for o in OSES)
            + (" %s |" % (info["AVL"] or "?") if avl else "")
            + " %s | %s |" % (min_core(info, shown(releases)), cell(info["DESCRIPTION"])))
    per = ", ".join(f"{sum(1 for n in names if o in n[2])} for {o}" for o in OSES)
    rows += ["", f"{len(names)} items: {per}.", MARK_END]
    return "\n".join(rows)


def index(names, avl=False, root="."):
    """ApolloSoftware.index: one line per Name, Cat/Name then TAB separated
    KEY=VALUE fields; the description wrapped, its line breaks as "\\n"."""
    out = [f"; {INDEX} - generated from the Info files by "
           ".github/scripts/releases.py, do not edit",
           "; Category/Name<TAB>OS=...<TAB>OS.<release>=...<TAB>AVL=...<TAB>MANAGED=...<TAB>MINCORE=..."
           "<TAB>MINCORE.<release>=...<TAB>DESCRIPTION=line\\nline"]
    for cat, name, tags, releases, info in names:
        f = [f"{cat}/{name}", "OS=" + ",".join(o for o in OSES if o in tags)]
        for r in releases:      # a release for fewer systems than the Name (its union)
            if info.get("OS." + r) and info["OS." + r] != info["OS"]:
                f.append(f"OS.{r}=" + ",".join(info["OS." + r]))
        if info["AVL"]:
            f.append("AVL=" + info["AVL"])
        f.append("MANAGED=" + info["MANAGED"])
        if info["MINCORE"]:
            f.append("MINCORE=" + info["MINCORE"])
        for r in releases:
            if info.get("MINCORE." + r):
                f.append(f"MINCORE.{r}=" + info["MINCORE." + r])
        if cat == "ROM":
            for rel in releases:
                mods = [e for i, e in read_modules(root, cat, name, rel)]
                if mods:
                    f.append(f"MODULES.{rel}=" + ",".join(mods))
        if info["DESCRIPTION"]:
            f.append("DESCRIPTION=" + "\\n".join(wrap(info["DESCRIPTION"])))
        out.append("\t".join(f))
    return "\n".join(out) + "\n"


def write_index(path, names, avl=False, root=".", os_line=None):
    new = index(names, avl, root) + (os_line + "\n" if os_line else "")
    old = open(path, encoding="ascii").read() if os.path.exists(path) else None
    if new != old:
        open(path, "w", encoding="ascii", newline="\n").write(new)
        return True
    return False


def crc16(data):
    """CRC-16 of LhA (CRC-16/ARC)"""
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def lha(members):
    """An LhA archive of [(name, data, (y, m, d))]: level-0 headers, method
    -lh0- (stored), which every Amiga LhA and unarchiver reads. A name may
    hold drawers, "/" separated (Devs/Networks/v4net.device). Written here
    rather than by a tool, so it is the same on every machine."""
    out = bytearray()
    for name, data, (y, mo, d) in members:
        fn = name.encode("ascii")
        if len(fn) > 230:
            raise ValueError(f"{name}: too long for an LhA level-0 header")
        stamp = (12 << 11) | ((y - 1980) << 25) | (mo << 21) | (d << 16)     # 12:00
        body = (b"-lh0-" + struct.pack("<IIIBB", len(data), len(data), stamp, 0x20, 0)
                + bytes([len(fn)]) + fn + struct.pack("<H", crc16(data)))
        out += bytes([len(body), sum(body) & 0xFF]) + body + data
    return bytes(out + b"\0")


def write_downloads(root, names, outdir, date):
    """The downloads of the web page (ApolloSoftware only: the AVL
    repository has no web page): for the Release and the Beta of every
    Name (and for each OS its own, when OS.<release> holds one back) an
    .lha of its files as they go to SYS: (download/<Category>/
    <Name>-<version>.lha); for Cores and ROM the file itself (the core,
    the ROM image). ROM modules - files in a ROM/ or EXP/
    drawer - are left out, so a Name that is only that gets no link.
    A release with system drawers gets one .lha per such system
    (<Name>-<version>-<system>.lha) besides the one of the other systems.
    Returns {(cat, name, release): link, (cat, name, release, system):
    link} below outdir."""
    links = {}
    for cat, name, tags, releases, info in names:
        for rel in kept(releases, info, OSES):
            mine_os = rel_oses(info, rel)
            own = sys_drawers(root, cat, name, rel)
            if own and cat not in ROM_CATS:
                rest = [o for o in mine_os if o not in own]
                for suffix, systems in [(o, [o]) for o in own if o in mine_os] + ([(None, rest)] if rest else []):
                    files = [(sub, key) for sub, key in release_files(root, cat, name, rel, os_name=systems[0])
                             if ":" not in key]
                    if not files:
                        continue
                    link = "/".join(["download", cat, f"{name}-{rel}" + (f"-{suffix}" if suffix else "") + ".lha"])
                    os.makedirs(os.path.join(outdir, os.path.dirname(link)), exist_ok=True)
                    cut = len(suffix) + 1 if suffix else 0
                    members = [(sub[cut:].replace(os.sep, "/"), open(os.path.join(root, cat, name, rel, sub), "rb").read(), date)
                               for sub, key in sorted(files)]
                    with open(os.path.join(outdir, link), "wb") as f:
                        f.write(lha(members))
                    for o in systems:
                        links[(cat, name, rel, o)] = link
                    if not suffix or (cat, name, rel) not in links:
                        links[(cat, name, rel)] = link
                continue
            files = [(sub, key) for sub, key in release_files(root, cat, name, rel) if ":" not in key]
            if not files:
                continue
            if cat in ROM_CATS:
                image = name if cat == "ROM" else files[0][0]       # the core / the ROM image
                if not os.path.isfile(os.path.join(root, cat, name, rel, image)):
                    continue
                link = "/".join(["download", cat, name, rel, image])
                os.makedirs(os.path.join(outdir, os.path.dirname(link)), exist_ok=True)
                shutil.copyfile(os.path.join(root, cat, name, rel, image), os.path.join(outdir, link))
            else:
                link = "/".join(["download", cat, f"{name}-{rel}.lha"])
                os.makedirs(os.path.join(outdir, os.path.dirname(link)), exist_ok=True)
                members = [(sub.replace(os.sep, "/"), open(os.path.join(root, cat, name, rel, sub), "rb").read(), date)
                           for sub, key in sorted(files)]
                with open(os.path.join(outdir, link), "wb") as f:
                    f.write(lha(members))
            links[(cat, name, rel)] = link
    return links


KIT = "ApolloUpdate-Offline.zip"
OFFLINE_DIR = "ApolloSoftware-Offline"
OFFLINE_INFO = "ApolloSoftware.offline"
# Titles that are only offered online: Category/Name -> why
NOT_IN_KIT = {
    "Tools/ApolloPOVRay": "the POV-Ray licence limits bundling; until the POV-Ray team agrees",
}


def write_kit(root, names, outdir, date, commit, program=None, icon=None):
    """ApolloUpdate-Offline.zip, the Offline Kit and the one offline
    archive: ApolloUpdate and its icon, and the drawer ApolloSoftware-Offline
    with the Release and the Beta of every Name but NOT_IN_KIT (also per OS) in the repository's own
    layout (Category/Name/Release/..., the Info files), ApolloSoftware.index
    and ApolloSoftware.offline (date, commit). ApolloUpdate reads the zip
    itself (each member deflated on its own), or the drawer it is unzipped
    in on a PC or Mac. ZIP because Windows and macOS open it themselves.
    Returns its size."""
    import zipfile
    stamp = date + (12, 0, 0)

    def put(z, name, data):
        zi = zipfile.ZipInfo(name, stamp)
        zi.compress_type = zipfile.ZIP_DEFLATED
        zi.external_attr = 0o644 << 16
        z.writestr(zi, data, compresslevel=9)

    path = os.path.join(outdir, KIT)
    with zipfile.ZipFile(path, "w") as z:
        for src, name in ((program, "ApolloUpdate"), (icon, "ApolloUpdate.info")):
            if src and os.path.isfile(src):
                put(z, name, open(src, "rb").read())
        for cat, name, tags, releases, info in names:
            if f"{cat}/{name}" in NOT_IN_KIT:
                continue
            npath = os.path.join(root, cat, name)
            if os.path.isfile(os.path.join(npath, INFO)):
                put(z, f"{OFFLINE_DIR}/{cat}/{name}/{INFO}", open(os.path.join(npath, INFO), "rb").read())
            for rel in kept(releases, info, OSES):
                for dirpath, dirs, fns in os.walk(os.path.join(npath, rel)):
                    dirs.sort()
                    for fn in sorted(fns):
                        if JUNK.match(fn):
                            continue
                        full = os.path.join(dirpath, fn)
                        sub = os.path.relpath(full, root).replace(os.sep, "/")
                        put(z, f"{OFFLINE_DIR}/{sub}", open(full, "rb").read())
        put(z, f"{OFFLINE_DIR}/{INDEX}", open(os.path.join(root, INDEX), "rb").read())
        put(z, f"{OFFLINE_DIR}/{OFFLINE_INFO}",
            ("date=%04d-%02d-%02d\ncommit=%s\n" % (date + (commit,))).encode("ascii"))
    return os.path.getsize(path)


TREE = "ApolloSoftware.tree"


def write_tree(root, outdir):
    """ApolloSoftware.tree for ApolloUpdate, on the web page: the commit the
    page was made from and every file of it with its size, as the GitHub
    API's recursive tree ({"sha": ..., "tree": [{"path", "type", "size"}],
    "truncated": false}). ApolloUpdate reads the repository from it, not
    from api.github.com (60 requests an hour per IP address without a
    token), and the files from raw.githubusercontent.com at that commit.
    Returns the number of files; 0 when root is no git checkout."""
    import json
    import subprocess
    try:
        sha = subprocess.run(["git", "-C", root, "rev-parse", "HEAD"], check=True,
                             capture_output=True, text=True).stdout.strip()
        out = subprocess.run(["git", "-C", root, "ls-tree", "-r", "-l", "-z", "HEAD"], check=True,
                             capture_output=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return 0
    if not re.fullmatch(r"[0-9a-f]{40}", sha):
        return 0
    tree = []
    for entry in out.split(b"\0"):
        if not entry:
            continue
        meta, path = entry.split(b"\t", 1)
        mode, kind, _obj, size = meta.split()
        if kind != b"blob":
            continue            # submodules: no file to download
        tree.append({"path": path.decode("utf-8"), "type": "blob", "size": int(size)})
    with open(os.path.join(outdir, TREE), "w", encoding="utf-8", newline="\n") as f:
        json.dump({"sha": sha, "tree": tree, "truncated": False}, f, ensure_ascii=True,
                  separators=(",", ":"))
    return len(tree)


def write_readme(path, names, avl=False):
    text = open(path, encoding="utf-8").read() if os.path.exists(path) else "# ApolloSoftware\n"
    new = table(names, avl)
    if MARK_START in text and MARK_END in text:
        a = text.index(MARK_START)
        b = text.index(MARK_END) + len(MARK_END)
        out = text[:a] + new + text[b:]
    else:
        out = text.rstrip("\n") + "\n\n## Releases\n\n" + new + "\n"
    if out != text:
        open(path, "w", encoding="utf-8").write(out)
        return True
    return False


# --------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    ap.add_argument("--selftest", action="store_true", help="test the release order only")
    ap.add_argument("--check", action="store_true", help="fail on layout errors")
    ap.add_argument("--readme", help="README.md to update")
    ap.add_argument("--index", help=f"{INDEX} to write")
    ap.add_argument("--site", help="write the web page (GitHub Pages) into this folder")
    ap.add_argument("--create-info", action="store_true",
                    help="give a new Name a template Info file")
    ap.add_argument("--root", default=".", help="top of the repository")
    ap.add_argument("--avl", action="store_true", help="ApolloSoftware-AVL rules (AVL= levels)")
    ap.add_argument("--public", help="AVL: checkout of the public ApolloSoftware to compare with")
    args = ap.parse_args()

    if args.selftest:
        return 0 if selftest() else 1

    made_warnings = []
    if args.create_info:
        create_info(args.root, args.avl, made_warnings)
    names, errors, warnings = scan(args.root, args.avl)
    warnings[:0] = made_warnings
    check_files(args.root, names, errors, warnings)
    check_modules(args.root, names, errors)
    check_exp(args.root, names, errors)
    os_versions, os_info = check_os(args.root, args.avl, errors, warnings)
    if args.avl and args.public:
        check_public(args.root, names, args.public, errors)

    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    report = []
    for w in warnings:
        print("warning:", w)
        print(f"::warning::{w}")
        report.append(f"- ⚠️ {w}")
    for e in errors:
        print("ERROR:", e)
        print(f"::error::{e}")
        report.append(f"- ❌ {e}")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write("## ApolloSoftware%s check\n\n" % ("-AVL" if args.avl else ""))
            f.write("\n".join(report) + "\n" if report else "All checks passed.\n")

    if args.check and errors:
        print(f"{len(errors)} error(s): README and index not updated")
        return 1

    if args.readme:
        changed = write_readme(args.readme, names, args.avl)
        print(f"{args.readme}: {'updated' if changed else 'unchanged'} ({len(names)} items)")
    if args.index:
        changed = write_index(args.index, names, args.avl, args.root, os_index(os_versions, os_info))
        print(f"{args.index}: {'updated' if changed else 'unchanged'} ({len(names)} items)")
    if args.site:
        au = [n for n in names if (n[0], n[1]) == ("Tools", "ApolloUpdate")]
        version = release_beta(au[0][3])[0] if au else ""
        version = "" if version == "-" else version
        stamp = f"ApolloUpdate {version}" if version else ""
        if au:      # the date of its $VER string: "(07.10.26)" -> 7-Oct-2026
            prog = os.path.join(args.root, "Tools", "ApolloUpdate", version, "Tools", "ApolloUpdate")
            m = re.search(rb"\$VER: \S+ \S+ \((\d\d)\.(\d\d)\.(\d\d)\)",
                          open(prog, "rb").read()) if os.path.isfile(prog) else None
            if m:
                d, mo, y = (int(x) for x in m.groups())
                stamp += " (%d-%s-%d)" % (d, ("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec"
                                               .split()[mo - 1]), 2000 + y)
        today = time.gmtime()
        day = (today.tm_year, today.tm_mon, today.tm_mday)
        downloads = {} if args.avl else write_downloads(args.root, names, args.site, day)
        offline = 0
        if not args.avl:
            tools = os.path.join(args.root, "Tools", "ApolloUpdate", version, "Tools") if version else None
            offline = write_kit(args.root, names, args.site, day, os.environ.get("GITHUB_SHA", "local")[:12],
                                tools and os.path.join(tools, "ApolloUpdate"),
                                tools and os.path.join(tools, "ApolloUpdate.info"))
            print(f"{KIT}: {offline // 1024} KB")
            files = write_tree(args.root, args.site)
            print(f"{TREE}: {files} files" if files else f"{TREE}: not written (no git checkout)")
        pages = webpage.build(
            names, args.site,
            assets=os.path.join(args.root, ".github", "site"),
            program=os.path.join(args.root, "Tools", "ApolloUpdate", version, "Tools", "ApolloUpdate")
                    if version else None,
            version=version, stamp=stamp, downloads=downloads, offline=offline)
        print(f"{args.site}: {pages} pages")
    return 0


if __name__ == "__main__":
    sys.exit(main())
