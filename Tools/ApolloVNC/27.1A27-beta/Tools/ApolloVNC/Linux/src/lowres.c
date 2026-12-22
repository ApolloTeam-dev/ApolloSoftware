/* lowres.c - a lower resolution while an Amiga is connected (Linux only)
 *
 * A Linux desktop of 1920x1080 or more is large for a Vampire (more data per
 * frame, and in PIP larger than most Workbench screens). At its start the
 * server asks (in its terminal, only then) whether it should switch the
 * monitor to 1280x720 (or the largest mode up to that) while an Amiga is
 * connected. The old mode is set again when the session ends, when the
 * server is stopped (Ctrl-C, avs_stop.sh) and when no client comes back
 * after the switch.
 *
 * Option lowres=ask (default) | lowres=no | lowres=yes | lowres=WxH
 *
 * The switch itself: when a client connects, the server switches with
 * xrandr and restarts without an answer (as after a resolution change): the
 * client tries again, and the next session runs with the new size.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <poll.h>
#include <sys/select.h>
#include "lowres.h"

#define LOWRES_ASK_SECS		20		/* the question waits that long, then "no" */
#define LOWRES_MIN_W		1920	/* asked from 1920x1080 on */
#define LOWRES_MIN_H		1080

static char output[64];				/* xrandr output, e.g. HDMI-1 */
static char orig_mode[32];			/* e.g. 1920x1080 */
static char orig_rate[16];			/* e.g. 60.00 */
static char low_mode[32];			/* the mode for the Amiga ("" = off) */
static volatile int switched;		/* low_mode is set now */
static int pending;					/* switched, the client has not come back yet */

/* the connected output, its current mode and rate, and the best mode up to
 * want_w x want_h (exactly that size if it exists). Returns 0 if xrandr
 * does not help (missing, several outputs, no smaller mode) */
static int read_xrandr(int want_w, int want_h, int *cur_w, int *cur_h)
{
	FILE *p = popen("xrandr --query 2>/dev/null", "r");
	char line[512], out[64] = "", mode[32], best[32] = "";
	int in_output = 0, outputs = 0, w, h, bw = 0, bh = 0;

	if (!p) return 0;
	*cur_w = *cur_h = 0;
	while (fgets(line, sizeof(line), p))
	{
		if (line[0] != ' ')
		{
			/* "HDMI-1 connected primary 1920x1080+0+0 ..." */
			in_output = 0;
			if (sscanf(line, "%63s", out) == 1 && strstr(line, " connected"))
			{
				outputs++;
				in_output = 1;
				snprintf(output, sizeof(output), "%s", out);
			}
			continue;
		}
		if (!in_output) continue;
		/* "   1920x1080     60.00*+  50.00    59.94" */
		if (sscanf(line, " %31s", mode) != 1 || sscanf(mode, "%dx%d", &w, &h) != 2) continue;
		{
			char *star = strchr(line, '*');
			if (star && !*cur_w)
			{
				char *s = star;
				while (s > line && s[-1] != ' ') s--;
				snprintf(orig_mode, sizeof(orig_mode), "%s", mode);
				snprintf(orig_rate, sizeof(orig_rate), "%.*s", (int)(star - s), s);
				*cur_w = w;
				*cur_h = h;
			}
		}
		/* the largest mode up to want (an exact match wins) */
		if (w <= want_w && h <= want_h && (w * h > bw * bh || (w == want_w && h == want_h)))
		{
			if (bw == want_w && bh == want_h) continue;
			bw = w;
			bh = h;
			snprintf(best, sizeof(best), "%s", mode);
		}
	}
	pclose(p);
	if (outputs != 1 || !*cur_w || !best[0]) return 0;
	snprintf(low_mode, sizeof(low_mode), "%s", best);
	return 1;
}

