/* avnc_discovery.h - finding ApolloVNCServers in the local network
 *
 * ApolloVNCConnect ("Scan") sends AVNC_DISCOVER_REQUEST as a UDP broadcast
 * to AVNC_DISCOVER_PORT. Every ApolloVNCServer (27.01 A18 and newer) answers
 * the sender with one datagram of text lines:
 *
 *   AVNC-SERVER 1
 *   version=27.01 A18
 *   port=5555          (ApolloVNCServer, RFBPORT of the client)
 *   vncport=5900       (x11vnc, VNCPORT of the client)
 *   name=linuxpc       (host name)
 *   busy=0             (1: a client is connected)
 *   user=vncuser       (since A19: the login name, the usual Samba user)
 *   share=ApolloVNC;Downloads/ApolloVNC/   (since A19, one line per
 *                      Samba share: its name; then where the media folder
 *                      of the server (videos, mp3; ~/Downloads before A25,
 *                      ~/Downloads/ApolloVNC since A25) is inside it,
 *                      "" = the share itself, "-" = not in this share)
 *
 * The address of the server is the sender of the answer. The password is
 * never sent. The server can be started with "nodiscovery" to stay silent.
 */
#ifndef AVNC_DISCOVERY_H
#define AVNC_DISCOVERY_H

#define AVNC_DISCOVER_PORT		5555		/* UDP, whatever the TCP ports are */
#define AVNC_DISCOVER_REQUEST	"AVNC-DISCOVER 1"
#define AVNC_DISCOVER_ANSWER	"AVNC-SERVER 1\n"
#define AVNC_DISCOVER_MAXLEN	512			/* one answer at most */

/* the media folder of the server (since 27.01 A25): downloaded videos and
 * mp3s, relative to $HOME; on the Amiga the Videopath is the Samba drive
 * + this folder, e.g. AVNC:Downloads/ApolloVNC/ */
#define AVNC_MEDIA_DIR			"Downloads/ApolloVNC"
#define AVNC_MEDIA_SUBDIR		"ApolloVNC"	/* inside Downloads */

/* "Test" of ApolloVNCConnect (servers from 27.01 A23 on), sent to the
 * address of one server:
 *
 * AVNC_TEST_REQUEST => AVNC_TEST_ANSWER with the lines of the discovery
 * answer and:
 *   auth=pw            (pw: x11vnc asks for the password, none: it doesn't)
 *   passwd=1           (~/.vnc/passwd exists)
 *   x11vnc=running     (running / stopped / missing = not installed)
 *   screen=1280x720    (the X screen; empty if it can't be read)
 *   depth=24
 *   monitors=1         (xrandr --listmonitors; -1: unknown)
 *   os=Debian GNU/Linux 13 (trixie)
 *   desktop=MATE
 *   arch=x86_64
 *   challenge=<32 hex digits>  (16 random bytes, valid AVNC_TEST_CHALLENGE_SECS)
 *
 * AVNC_PWCHECK_REQUEST "response=<32 hex>" (the challenge encrypted with the
 * password as in the VNC authentication, see vncdes.c) => AVNC_PWCHECK_ANSWER
 *   result=ok | wrong | none (no password used) | nopasswd (no ~/.vnc/passwd)
 *          | nochallenge (none asked for, too old or used)
 * The password itself is never sent. */
#define AVNC_TEST_REQUEST		"AVNC-TEST 1"
#define AVNC_TEST_ANSWER		"AVNC-TESTINFO 1\n"
#define AVNC_PWCHECK_REQUEST	"AVNC-PWCHECK 1\n"
#define AVNC_PWCHECK_ANSWER		"AVNC-PWRESULT 1\n"
#define AVNC_TEST_MAXLEN		1024
#define AVNC_TEST_CHALLENGE_SECS	60

#endif
