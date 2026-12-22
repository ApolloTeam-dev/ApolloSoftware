/* discovery.c - answers the "Scan" of ApolloVNCConnect (see avnc_discovery.h)
 *
 * A child process (forked once at the start: the server restarts after each
 * client with a goto, the child stays) waits for the broadcast request on
 * UDP port AVNC_DISCOVER_PORT and answers the sender. It ends with the
 * server (PR_SET_PDEATHSIG). Whether a client is connected is shared with
 * it in an anonymous shared mapping.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <ctype.h>
#include <strings.h>
#include <pwd.h>
#include <time.h>
#include <dirent.h>
#include <sys/utsname.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <X11/Xlib.h>

#include "version.h"
#include "avnc_discovery.h"
#include "discovery.h"
#include "vncdes.h"

static volatile int *busy_flag = NULL;

void DiscoverySetBusy(int busy)
{
	if (busy_flag) *busy_flag = busy;
}

/* the Samba shares of /etc/samba/smb.conf as "share=" lines (see
 * avnc_discovery.h): name; where the media folder ~/Downloads/ApolloVNC is
 * inside it */
#define MAX_SHARES	6

static void trim(char *s)
{
	char *p = s;
	size_t n;

	while (isspace((unsigned char)*p)) p++;
	memmove(s, p, strlen(p) + 1);
	n = strlen(s);
	while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

static void add_share(char *out, size_t len, const char *name, const char *path, const char *downloads)
{
	char line[256];
	size_t pl;

	if (!name[0] || !path[0]) return;
	pl = strlen(path);
	while (pl > 1 && path[pl - 1] == '/') pl--;
	if (!strncmp(downloads, path, pl) && (downloads[pl] == '/' || downloads[pl] == 0))
	{
		const char *rel = downloads + pl;
		while (*rel == '/') rel++;
		snprintf(line, sizeof(line), "share=%s;%s%s\n", name, rel, *rel ? "/" : "");
	}
	else snprintf(line, sizeof(line), "share=%s;-\n", name);
	if (strlen(out) + strlen(line) < len) strcat(out, line);
}

static void samba_shares(char *out, size_t len)
{
	char line[512], name[64] = "", path[256] = "", downloads[300];
	const char *home = getenv("HOME");
	FILE *f;
	int n = 0;

	out[0] = 0;
	snprintf(downloads, sizeof(downloads), "%s/" AVNC_MEDIA_DIR, home ? home : "");
	if (!(f = fopen("/etc/samba/smb.conf", "r"))) return;
	while (fgets(line, sizeof(line), f) && n < MAX_SHARES)
	{
		char *p;
		trim(line);
		if (!line[0] || line[0] == '#' || line[0] == ';') continue;
		if (line[0] == '[')
		{
			if (name[0]) { add_share(out, len, name, path, downloads); n++; }
			name[0] = path[0] = 0;
			if ((p = strchr(line, ']'))) *p = 0;
			/* not file shares (or no fixed path) */
			if (!strcasecmp(line + 1, "global") || !strcasecmp(line + 1, "printers") ||
			    !strcasecmp(line + 1, "print$")) continue;
			snprintf(name, sizeof(name), "%.63s", line + 1);	/* longer names are cut */
			if (!strcasecmp(name, "homes") && home) snprintf(path, sizeof(path), "%s", home);
			continue;
		}
		if (name[0] && !strncasecmp(line, "path", 4) && (p = strchr(line, '=')))
		{
			snprintf(path, sizeof(path), "%s", p + 1);
			trim(path);
		}
	}
	if (name[0] && n < MAX_SHARES) add_share(out, len, name, path, downloads);
	fclose(f);
}

/* ---------------------------------------------- "Test" of ApolloVNCConnect */

static unsigned char challenge[VNCDES_CHALLENGE];
static time_t challenge_time = 0;			/* 0: none open */
static struct in_addr challenge_for;

static int hexval(int c)
{
	if (c >= '0' && c <= '9') return c - '0';
	c = tolower(c);
	return (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

/* x11vnc for our port: running / stopped / missing (not installed) */
static const char *x11vnc_state(unsigned short vnc_port)
{
	DIR *d;
	struct dirent *e;
	char path[300], cmd[400], port[16];
	int found = 0;

	snprintf(port, sizeof(port), "%u", vnc_port);
	if ((d = opendir("/proc")))
	{
		while (!found && (e = readdir(d)))
		{
			FILE *f;
			size_t n, i;
			if (!isdigit((unsigned char)e->d_name[0])) continue;
			snprintf(path, sizeof(path), "/proc/%s/cmdline", e->d_name);
			if (!(f = fopen(path, "r"))) continue;
			n = fread(cmd, 1, sizeof(cmd) - 1, f);
			fclose(f);
			cmd[n] = 0;
			if (strcmp(cmd, "x11vnc")) continue;		/* argv[0] */
			for (i = 0; i + 1 < n; i++) if (!cmd[i]) cmd[i] = ' ';	/* the arguments */
			if (strstr(cmd, "-rfbport") && strstr(cmd, port)) found = 1;
		}
		closedir(d);
	}
	if (found) return "running";
	if (!access("/usr/bin/x11vnc", X_OK) || !access("/usr/local/bin/x11vnc", X_OK)) return "stopped";
	return "missing";
}

/* the test answer (see avnc_discovery.h) */
static int test_answer(char *out, size_t len, const char *base, unsigned short vnc_port, int auth,
                       struct in_addr from)
{
	char screen[24] = "", os[80] = "", line[200], home[256], *p;
	int depth = 0, monitors = -1, i;
	struct utsname un;
	Display *dis;
	FILE *f;
	size_t n;

	if ((dis = XOpenDisplay(NULL)))
	{
		snprintf(screen, sizeof(screen), "%dx%d", DisplayWidth(dis, DefaultScreen(dis)), DisplayHeight(dis, DefaultScreen(dis)));
		depth = DefaultDepth(dis, DefaultScreen(dis));
		XCloseDisplay(dis);
	}
	if ((f = popen("xrandr --listmonitors 2>/dev/null", "r")))
	{
		if (fgets(line, sizeof(line), f) && !strncmp(line, "Monitors:", 9)) monitors = atoi(line + 9);
		pclose(f);
	}
	if ((f = fopen("/etc/os-release", "r")))
	{
		while (fgets(line, sizeof(line), f))
			if (!strncmp(line, "PRETTY_NAME=", 12))
			{
				p = line + 12;
				if (*p == '"') p++;
				snprintf(os, sizeof(os), "%.79s", p);
				for (i = 0; os[i]; i++) if (os[i] == '"' || os[i] == '\n') { os[i] = 0; break; }
			}
		fclose(f);
	}
	if (uname(&un) < 0) strcpy(un.machine, "?");
	p = getenv("HOME");
	snprintf(home, sizeof(home), "%s/.vnc/passwd", p ? p : "");

	/* a new challenge for this client */
	if ((f = fopen("/dev/urandom", "rb")))
	{
		if (fread(challenge, 1, sizeof(challenge), f) == sizeof(challenge))
		{
			challenge_time = time(NULL);
			challenge_for = from;
		}
		fclose(f);
	}

	n = snprintf(out, len, AVNC_TEST_ANSWER "%sauth=%s\npasswd=%d\nx11vnc=%s\nscreen=%s\ndepth=%d\nmonitors=%d\n"
	             "os=%s\ndesktop=%s\narch=%s\nchallenge=",
	             base, auth ? "pw" : "none", access(home, R_OK) == 0, x11vnc_state(vnc_port), screen, depth, monitors,
	             os, getenv("XDG_CURRENT_DESKTOP") ? getenv("XDG_CURRENT_DESKTOP") : "", un.machine);
	for (i = 0; i < VNCDES_CHALLENGE && challenge_time && n + 3 < len; i++)
		n += snprintf(out + n, len - n, "%02x", challenge[i]);
	if (n + 2 < len) { out[n++] = '\n'; out[n] = 0; }
	return (int)(n < len ? n : len - 1);
}

/* the answer to a password check: compares with ~/.vnc/passwd */
static const char *pw_check(const char *req, int auth, struct in_addr from)
{
	unsigned char resp[VNCDES_CHALLENGE], mine[VNCDES_CHALLENGE], enc[8];
	char path[256], pw[9], *p;
	const char *r;
	FILE *f;
	int i, ok;

	if (!auth) return "none";
	if (!challenge_time || (time(NULL) - challenge_time > AVNC_TEST_CHALLENGE_SECS) ||
	    (challenge_for.s_addr != from.s_addr)) return "nochallenge";
	challenge_time = 0;						/* one try per challenge */
	if (!(p = strstr(req, "response="))) return "nochallenge";
	p += 9;
	for (i = 0; i < VNCDES_CHALLENGE; i++)
	{
		int h = hexval(p[2 * i]), l = (h < 0) ? -1 : hexval(p[2 * i + 1]);
		if (h < 0 || l < 0) return "wrong";
		resp[i] = (unsigned char)(h * 16 + l);
	}
	p = getenv("HOME");
	snprintf(path, sizeof(path), "%s/.vnc/passwd", p ? p : "");
	if (!(f = fopen(path, "rb"))) return "nopasswd";
	ok = fread(enc, 1, 8, f) == 8;
	fclose(f);
	if (!ok) return "nopasswd";
	VncDesDecryptPasswd(enc, pw);
	memcpy(mine, challenge, sizeof(mine));
	VncDesResponse(mine, pw);
	r = memcmp(mine, resp, sizeof(mine)) ? "wrong" : "ok";
	memset(pw, 0, sizeof(pw));
	sleep(1);								/* no fast guessing */
	return r;
}

/* "avs storepasswd": the VNC password from stdin (one line, 1-8 characters)
 * to ~/.vnc/passwd, as x11vnc -storepasswd writes it (used by install-avnc:
 * the password is not on a command line). Returns the exit code */
int StorePasswd(void)
{
	char line[128], path[512], *p = getenv("HOME");
	unsigned char enc[8];
	size_t l;
	int fd, ok;

	if (!p || !fgets(line, sizeof(line), stdin)) { fprintf(stderr, "storepasswd: no password\n"); return 1; }
	line[strcspn(line, "\r\n")] = 0;
	l = strlen(line);
	if (l < 1 || l > 8)
	{
		memset(line, 0, sizeof(line));
		fprintf(stderr, "storepasswd: the password must have 1 to 8 characters\n");
		return 1;
	}
	snprintf(path, sizeof(path), "%s/.vnc", p);
	mkdir(path, 0700);
	snprintf(path, sizeof(path), "%s/.vnc/passwd", p);
	VncDesEncryptPasswd(line, enc);
	memset(line, 0, sizeof(line));
	if ((fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600)) < 0) { perror(path); return 1; }
	ok = (write(fd, enc, 8) == 8);
	fchmod(fd, 0600);
	close(fd);
	if (!ok) { fprintf(stderr, "storepasswd: could not write %s\n", path); return 1; }
	printf("VNC password stored in %s\n", path);
	return 0;
}

static void responder(unsigned short rfb_port, unsigned short vnc_port, int auth)
{
	struct sockaddr_in addr, from;
	socklen_t fromlen;
	char req[128], answer[AVNC_TEST_MAXLEN], host[64], shares[AVNC_DISCOVER_MAXLEN / 2], user[40];
	struct passwd *pw;
	int s, yes = 1;
	ssize_t n;

	if ((s = socket(AF_INET, SOCK_DGRAM, 0)) < 0) { perror("discovery: socket"); _exit(0); }
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(AVNC_DISCOVER_PORT);
	if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) < 0)
	{
		perror("discovery: bind (ApolloVNCConnect can't find this server)");
		_exit(0);
	}
	if (gethostname(host, sizeof(host) - 1) < 0) strcpy(host, "?");
	host[sizeof(host) - 1] = 0;
	/* the login name: the usual Samba user (a default for ApolloVNCConnect) */
	pw = getpwuid(getuid());
	snprintf(user, sizeof(user), "%s", (pw && pw->pw_name) ? pw->pw_name : "");

	for (;;)
	{
		fromlen = sizeof(from);
		n = recvfrom(s, req, sizeof(req) - 1, 0, (struct sockaddr *)&from, &fromlen);
		if (n <= 0) continue;
		req[n] = 0;
		/* the password check of "Test" */
		if (!strncmp(req, AVNC_PWCHECK_REQUEST, strlen(AVNC_PWCHECK_REQUEST)))
		{
			n = snprintf(answer, sizeof(answer), AVNC_PWCHECK_ANSWER "result=%s\n", pw_check(req, auth, from.sin_addr));
			sendto(s, answer, n, 0, (struct sockaddr *)&from, fromlen);
			continue;
		}
		/* only the exact requests (anything else: no answer) */
		if (strncmp(req, AVNC_DISCOVER_REQUEST, strlen(AVNC_DISCOVER_REQUEST)) &&
		    strncmp(req, AVNC_TEST_REQUEST, strlen(AVNC_TEST_REQUEST))) continue;
		samba_shares(shares, sizeof(shares));		/* read again: may have changed */
		n = snprintf(answer, AVNC_DISCOVER_MAXLEN,
			"version=%s\nport=%u\nvncport=%u\nname=%s\nbusy=%d\nuser=%s\n%s",
			APOLLOVNC_VERSION, rfb_port, vnc_port, host, busy_flag ? *busy_flag : 0, user, shares);
		if (n >= AVNC_DISCOVER_MAXLEN) n = AVNC_DISCOVER_MAXLEN - 1;
		if (!strncmp(req, AVNC_TEST_REQUEST, strlen(AVNC_TEST_REQUEST)))
		{
			char base[AVNC_DISCOVER_MAXLEN];
			memcpy(base, answer, n + 1);
			n = test_answer(answer, sizeof(answer), base, vnc_port, auth, from.sin_addr);
		}
		else
		{
			memmove(answer + strlen(AVNC_DISCOVER_ANSWER), answer, n + 1);
			memcpy(answer, AVNC_DISCOVER_ANSWER, strlen(AVNC_DISCOVER_ANSWER));
			n += strlen(AVNC_DISCOVER_ANSWER);
			if (n >= AVNC_DISCOVER_MAXLEN) n = AVNC_DISCOVER_MAXLEN - 1;
		}
		sendto(s, answer, n, 0, (struct sockaddr *)&from, fromlen);
	}
}

void StartDiscovery(unsigned short rfb_port, unsigned short vnc_port, int auth)
{
	pid_t parent = getpid(), pid;
	void *m;

	m = mmap(NULL, sizeof(int), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (m != MAP_FAILED) { busy_flag = (volatile int *)m; *busy_flag = 0; }

	pid = fork();
	if (pid < 0) { perror("discovery: fork"); return; }
	if (pid > 0) return;			/* server */

	/* child: end with the server, no Ctrl-C of the terminal of its own */
	prctl(PR_SET_PDEATHSIG, SIGTERM);
	if (getppid() != parent) _exit(0);
	signal(SIGINT, SIG_IGN);
	responder(rfb_port, vnc_port, auth);
	_exit(0);
}
