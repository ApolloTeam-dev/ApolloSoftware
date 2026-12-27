ApolloAMP+ 26.12

More Than Just Audio!

(c) 2026 RedBug (m dot maci at gmx dot ch)

ApolloAMP+ (Codename: Intrepid) is a WinAMP clone for Apollo V4 cards with direct hardware
audio and video playback via SAGA and ARNE (no AHI = better quality), or audio via AirPlay.

Requirements:
- Apollo V4 in SAGA mode (V4SA / V4SA+, Firebird, Manticore, Icedrake, Unicorn A6000)
- RTG Workbench in Truecolor (8 bit works with reduced colours); 800x600 or more for video
- mpega.library for MP3: libmad (NOT Tavenard) https://aminet.net/package/util/libs/mpega_libmad
  or https://aminet.net/package/util/libs/mpega080
- AmiSSL for HTTPS streams, online cover art and lyrics:
  https://aminet.net/package/util/libs/AmiSSL-v5-OS3
- Optional: xpkmaster.library (+ xfdmaster.library) for packed modules (Aminet:
  util/pack/xpk_User.lha)

Icons:
The first start of ApolloAMP+ shows a welcome window with the news of this version. On
ApolloOS and AmigaOS 3.2 it also offers to give the drawer, guide, text and PDF icons the look
of your system's icons (the default icons in ENV:Sys): with the box ticked, "Let's go!" runs
AdaptIcons (in the ApolloAMP+ drawer), which keeps their positions and drawer windows; the
program icons stay. AdaptIcons can also be started later from its icon; on Coffin it brings
the Coffin icons back. Needs icon.library 44 or newer. The window is shown once (the file
Icons/FirstRun.done; delete it to see it again).

Skins:
Classic WinAMP 2.x skins (IFF, BMP, PNG; on ApolloOS PNG works best). Load them with the
lightning button (bottom right) or File/Skin; File/Save keeps the skin. A .wsz file is a ZIP
archive: unpack it into a folder of its own (e.g. Skins/MySkin) and load that folder. Skins
without playlist or equalizer images use Skins/defplaylist and Skins/defeqmain.
The playing title in the playlist is highlighted with "ApolloCurrent=#RRGGBB" from the skin's
pledit.txt, else "Current=", else a colour that stands out. A skin without pledit.txt can get
one with these two lines:
  [Text]
  ApolloCurrent=#FFFFFF

Audio:
- MP3, AIFF, WAV (16 bit, 8-65 kHz), FLAC (8-32 bit, up to 192 kHz), M4A (AAC and Apple
  Lossless), Ogg Vorbis (.ogg/.oga), Ogg Opus (.opus). Unsupported files (e.g. 8 / 24 bit or
  float WAV) show a message. Opus needs about half of the CPU (surround is too heavy).
- Files are played while they are read: playback starts at once, seeking works at any time.
- Tracker modules: MOD, XM, S3M, IT ("song.mod" or "mod.song"), played with libxmp-lite;
  packed modules (XPK, PowerPacker) with xpkmaster.library.
- Streams: MP3 via http/https (M3U/PLS), MP2 with mpega.library. On a stream with ICY
  metadata, click on the song title to save it to FAVORITES.TXT.
- Output: ARNE or an AirPlay receiver (see Audio menu below).

Video:
MPEG-1 files are played via RiVA. Both builds are included (drawer RiVA_Builds): RiVA 0.65 for
the 128-bit AMMX of the new cores and RiVA 0.64 for cores before 12896 (64-bit AMMX). At the
start ApolloAMP+ copies the one for your core into its drawer, if it is not there yet.
Video is not supported on the internal test cores 12896 to 12969 (RiVA 0.65 needs core 12970
or later); official cores are not affected.
Wormhole: start ". wormhole_start.sh" on a Linux box with
Samba and copy ANY video format into one of its folders to watch it.

Main window:
The song title is the text of its playlist line, with the number in front. Titles longer than
29 characters scroll: menu Title/Scrolling ("Characters", the default; "Smooth"; "Off") and
Title/Speed (5, 10, 20, 40 pixels per second); tooltypes TITLESCROLL and SCROLLSPEED.
Spectrum analyzer below the digits (click: off / on). AmigaAMP skins with an "anim" image
(e.g. the boing ball) are animated, also in ApolloAMPWeb.

Equalizer:
- The EQ button opens the skin's equalizer below the main window: preamp and 10 bands (60 Hz -
  16 kHz, -12 to +12 dB), ON / AUTO. Applied to all audio files and streams (not to videos).
- OFF or all bands at 0 dB: the sound is untouched and costs no CPU time. Each band that is not
  at 0 dB costs about 2.5 % CPU (10 bands about 25 %).
- PRESETS: a click loads a preset at once; Save..., Delete, Reset; "Save for song" / "Delete
  for song". AUTO loads the preset of a song when it starts.
- Presets are WinAMP EQF files in PROGDIR:Presets/ (all *.eqf and *.q1 files there, e.g.
  winamp.q1): ApolloAMP.eqf (included), User.eqf (yours), AutoLoad.q2 (per song).
- File/Save keeps the window open and the settings (tooltypes SHOWEQ and EQ).

