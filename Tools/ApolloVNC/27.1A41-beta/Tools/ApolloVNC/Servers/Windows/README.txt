ApolloVNCServer for Windows
===========================

Shows a Windows PC on a Vampire Amiga, as the Linux server does. The programs
on the Amiga are the same for both.

Needs: Windows 10 (version 1803 or newer) or Windows 11, 64 bit.


INSTALL
  1. Unpack the whole .zip archive.
  2. Start Install-ApolloVNC in the folder "Windows".
     "Windows protected your PC" (the program is not signed): click on
     "More info", then on "Run anyway".
  3. Choose the ApolloVNC password (for the connection) and the password of the
     Amiga drive (for videos and mp3s).
  4. Windows asks once whether the setup may change this PC (firewall, drive).
  5. Start the server with the icon ApolloVNCStart. On the Amiga: start
     ApolloVNCConnect, press "Scan", then "Use" and "Create".

UNINSTALL
  Settings > Apps > ApolloVNCServer, or Uninstall-ApolloVNC in the folder of
  the program (usually %LOCALAPPDATA%\Programs\ApolloVNCServer).

WHAT THE INSTALLER SETS UP
  - the program, for your user only, with yt-dlp and ffmpeg in "tools"
  - a firewall rule for ApolloVNCServer.exe (private networks)
  - the share "ApolloVNC" (your folder Downloads\ApolloVNC) with a Windows
    account "ApolloVNC" that can only use this folder over the network, and a
    firewall rule for it (port 445, only from the local network)
  - the desktop icons, and the automatic start if you want it

GOOD TO KNOW
  - The network must be a "private network" for Windows (Settings > Network &
    internet), else the firewall stays closed.
  - The lock screen and the questions of Windows for administrator rights
    can't be shown on the Amiga. Don't lock the PC while you use it from there.
  - Windows of programs that run as administrator don't take keyboard and mouse
    from the Amiga (unless ApolloVNCServer runs as administrator, too).
  - Only the main monitor is shown.
  - Encrypted sessions work, but there are no downloads through Tor: "Get" is
    refused in an encrypted session (option clearget: normal download).
  - Options: as on Linux (see ApolloVNC.guide), also
      gdi / dxgi   the way the screen is read (default: dxgi if possible)
      stop         stops the running server

FILES
  %USERPROFILE%\.vnc\passwd                     the ApolloVNC password
  %USERPROFILE%\.config\ApolloVNC\programs      programs the Amiga may start
  %USERPROFILE%\Downloads\ApolloVNC             videos and mp3s
  urls.lst (folder of the program)              video sites for "Get"

LICENSE
  ApolloVNCServer: (c) RedBug / ApolloTeam, all rights reserved. The screen and
  input code and parts of the download code come from the Windows port of
  ApolloVNCServer 26.06.
  yt-dlp and ffmpeg are not part of ApolloVNC: the installer gets them from
  github.com/yt-dlp and gyan.dev.
