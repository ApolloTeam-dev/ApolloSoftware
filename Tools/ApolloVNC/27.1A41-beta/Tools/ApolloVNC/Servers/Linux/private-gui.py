#!/usr/bin/env python3
"""The windows for encrypted sessions of ApolloVNCServer (see private.h).

private-gui.py unlock        asks for the passphrase (or creates the vault);
                             the key goes to stdout, for the server
private-gui.py               editor for the encrypted list of video sites
                             (icon ApolloVNCPrivate on the desktop)
private-gui.py notice TEXT   a message of the server

The passphrase is typed on the Linux desktop, here or with ApolloVNC (the
connection is encrypted then). Everything cryptographic is done by avnc-vault.
"""
import os
import signal
import subprocess
import sys
import threading
import unicodedata

sys.dont_write_bytecode = True
import gi  # noqa: E402
gi.require_version("Gtk", "3.0")
from gi.repository import GLib, Gtk  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "avnc-vault")
ICON = os.path.join(HERE, "icons", "ApolloVNCServerStart.png")
PLAIN_LIST = os.path.join(HERE, "urls.lst")
MIN_LENGTH = 12
TYPES = (("standard", "Normal video (landscape)"), ("tiktok", "TikTok (portrait)"))
WRONG, NOFILE = 2, 3