Playlist window:
- M3U / PLS playlists, drawers (all songs in it) or single files; up to 32000 titles.
- Titles from the tags (MP3, FLAC, M4A, Ogg Vorbis / Opus), module names, else the file name
  (M3U #EXTINF names are kept). Menu Title/Playlist (tooltype PLNAMES): "Artist and title",
  "Title only" or "Automatic" (the default: the title alone while all songs are from one
  album, else both).
- Durations are scanned in the background and remembered by file name.
- Bottom bar: time of the playing song (or of the selected titles) and of the playlist; click
  on it to show the title instead.
- Height: drag the bottom right corner (tooltype PLHEIGHT). Mouse wheel scrolls.
- Drag & drop files or drawers from Workbench onto the window (onto a title: inserted in front).
- Keys: cursor up / down (Shift: page), Home / End, Return = play, Del = remove, Ctrl+A =
  select all; typing letters jumps to a matching title.

Playlist editing:
Click selects a title (Shift: add to the selection, Ctrl / Alt: add / remove one), double click
plays it. A click on a selected title unselects all titles, Shift + click only this one. Drag
titles with the left mouse button to move them. Hold a button at the bottom of the window and
release the mouse button on an entry:
- ADD (+):     URL (stream), DIR (a drawer), FILE (files); inserted after the selection
- REM (-):     MISC (missing files and duplicates), ALL, CROP (all but the selected), SEL
- SEL (**):    INV, ZERO, ALL
- MISC (OPT):  SORT, INFO, OPTS (sort by title / path, reverse, randomize)
- LIST (FILE): NEW, SAVE (M3U), LOAD
Eject replaces the playlist, ADD FILE adds to it: select files (Shift + click), or nothing for
the whole drawer.

Cover art:
The playlist window shows the cover of the playing song with album, artist and year. It is
taken from the file, the song's folder (cover.*, front.*, folder.*, any picture),
PROGDIR:Covers, or online (tooltype ONLINECOVER, default YES): MusicBrainz / Cover Art Archive
by album and artist tags, kept in PROGDIR:Covers. MPEG-1 videos show a frame of the video.
Click on the picture for the big view; the small buttons at the bottom right hide / show it.

Lyrics:
Menu Title/Playlist/Lyrics (tooltype LYRICS=YES) shows the lyrics of the playing song instead
of the titles. They come from the file (ID3 USLT, LYRICS tags, M4A lyr), a .lrc / .txt file
next to the song, PROGDIR:Lyrics, or online (tooltype ONLINELYRICS, default YES) from LRCLIB
by artist, title, album and duration, kept in PROGDIR:Lyrics. Online lookups wait until the
song has played a few seconds. ApolloAMPWeb shows the lyrics too.

Remote control:
Click on STATUS (left of the big digits), then use joystick, joypad or mouse: up / down or the
wheel change the song (playing) or the volume; fire / middle button toggles between the two.
The red (1) / yellow (2) light shows the mode; for video use mode 2. VOICE=1 gives spoken
feedback (narrator.device, not on AROS).

Opening files, Shell and ARexx:
- Workbench: project icons with ApolloAMP+ as default tool (also several with shift-click)
- Shell: ApolloAMP+ <file> [<file> ...]; tooltypes are options, with their keyword (VOLUME=128)
- If ApolloAMP+ is already running, it plays the files (they replace its playlist).
- ARexx port APOLLOAMP: PLAY [file ...], ADD file ..., STOP, PAUSE, NEXT, PREV, VOLUME [0-255],
  STATUS, TITLE, QUIT (see "ARexx port" in ApolloAMP+.guide)
Tranquillity, the audio server of ApolloAMP+, also runs in the shell: Tranquillity ?

Tooltypes:
SKIN/K,FILE/K,VOLUME/N,BALANCE/N,VOICE/N,PRIOLO/N,PRIONO/N,PRIOHI/N,REORDER/N,AUDPER2/S,
POSITION/K,VIDEOPOS/K,PATH/K,SHOWPLAYLIST/S,PLHEIGHT/N,ONLINECOVER/K,SHOWEQ/S,EQ/K,
TITLESCROLL/K,SCROLLSPEED/N,MP3DECODER/K,LANGUAGE/K,WEB/N,WEBTOKEN/K,
RemotePlaylistEditAndWrite/K,RemoteEqualizerEditAndWrite/K,RemoteView/K,AUDIO/K,AIRPLAY/K,PLNAMES/K,
LYRICS/K,ONLINELYRICS/K,LYRICSHOST/K

Examples:
SKIN=Skins/SonyESX       Skin folder
PATH=Music:Albums        Default folder of the file requester
FILE=Music:Albums        Load and play all songs of the drawer (also a file or an M3U)
POSITION=200,10          Position of the main window (VIDEOPOS: the RiVA video window)
VOLUME=64                Volume at the start, 0..255 (default 128)
BALANCE=-20              Balance at the start, -100 .. 100
PLHEIGHT=400             Maximum height of the playlist window (default 300)
PLNAMES=BOTH             Playlist names: BOTH, TITLE or AUTO (default)
ONLINECOVER=NO           No online cover art (default YES)
LYRICS=YES               Lyrics instead of the titles (default NO)
ONLINELYRICS=NO          No online lyrics (default YES); LYRICSHOST: an LRCLIB mirror
TITLESCROLL=PIXEL        Smooth title scrolling (CHAR: the default, OFF)
SCROLLSPEED=30           Smooth scrolling speed, 1-200 pixels per second (default 10)
MP3DECODER=MINIMP3       MP3 radio streams with the built-in decoder (default MPEGA)
LANGUAGE=de              en, es, de, fr, it, pt, nl, sv, da, no, ca, gl, eu, af, fi
                         (default: the Locale preferences)
PRIOLO=-1 PRIONO=0 PRIOHI=2   Task priorities (may help streams that lose sync)
WEB=8080                 ApolloAMPWeb on port 8080 (see below); WEBTOKEN=secret protects it
AUDIO=AIRPLAY            Play on the AirPlay receiver of AIRPLAY (default ARNE)
AIRPLAY=192.168.1.20     The receiver: address[:port]|et|name (written by File/Save)
File/Save writes the current settings into the icon (other tooltypes are kept).

ApolloAMPWeb (web browser):
With WEB=8080 (set in the icon) ApolloAMP+ is also shown in a web browser on a computer,
tablet or phone in the local network: http://<address of the Amiga>:8080, or with
WEBTOKEN=<secret> http://<address>:8080/?t=<secret>. The page shows the current skin (main
window, equalizer, playlist, cover art, lyrics) and controls the playback on the Amiga; its
file browser loads songs and skins. Remove WEB=8080 to switch it off.
- RemotePlaylistEditAndWrite=YES: the page may edit and save the playlist (default NO)
- RemoteEqualizerEditAndWrite=YES: the page's File/Save also saves the equalizer (default NO)
- RemoteView=Portrait|Landscape: keep that view on a phone (default Both)
On a phone the page goes fullscreen at the first touch; in landscape a two-finger swipe moves
between the windows. Messages appear on the Amiga and in the page; OK in either closes both.
Needs a TCP/IP stack and the drawer Web. Local network only (no encryption).

