/*
 * geturl - "Get" button of ApolloVNCClient (Linux only)
 *
 * Copies the url of the browser on the server, as the user would do it:
 * Ctrl+L (address bar), Ctrl+C (copy), Esc. The keys are sent with the
 * XTEST extension of the X server (as x11vnc does); libXtst is loaded at
 * run time, so building needs no libxtst-dev.
 *
 * Safety: keys are only sent to a browser window (WM_CLASS, exact list), never
 * to whatever window happens to be active (Ctrl+C in a terminal would stop
 * the running program). Tor Browser is never used (see is_tor_browser).
 * If the active window is not a browser, the topmost browser window is
 * activated first.
 *
 * To tell a fresh url from an old clipboard, a marker text is put into the
 * clipboard first; if the browser does not replace it, the old clipboard
 * is restored.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <unistd.h>
#include <dlfcn.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>

#include "clip.h"
#include "geturl.h"

extern struct ClipText GlobalClip;		/* clip.c */
extern uint16_t OPTION_verbose;

/* WM_CLASS class names (exact, case ignored) of the browsers we send keys to
 * => Tor Browser (class "Tor Browser") and other privacy browsers are not in
 *    the list on purpose: the url would be downloaded outside of Tor */
static const char *browsers[] = {
	"firefox", "firefox-esr", "firefox-nightly", "librewolf", "waterfox", "palemoon", "pale moon", "seamonkey",
	"chromium", "chromium-browser", "google-chrome", "google-chrome-stable", "google-chrome-beta",
	"brave-browser", "vivaldi", "vivaldi-stable", "opera", "epiphany", "org.gnome.epiphany", "falkon", "midori",
	NULL
};

typedef int (*fake_key_fn)(Display*, unsigned int, Bool, unsigned long);
static fake_key_fn fake_key;

static int load_xtest(void)
{
	void *h;
	if (fake_key) return 1;
	if (!(h = dlopen("libXtst.so.6", RTLD_NOW))) return 0;
	fake_key = (fake_key_fn)dlsym(h, "XTestFakeKeyEvent");
	return fake_key != NULL;
}

static Window get_window_prop(Display *d, Window w, const char *name)
{
	Atom type;
	int format;
	unsigned long n, after;
	unsigned char *data = NULL;
	Window r = None;

	if (XGetWindowProperty(d, w, XInternAtom(d, name, False), 0, 1, False, XA_WINDOW,
	                       &type, &format, &n, &after, &data) == Success && data)
	{
		if (n == 1 && format == 32) r = *(Window*)data;
		XFree(data);
	}
	return r;
}

static int in_browser_list(const char *s, size_t len)
{
	int i;
	for (i = 0; browsers[i]; i++)
		if (strlen(browsers[i]) == len && !strncasecmp(s, browsers[i], len)) return 1;
	return 0;
}

/* snap packages (Ubuntu) use "<snap>_<app>", e.g. "firefox_firefox":
 * both parts must be in the list */
static int class_is_browser(const char *s)
{
	const char *u;
	if (!s) return 0;
	if (in_browser_list(s, strlen(s))) return 1;
	return (u = strchr(s, '_')) && in_browser_list(s, u - s) && in_browser_list(u + 1, strlen(u + 1));
}

/* Tor Browser? (older versions report the class "Firefox")
 * => look at the program of the window (_NET_WM_PID): the Tor Browser bundle
 *    runs Browser/firefox.real (folder tor-browser by default)
 * (not the title: a normal browser can show a page about Tor Browser) */
static int is_tor_browser(Display *d, Window w)
{
	Atom type;
	int format, tor = 0;
	unsigned long n, after;
	unsigned char *data = NULL;

	if (XGetWindowProperty(d, w, XInternAtom(d, "_NET_WM_PID", False), 0, 1, False, XA_CARDINAL,
	                       &type, &format, &n, &after, &data) == Success && data)
	{
		if (n == 1 && format == 32)
		{
			char link[64], exe[1024];
			ssize_t l;
			snprintf(link, sizeof(link), "/proc/%lu/exe", *(unsigned long*)data);
			if ((l = readlink(link, exe, sizeof(exe) - 1)) > 0)
			{
				exe[l] = 0;
				for (l = 0; exe[l]; l++) exe[l] = tolower((unsigned char)exe[l]);
				if (strstr(exe, "tor-browser") || strstr(exe, "torbrowser") || strstr(exe, "tor browser") ||
				    strstr(exe, "/firefox.real")) tor = 1;
			}
		}
		XFree(data);
	}
	return tor;
}

