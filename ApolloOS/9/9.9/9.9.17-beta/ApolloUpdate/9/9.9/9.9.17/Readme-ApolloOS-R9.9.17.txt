ApolloOS R9.9.17-beta needs core 12979 or newer (128-bit AMMX): do not install it on an older core. For SVN core r12991 and newer it is required: older versions copy too many bytes there and stop with a yellow screen.
S:Startup-Sequence changed since R9.9.2 (A-GAMES: = SYS:Personal/Games/WHDLoad; new line Run >NIL: QUIET C:DefIcons QUIET after AddDataTypes) and the Personal drawer is now left out on the Workbench (.backdrop).
Updates never change S: or .backdrop, so copy these lines by hand (or Leave Out the Personal drawer).

Window themes are gone from ApolloOS R10. Your windows always use the
ApolloOS look. Prefs/Appearance now only sets how windows behave.

An updated card keeps the old theme files. They no longer change your
windows. Only if you had switched on "Override Zune configuration" does
the old theme still set the Zune settings at every start, until step 1.
You can remove the files. Change the Startup-Sequence FIRST: the old one
needs the theme drawer.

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

