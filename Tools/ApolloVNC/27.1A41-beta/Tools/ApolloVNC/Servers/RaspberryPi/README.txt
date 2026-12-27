ApolloVNCServer for the Raspberry Pi
====================================
NOT TESTED ON A REAL PI YET: please tell us what happens. There is no installer.

arm64/   64-bit Raspberry Pi OS 11 or newer: one program for Pi 3, 4 and 5
armhf/   32-bit Raspberry Pi OS 11 or newer, Pi 2 or newer
Which one? Type in a terminal: getconf LONG_BIT

1. The server needs X11: sudo raspi-config, Advanced Options, Wayland, X11, then reboot.
2. Keyboard and mouse: sudo apt install x11vnc
3. Unpack the .zip archive (not the .lha) on the Pi. In a terminal in arm64/ or armhf/:
     chmod +x avs
     ./avs storepasswd       once: the password, 1 to 8 characters
     ./avs                   starts the server, Ctrl-C ends it

Videos ("Get") are not set up. The client for the Pi is in Clients/RaspberryPi.

(c) RedBug / ApolloTeam