Menus (right mouse button):
- File:  Skin, Save, About, Language (15 languages, Automatic = Locale preferences), Quit
- Video: RiVA settings: Size (PIP / fullscreen), Buffers, Text (subtitles, decoder info)
- Title: Scrolling, Speed, Playlist (names, Lyrics)
- Audio: ARNE or AirPlay

AirPlay (Audio menu):
"AirPlay ..." searches the network for receivers (AirPlay 1 speakers, AV receivers, Apple TV,
AirPort Express ...) and plays on the chosen one; later it offers the known receiver or "Other
receiver ...". Where the search cannot work (no multicast, e.g. AROSTCP on ApolloOS), use
"Enter address..." (e.g. 192.168.1.20 or 192.168.1.20:7000).
- All formats and radio streams play (as Apple Lossless, 44.1 kHz), about 2 s later than ARNE.
- Volume and balance work; receivers with a display show title, artist, album and time;
  receivers with a remote control (e.g. Sony) control ApolloAMP+ (needs multicast).
- If the receiver does not answer, ApolloAMP+ plays on ARNE again.
- Needs a TCP/IP stack and PlayAir in the ApolloAMP+ drawer (always from the same archive as
  Tranquillity). Only AirPlay 1 receivers (or AirPlay 2 receivers that accept AirPlay 1)
  without a password.
AirPlay is a trademark of Apple Inc.; PlayAir is an independent implementation.

Diagnostics:
SetEnv APOLLOAMP_NOCOVER 1 (no cover art) and SetEnv APOLLOAMP_NODURATIONS 1 (no durations)
switch off the background scans.

Versions:

(1) The LE (Limited Edition) is free and has the following limitations:
- Skins turn gray after 5 minutes
- Streaming (http/https) stops after 5 minutes
- AirPlay switches to ARNE after 5 minutes
- M4A playback is not possible
MP3, WAV, AIFF, FLAC, Ogg Vorbis / Opus and module (MOD, XM, S3M, IT) playback is unlimited.

(2) The full and unlimited version is available for a small fee at: 
apollo-vampire-lair.com

Thank you for supporting our work!

* * *

RELEASE NOTES

