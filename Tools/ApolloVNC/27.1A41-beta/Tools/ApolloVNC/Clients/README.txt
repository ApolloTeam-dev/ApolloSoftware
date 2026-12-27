ApolloVNCClient for other systems
=================================
They show the screen of an ApolloVNCServer (Amiga, Linux, Windows, macOS, Raspberry Pi) of
the same version. No videos ("Get"). F11: full screen, F12: menus. The client for the Amiga
is in the main folder. New programs: please tell us what doesn't work.

Linux/        PC (x86-64). Start ApolloVNCConnect (needs python3-gi and gir1.2-gtk-3.0),
              or in a terminal: ./avc <address of the server>      (./avc help: all options)
Windows/      Windows 10 / 11, 64 bit: ApolloVNCConnect.exe. Tested with Wine only.
macOS/        macOS 13 or newer, Apple and Intel processors: unpack ApolloVNC_macOS.zip on the
              Mac, start ApolloVNC. The first time macOS refuses it: System Settings, Privacy &
              Security, "Open Anyway". Not tested on a real Mac yet.
RaspberryPi/  arm64: 64-bit Raspberry Pi OS (Pi 3, 4, 5), armhf: 32-bit (Pi 2 or newer).
              Start as on Linux. Not tested on a real Pi yet.

Linux and Raspberry Pi: unpack the .zip archive there, not the .lha. If the programs don't
start: chmod +x avc ApolloVNCConnect

(c) RedBug / ApolloTeam