static int set_mode(const char *mode, const char *rate)
{
	char cmd[256];
	if (rate && rate[0])
		snprintf(cmd, sizeof(cmd), "xrandr --output '%s' --mode '%s' --rate '%s' 2>/dev/null", output, mode, rate);
	else
		snprintf(cmd, sizeof(cmd), "xrandr --output '%s' --mode '%s' 2>/dev/null", output, mode);
	return system(cmd) == 0;
}

static void on_signal(int sig)
{
	LowResRestore();
	signal(sig, SIG_DFL);
	raise(sig);
}

/* y or n within secs (no answer = n) */
static int ask_yes(int secs)
{
	fd_set fds;
	struct timeval tv;
	char answer[16];

	fflush(stdout);
	FD_ZERO(&fds);
	FD_SET(0, &fds);
	tv.tv_sec = secs;
	tv.tv_usec = 0;
	if (select(1, &fds, NULL, NULL, &tv) <= 0) { printf("\n(no answer: no)\n"); return 0; }
	if (!fgets(answer, sizeof(answer), stdin)) return 0;
	return answer[0] == 'y' || answer[0] == 'Y' || answer[0] == 'j' || answer[0] == 'J';
}

void LowResSetup(const char *opt)
{
	int want_w = 1280, want_h = 720, cur_w, cur_h, ask = 1;

	low_mode[0] = 0;
	if (opt && !strcmp(opt, "no")) return;
	if (opt && !strcmp(opt, "yes")) ask = 0;
	else if (opt && sscanf(opt, "%dx%d", &want_w, &want_h) == 2) ask = 0;
	else if (opt && strcmp(opt, "ask"))
	{
		printf("Option lowres=%s: use ask, no, yes or WxH (e.g. 1280x720).\n", opt);
		return;
	}
	if (!read_xrandr(want_w, want_h, &cur_w, &cur_h)) { low_mode[0] = 0; return; }
	if (!strcmp(low_mode, orig_mode)) { low_mode[0] = 0; return; }
	if (ask)
	{
		/* only for large screens and only with a terminal to answer in */
		if (cur_w < LOWRES_MIN_W || cur_h < LOWRES_MIN_H || !isatty(0)) { low_mode[0] = 0; return; }
		printf("\nThe screen is %dx%d. That is a lot for a Vampire: more data per frame,\n"
		       "and in a window (PIP) it may not fit on the Workbench.\n"
		       "Switch to %s while an Amiga is connected (back to %dx%d afterwards)?\n"
		       "(lowres=yes / lowres=no skip this question) [y/n, %d s] ",
		       cur_w, cur_h, low_mode, cur_w, cur_h, LOWRES_ASK_SECS);
		if (!ask_yes(LOWRES_ASK_SECS)) { low_mode[0] = 0; return; }
	}
	printf("While an Amiga is connected, %s uses %s (now %s).\n", output, low_mode, orig_mode);
	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);
	signal(SIGHUP, on_signal);
}

int LowResSwitch(void)
{
	if (!low_mode[0] || switched) { pending = 0; return 0; }
	if (!set_mode(low_mode, NULL))
	{
		printf("Could not switch to %s (xrandr) - keeping %s.\n", low_mode, orig_mode);
		low_mode[0] = 0;
		return 0;
	}
	switched = 1;
	pending = 1;
	printf("Switched to %s for the Amiga - restarting.\n", low_mode);
	return 1;
}

int LowResPending(void)
{
	return pending;
}

void LowResRestore(void)
{
	if (!switched) return;
	switched = 0;
	pending = 0;
	set_mode(orig_mode, orig_rate);
	printf("Back to %s.\n", orig_mode);
}

/* switched, but no client within secs: back to the old mode (returns 1) */
int LowResWait(int socket, int secs)
{
	struct pollfd pfd;
	if (!pending) return 0;
	pfd.fd = socket;
	pfd.events = POLLIN;
	if (poll(&pfd, 1, secs * 1000) > 0) return 0;
	printf("No client came back.\n");
	LowResRestore();
	return 1;
}
