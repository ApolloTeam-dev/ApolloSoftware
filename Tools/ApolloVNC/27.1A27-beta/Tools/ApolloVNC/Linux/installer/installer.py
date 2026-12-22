#!/usr/bin/env python3
"""Graphical installer for ApolloVNCServer (started by install-avnc-gui).

Job and Window are also used by uninstaller.py.

Does the same as install-avnc, except WiFi-over-Ethernet (WoE.sh install).
The steps that need root are in root-steps.sh, started once with pkexec (it
asks for the password in a window of the system). They run first: when the
user cancels there, nothing was changed.

--dry-run: only show what would be done.
"""
import glob
import os
import re
import shutil
import subprocess
import sys
import threading

import gi
gi.require_version("Gtk", "3.0")
from gi.repository import GLib, Gtk, Pango  # noqa: E402

HOME = os.path.expanduser("~")
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.dirname(HERE)              # the "Linux" folder of the release
TARGET = os.path.join(HOME, "ApolloVNCServer")
ICON = os.path.join(SOURCE, "icons", "ApolloVNCServerStart.png")
AUTOSTART_DIR = os.path.join(HOME, ".config", "autostart")
AUTOSTART = os.path.join(AUTOSTART_DIR, "ApolloVNCServer.desktop")
AUTOLOGIN = "/etc/lightdm/lightdm.conf.d/50-apollovnc-autologin.conf"      # as in root-steps.sh
PROGRAMS = ["avs", "ApolloVNCServer", "avs_stop.sh", "e4v", "WoE.sh", "tools/yt-dlp"]
NEEDED = PROGRAMS + ["urls.txt", "icons/ApolloVNCServerStart.png"]

ALLOWLIST = """\
# ApolloVNCServer: programs that ApolloVNCClient may start with PROGRAM=name
#
# One command line per line. PROGRAM=name must match a line exactly,
# anything else is refused. Lines starting with # are ignored.
# The line is run by the shell in the background (no & needed).
#
# Examples:
# firefox
# xterm
# mousepad
"""


class Failed(Exception):
    """A step failed; the text is shown to the user."""


def password_problem(pw, again):
    """Why the password can't be used, or None (rules as in install-avnc)."""
    if not 1 <= len(pw) <= 8:
        return "Please use 1 to 8 characters for password."
    if re.search(r"[^!-~]|[\"'@/:]", pw):
        return "Please don't use spaces, quotes, @, /, : or special letters (ä, é ...)."
    if pw != again:
        return "The two passwords are different."
    return None


def desktop_dir():
    """The desktop folder (its name depends on the language)."""
    try:
        d = subprocess.run(["xdg-user-dir", "DESKTOP"], capture_output=True, text=True).stdout.strip()
    except OSError:
        d = ""
    return d if d and os.path.realpath(d) != os.path.realpath(HOME) else os.path.join(HOME, "Desktop")


def terminal_command(program, *args):
    """The command that runs a program in a terminal window, or None."""
    for term, opts in (("mate-terminal", ["--title=ApolloVNCServer", "-x"]),
                       ("x-terminal-emulator", ["-e"]), ("qterminal", ["-e"]), ("xterm", ["-e"])):
        if shutil.which(term):
            return [term, *opts, program, *args]
    return None


def desktop_quote(arg):
    """An argument for Exec= of a .desktop file."""
    if re.fullmatch(r"[\w./=@:+,-]+", arg):
        return arg
    return '"' + re.sub(r'(["`$\\])', r"\\\1", arg).replace("\\", "\\\\").replace("%", "%%") + '"'


def other_autostart():
    """An autostart entry of the user's own that already starts avs."""
    for f in sorted(glob.glob(os.path.join(glob.escape(AUTOSTART_DIR), "*.desktop"))):
        if f == AUTOSTART:
            continue
        try:
            with open(f, encoding="utf-8", errors="replace") as fh:
                if re.search(r"^Exec=.*/avs( |$)", fh.read(), re.M):
                    return f
        except OSError:
            pass
    return None