def tool(*args, stdin=b""):
    r = subprocess.run([TOOL, *args], input=stdin, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return r.returncode, r.stdout, r.stderr.decode(errors="replace").strip()


def vault_file(name):
    rc, out, err = tool("path", name)
    if rc:
        sys.exit(err)
    return os.fsdecode(out.rstrip(b"\n"))


def encode(passphrase):
    """The same bytes, however the keyboard makes an é."""
    return unicodedata.normalize("NFC", passphrase).encode() + b"\n"


def read_plain_list():
    try:
        with open(PLAIN_LIST, encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return ""


def parse(text):
    """The lines "url,type" as a list of (url, type)."""
    rows = []
    for line in text.splitlines():
        url, _, kind = line.strip().partition(",")
        if url and not url.startswith("#") and url not in (r[0] for r in rows):
            rows.append((url, kind.split(",")[0] if kind.split(",")[0] in dict(TYPES) else "standard"))
    return rows


def unparse(rows):
    return "".join(f"{url},{kind}\n" for url, kind in rows)


def site_problem(url, rows):
    """Why this can't be in the list, or None."""
    if not url.isascii() or any(c.isspace() or c in ',"\\' for c in url):
        return "Please enter an address without spaces, commas and special letters."
    if len(url) < 5 or "." not in url:
        return "Please enter the address of a site, e.g. https://www.example.org/video/"
    if url in (r[0] for r in rows):
        return "This address is already in the list."
    return None


def write_list(key, rows):
    """None or an error text."""
    rc, _, err = tool("seal", "urls", vault_file("urls.enc"), stdin=key + b"\n" + unparse(rows).encode())
    return (err or f"error {rc}") if rc else None


def label(text, markup=False):
    w = Gtk.Label(xalign=0, wrap=True, max_width_chars=60)
    w.set_markup(text) if markup else w.set_text(text)
    return w


def message(parent, kind, text):
    d = Gtk.MessageDialog(transient_for=parent, modal=True, message_type=kind,
                          buttons=Gtk.ButtonsType.OK, text=text, title="ApolloVNC")
    d.set_keep_above(True)
    d.run()
    d.destroy()


class PassphraseDialog(Gtk.Dialog):
    """Asks for the passphrase, or for a new one. key: the result (hex) or None."""

    def __init__(self, parent=None, change=False):
        super().__init__(title="ApolloVNC: encrypted downloads", transient_for=parent, modal=parent is not None)
        self.key, self.busy = None, False
        self.new = change or not os.path.exists(vault_file("vault.key"))
        self.change = change
        self.set_border_width(12)
        self.set_position(Gtk.WindowPosition.CENTER)
        self.set_keep_above(True)
        self.set_resizable(False)
        if os.path.exists(ICON):
            self.set_icon_from_file(ICON)
        box = self.get_content_area()
        box.set_spacing(10)
        if change:
            title, text = "Change the passphrase", "Everything that is already encrypted stays readable."
        elif self.new:
            title, text = "Choose a passphrase", (
                "In encrypted sessions, videos and mp3s are only downloaded from Tor Browser, through Tor. "
                "The list of your video sites and the videos you save are encrypted with this passphrase.\n\n"
                f"At least {MIN_LENGTH} characters, e.g. four or five random words. Not your Linux, ApolloVNC or Samba password.")
        else:
            title, text = "Enter your passphrase", "For the encrypted list of video sites and the saved videos."
        box.add(label("<big><b>" + title + "</b></big>", True))
        box.add(label(text))

        grid = Gtk.Grid(column_spacing=10, row_spacing=6)
        self.entries = []
        names = (["Old passphrase:"] if change else []) + (["New passphrase:", "The same again:"] if self.new else ["Passphrase:"])
        for row, name in enumerate(names):
            e = Gtk.Entry(visibility=False, width_chars=36, max_length=200)
            e.set_input_purpose(Gtk.InputPurpose.PASSWORD)
            e.connect("changed", lambda *a: self.error.hide())
            e.connect("activate", self.on_enter)
            grid.attach(label(name), 0, row, 1, 1)
            grid.attach(e, 1, row, 1, 1)
            self.entries.append(e)
        show = Gtk.CheckButton(label="Show")
        show.connect("toggled", lambda b: [e.set_visibility(b.get_active()) for e in self.entries])
        grid.attach(show, 1, len(names), 1, 1)
        box.add(grid)
        self.take_list = Gtk.CheckButton(label="Start with the sites of the normal list (urls.lst)", active=True)
        if self.new and not change:
            box.add(self.take_list)
            box.add(label("<b>If you forget the passphrase, nobody can restore the encrypted files.</b>", True))
        self.error = label("")
        self.error.set_no_show_all(True)
        box.add(self.error)
        self.add_button("Cancel", Gtk.ResponseType.CANCEL)
        self.ok = self.add_button("Change" if change else "Create" if self.new else "Unlock", Gtk.ResponseType.OK)
        self.ok.get_style_context().add_class("suggested-action")
        self.connect("delete-event", lambda *a: self.busy)

    def ask(self):
        self.show_all()
        self.present()
        self.entries[0].grab_focus()
        while True:
            r = self.run()
            if self.busy:                       # avnc-vault works: about a second
                continue
            if r != Gtk.ResponseType.OK:
                break
            if self.work():
                break
        for e in self.entries:
            e.set_text("")
        self.destroy()
        return self.key

    def on_enter(self, entry):
        i = self.entries.index(entry)
        if i + 1 < len(self.entries):
            self.entries[i + 1].grab_focus()
        else:
            self.response(Gtk.ResponseType.OK)

    def show_error(self, text):
        self.error.set_markup('<span foreground="#c00000"><b>' + GLib.markup_escape_text(text) + "</b></span>")
        self.error.show()
        return False

    def work(self):
        texts = [e.get_text() for e in self.entries]
        if self.new:
            if len(texts[-2]) < MIN_LENGTH:
                return self.show_error(f"The passphrase needs at least {MIN_LENGTH} characters.")
            if texts[-1] != texts[-2]:
                return self.show_error("The two passphrases are different.")
        if not texts[0]:
            return self.show_error("Please enter the passphrase.")
        if self.change:
            args, data = ("passwd",), encode(texts[0]) + encode(texts[1])
        else:
            args, data = ("create" if self.new else "unlock",), encode(texts[0])

        # in a thread: the window stays alive
        result = []
        loop = GLib.MainLoop()

        def run():
            result.append(tool(*args, stdin=data))
            GLib.idle_add(loop.quit)
        self.busy = True
        self.get_content_area().set_sensitive(False)
        self.ok.set_sensitive(False)
        threading.Thread(target=run, daemon=True).start()
        loop.run()
        self.busy = False
        self.get_content_area().set_sensitive(True)
        self.ok.set_sensitive(True)
        rc, out, err = result[0]

        if rc == WRONG:
            self.entries[0].set_text("")
            self.entries[0].grab_focus()
            return self.show_error("The passphrase is wrong.")
        if rc:
            return self.show_error("This did not work: " + (err or f"error {rc}"))
        self.key = out.strip() or b"ok"
        if self.new and not self.change:
            problem = write_list(self.key, parse(read_plain_list()) if self.take_list.get_active() else [])
            if problem:
                message(self, Gtk.MessageType.WARNING, "The list of video sites could not be written: " + problem)
        return True


class Editor(Gtk.Window):
    def __init__(self, key, rows):
        super().__init__(title="ApolloVNC: encrypted list of video sites")
        self.key, self.changed = key, False
        self.set_default_size(620, 460)
        self.set_border_width(12)
        self.set_position(Gtk.WindowPosition.CENTER)
        if os.path.exists(ICON):
            self.set_icon_from_file(ICON)
        self.connect("delete-event", self.on_close)
        self.connect("destroy", Gtk.main_quit)
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        self.add(box)
        box.add(label("In encrypted sessions, Get downloads pages of Tor Browser whose address contains one of "
                      "these texts. A double-click changes an address."))

        self.store = Gtk.ListStore(str, str)
        for r in rows:
            self.store.append([r[0], dict(TYPES)[r[1]]])
        self.view = Gtk.TreeView(model=self.store)
        self.view.get_selection().set_mode(Gtk.SelectionMode.MULTIPLE)
        cell = Gtk.CellRendererText(editable=True)
        cell.connect("edited", self.on_edited)
        col = Gtk.TreeViewColumn("Address", cell, text=0)
        col.set_expand(True)
        self.view.append_column(col)
        kinds = Gtk.ListStore(str)
        for _, name in TYPES:
            kinds.append([name])
        combo = Gtk.CellRendererCombo(editable=True, model=kinds, text_column=0, has_entry=False)
        combo.connect("edited", self.on_kind)
        self.view.append_column(Gtk.TreeViewColumn("Type", combo, text=1))
        scroll = Gtk.ScrolledWindow(vexpand=True, shadow_type=Gtk.ShadowType.IN)
        scroll.add(self.view)
        box.pack_start(scroll, True, True, 0)

        row = Gtk.Box(spacing=8)
        self.new = Gtk.Entry(hexpand=True, placeholder_text="https://www.example.org/video/")
        self.new.connect("activate", self.on_add)
        self.kind = Gtk.ComboBoxText()
        for _, name in TYPES:
            self.kind.append_text(name)
        self.kind.set_active(0)
        add = Gtk.Button(label="Add")
        add.connect("clicked", self.on_add)
        row.pack_start(self.new, True, True, 0)
        row.add(self.kind)
        row.add(add)
        box.add(row)
        self.error = label("")
        self.error.set_no_show_all(True)
        box.add(self.error)

        row = Gtk.Box(spacing=8)
        for text, func in (("Remove", self.on_remove), ("Import urls.lst", self.on_import),
                           ("Change passphrase...", self.on_passphrase)):
            b = Gtk.Button(label=text)
            b.connect("clicked", func)
            row.add(b)
        self.save = Gtk.Button(label="Save")
        self.save.get_style_context().add_class("suggested-action")
        self.save.connect("clicked", lambda *a: self.on_save())
        self.save.set_sensitive(False)
        row.pack_end(self.save, False, False, 0)
        box.add(row)
        self.show_all()

    def rows(self):
        kinds = {name: kind for kind, name in TYPES}
        return [(r[0], kinds[r[1]]) for r in self.store]

    def touch(self):
        self.changed = True
        self.save.set_sensitive(True)
        self.error.hide()

    def show_error(self, text):
        self.error.set_markup('<span foreground="#c00000"><b>' + GLib.markup_escape_text(text) + "</b></span>")
        self.error.show()

    def on_edited(self, _cell, path, text):
        text = text.strip()
        if text == self.store[path][0]:
            return
        problem = site_problem(text, self.rows())
        if problem:
            self.show_error(problem)
            return
        self.store[path][0] = text
        self.touch()

    def on_kind(self, _cell, path, text):
        if text in (name for _, name in TYPES) and text != self.store[path][1]:
            self.store[path][1] = text
            self.touch()

    def on_add(self, *_):
        text = self.new.get_text().strip()
        problem = site_problem(text, self.rows())
        if problem:
            self.show_error(problem)
            return
        it = self.store.append([text, self.kind.get_active_text()])
        self.view.scroll_to_cell(self.store.get_path(it))
        self.new.set_text("")
        self.touch()

    def on_remove(self, *_):
        model, paths = self.view.get_selection().get_selected_rows()
        for it in [model.get_iter(p) for p in paths]:
            model.remove(it)
        if paths:
            self.touch()

    def on_import(self, *_):
        have = [r[0] for r in self.rows()]
        new = [r for r in parse(read_plain_list()) if r[0] not in have]
        for url, kind in new:
            self.store.append([url, dict(TYPES)[kind]])
        if new:
            self.touch()
        else:
            self.show_error("All sites of urls.lst are already in the list.")

    def on_passphrase(self, *_):
        if PassphraseDialog(self, change=True).ask():
            message(self, Gtk.MessageType.INFO, "The passphrase was changed.")

    def on_save(self):
        problem = write_list(self.key, self.rows())
        if problem:
            self.show_error("The list could not be saved: " + problem)
            return False
        self.changed = False
        self.save.set_sensitive(False)
        return True

    def on_close(self, *_):
        if not self.changed:
            return False
        d = Gtk.MessageDialog(transient_for=self, modal=True, message_type=Gtk.MessageType.QUESTION,
                              text="Save the changes?", title="ApolloVNC")
        d.add_buttons("Don't save", Gtk.ResponseType.NO, "Cancel", Gtk.ResponseType.CANCEL, "Save", Gtk.ResponseType.YES)
        r = d.run()
        d.destroy()
        if r == Gtk.ResponseType.YES:
            return not self.on_save()
        return r != Gtk.ResponseType.NO


def edit():
    key = PassphraseDialog().ask()
    if not key:
        return
    path = vault_file("urls.enc")
    rows = []
    if os.path.exists(path):
        rc, out, err = tool("open", "urls", path, stdin=key + b"\n")
        if rc:
            # never overwrite a list that can't be read
            message(None, Gtk.MessageType.ERROR, "The encrypted list can't be opened: " +
                    ("it is damaged or belongs to another vault." if rc == WRONG else err) + "\n\n" + path)
            return
        rows = parse(out.decode(errors="replace"))
    Editor(key, rows)
    Gtk.main()


def main():
    signal.signal(signal.SIGINT, signal.SIG_DFL)
    args = sys.argv[1:]
    if args[:1] not in ([], ["unlock"], ["notice"]) or (args[:1] == ["notice"] and len(args) != 2):
        sys.exit(__doc__)
    if not Gtk.init_check()[0]:
        sys.exit("private-gui.py: no graphical desktop")
    if args[:1] == ["notice"]:
        message(None, Gtk.MessageType.INFO, args[1])
    elif args == ["unlock"]:
        # only the key may go to stdout (it is the pipe to the server)
        out = os.fdopen(os.dup(1), "wb")
        os.dup2(2, 1)
        key = PassphraseDialog().ask()
        if not key:
            sys.exit(1)
        out.write(key + b"\n")
        out.close()
    else:
        edit()


if __name__ == "__main__":
    main()
