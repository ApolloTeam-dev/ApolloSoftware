ApolloOS R9.9.21-beta needs core 12979 or newer and EXP 48.25-beta or newer: do not install it on an older core. Coming from R9.9.16-beta or older: install this version first, then flash core 12991 or newer. Older versions stop on that core with a yellow screen.

FIRST: UPDATE ApolloUpdate TO 0.144 OR NEWER
Older versions of ApolloUpdate can stop this update halfway, because a file (such as the wallpaper) is in use. Let ApolloUpdate update itself to 0.144 or newer first, start it again, and then install ApolloOS R9.9.21-beta.

CORE 13011 AND NEWER: INSTALL THIS VERSION FIRST
These cores use two old instructions for something else. ApolloOS R9.9.18-beta and older then mix up registers between programs, which can crash the V4. If you have such a version, install R9.9.21-beta and restart before you flash such a core.
Core 13017 and newer: use EXP 48.28-beta or newer. On an older core stay with EXP 48.25-beta.

NEW IN THIS VERSION
- SAGA Scroll Mode (new, off by default): drag the Workbench screen down like in the old days, and it stays where you let it go. Turn it on in Prefs/Appearance; a test card shows in the free area above. Programs can draw there, or keep a video in its place, with the new sagascroll.library.
- Dragging a window: it no longer sits 1 pixel too far left while you drag it, stays visible at the top edge of the screen, and no longer shows a wrong picture for a moment when you press the mouse button.
- After a change of screen mode the picture could be grey or garbled. This is fixed for switches between different modes.
- New drawer Personal/Graphics with its icon.

Part of this version is in the ROM and part on the disk: install both, and restart.

SINCE R9.9.20-beta
- Task switch: the two accumulator registers ACC0 and ACC1 are kept when the V4 switches between programs.
- ApolloHDToolBox 0.9: shows writable USB drives (with the Neptune USB stack running) and asks before it writes a table over a FAT or exFAT volume that has none.
- EXP 48.28-beta (separate, core 13017 or newer): programs can add to or change files on exFAT cards; SD cards: every block read is checked; CF cards and IDE disks: a failed write is reported.

IF YOU HAVE R9.9.18-beta OR NEWER
Install ApolloUpdate 0.144 or newer, then this update, and restart. The steps below are only for older versions.

COMING FROM R9.9.17-beta OR OLDER: DO THIS FIRST
ApolloUpdate now keeps its data in S:ApolloUpdate, no longer in SYS:ApolloUpdate. Follow this order and do not restart the V4 before step 5 is done.

1. With ApolloUpdate, install only the new ApolloUpdate (0.144 or newer).
2. Start the new ApolloUpdate, click Cancel in its first requester and quit it.
3. In a Shell:
     Rename SYS:ApolloUpdate S:ApolloUpdate
4. In S:Startup-Sequence, change SYS:ApolloUpdate to S:ApolloUpdate in the two ROM lines, so that they read:
     If EXISTS S:ApolloUpdate/ROM/ROM
       C:ApolloMap >NIL: S:ApolloUpdate/ROM/ROM
   Without this the V4 starts the ROM in the flash, without a message.
5. Install ApolloOS R9.9.21-beta with ApolloUpdate, then restart.

If step 3 says that the object already exists, first do: Rename S:ApolloUpdate S:ApolloUpdate.old

YOUR OWN MUI SETTINGS ARE REPLACED (from R9.9.17-beta or older)
This update writes a new ENVARC:Zune/global.prefs. If you changed settings in Prefs/Zune, first do:
     Copy ENVARC:Zune/global.prefs ENVARC:Zune/global.prefs.old
To get them back later, copy that file over the new one and restart.

THEMES (since R9.9.17-beta)
SYS:Prefs/Appearance now changes the look of the whole system at once, without a restart. Light (the standard look) and Dark are included, and you can make your own. Test shows a theme for 15 seconds, Use keeps it until the next start, Save keeps it for good.
Accents in MUI programs are now grey instead of blue.

KNOWN PROBLEMS
- Only if you stay on ApolloUpdate 0.143: update right after a restart, before plugging in a USB device. Otherwise it can stop with "This file is in use by another program". ApolloUpdate 0.144 does not have this problem.
- Renaming the same volume (a disk) more than once with pfs3aio 3.2-RC10-beta can damage memory (found in an emulator, not yet seen on a V4). Renaming a drawer, as in step 3, is something else.
- After quick theme switches, windows can change their order.
- Some open programs show new theme colours only when they draw again.
- SAGA Scroll Mode was tested with a Workbench of 1280x720 in 8, 16 and 32 bit; other sizes, 15 and 24 bit are not tested. While you drag a window over the left edge of the screen, a few columns there show the background. ApolloAMP+ 27.1A0-beta does not know this mode yet: its video stays behind when you drag the screen down.
- A video with a very low bitrate (about 0.36 Mbit/s) can freeze or crash the V4 in RiVA, the video player of ApolloAMP+.

Not inside this update, install them separately in ApolloUpdate: ApolloAMP+ 27.1A0-beta and ApolloVNC 27.1A41-beta (both need core 12981 or newer), Amelinium 2.1.6, v4usb.device 1.0-beta and Neptune 6.5.1-beta (USB, needs core 12991 or newer).

S:STARTUP-SEQUENCE
S:Startup-Sequence changed since R9.9.2 (A-GAMES: = SYS:Personal/Games/WHDLoad; new line C:Assign >NIL: A-GRAPHICS: SYS:Personal/Graphics; new line Run >NIL: QUIET C:DefIcons QUIET after AddDataTypes) and the Personal drawer is now left out on the Workbench (.backdrop).
Updates never change S: or .backdrop, so copy these lines by hand (or Leave Out the Personal drawer).

OLD AROS WINDOW THEMES
The old AROS window themes are gone since R9.9.17. An updated card can keep their files; you can remove them. Change the Startup-Sequence FIRST: the old one needs the theme drawer.

1. Make a copy of S:Startup-Sequence, open the original in an editor and
   remove these two blocks:
   - from the line "; Themes (Prefs/Appearance): THEME: is the chosen"
     up to, but not including, "C:Assign >NIL: REXX: S:"
   - from the line "; The theme's window decorator" up to, but not
     including, "; RTG screen: IPrefs"
2. Restart the V4.
3. Delete:
   SYS:Prefs/Presets/Themes (the whole drawer; keep Prefs/Presets)
   C:Decoration
   LIBS:decorator.library
   LIBS:decortheme.library
   ENVARC:SYS/theme.var
   ENVARC:SYS/themesize.var (if it is there)
   ENVARC:Zune/usethemeprefs (if it is there)
   SYS:Locale/Help/#?/Commands/Decoration.guide

