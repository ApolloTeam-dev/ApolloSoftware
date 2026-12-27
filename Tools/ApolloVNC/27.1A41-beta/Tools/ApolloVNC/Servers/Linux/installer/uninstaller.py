#!/usr/bin/env python3
"""Graphical uninstaller for ApolloVNCServer (install-avnc-gui --uninstall).

Removes what install-avnc-gui, install-avnc and WoE.sh have created: only the
parts the user ticks (e.g. just the automatic login), or everything. In the
program folder only the files listed in files.txt (made by build_release)
are deleted, everything else in it stays. The root steps (uninstall-root.sh,
only started when needed) run first: when the user cancels there, nothing was
changed.

--dry-run: only show what would be done.
"""
import os
import re
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode = True      # no __pycache__ in the program folder
from installer import (AUTOLOCK, AUTOLOGIN, AUTOSTART, HERE, HOME, Failed, GLib, Gtk, Job, Window,  # noqa: E402
                       autologin_state, desktop_dir, installed_folder, main, other_autostart, server_running)

INSTALL_PWD = os.path.join(HOME, ".avnc", "install_pwd")
VNC_PASSWORD = os.path.join(HOME, ".vnc", "passwd")
ALLOWLIST = os.path.join(HOME, ".config", "ApolloVNC", "programs")
CREATED = ["avs.log"]                                           # by the server itself
ICONS = ["ApolloVNCStart", "ApolloVNCStop", "ApolloVNCPrivate"]
WOE_ICON = "ApolloWoE"
WOE = "/usr/local/sbin/WoE_run"
SUDOERS = f"/etc/sudoers.d/apollovnc-{os.getuid()}"


def program_files():
    """The files of ApolloVNCServer, relative to its folder."""
    try:
        with open(os.path.join(HERE, "files.txt"), encoding="utf-8") as f:
            names = f.read().splitlines()
    except OSError:
        return []
    return [n for n in names if n and not os.path.isabs(n) and ".." not in n.split("/")]


def other_shares():
    """Does this PC share anything else with Samba (except the defaults)?"""
    try:
        with open("/etc/samba/smb.conf", encoding="utf-8", errors="replace") as f:
            names = re.findall(r"^\s*\[\s*(.*?)\s*\]", f.read(), re.M)
    except OSError:
        return False
    return any(n.lower() not in ("global", "homes", "printers", "print$", "apollovnc") for n in names)


def own_autologin():
    """Did the graphical installer set up the automatic login of this user?"""
    try:
        with open(AUTOLOGIN, encoding="utf-8") as f:
            return "autologin-user=" + GLib.get_user_name() in f.read().splitlines()
    except OSError:
        return False


def server_pids():
    out = subprocess.run(["pgrep", "-u", str(os.getuid()), "-x", "avs|ApolloVNCServer|x11vnc"],
                         capture_output=True, text=True).stdout
    return [int(p) for p in out.split()]