def folder_problem(folder):
    """Why ApolloVNCServer can't be installed to this folder, or None."""
    if not os.path.isabs(folder):
        return "Please enter the whole path of the folder, starting with / or ~/."
    if re.search(r"[\"'`$\\%]|[^ -~\u00a0-\uffff]", folder):
        return "Please choose a folder without quotes, $, % or \\ in its name."
    real, source = os.path.realpath(folder), os.path.realpath(SOURCE)
    if real.startswith(source + "/"):
        return "Please choose a folder outside of the unpacked archive."
    parent = real                               # the part that exists already
    while not os.path.lexists(parent):
        parent = os.path.dirname(parent)
    if not os.path.isdir(parent):
        return parent + " is not a folder."
    if not os.access(parent, os.R_OK | os.W_OK | os.X_OK):
        return "You are not allowed to write to " + parent + "."
    if os.statvfs(parent).f_flag & os.ST_NOEXEC:
        return "Programs can't be started from this drive. Please choose another one."
    if foreign_folder(real):
        return "This folder contains other files. Please use a folder of its own, e.g. " + os.path.join(folder, "ApolloVNCServer")
    return None


def foreign_folder(folder):
    """An existing folder with files, but without ApolloVNCServer."""
    return (os.path.isdir(folder) and os.access(folder, os.R_OK) and bool(os.listdir(folder))
            and not os.path.exists(os.path.join(folder, "avs")))


def installed_folder():
    """The folder of the last installation, if it still exists."""
    try:
        with open(os.path.join(HOME, ".avnc", "install_pwd"), encoding="utf-8") as f:
            folder = f.read().strip()
    except (OSError, UnicodeDecodeError):
        return None
    return folder if os.path.exists(os.path.join(folder, "avs")) else None


