#!/usr/bin/env python3
"""
prcheck.py - the check of a Pull Request on ApolloSoftware (or
ApolloSoftware-AVL): the ApolloSoftware-Manager and anyone else propose
changes as Pull Requests, a Maintainer merges them. Run by
.github/workflows/prcheck.yml with the base of the Pull Request checked out
in .base:

    python3 .github/scripts/prcheck.py --base .base [--avl [--public .public]]

First the full layout check of releases.py on the proposed tree (as the
push workflow does after the merge, but without making a missing Info file:
a Pull Request brings its own). Then what only a comparison with the base
shows:

  errors     generated parts edited (the README table between the
             releases: markers, ApolloSoftware.index: the workflow writes
             them after the merge);
             a version folder with a space; a ROM version that is
             not Rx.y-RCz (optionally -beta); a file over 95 MB (GitHub
             takes 100 MB at most)
  warnings   a SYS: drawer no Name used before (C, Devs, Libs ...); a file
             that lands elsewhere than in the newest release before it
             (Devs/x.device after Devs/Networks/x.device); a new version
             lower than the newest; an existing release changed (normally a
             new version is added instead); a whole Name or its newest
             release removed; a file over 50 MB; changes in .github;
             README.md text changed outside the releases table
  ApolloOS   (errors) a released version (ApolloOS and ApolloROM) changed
             or removed; a beta changed in place (withdraw it and make the
             next number); a new version not newer than all before. A
             promotion drops -beta and is rebuilt without it (make os-promote):
             the same files and ROM, new bytes

The result is the job summary: the errors and warnings, what the Pull
Request adds, changes and removes, and the README rows as they will be.
The script shares the rules of releases.py (same folder, imported).
"""

import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import releases as R                    # noqa: E402

GENERATED = {"README.md", R.INDEX}
WARN_SIZE = 50 * 1024 * 1024
MAX_SIZE = 95 * 1024 * 1024
ROM_VER = re.compile(r"^R\d+\.\d+(-RC\d+)?(-beta)?$")
# the drawers of a standard SYS:, plus the ROM module drawers
SYS_DRAWERS = {"c", "classes", "devs", "expansion", "fonts", "help", "l", "libs", "locale",
               "prefs", "rexxc", "s", "storage", "system", "tools", "utilities", "wbstartup",
               "exp", "rom"}


def tree(root, avl, public=None):
    """{(cat, name): {"releases": [newest first], "info": {...}, "files":
    {rel: {sub: size}}, "dst": {rel: {system: {sub: SYS path}}}}}, errors,
    warnings - releases.py's scan and checks. A file in a system drawer
    (OtherOS/Utilities/x) has its SYS: path without the drawer."""
    names, errors, warnings = R.scan(root, avl)
    R.check_files(root, names, errors, warnings)
    R.check_modules(root, names, errors)
    if avl and public:
        R.check_public(root, names, public, errors)
    out = {}
    for cat, name, tags, rels, info in names:
        files, dst = {}, {}
        for rel in rels:
            files[rel] = {sub: os.path.getsize(os.path.join(root, cat, name, rel, sub))
                          for sub, key in R.release_files(root, cat, name, rel)}
            dst[rel] = {o: dict(R.release_files(root, cat, name, rel, os_name=o)) for o in R.rel_oses(info, rel)}
        out[(cat, name)] = {"releases": rels, "info": info, "files": files, "dst": dst,
                            "row": (cat, name, tags, rels, info)}
    return out, names, errors, warnings


def readme_table(path):
    """The generated part of a README (between the releases: markers),
    None when the file or a marker is missing"""
    if not os.path.isfile(path):
        return None
    text = open(path, encoding="utf-8", errors="replace").read()
    if R.MARK_START not in text or R.MARK_END not in text:
        return None
    return text[text.index(R.MARK_START):text.index(R.MARK_END) + len(R.MARK_END)]


def changed_top(base, head):
    """Top-level files and .github files that differ between base and head"""
    out = []
    for f in sorted(GENERATED):
        a, b = os.path.join(base, f), os.path.join(head, f)
        if os.path.isfile(a) != os.path.isfile(b) or (
                os.path.isfile(a) and open(a, "rb").read() != open(b, "rb").read()):
            out.append(f)
    gh = []
    for root in (base, head):
        for dirpath, dirs, fns in os.walk(os.path.join(root, ".github")):
            dirs[:] = [d for d in dirs if d != "__pycache__"]
            for fn in fns:
                gh.append(os.path.relpath(os.path.join(dirpath, fn), root))
    for f in sorted(set(gh)):
        a, b = os.path.join(base, f), os.path.join(head, f)
        if not (os.path.isfile(a) and os.path.isfile(b) and open(a, "rb").read() == open(b, "rb").read()):
            out.append(f)
    return out