class Uninstall(Job):
    """parts: what to remove, a set of autologin, lock, autostart, woe, sudo-rights,
    server; with server also samba-login and settings."""

    ROOT_PARTS = ("autologin", "server", "samba-login", "sudo-rights", "woe")

    def __init__(self, folder, parts, dry, step, log, warn):
        super().__init__(dry, step, log, warn)
        self.folder, self.parts, self.kept = folder, parts, []

    def run(self):
        root = ["--" + p for p in self.ROOT_PARTS if p in self.parts]
        if root:                            # else no administrator password needed
            self.root_steps("uninstall-root.sh", root)
        if "server" in self.parts:
            self.stop_server()
        if "autostart" in self.parts:
            self.step("Removing the autostart entry")
            self.remove(AUTOSTART)
        if "lock" in self.parts:
            self.step("Removing the screen lock")
            self.remove(AUTOLOCK)
        if self.parts & {"server", "woe"}:
            self.launchers()
        if "server" in self.parts:
            self.program()
            self.user_settings()

    def stop_server(self):
        self.step("Stopping ApolloVNCServer")
        for sig in (signal.SIGTERM, signal.SIGKILL):
            pids = server_pids()
            for pid in pids:
                self.log(f"+ stop process {pid}")
                if not self.dry:
                    try:
                        os.kill(pid, sig)
                    except ProcessLookupError:
                        pass
            for _ in range(20):
                if self.dry or not server_pids():
                    return
                time.sleep(0.1)

    def launchers(self):
        self.step("Removing the desktop icons")
        for d in dict.fromkeys((desktop_dir(), os.path.join(HOME, "Desktop"))):
            # without the program folder the WoE icon doesn't work either
            for name in (ICONS if "server" in self.parts else []) + [WOE_ICON]:
                self.remove(os.path.join(d, name + ".desktop"))
        other = other_autostart() if "server" in self.parts else None
        if other:
            self.warn("Your own autostart entry for ApolloVNCServer was kept: " + other)

    def program(self):
        self.step("Removing the program files")
        if not self.folder:
            self.log("The program folder was not found.")
            return
        top = os.path.realpath(self.folder)
        folders = {top}
        for name in program_files() + CREATED:
            path = os.path.join(top, name)
            parent = os.path.dirname(path)
            if os.path.realpath(parent) != parent:      # a link to another place
                continue
            self.remove(path)
            while len(parent) > len(top):
                folders.add(parent)
                parent = os.path.dirname(parent)
        if self.dry:
            return
        for d in sorted(folders, key=len, reverse=True):
            self.remove_empty(d)
        if os.path.isdir(top):
            self.kept = sorted(os.listdir(top))

    def user_settings(self):
        self.step("Removing the settings")
        self.remove(INSTALL_PWD)
        for f in ("ytdlp-tor-update", "urls-full-added"):
            self.remove(os.path.join(os.path.dirname(INSTALL_PWD), f))
        self.remove_empty(os.path.dirname(INSTALL_PWD))
        if "settings" in self.parts:
            for f in (VNC_PASSWORD, ALLOWLIST):
                self.remove(f)
                self.remove_empty(os.path.dirname(f))

    def remove(self, path):
        if not os.path.lexists(path) or (os.path.isdir(path) and not os.path.islink(path)):
            return
        self.log("+ delete " + path)
        if not self.dry:
            try:
                os.remove(path)
            except OSError as e:
                self.warn(f"{path} could not be deleted ({e.strerror}).")

    def remove_empty(self, folder):
        if not self.dry:
            try:
                os.rmdir(folder)
                self.log("+ delete " + folder)
            except OSError:
                pass                                    # not empty: stays