def autologin_state():
    """(can be changed here, active, text for the checkbox)"""
    text = "Log in automatically when the PC starts"
    try:
        with open("/etc/X11/default-display-manager", encoding="utf-8") as f:
            manager = os.path.basename(f.read().strip())
    except OSError:
        manager = ""
    lightdm = shutil.which("lightdm") or shutil.which("lightdm", path="/usr/sbin")
    if manager != "lightdm" or not lightdm:
        return False, False, text + " (only possible with LightDM)"
    try:
        out = subprocess.run([lightdm, "--show-config"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             timeout=10).stdout.decode(errors="replace")
    except (OSError, subprocess.TimeoutExpired):
        out = ""
    m = re.search(r"^(?:[A-Z]+ +)?autologin-user=(.+)$", out, re.M)
    user = m.group(1).strip() if m else ""
    if user and not (user == GLib.get_user_name() and os.path.exists(AUTOLOGIN)):
        return False, True, f"Automatic login is already set up (user {user})"
    return True, bool(user), text


def server_running():
    return subprocess.run(["pgrep", "-u", str(os.getuid()), "-x", "avs"],
                          stdout=subprocess.DEVNULL).returncode == 0


def ip_addresses():
    try:
        out = subprocess.run(["hostname", "-I"], capture_output=True, text=True).stdout
    except OSError:
        out = ""
    return [a for a in out.split() if re.fullmatch(r"[\d.]+", a)]


def write_file(path, text, mode=0o644):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    os.chmod(path, mode)


class Job:
    """The work itself (no window code). step / log / warn: callbacks."""

    def __init__(self, dry, step, log, warn):
        self.dry, self.step, self.log, self.warn = dry, step, log, warn

    def root_steps(self, script, args, stdin=""):
        """The steps of a root script, started with pkexec."""
        cmd = ["/bin/bash", os.path.join(HERE, script), *args]
        cmd = cmd + ["--dry-run"] if self.dry else ["pkexec"] + cmd
        self.step("Waiting for the administrator password")
        try:
            p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        except OSError as e:
            raise Failed(f"Can't start {cmd[0]}: {e.strerror}.")
        try:
            p.stdin.write(stdin.encode())
            p.stdin.close()
        except BrokenPipeError:
            pass
        failed, done, started = None, False, False
        for raw in p.stdout:
            line = raw.decode(errors="replace").rstrip()
            if line.startswith("@@STEP "):
                started = True
                self.step(line[7:])
            elif line.startswith("@@WARN "):
                self.warn(line[7:])
            elif line.startswith("@@FAIL "):
                failed = line[7:]
            elif line == "@@DONE":
                done = True
            else:
                self.log(line)
        rc = p.wait()
        if failed:
            raise Failed(failed)
        if not started:
            raise Failed("The administrator password was not entered, or this user is not allowed "
                         "to do this. Nothing was changed.")
        if not done or rc:
            raise Failed(f"The system part stopped (code {rc}).")

    def write(self, path, text, mode=0o644):
        self.log("+ write " + path)
        if not self.dry:
            write_file(path, text, mode)

    def command(self, cmd, error, stdin="", timeout=None, mkdir=None):
        self.log("+ " + (" ".join(cmd) if len(cmd) < 8 else " ".join(cmd[:4]) + f" ... ({len(cmd) - 5} files) " + cmd[-1]))
        if self.dry:
            return
        try:
            if mkdir:
                os.makedirs(mkdir, exist_ok=True)
            r = subprocess.run(cmd, input=stdin.encode(), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
        except (OSError, subprocess.TimeoutExpired) as e:
            self.log(str(e))
            raise Failed(error)
        for line in r.stdout.decode(errors="replace").splitlines():
            self.log(line)
        if r.returncode:
            raise Failed(error)


class Install(Job):
    def __init__(self, password, folder, autostart, autologin, dry, step, log, warn):
        super().__init__(dry, step, log, warn)
        self.password, self.folder = password, folder
        self.autostart, self.autologin = autostart, autologin      # True, False, None = keep

    def run(self):
        login = [] if self.autologin is None else ["--autologin=" + ("on" if self.autologin else "off")]
        self.root_steps("root-steps.sh", login, self.password + "\n")
        self.copy_files()
        self.settings()
        self.vnc_password()
        self.update_ytdlp()
        self.launchers()

    def copy_files(self):
        self.step("Copying ApolloVNCServer to " + self.folder)
        if os.path.realpath(self.folder) != os.path.realpath(SOURCE):
            files = sorted(glob.glob(os.path.join(glob.escape(SOURCE), "*")))
            # --remove-destination: a running avs can't be overwritten, but
            # replaced. Other files in the folder stay.
            self.command(["cp", "-r", "--remove-destination", "--", *files, self.folder + "/"],
                         "The files could not be copied.", mkdir=self.folder)
        if not self.dry:
            for f in PROGRAMS:
                os.chmod(os.path.join(self.folder, f), 0o755)

    def settings(self):
        self.step("Writing the settings")
        self.write(os.path.join(HOME, ".avnc", "install_pwd"), self.folder + "\n")
        allow = os.path.join(HOME, ".config", "ApolloVNC", "programs")
        if not os.path.exists(allow):           # a reinstall keeps it
            self.write(allow, ALLOWLIST)

    def vnc_password(self):
        self.step("Setting the VNC password")
        self.command([os.path.join(self.folder, "avs"), "storepasswd"],
                     "The VNC password could not be stored.", stdin=self.password + "\n")

    def update_ytdlp(self):
        self.step("Updating yt-dlp (video downloads)")
        try:
            self.command([os.path.join(self.folder, "tools", "yt-dlp"), "-U"], "yt-dlp", timeout=180)
        except Failed:
            self.warn("yt-dlp could not be updated now (it tries again at each download).")

    def launchers(self):
        self.step("Creating the desktop icons")
        d, icons = desktop_dir(), os.path.join(self.folder, "icons")

        def entry(name, icon, *cmd):
            self.write(os.path.join(d, name + ".desktop"),
                       "[Desktop Entry]\nVersion=1.0\nType=Application\nTerminal=true\n"
                       f"Name={name}\nIcon={icons}/{icon}\nExec={' '.join(map(desktop_quote, cmd))}\n", 0o755)
        entry("ApolloVNCStart", "ApolloVNCServerStart.png", os.path.join(self.folder, "avs"), "pw")
        entry("ApolloVNCStop", "ApolloVNCServerStop.png", os.path.join(self.folder, "avs_stop.sh"))

        if self.autostart is None:
            self.log("The existing autostart entry is kept.")
        elif self.autostart:
            cmd = terminal_command(os.path.join(self.folder, "avs"), "pw")
            if not cmd:
                self.warn("No terminal program found: ApolloVNCServer does not start at login.")
                return
            self.write(AUTOSTART,
                       "[Desktop Entry]\nType=Application\nName=ApolloVNCServer\n"
                       "Comment=ApolloVNC server for the Vampire (created by install-avnc-gui)\n"
                       f"Icon={icons}/ApolloVNCServerStart.png\nExec={' '.join(map(desktop_quote, cmd))}\n"
                       "X-MATE-Autostart-Delay=5\nX-GNOME-Autostart-enabled=true\n")
        elif os.path.exists(AUTOSTART):
            self.log("+ remove " + AUTOSTART)
            if not self.dry:
                os.remove(AUTOSTART)


class Window(Gtk.Window):
    TITLE = "ApolloVNC installer"
    FAILED = "The installation was not finished"

    def __init__(self, dry):
        super().__init__(title=self.TITLE + (" (dry run: nothing is changed)" if dry else ""))
        self.dry, self.running, self.warnings, self.steps = dry, False, [], 0
        self.set_default_size(560, 420)
        self.set_border_width(16)
        self.set_position(Gtk.WindowPosition.CENTER)
        if os.path.exists(ICON):
            self.set_icon_from_file(ICON)
        self.connect("delete-event", lambda *a: self.running)      # not in the middle
        self.connect("destroy", Gtk.main_quit)
        self.stack = Gtk.Stack()
        self.add(self.stack)
        self.stack.add_named(self.setup_page(), "setup")
        self.stack.add_named(self.progress_page(), "progress")
        self.show_all()
        self.error.hide()
        self.close.hide()
        self.back.hide()
        self.start.hide()

    @staticmethod
    def label(text, markup=False):
        w = Gtk.Label(xalign=0, wrap=True, max_width_chars=64)
        w.set_markup(text) if markup else w.set_text(text)
        return w

    def header(self, title, text):
        texts = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6, valign=Gtk.Align.CENTER)
        texts.add(self.label("<big><b>" + title + "</b></big>", True))
        texts.add(self.label(text))
        head = Gtk.Box(spacing=14)
        if os.path.exists(ICON):
            head.add(Gtk.Image.new_from_file(ICON))
        head.pack_start(texts, True, True, 0)
        return head

    def setup_page(self):
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        box.add(self.header("Install ApolloVNCServer",
                            "Installs the needed packages, sets up the Samba share for the Amiga and "
                            "opens the firewall. You use it at your own risk."))
        grid = Gtk.Grid(column_spacing=10, row_spacing=6)
        self.pw, self.pw2 = Gtk.Entry(), Gtk.Entry()
        for row, (text, e) in enumerate((("ApolloVNC password:", self.pw), ("The same again:", self.pw2))):
            e.set_visibility(False)
            e.set_width_chars(16)
            e.connect("changed", lambda *a: self.error.hide())
            grid.attach(self.label(text), 0, row, 1, 1)
            grid.attach(e, 1, row, 1, 1)
        show = Gtk.CheckButton(label="Show")
        show.connect("toggled", lambda b: [e.set_visibility(b.get_active()) for e in (self.pw, self.pw2)])
        grid.attach(show, 2, 0, 1, 1)
        box.add(grid)
        box.add(self.label("A new password for the Amiga, 1 to 8 characters: for the VNC connection and "
                           "the Samba share. It is not your Linux password."))
        self.in_home = Gtk.RadioButton.new_with_label(None, "Install to " + TARGET + " (recommended)")
        self.in_home.get_child().set_ellipsize(Pango.EllipsizeMode.MIDDLE)
        box.add(self.in_home)
        self.custom = Gtk.RadioButton.new_with_label_from_widget(self.in_home, "Other folder:")
        self.path = Gtk.Entry(hexpand=True)
        self.browse = Gtk.Button(label="Browse...")
        self.browse.connect("clicked", self.on_browse)
        self.path.connect("changed", lambda *a: self.error.hide())
        self.path.connect("activate", self.on_install)
        row = Gtk.Box(spacing=8)
        row.add(self.custom)
        row.pack_start(self.path, True, True, 0)
        row.add(self.browse)
        box.add(row)
        self.custom.connect("toggled", self.on_custom)
        last = installed_folder()               # a reinstall goes to the same folder
        if last and os.path.realpath(last) != os.path.realpath(TARGET):
            self.path.set_text(last)
            self.custom.set_active(True)
        self.on_custom()
        self.other = other_autostart()
        self.auto = Gtk.CheckButton(label="Start ApolloVNCServer when I log in")
        self.auto.set_active(bool(self.other) or os.path.exists(AUTOSTART))
        if self.other:
            self.auto.set_sensitive(False)
            self.auto.set_label("ApolloVNCServer already starts at login (" + os.path.basename(self.other) + ")")
        box.add(self.auto)
        self.login_ours, self.login_was, text = autologin_state()
        self.login = Gtk.CheckButton(label=text)
        self.login.set_active(self.login_was)
        self.login.set_sensitive(self.login_ours)
        box.add(self.login)
        self.login_note = self.label("Anyone who switches on this PC then gets into your account without a password. "
                                     "The system may still ask for the password of the keyring.")
        self.login_note.set_margin_start(26)
        self.login_note.set_no_show_all(True)
        self.login.connect("toggled", self.on_login)
        self.on_login()
        box.add(self.login_note)
        self.error = self.label("")
        box.add(self.error)
        if os.environ.get("XDG_SESSION_TYPE") == "wayland":
            box.add(self.label("<b>Note:</b> this is a Wayland session. ApolloVNCServer needs X11 (Xorg): "
                               "choose it at the login screen.", True))
        button = Gtk.Button(label="Install")
        button.get_style_context().add_class("suggested-action")
        button.set_halign(Gtk.Align.END)
        button.connect("clicked", self.on_install)
        self.pw2.connect("activate", self.on_install)
        box.pack_end(button, False, False, 0)
        return box

    def progress_page(self):
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        self.status = self.label("")
        self.status.set_selectable(True)
        self.status.set_can_focus(False)
        box.add(self.status)
        self.bar = Gtk.ProgressBar()
        box.add(self.bar)
        self.details = Gtk.Expander(label="Details")
        self.text = Gtk.TextView(editable=False, monospace=True, cursor_visible=False, wrap_mode=Gtk.WrapMode.CHAR)
        self.end = self.text.get_buffer().create_mark("end", self.text.get_buffer().get_end_iter(), False)
        scroll = Gtk.ScrolledWindow(vexpand=True, min_content_height=200)
        scroll.add(self.text)
        self.details.add(scroll)
        box.pack_start(self.details, True, True, 0)
        row = Gtk.Box(spacing=8, halign=Gtk.Align.END)
        self.back, self.start, self.close = (Gtk.Button(label=t) for t in ("Back", "Start ApolloVNCServer", "Close"))
        self.back.connect("clicked", lambda *a: self.stack.set_visible_child_name("setup"))
        self.start.connect("clicked", self.on_start)
        self.close.connect("clicked", lambda *a: self.destroy())
        for b in (self.back, self.start, self.close):
            row.add(b)
        box.pack_end(row, False, False, 0)
        return box

    def on_custom(self, *_):
        for w in (self.path, self.browse):
            w.set_sensitive(self.custom.get_active())
        if hasattr(self, "error"):
            self.error.hide()

    def on_login(self, *_):
        self.login_note.set_visible(self.login_ours and self.login.get_active())

    def on_browse(self, *_):
        d = Gtk.FileChooserDialog(title="Folder for ApolloVNCServer", transient_for=self,
                                  action=Gtk.FileChooserAction.SELECT_FOLDER)
        d.add_buttons("Cancel", Gtk.ResponseType.CANCEL, "Select", Gtk.ResponseType.OK)
        now = os.path.expanduser(self.path.get_text().strip())
        d.set_current_folder(now if os.path.isdir(now) else HOME)
        if d.run() == Gtk.ResponseType.OK and d.get_filename():
            folder = d.get_filename()
            # not between the user's own files: a folder of its own
            self.path.set_text(os.path.join(folder, "ApolloVNCServer") if foreign_folder(folder) else folder)
        d.destroy()

    def on_install(self, *_):
        if self.running:
            return
        folder = TARGET
        if self.custom.get_active():
            folder = os.path.expanduser(self.path.get_text().strip())
            folder = os.path.normpath(folder) if folder else ""
        problem = password_problem(self.pw.get_text(), self.pw2.get_text())
        missing = [f for f in NEEDED if not os.path.exists(os.path.join(SOURCE, f))]
        if not problem and self.custom.get_active():
            problem = folder_problem(folder)
        if missing:
            problem = "Files are missing (" + ", ".join(missing[:3]) + " ...): start the installer from the Linux folder of ApolloVNC."
        if problem:
            self.show_error(problem)
            return
        # only when it was or shall be on: None doesn't touch it
        want = self.login.get_active()
        autologin = want if self.login_ours and (want or self.login_was) else None
        self.start_job(13 + (autologin is not None), lambda *callbacks: Install(
            self.pw.get_text(), folder, None if self.other else self.auto.get_active(), autologin, self.dry, *callbacks),
            lambda job: self.installed(folder, autologin))

    def show_error(self, problem):
        self.error.set_markup('<span foreground="#c00000"><b>' + GLib.markup_escape_text(problem) + "</b></span>")
        self.error.show()

    def start_job(self, total, make_job, done):
        """Run a Job in a thread and show it; done(job) when it went well."""
        if self.running:
            return
        self.running, self.warnings, self.steps, self.total = True, [], 0, total
        self.text.get_buffer().set_text("")
        for b in (self.back, self.start, self.close):
            b.hide()
        self.bar.set_fraction(0)
        self.bar.show()
        self.stack.set_visible_child_name("progress")

        def ui(f):      # the work runs in a thread, GTK only in the main one
            return lambda *a: GLib.idle_add(lambda: f(*a) and False)
        job = make_job(ui(self.show_step), ui(self.add_log), ui(self.add_warning))

        def work():
            try:
                job.run()
                error = None
            except Failed as e:
                error = str(e)
            except Exception as e:                  # e.g. disk full: show it, don't hang
                error = f"{type(e).__name__}: {e}"
            GLib.idle_add(self.finished, error, done, job)
        threading.Thread(target=work, daemon=True).start()

    def show_step(self, text):
        self.steps += 1
        self.bar.set_fraction(min(self.steps / self.total, 0.98))
        self.status.set_markup("<b>" + GLib.markup_escape_text(text + " ...") + "</b>")
        self.add_log("== " + text)

    def add_log(self, line):
        buf = self.text.get_buffer()
        buf.insert(buf.get_end_iter(), line + "\n")
        self.text.scroll_to_mark(self.end, 0, False, 0, 0)

    def add_warning(self, text):
        self.warnings.append(text)
        self.add_log("WARNING: " + text)

    def finished(self, error, done, job):
        self.running = False
        self.close.show()
        if error:
            self.status.set_markup("<big><b>" + self.FAILED + "</b></big>\n\n" + GLib.markup_escape_text(error))
            self.add_log("ERROR: " + error)
            self.back.show()
            return False
        self.bar.set_fraction(1)
        done(job)
        return False

    def warning_text(self):
        return "".join("<b>Note:</b> " + GLib.markup_escape_text(w) + "\n" for w in self.warnings) + ("\n" if self.warnings else "")

    def installed(self, folder, autologin):
        esc = GLib.markup_escape_text
        self.pw.set_text("")
        self.pw2.set_text("")
        self.folder = folder
        running = server_running()
        text = "<big><b>" + ("Dry run finished, nothing was changed" if self.dry else "ApolloVNCServer is installed") + "</b></big>\n\n"
        text += self.warning_text()
        text += ("For ApolloVNCConnect on the Amiga (Scan, Use, Create):\n"
                 f"    Address of this PC:  <b>{esc(', '.join(ip_addresses()) or 'not connected')}</b>\n"
                 f"    Samba user:  <b>{esc(GLib.get_user_name())}</b>\n"
                 "    Password:  the ApolloVNC password you just chose (VNC and Samba)\n\n")
        text += ("ApolloVNCServer is running: stop and start it again to use the new version."
                 if running else "Start the server here or with the icon ApolloVNCStart on the desktop.")
        if autologin and not any("automatic login" in w for w in self.warnings):
            text += "\n\nThe automatic login works from the next start of the PC."
        text += "\n\nWiFi-over-Ethernet is not set up here. If you need it, run in a terminal:\n" + esc(f"cd '{folder}' && ./WoE.sh install")
        self.status.set_markup(text)
        self.start.set_visible(not running and not self.dry)

    def on_start(self, *_):
        cmd = terminal_command(os.path.join(self.folder, "avs"), "pw")
        if cmd:
            subprocess.Popen(cmd, cwd=self.folder, start_new_session=True)
            self.start.hide()


def main(window=Window):
    if os.getuid() == 0:
        sys.exit("Please start this program as your normal user, not as root.")
    if not Gtk.init_check()[0]:
        sys.exit("No graphical desktop found. Please use install-avnc.")
    window("--dry-run" in sys.argv[1:])
    Gtk.main()


if __name__ == "__main__":
    main()
