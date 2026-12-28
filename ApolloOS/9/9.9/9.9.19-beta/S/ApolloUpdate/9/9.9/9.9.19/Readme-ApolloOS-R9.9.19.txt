ApolloOS R9.9.19-beta needs core 12979 or newer and EXP 48.25-beta or newer: do not install it on an older core. Coming from R9.9.16-beta or older: install this version first, then flash core 12991 or newer. Older versions stop on that core with a yellow screen.

CORE 13011 AND NEWER: INSTALL THIS VERSION FIRST
These cores use two old instructions for something else. ApolloOS R9.9.18-beta and older then mix up registers between programs, which can crash the V4. This version no longer uses them. Install it and restart before you flash such a core.
Core 13017 and newer: use EXP 48.26-beta. On an older core stay with EXP 48.25-beta.

NEW IN THIS VERSION
- Task switch: ready for core 13011 and newer.
- The data cache bit is now on. It makes no measurable difference on core 12991.

IF YOU HAVE R9.9.18-beta
Just install this update with ApolloUpdate and restart. The steps below are only for older versions.

COMING FROM R9.9.17-beta OR OLDER: DO THIS FIRST
ApolloUpdate now keeps its data in S:ApolloUpdate, no longer in SYS:ApolloUpdate. Follow this order and do not restart the V4 before step 5 is done.

1. With ApolloUpdate, install only the new ApolloUpdate (0.141).
2. Start the new ApolloUpdate, click Cancel in its first requester and quit it.
3. In a Shell:
     Rename SYS:ApolloUpdate S:ApolloUpdate
4. In S:Startup-Sequence, change SYS:ApolloUpdate to S:ApolloUpdate in the two ROM lines, so that they read:
     If EXISTS S:ApolloUpdate/ROM/ROM
       C:ApolloMap >NIL: S:ApolloUpdate/ROM/ROM
   Without this the V4 starts the ROM in the flash, without a message.
5. Install ApolloOS R9.9.19-beta with ApolloUpdate, then restart.

If step 3 says that the object already exists, first do: Rename S:ApolloUpdate S:ApolloUpdate.old

YOUR OWN MUI SETTINGS ARE REPLACED (from R9.9.17-beta or older)
This update writes a new ENVARC:Zune/global.prefs. If you changed settings in Prefs/Zune, first do:
     Copy ENVARC:Zune/global.prefs ENVARC:Zune/global.prefs.old
To get them back later, copy that file over the new one and restart.

THEMES (since R9.9.17-beta)
SYS:Prefs/Appearance now changes the look of the whole system at once, without a restart. Light (the standard look) and Dark are included, and you can make your own. Test shows a theme for 15 seconds, Use keeps it until the next start, Save keeps it for good.
Accents in MUI programs are now grey instead of blue.

KNOWN PROBLEMS
- Renaming the same volume (a disk) more than once with pfs3aio 3.2-RC10-beta can damage memory (found in an emulator, not yet seen on a V4). Renaming a drawer, as in step 3, is something else.
- After quick theme switches, windows can change their order.
- Some open programs show new theme colours only when they draw again.

Not inside this update, install them separately in ApolloUpdate: ApolloAMP+ 27.1A0-beta and ApolloVNC 27.1A41-beta (both need core 12981 or newer), Amelinium 2.1.5.

S:STARTUP-SEQUENCE
S:Startup-Sequence changed since R9.9.2 (A-GAMES: = SYS:Personal/Games/WHDLoad; new line Run >NIL: QUIET C:DefIcons QUIET after AddDataTypes) and the Personal drawer is now left out on the Workbench (.backdrop).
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