VERSION 27.01 A0 - ALPHA (RiVA 0.65 A1#2 and 0.64 A5#2)
(all changes since 26.12 R2)

New features:
- RiVA 0.65 A1#2 for the 128-bit AMMX of the new cores; RiVA 0.64 A5#2 for cores before 12896
  is also included. ApolloAMP+ checks the core at the start and copies the right one into
  its drawer

Fixes:
- RiVA 0.64 A5#2: NOINITSEEK determines no duration at all and cuts the audio off at the end
  of the file (a video that is still being written, e.g. by ApolloVNC, lost its sound after
  a few seconds)
- Started from a Shell, ApolloAMP+ no longer ends with "unfreed signal" (the Shell lost two
  signals at each start)

VERSION 26.12 R2 - UPDATE (RiVA 0.64 R4)
(all changes since 26.12 R1)

New features:
- Open files from Workbench: project icons with ApolloAMP+ as default tool, also several at
  once (shift-click)
- Open files from the Shell: ApolloAMP+ <file> [<file> ...]
- A second start hands its files to the ApolloAMP+ that is running
- ARexx port APOLLOAMP: PLAY, ADD, STOP, PAUSE, NEXT, PREV, VOLUME, STATUS, TITLE, QUIT
- The equalizer and playlist windows have the menus as well

Changes:
- Shell: the number options need their keyword (e.g. VOLUME=128); wrong arguments end the
  program

Fixes:
- RiVA 0.64 R4: videos start from their project icon again (RiVA as default tool)
- A start from another directory did not find Tranquillity, RiVA and the skins
- A message appears when Tranquillity does not start (ApolloAMP+ waited forever)
- A click on EJECT during the start was only seen later
- ARexx messages to the internal ports get an error instead of being freed
- Skins: garbage below small digits and small status icons (e.g. MotorheadAMP); pause / stop
  icon and time stay visible; short titles cover the older text

VERSION 26.12 R1 - UPDATE (RiVA 0.64 R2)
(all changes since 26.11, up to alpha A82)

New audio formats:
- Ogg Vorbis and Ogg Opus
- Tracker modules (MOD, XM, S3M, IT), also packed (XPK, PowerPacker)
- M4A: Apple Lossless; M4A also on ApolloOS / AROS
- FLAC: mono, 8-32 bit, up to 192 kHz; WAV / AIFF: mono, AIFF-C, 8-65 kHz
- MP3: mono files; MP2 radio streams

Playback:
- All formats play while the file is read: instant start, seeking at any time, PAUSE / PLAY
  continue where they stopped, no stalls of the GUI and Workbench
- Much less CPU time for MP3, FLAC, M4A and MP3 radio streams (tooltype MP3DECODER)

New features:
- Equalizer: preamp + 10 bands, WinAMP presets, a preset per song (AUTO)
- AirPlay: play on a receiver in the network, with its display and remote control
- ApolloAMPWeb: ApolloAMP+ in a web browser on a computer, tablet or phone
- 15 languages (menu File/Language, tooltype LANGUAGE)
- Cover art (file, folder or online; a frame for MPEG-1 videos) and lyrics (file, .lrc / .txt
  or online) in the playlist window
- Playlist editing (add, remove, select, sort, move, save as M3U), drag & drop from Workbench
- Durations and titles from the tags, menu Title/Playlist (Automatic is the default)
- The main window shows the title as in the playlist, with its number
- Up to 32000 titles, resizable playlist window, keys, mouse wheel, bottom bar with times
- Spectrum analyzer, skin animation, smooth title scrolling
- Video: switch between fullscreen and window (PIP)
- ApolloAMP+.guide (the manual as AmigaGuide)
- Welcome window at the first start (File/About looks the same); AdaptIcons: the
  icons get the look of ApolloOS, AmigaOS 3.2 or Coffin
- The AirPlay program is now called PlayAir (a playair from an older version can be
  deleted)
- New chapter Architecture: programs, processes and message ports
- The license key is now ApolloAMP+.key: when updating, copy the key of the new archive (FE)

Fixes:
- VOLUME and BALANCE tooltypes were not used at the start
- Playlists with more than 150 titles could freeze the machine; Tranquillity without a file
  froze it too; a too small stack could freeze it at the start (online license check)
- 8 kHz WAV files stopped at once with "Buffer underflow"; seeking far into long songs too
- A refused file (e.g. 8 bit WAV) left the player "loading" (File/Quit needed two picks)
- PAUSE right after starting a song lost the position and no longer resumed
- Radio streams did not play with older AmiSSL versions (HTTP needs no AmiSSL now, HTTPS needs
  5.1 or newer); streams that send ~20 s at once stuttered
- ApolloOS: IFF skins could not be loaded; wrong colours of transparent PNG skins
- File/Save writes the icon in the program drawer and keeps other tooltypes
- License key read from the program drawer; license check across the year boundary
- Moving the windows was jerky; AmigaOS 3.2: corrupted windows after dragging off screen
- URLs in M3U playlists without #EXTINF showed as empty lines; RiVA did not start again
  after a stop from the playlist window; status / NEXT / PREV lost after a requester
- Skins: kbps position, EQ / PL button images

VERSION 26.11 - UPDATE

- Added MPEG1 video playback via RiVA
- New message handling via Tranquillity
- Added gadtools menus (video parameters)
- New tooltypes (POSITION, VIDEOPOS, PATH,
  SHOWPLAYLIST)
- Improved seek function / posbar handling
- Watch ANY video (wormhole for Linux, SAMBA)
- Different improvements in skin rendering
- Fixed wrong license check in 26.9 R1
- Adapted task priorities for higher loads
- Preferences can now be saved via menu
- A series of bugfixes (e.g. skin renderings)

VERSION 26.9 R1 - INITIAL RELEASE

- Classic WinAMP 2.x skins (BMP, IFF, PNG)
- MP3, AIFF, WAV, FLAC, M4A (AAC) formats
- MP3 streaming (http/https via AmiSSL)
- ICY metadata parsing (artist & title)
- One-Click-Favorite-Saving (streams)
- Single file and directory playlists
- Basic M3U/PLS playlist support
- Tranquillity audio server (ARNE)
- Native audio quality (no AHI)
- Remote control (mouse/joyport)
- Text-to-speak (narrator.device)
- Collection of nice skins included

* * *

ARCHITECTURE

How ApolloAMP+ is built: its programs and processes and how they talk to each other
(Exec message ports).

Overview
--------

  +----------------+          +-----------------------------------------------------------+
  |  Web browser   |   HTTP   |  ApolloAMP+  (GUI, one Amiga program, several processes)  |
  |  (PC, phone)   |<-------->|                                                           |
  |                |   :8080  |  +---------------------+     +-------------------------+  |
  |  ApolloAMPWeb  |          |  | "ApolloAMP web"     |     | main process (GUI)      |  |
  |  index.html    |          |  | HTTP server process |<--->| Intuition windows,      |  |
  |  app.js ...    |          |  | web.c (bsdsocket)   | msg | skins, menus, playlist, |  |
  +----------------+          |  +---------------------+     | equalizer, cover art,   |  |
                              |                              | licence, tooltypes      |  |
                              |  +---------------------+     |                         |  |
                              |  | "ApolloAMP cover"   |<--->| port "ApolloAMPIntrepid"|  |
                              |  | cover art, lyrics,  |     +------------+------------+  |
                              |  | online (HTTPS)      |                  |               |
                              |  +---------------------+                  |               |
                              +-------------------------------------------|---------------+
                                                                          |
                                                    SPK_CMD_* (commands)  |  ^  GUI_NOTIFY_* (state, title,
                                              to "ApolloAMPTranquillity"  |  |  position, playlist, durations)
                                                                          v  |  to "ApolloAMPIntrepid"
                              +-------------------------------------------|---------------+
                              |  Tranquillity  (player process, started by the GUI)       |
                              |                                                           |
                              |  playlists (M3U, PLS, drawers)   decoders: MP3 (mpega /   |
                              |  radio streams (HTTP/HTTPS, ICY) minimp3), FLAC, M4A (AAC,|
                              |  "Tranquillity durations"        ALAC), Ogg Vorbis, Opus, |
                              |   (tags + durations scanner)     WAV, AIFF, modules (xmp) |
                              |                                                           |
                              |              PCM ring buffer (16 bit stereo, 16 s)        |
                              |                  |                          |             |
                              +------------------|--------------------------|-------------+
                                                 |                          |
                                 AUDIO=ARNE      |                          |  AUDIO=AIRPLAY
                                 (default)       v                          v
                              +---------------------+     +-----------------------------------+
                              | ARNE (Apollo 68080  |     | PlayAir  (started by Tranquillity,|
                              | 16 bit audio DMA)   |     | port "playair.server")            |
                              | reads the ring      |     | reads the ring in real time,      |
                              |        |            |     | resamples to 44.1 kHz, ALAC, RAOP |
                              |        v            |     +-----------------+-----------------+
                              |  speakers / amp     |                       |
                              +---------------------+                       | RTSP (TCP) + RTP audio,
                                                                            | timing, control (UDP)
                                                                            v
  +------------------+  IR   +----------------------------------------------------------------+
  | remote control   |------>|  AirPlay receiver  (e.g. Sony)                                 |
  | of the receiver  |       |  plays the audio ~2 s later; volume, display (title/progress)  |
  +------------------+       +----------------------------------------------------------------+


1. ApolloAMP+  -  the GUI
------------------------

  Process "ApolloAMP+" (main)
    - windows: main window, playlist, equalizer (Intuition, Winamp 2 skins)
    - menus, tooltypes (File/Save), catalogs, licence (LE turns gray after 5 min)
    - owns the public message port "ApolloAMPIntrepid": everything that
      happens arrives here (Tranquillity, RiVA, PlayAir's remote control)
    - sends commands to Tranquillity:   SendCMD(SPK_CMD_xxx, arg1, arg2)
    - RiVA (MPEG-1 video) is controlled through "RiVARemotePort"
    - the first start shows a welcome window (firstrun.c, File/About shows
      the same); on ApolloOS / AmigaOS 3.2 it can run AdaptIcons, a separate
      tool in the drawer, which gives the icons the look of the system

  Process "ApolloAMP web"   (web.c, only with WEB=<port>, e.g. 8080)
    - HTTP server on its own bsdsocket base
    - does not touch the GUI's data: each request goes as a message to the
      GUI process (web_gui.c), which answers it in its own context
    - live updates: Server-Sent Events (/api/events), signalled by the GUI

  Process "ApolloAMP cover" (cover.c / cover_online.c / lyrics.c)
    - reads the cover art and tags of the playing song, looks covers up
      online (HTTPS, AmiSSL) and keeps them in PROGDIR:Covers
    - lyrics for the playlist window (Title/Playlist/Lyrics): sidecar files,
      the cache PROGDIR:Lyrics and the online lookup (LRCLIB)


2. Tranquillity  -  the player
------------------------------

  Started by the GUI (server mode), port "ApolloAMPTranquillity".

     GUI ---- SPK_CMD_LOAD / PLAY / PAUSE / STOP / NEXT / SEEK / VOL ... ----> Tranquillity
     GUI <--- GUI_NOTIFY_STATUS / TITLE / SEEK / PLAYLIST / DURATIONS ... --- Tranquillity

  Inside:

     files / HTTP(S) stream
            |
            v
     +--------------+    +------------+    +-------------------------+
     | demux, tags  |--->|  decoder   |--->|  ring buffer (PCM)      |---> ARNE  or  PlayAir
     | ICY metadata |    | (format)   |    |  equalizer filters it   |
     +--------------+    +------------+    |  just ahead of playback |
                                           +-------------------------+

     Radio: decoding waits while 14 s are ahead of the playback (the ring
     holds 16 s), so a server's burst at connect does not overwrite audio.

  Process "Tranquillity durations": scans the playlist in the background
  (durations, "Artist - Title", album) -> GUI_NOTIFY_DURATIONS.

  MPEG-1 video: Tranquillity starts RiVA ("RiVA <file> GUIPORT=ApolloAMPIntrepid");
  RiVA reports to the GUI, keys go to its port "RiVARemotePort".


3. PlayAir  -  the AirPlay sender
---------------------------------

  Started by Tranquillity as a process ("PlayAir SERVE"), port "playair.server".
  Its process "RAOP clock" answers the receiver's timing requests.

     Tranquillity                         PlayAir                       receiver
     ------------                         -------                       --------
     PLAYAIR_CONNECT (host, et, volume) -> RTSP ANNOUNCE / SETUP ------>
     PLAYAIR_START   (ring, rate)       -> reads the ring in real time
                     <- E-clock of frame 0  RTP: ALAC frames (UDP) ----> plays ~2 s later
     PLAYAIR_VOLUME / METADATA          -> SET_PARAMETER --------------> volume, display
     PLAYAIR_STOP / QUIT                -> FLUSH / TEARDOWN ----------->

  The E-clock reply tells Tranquillity when frame 0 is played: position,
  equalizer and spectrum analyzer follow the receiver's playback.


4. Remote control of the AirPlay receiver (DACP)
------------------------------------------------

  +-----------+ IR  +----------+  mDNS: "iTunes_Ctrl_<DACP-ID>._dacp._tcp"  +-----------+
  | remote    |---->| receiver |------------------------------------------->|  PlayAir  |
  | control   |     | (Sony)   |  HTTP GET /ctrl-int/1/<cmd>                | (dacp.c)  |
  +-----------+     +----------+  (Active-Remote header)  ----------------->| :port     |
                                                                            +-----+-----+
                       play / pause / stop / next / prev / volume / mute          |
                                                                                  | PlayairRemoteMsg
                                                                                  | (GUI_NOTIFY_AIRPLAY_REMOTE)
                                                                                  v
                                                                       port "ApolloAMPIntrepid"
                                                                       GUI acts as on a click
                                                                       (-> SPK_CMD_* to Tranquillity)

  PlayAir announces its DACP service with mDNS (multicast 224.0.0.251:5353),
  again every 60 s. Without multicast (AROSTCP + v4net on the V4SA) there is
  no remote control; playing works anyway.


5. ApolloAMPWeb  -  the web interface
-------------------------------------

  Browser                                   ApolloAMP+
  -------                                   ----------
  GET /, app.js, layout.js ...    ------->  PROGDIR:Web/ (static files)
  GET /api/state, playlist, menu,  ------->  web process -> GUI (message) -> JSON
      lyrics, dir, skininfo
  GET /api/skin/<name>.bmp        ------->  the skin bitmaps from the GUI's memory
                                            (gray in the LE after 5 minutes)
  GET /api/events (SSE)           <-------  state changes, spectrum analyzer frames
  GET|POST /api/cmd?c=...         ------->  same actions as the GUI buttons / menus
  GET /api/airplay                ------->  AirPlay receivers ("PlayAir LIST", ~2 s)

  app.js draws the main window with the same tables as the Amiga GUI
  (layout.js is made from assets_areas.c by webtools/mklayout.py), so a
  skin looks the same in the browser.


Message ports at a glance
-------------------------

  "ApolloAMPIntrepid"      GUI          <- Tranquillity (GUI_NOTIFY_*), RiVA, PlayAir (remote)
  "ApolloAMPTranquillity"  Tranquillity <- GUI (SPK_CMD_*)
  "playair.server"         PlayAir      <- Tranquillity (PLAYAIR_*)
  "RiVARemotePort"         RiVA         <- GUI / Tranquillity (video)

* * *

COPYRIGHT

(c) 2026 RedBug / ApolloTeam

Third-party copyrights and patents have been carefully researched, and no known 
conflicts with existing rights or licenses have been identified. However, patent 
rights may vary by jurisdiction. ApolloAMP+ may disable individual codecs or 
functionalities without notice in response to a rights holder's claim or for 
legal or technical reasons. ApolloAMP+ performs a secure HTTPS revocation check at 
startup. No personal information beyond standard connection data is transmitted.
The online cover art search (tooltype ONLINECOVER, default YES) sends the album and
artist names of the playing song to musicbrainz.org and downloads the picture from
coverartarchive.org / archive.org. Set ONLINECOVER=NO to switch it off.
The online lyrics search (only with the lyrics shown, tooltype ONLINELYRICS, default YES)
sends the artist, title and album names and the duration of the playing song to lrclib.net.
Set ONLINELYRICS=NO to switch it off.

THIRD PARTY LICENSES

(1) https://github.com/nothings/stb/blob/master/stb_image.h [PNG / JPEG / BMP / GIF loader, MIT/PD]
(2) https://github.com/mackron/dr_libs (dr_flac 0.13.5) [FLAC decoding, Public Domain / MIT-0]
(3) https://github.com/lieff/minimp3/blob/master/minimp3.h [MP3 Streaming, CC0]
(4) https://github.com/lieff/minimp4 [MP4 parsing, CC0]
(5) https://github.com/CrispStrobe/glint.git [AAC decoding, MIT]
(6) https://github.com/libxmp/libxmp (libxmp-lite 4.7.4) [MOD / XM / S3M / IT playback, MIT]
(7) https://gitlab.xiph.org/xiph/tremor (Tremor) [Ogg Vorbis decoding, BSD]
(8) https://gitlab.xiph.org/xiph/ogg (libogg 1.3.5) [Ogg container, BSD]
(9) https://opus-codec.org (libopus 1.6.1) [Opus decoding, BSD]
(10) https://opus-codec.org (opusfile 0.12) [Ogg Opus files, BSD]
(11) https://github.com/macosforge/alac [Apple Lossless (ALAC) decoding, Apache 2.0]

ORIGINAL LICENSE NOTICES

FOR (1) - STB IMAGE LOADER

------------------------------------------------------------------------------
This software is available under 2 licenses -- choose whichever you prefer.
------------------------------------------------------------------------------
ALTERNATIVE A - MIT License
Copyright (c) 2017 Sean Barrett
Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
------------------------------------------------------------------------------
ALTERNATIVE B - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this
software, either in source code form or as a compiled binary, for any purpose,
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this
software dedicate any and all copyright interest in the software to the public
domain. We make this dedication for the benefit of the public at large and to
the detriment of our heirs and successors. We intend this dedication to be an
overt act of relinquishment in perpetuity of all present and future rights to
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
------------------------------------------------------------------------------

FOR (2): DR_FLAC

https://github.com/mackron/dr_libs
dr_flac - FLAC audio decoder, David Reid. Choice of public domain or MIT-0.

------------------------------------------------------------------------------
ALTERNATIVE 1 - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this
software, either in source code form or as a compiled binary, for any purpose,
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this
software dedicate any and all copyright interest in the software to the public
domain. We make this dedication for the benefit of the public at large and to
the detriment of our heirs and successors. We intend this dedication to be an
overt act of relinquishment in perpetuity of all present and future rights to
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
For more information, please refer to <http://unlicense.org/>
------------------------------------------------------------------------------
ALTERNATIVE 2 - MIT No Attribution
Copyright 2023 David Reid
Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
------------------------------------------------------------------------------

FOR (3): MINIMP3

https://github.com/lieff/minimp3
To the extent possible under law, the author(s) have dedicated all copyright and 
related and neighboring rights to this software to the public domain worldwide.
This software is distributed without any warranty.
See <http://creativecommons.org/publicdomain/zero/1.0/>.

FOR (4): MINIMP4

https://github.com/aspt/mp4
https://github.com/lieff/minimp4
To the extent possible under law, the author(s) have dedicated all copyright and 
related and neighboring rights to this software to the public domain worldwide.
This software is distributed without any warranty.
See <http://creativecommons.org/publicdomain/zero/1.0/>.

For (5): GLINT

MIT License

Copyright (c) 2026 CrispStrobe

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.

For (6): LIBXMP-LITE

Extended Module Player Lite
Copyright (C) 1996-2026 Claudio Matsuoka and Hipolito Carraro Jr

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.

Parts of libxmp-lite are public domain: the IT sample decompressor and the
IT filter are based on the public domain code by Olivier Lapicque.

For (7): TREMOR

Copyright (c) 2002, Xiph.org Foundation

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

- Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

- Neither the name of the Xiph.org Foundation nor the names of its
contributors may be used to endorse or promote products derived from
this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

For (8): LIBOGG

Copyright (c) 2002, Xiph.org Foundation

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

- Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

- Neither the name of the Xiph.org Foundation nor the names of its
contributors may be used to endorse or promote products derived from
this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

For (9): LIBOPUS

Copyright 2001-2023 Xiph.Org, Skype Limited, Octasic,
                    Jean-Marc Valin, Timothy B. Terriberry,
                    CSIRO, Gregory Maxwell, Mark Borgerding,
                    Erik de Castro Lopo, Mozilla, Amazon

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

- Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

- Neither the name of Internet Society, IETF or IETF Trust, nor the
names of specific contributors, may be used to endorse or promote
products derived from this software without specific prior written
permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

Opus is subject to the royalty-free patent licenses which are
specified at:

Xiph.Org Foundation:
https://datatracker.ietf.org/ipr/1524/

Microsoft Corporation:
https://datatracker.ietf.org/ipr/1914/

Broadcom Corporation:
https://datatracker.ietf.org/ipr/1526/

For (10): OPUSFILE

Copyright (c) 1994-2013 Xiph.Org Foundation and contributors

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

- Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

- Neither the name of the Xiph.Org Foundation nor the names of its
contributors may be used to endorse or promote products derived from
this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

FOR (11) - APPLE LOSSLESS (ALAC) DECODER

------------------------------------------------------------------------------
Copyright (c) 2011 Apple Inc. All rights reserved.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

The decoder files are used unchanged (https://github.com/macosforge/alac).
The full license text follows.
------------------------------------------------------------------------------

Apache License

Version 2.0, January 2004

http://www.apache.org/licenses/

TERMS AND CONDITIONS FOR USE, REPRODUCTION, AND DISTRIBUTION

1. Definitions.

"License" shall mean the terms and conditions for use, reproduction, and 
distribution as defined by Sections 1 through 9 of this document.

"Licensor" shall mean the copyright owner or entity authorized by the 
copyright owner that is granting the License.

"Legal Entity" shall mean the union of the acting entity and all other 
entities that control, are controlled by, or are under common control with 
that entity. For the purposes of this definition, "control" means (i) the 
power, direct or indirect, to cause the direction or management of such 
entity, whether by contract or otherwise, or (ii) ownership of fifty percent 
(50%) or more of the outstanding shares, or (iii) beneficial ownership of 
such entity.

"You" (or "Your") shall mean an individual or Legal Entity exercising 
permissions granted by this License.

"Source" form shall mean the preferred form for making modifications, 
including but not limited to software source code, documentation source, and 
configuration files.

"Object" form shall mean any form resulting from mechanical transformation or 
translation of a Source form, including but not limited to compiled object 
code, generated documentation, and conversions to other media types.

"Work" shall mean the work of authorship, whether in Source or Object form, 
made available under the License, as indicated by a copyright notice that is 
included in or attached to the work (an example is provided in the Appendix 
below).

"Derivative Works" shall mean any work, whether in Source or Object form, 
that is based on (or derived from) the Work and for which the editorial 
revisions, annotations, elaborations, or other modifications represent, as a 
whole, an original work of authorship. For the purposes of this License, 
Derivative Works shall not include works that remain separable from, or 
merely link (or bind by name) to the interfaces of, the Work and Derivative 
Works thereof.

"Contribution" shall mean any work of authorship, including the original 
version of the Work and any modifications or additions to that Work or 
Derivative Works thereof, that is intentionally submitted to Licensor for 
inclusion in the Work by the copyright owner or by an individual or Legal 
Entity authorized to submit on behalf of the copyright owner. For the 
purposes of this definition, "submitted" means any form of electronic, 
verbal, or written communication sent to the Licensor or its representatives, 
including but not limited to communication on electronic mailing lists, 
source code control systems, and issue tracking systems that are managed by, 
or on behalf of, the Licensor for the purpose of discussing and improving the 
Work, but excluding communication that is conspicuously marked or otherwise 
designated in writing by the copyright owner as "Not a Contribution."

"Contributor" shall mean Licensor and any individual or Legal Entity on 
behalf of whom a Contribution has been received by Licensor and subsequently 
incorporated within the Work.

2. Grant of Copyright License. Subject to the terms and conditions of this 
License, each Contributor hereby grants to You a perpetual, worldwide, 
non-exclusive, no-charge, royalty-free, irrevocable copyright license to 
reproduce, prepare Derivative Works of, publicly display, publicly perform, 
sublicense, and distribute the Work and such Derivative Works in Source or 
Object form.

3. Grant of Patent License. Subject to the terms and conditions of this 
License, each Contributor hereby grants to You a perpetual, worldwide, 
non-exclusive, no-charge, royalty-free, irrevocable (except as stated in this 
section) patent license to make, have made, use, offer to sell, sell, import, 
and otherwise transfer the Work, where such license applies only to those 
patent claims licensable by such Contributor that are necessarily infringed 
by their Contribution(s) alone or by combination of their Contribution(s) 
with the Work to which such Contribution(s) was submitted. If You institute 
patent litigation against any entity (including a cross-claim or counterclaim 
in a lawsuit) alleging that the Work or a Contribution incorporated within 
the Work constitutes direct or contributory patent infringement, then any 
patent licenses granted to You under this License for that Work shall 
terminate as of the date such litigation is filed.

4. Redistribution. You may reproduce and distribute copies of the Work or 
Derivative Works thereof in any medium, with or without modifications, and in 
Source or Object form, provided that You meet the following conditions:

You must give any other recipients of the Work or Derivative Works a copy of 
this License; and

You must cause any modified files to carry prominent notices stating that You 
changed the files; and

You must retain, in the Source form of any Derivative Works that You 
distribute, all copyright, patent, trademark, and attribution notices from 
the Source form of the Work, excluding those notices that do not pertain to 
any part of the Derivative Works; and

If the Work includes a "NOTICE" text file as part of its distribution, then 
any Derivative Works that You distribute must include a readable copy of the 
attribution notices contained within such NOTICE file, excluding those 
notices that do not pertain to any part of the Derivative Works, in at least 
one of the following places: within a NOTICE text file distributed as part of 
the Derivative Works; within the Source form or documentation, if provided 
along with the Derivative Works; or, within a display generated by the 
Derivative Works, if and wherever such third-party notices normally appear. 
The contents of the NOTICE file are for informational purposes only and do 
not modify the License. You may add Your own attribution notices within 
Derivative Works that You distribute, alongside or as an addendum to the 
NOTICE text from the Work, provided that such additional attribution notices 
cannot be construed as modifying the License. You may add Your own copyright 
statement to Your modifications and may provide additional or different 
license terms and conditions for use, reproduction, or distribution of Your 
modifications, or for any such Derivative Works as a whole, provided Your 
use, reproduction, and distribution of the Work otherwise complies with the 
conditions stated in this License.

5. Submission of Contributions. Unless You explicitly state otherwise, any 
Contribution intentionally submitted for inclusion in the Work by You to the 
Licensor shall be under the terms and conditions of this License, without any 
additional terms or conditions. Notwithstanding the above, nothing herein 
shall supersede or modify the terms of any separate license agreement you may 
have executed with Licensor regarding such Contributions.

6. Trademarks. This License does not grant permission to use the trade names, 
trademarks, service marks, or product names of the Licensor, except as 
required for reasonable and customary use in describing the origin of the 
Work and reproducing the content of the NOTICE file.

7. Disclaimer of Warranty. Unless required by applicable law or agreed to in 
writing, Licensor provides the Work (and each Contributor provides its 
Contributions) on an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY 
KIND, either express or implied, including, without limitation, any 
warranties or conditions of TITLE, NON-INFRINGEMENT, MERCHANTABILITY, or 
FITNESS FOR A PARTICULAR PURPOSE. You are solely responsible for determining 
the appropriateness of using or redistributing the Work and assume any risks 
associated with Your exercise of permissions under this License.

8. Limitation of Liability. In no event and under no legal theory, whether in 
tort (including negligence), contract, or otherwise, unless required by 
applicable law (such as deliberate and grossly negligent acts) or agreed to 
in writing, shall any Contributor be liable to You for damages, including any 
direct, indirect, special, incidental, or consequential damages of any 
character arising as a result of this License or out of the use or inability 
to use the Work (including but not limited to damages for loss of goodwill, 
work stoppage, computer failure or malfunction, or any and all other 
commercial damages or losses), even if such Contributor has been advised of 
the possibility of such damages.

9. Accepting Warranty or Additional Liability. While redistributing the Work 
or Derivative Works thereof, You may choose to offer, and charge a fee for, 
acceptance of support, warranty, indemnity, or other liability obligations 
and/or rights consistent with this License. However, in accepting such 
obligations, You may act only on Your own behalf and on Your sole 
responsibility, not on behalf of any other Contributor, and only if You agree 
to indemnify, defend, and hold each Contributor harmless for any liability 
incurred by, or claims asserted against, such Contributor by reason of your 
accepting any such warranty or additional liability.
------------------------------------------------------------------------------