class UninstallWindow(Window):
    TITLE = "ApolloVNC uninstaller"
    FAILED = "ApolloVNCServer was not removed completely"

    def setup_page(self):
        self.folder, self.checks = installed_folder(), {}
        user = GLib.get_user_name()
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        box.add(self.header("Uninstall ApolloVNCServer", "Choose what you want to remove. Everything else stays as it is."))

        # the parts that can be removed alone
        if own_autologin():
            self.check(box, "autologin", "Automatic login of " + user)
        else:
            by_hand = autologin_state()[1]
            self.check(box, "autologin", "Automatic login (" + (
                "not set up by the installer: change it in /etc/lightdm" if by_hand else "not set up") + ")", False)
        if os.path.exists(AUTOLOCK):
            self.check(box, "lock", "Screen lock after the automatic login")
        other = other_autostart()
        if os.path.exists(AUTOSTART):
            self.check(box, "autostart", "Automatic start of ApolloVNCServer at login")
        else:
            self.check(box, "autostart", "Automatic start at login (" + (
                "your own entry " + os.path.basename(other) + ": change it in Startup Applications" if other else "not set up") + ")", False)
        if os.path.exists(WOE):
            self.check(box, "woe", "WiFi-over-Ethernet")
        # an unreadable /etc/sudoers.d: we can't know
        if os.path.exists(SUDOERS) or not os.access(os.path.dirname(SUDOERS), os.X_OK):
            self.check(box, "sudo-rights", "Sudo rights that install-avnc gave to " + user)
        self.check(box, "server", "ApolloVNCServer")

        self.more = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8, margin_start=26)
        self.more.add(self.label("The program with its desktop icons, the Samba share for the Amiga and the firewall rules.\n"
                                 "Folder:  " + (self.folder or "not found (the other parts can still be removed)") +
                                 ("\nIt is running and will be stopped." if server_running() else "")))
        shares = other_shares()
        self.check(self.more, "samba-login", "Also the Samba password of " + user +
                   (" (this PC has other shares that may need it)" if shares else ""))
        self.checks["samba-login"].set_active(not shares)
        self.check(self.more, "settings", "Also my settings (ApolloVNC password, list of allowed programs)")
        self.more.add(self.label("Kept: other files in this folder, your downloads, the encrypted videos with their "
                                 "key and list (~/.config/ApolloVNC) and the installed packages (samba, x11vnc, ffmpeg ...)."))
        box.add(self.more)

        self.error = self.label("")
        box.add(self.error)
        self.button = Gtk.Button(label="Remove", halign=Gtk.Align.END)
        self.button.get_style_context().add_class("destructive-action")
        self.button.connect("clicked", self.on_uninstall)
        box.pack_end(self.button, False, False, 0)
        self.checks["server"].connect("toggled", self.on_server)
        for b in self.checks.values():
            b.connect("toggled", self.update)
        self.update()
        return box

    def check(self, box, part, text, possible=True):
        b = Gtk.CheckButton(label=text, sensitive=possible)
        b.get_child().set_line_wrap(True)
        b.get_child().set_width_chars(min(len(text), 56))      # else the window gets too high
        b.get_child().set_xalign(0)
        b.possible = possible
        self.checks[part] = b
        box.add(b)

    def on_server(self, *_):
        """The whole server: usually with everything around it."""
        on = self.checks["server"].get_active()
        for part in ("autologin", "lock", "autostart", "woe"):
            b = self.checks.get(part)
            if b and b.possible:
                b.set_active(on)
        # they can't start any more without the program
        for part in ("autostart", "lock"):
            b = self.checks.get(part)
            if b:
                b.set_sensitive(b.possible and not on)

    def chosen(self):
        parts = {p for p, b in self.checks.items() if b.get_active()}
        return parts if "server" in parts else parts - {"samba-login", "settings"}

    def update(self, *_):
        self.more.set_sensitive(self.checks["server"].get_active())
        self.button.set_sensitive(bool(self.chosen()))

    def on_uninstall(self, *_):
        parts = self.chosen()
        if "server" in parts and self.folder and not program_files():
            self.show_error("The list installer/files.txt is missing: start the uninstaller from the Linux folder of ApolloVNC.")
            return
        steps = 1 + len(parts) + (5 if "server" in parts else 0)
        self.start_job(steps, lambda *callbacks: Uninstall(self.folder, parts, self.dry, *callbacks), self.uninstalled)

    def uninstalled(self, job):
        esc = GLib.markup_escape_text
        if self.dry:
            title = "Dry run finished, nothing was changed"
        else:
            title = "ApolloVNCServer is removed" if "server" in job.parts else "Done"
        text = "<big><b>" + title + "</b></big>\n\n" + self.warning_text()
        names = (("autologin", "Automatic login"), ("lock", "Screen lock"), ("autostart", "Automatic start at login"), ("woe", "WiFi-over-Ethernet"),
                 ("sudo-rights", "Sudo rights"), ("server", "ApolloVNCServer"), ("samba-login", "Samba password"),
                 ("settings", "Settings"))
        text += ("Would be removed:  " if self.dry else "Chosen:  " if self.warnings else "Removed:  ") + ", ".join(n for p, n in names if p in job.parts) + "\n\n"
        if job.kept:
            kept = ", ".join(job.kept[:6]) + (" ..." if len(job.kept) > 6 else "")
            text += f"These files are not part of ApolloVNC and were kept in {esc(self.folder)}:\n{esc(kept)}\n\n"
        if "server" in job.parts:
            text += "The installed packages were kept. Thank you for using ApolloVNC!"
        else:
            text += "ApolloVNCServer itself stays installed."
        self.status.set_markup(text)


if __name__ == "__main__":
    main(UninstallWindow)