static int is_browser(Display *d, Window w)
{
	XClassHint ch;
	int r;
	if (w == None || !XGetClassHint(d, w, &ch)) return 0;
	r = class_is_browser(ch.res_class);
	if (ch.res_name) XFree(ch.res_name);
	if (ch.res_class) XFree(ch.res_class);
	return r && !is_tor_browser(d, w);
}

/* topmost browser window (stacking order: bottom to top) */
static Window topmost_browser(Display *d)
{
	Atom type;
	int format;
	unsigned long n, after, i;
	unsigned char *data = NULL;
	Window r = None;

	if (XGetWindowProperty(d, DefaultRootWindow(d), XInternAtom(d, "_NET_CLIENT_LIST_STACKING", False),
	                       0, 4096, False, XA_WINDOW, &type, &format, &n, &after, &data) == Success && data)
	{
		Window *list = (Window*)data;
		for (i = n; i > 0 && r == None; i--)
			if (is_browser(d, list[i - 1])) r = list[i - 1];
		XFree(data);
	}
	return r;
}

static void activate(Display *d, Window w)
{
	XEvent e;
	memset(&e, 0, sizeof(e));
	e.xclient.type = ClientMessage;
	e.xclient.window = w;
	e.xclient.message_type = XInternAtom(d, "_NET_ACTIVE_WINDOW", False);
	e.xclient.format = 32;
	e.xclient.data.l[0] = 2;			/* source: pager (no focus stealing prevention) */
	e.xclient.data.l[1] = CurrentTime;
	XSendEvent(d, DefaultRootWindow(d), False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
	XFlush(d);
}

/* press (and release) a key, with Ctrl if ctrl != 0 */
static void key(Display *d, KeySym ks, int ctrl)
{
	KeyCode kc = XKeysymToKeycode(d, ks);
	KeyCode kctrl = XKeysymToKeycode(d, XK_Control_L);
	if (!kc) return;
	if (ctrl) fake_key(d, kctrl, True, 0);
	fake_key(d, kc, True, 0);
	fake_key(d, kc, False, 0);
	if (ctrl) fake_key(d, kctrl, False, 0);
	XFlush(d);
	usleep(60000);
}

int FetchBrowserURL(Display *d, int after_click, char *url, size_t len)
{
	static const char marker[] = "ApolloVNC: waiting for the url of the browser";
	Window target, active;
	char *saved;
	int i, ok = 0;

	if (!load_xtest())
	{
		printf("Get: libXtst.so.6 (XTEST) not found - can't send keys to the browser\n");
		return 0;
	}

	if (after_click)
	{
		/* fullscreen corner: the click also reached Linux (panel, menu, ...)
		 * => let it settle, then close what it may have opened */
		usleep(300000);
		key(d, XK_Escape, 0);
	}

	/* browser: the active window if it is one, else the topmost one */
	active = get_window_prop(d, DefaultRootWindow(d), "_NET_ACTIVE_WINDOW");
	target = is_browser(d, active) ? active : topmost_browser(d);
	if (target == None)
	{
		printf("Get: no browser window found\n");
		return 0;
	}
	if (target != active)
	{
		activate(d, target);
		for (i = 0; i < 20 && get_window_prop(d, DefaultRootWindow(d), "_NET_ACTIVE_WINDOW") != target; i++)
			usleep(50000);
		if (get_window_prop(d, DefaultRootWindow(d), "_NET_ACTIVE_WINDOW") != target)
		{
			printf("Get: could not activate the browser window\n");
			return 0;
		}
		usleep(150000);
	}

	/* marker into the clipboard: a fresh url replaces it */
	saved = strdup(GlobalClip.text ? GlobalClip.text : "");
	CopyText2Clipboard((char*)marker);
	GlobalClip.size = strlen(marker) + 1;
	SetClipType(CLIP_EMPTY);			/* also clears "from the Vampire" */

	key(d, XK_l, 1);					/* address bar, url selected */
	key(d, XK_c, 1);					/* copy */
	key(d, XK_Escape, 0);				/* leave the address bar's popup */

	for (i = 0; i < 20 && !ok; i++)		/* up to 2 s */
	{
		struct ClipText *ct = GetClipText(d);
		if (ct && ct->text && strcmp(ct->text, marker))
		{
			snprintf(url, len, "%s", ct->text);
			url[strcspn(url, "\r\n")] = 0;
			ok = 1;
		}
		else usleep(100000);
	}

	if (!ok)
	{
		printf("Get: the browser did not copy its url\n");
		CopyText2Clipboard(saved ? saved : "");		/* the old clipboard again */
		if (saved) GlobalClip.size = strlen(saved) + 1;
	}
	else if (OPTION_verbose >= 1) printf("Get: %s\n", url);

	free(saved);
	return ok;
}