def drawers_in(t):
    """Lower-case first drawers of the SYS: paths used by the Names of t"""
    used = set()
    for (cat, name), n in t.items():
        if cat in R.ROM_CATS:
            continue
        for rel, systems in n["dst"].items():
            for paths in systems.values():
                for path in paths.values():
                    if os.sep in path and ":" not in path:
                        used.add(path.split(os.sep)[0])
    return used


def compare(base, head, errors, warnings, changes):
    known = SYS_DRAWERS | drawers_in(base)
    for key in sorted(set(base) | set(head), key=lambda k: (k[0].lower(), k[1].lower())):
        cat, name = key
        b, h = base.get(key), head.get(key)
        label = f"{cat}/{name}"
        if not h:
            changes.append(f"removed: **{label}** (all of it: {', '.join(b['releases'])})")
            warnings.append(f"{label}: the whole item is removed")
            continue
        if not b:
            changes.append(f"new item: **{label}** {', '.join(h['releases'])}")
        else:
            gone = [r for r in b["releases"] if r not in h["releases"]]
            for r in gone:
                changes.append(f"removed: {label} **{r}**")
            if b["releases"] and b["releases"][0] in gone:
                warnings.append(f"{label}: its newest release {b['releases'][0]} is removed")
            if b["info"] != h["info"]:
                diff = [k for k in sorted(set(b["info"]) | set(h["info"])) if b["info"].get(k) != h["info"].get(k)]
                changes.append(f"Info changed: {label} ({', '.join(diff)})")

        newest_before = b["releases"][0] if b and b["releases"] else None
        before_paths = {}           # (system, file name) -> where the newest release had it
        if newest_before:
            for o, paths in b["dst"][newest_before].items():
                for path in paths.values():
                    before_paths.setdefault((o, os.path.basename(path)), path)

        for rel in h["releases"]:
            files = h["files"][rel]
            new = not b or rel not in b["releases"]
            rlabel = f"{label}/{rel}"
            if " " in rel:
                errors.append(f"{rlabel}: a version has no spaces")
            if cat == "ROM" and name == "ROM" and not ROM_VER.match(rel):
                errors.append(f"{rlabel}: a ROM version is Rx.y-RCz (e.g. R9.6-RC06, R9.6)")
            if new:
                if b:
                    changes.append(f"new version: {label} **{rel}**")
                if newest_before and R.version_cmp(rel, newest_before) < 0:
                    warnings.append(f"{rlabel}: lower than the newest version {newest_before}")
            elif b["files"][rel] != files:
                changes.append(f"changed: {rlabel} (files of an existing release)")
                warnings.append(f"{rlabel}: an existing release is changed - normally a new "
                                "version is added instead")
            if not new and b["files"][rel] == files:
                continue
            for sub, size in sorted(files.items()):
                flabel = f"{rlabel}/{sub}"
                if size > MAX_SIZE:
                    errors.append(f"{flabel}: {size // (1024 * 1024)} MB - GitHub takes at most 100 MB")
                elif size > WARN_SIZE:
                    warnings.append(f"{flabel}: {size // (1024 * 1024)} MB - a big file")
                if cat in R.ROM_CATS:
                    continue
                for o, paths in sorted(h["dst"][rel].items()):
                    path = paths.get(sub)
                    if path is None or ":" in path:
                        continue
                    if os.sep in path:
                        top = path.split(os.sep)[0]
                        if top not in known:
                            warnings.append(f"{flabel}: SYS:{top}/ is a drawer no item used before")
                            known.add(top)
                    was = before_paths.get((o, os.path.basename(path)))
                    if was and was != path and rel != newest_before:
                        warnings.append(f"{flabel}: lands in SYS:{os.path.dirname(path) or ''} on {o} - "
                                        f"{newest_before} had it in SYS:{os.path.dirname(was) or ''}")


def os_content(root, versions, t):
    """{tree:file: sha256} of one ApolloOS version in both trees; the ROM
    without its release name and checksum (R.os_rom_body)."""
    import hashlib
    v = versions[t]
    out = {}
    for key in ("os", "rom"):
        if not v[key]:
            continue
        for sub, size in R.os_files(root, v[key]):
            data = open(os.path.join(root, v[key], sub), "rb").read()
            if key == "rom" and sub == "ROM" and len(data) == R.OS_ROM_SIZE:
                data = R.os_rom_body(data)
            out[f"{key}:{sub}"] = hashlib.sha256(data).hexdigest()
    return out


def compare_os(base, head, errors, warnings, changes):
    """ApolloOS/ApolloROM: a release never changes or goes; a beta is kept
    as it is, removed (withdrawn) or promoted: -beta dropped and the version
    rebuilt without -beta in its name strings (R10-Dev make os-promote), so
    the same files (and ROM, if it had one) with new bytes; a new version is
    newer than all before."""
    bv, be = R.os_scan(base)
    hv, he = R.os_scan(head)
    newest = max(bv) if bv else None
    for t in sorted(set(bv) | set(hv)):
        name = R.os_ver(t)
        b, h = bv.get(t), hv.get(t)
        if b and not b["beta"]:
            if not h:
                errors.append(f"ApolloOS {name}: a released version is never removed")
            elif h["beta"] or os_content(base, bv, t) != os_content(head, hv, t):
                errors.append(f"ApolloOS {name}: a released version never changes - "
                              "make the next patch instead")
            elif b["rom"] and open(os.path.join(base, b["rom"], "ROM"), "rb").read() != \
                    open(os.path.join(head, h["rom"], "ROM"), "rb").read():
                errors.append(f"ApolloOS {name}: a released ROM never changes")
        elif b:                                     # a beta
            if not h:
                changes.append(f"withdrawn: ApolloOS **{name}-beta**")
            elif h["beta"]:
                if os_content(base, bv, t) != os_content(head, hv, t):
                    errors.append(f"ApolloOS {name}-beta: a beta never changes in place - withdraw it "
                                  "(remove it) and make the next number")
            elif set(os_content(base, bv, t)) != set(os_content(head, hv, t)):
                errors.append(f"ApolloOS {name}: a promotion keeps the beta's files (and ROM) - "
                              "only their bytes change in the rebuild without -beta")
            else:
                changes.append(f"promoted: ApolloOS **{name}-beta** to release {name} (rebuilt)")
        else:                                       # new
            label = name + ("-beta" if h["beta"] else "")
            changes.append(f"new version: ApolloOS **{label}**"
                           + (" with a ROM" if h["rom"] else ""))
            if newest and t <= newest:
                errors.append(f"ApolloOS {label}: a new version must be newer than "
                              f"{R.os_ver(newest)}, the newest before")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    ap.add_argument("--base", required=True, help="checkout of the Pull Request's base")
    ap.add_argument("--root", default=".", help="the proposed tree")
    ap.add_argument("--avl", action="store_true", help="ApolloSoftware-AVL rules")
    ap.add_argument("--public", help="AVL: checkout of the public ApolloSoftware")
    args = ap.parse_args()

    head, hnames, errors, warnings = tree(args.root, args.avl, args.public)
    base, bnames, berr, bwarn = tree(args.base, args.avl)
    changes = []
    for f in changed_top(args.base, args.root):
        if f == "README.md" and readme_table(os.path.join(args.base, f)) is not None and \
                readme_table(os.path.join(args.base, f)) == readme_table(os.path.join(args.root, f)):
            warnings.append(f"{f}: text changed outside the releases table - review it with care")
        elif f == "README.md":
            errors.append(f"{f}: the releases table is generated - the workflow writes it after the "
                          "merge; leave it out of the Pull Request (or bring the branch up to date "
                          "with the base: the workflow may have rewritten it since)")
        elif f in GENERATED:
            errors.append(f"{f}: generated - the workflow writes it after the merge; "
                          "leave it out of the Pull Request")
        else:
            warnings.append(f"{f}: a workflow or script changes - review it with care")
    compare(base, head, errors, warnings, changes)
    if not args.avl:
        R.check_os(args.root, False, errors, warnings)
        compare_os(args.base, args.root, errors, warnings, changes)

    rows = [head[k]["row"] for k in sorted(head) if k not in base or base[k]["info"] != head[k]["info"]
            or base[k]["releases"] != head[k]["releases"]]

    for w in warnings:
        print("warning:", w)
        print(f"::warning::{w}")
    for e in errors:
        print("ERROR:", e)
        print(f"::error::{e}")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write("## Pull Request check%s\n\n" % (" (ApolloSoftware-AVL)" if args.avl else ""))
            f.write(("❌ %d error(s) - this cannot be merged as it is\n\n" % len(errors)) if errors
                    else "✅ No errors - a Maintainer may merge it\n\n")
            if errors or warnings:
                f.write("\n".join([f"- ❌ {e}" for e in errors] + [f"- ⚠️ {w}" for w in warnings]) + "\n\n")
            f.write("### Changes\n\n")
            f.write("\n".join(f"- {c}" for c in changes) + "\n\n" if changes else "None in the software folders.\n\n")
            if rows:
                f.write("### README rows after the merge\n\n")
                table = [l for l in R.table(rows, args.avl).splitlines() if l.startswith("|")]
                f.write("\n".join(table) + "\n")
    print(f"{len(errors)} error(s), {len(warnings)} warning(s), {len(changes)} change(s)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
