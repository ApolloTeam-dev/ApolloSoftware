#!/bin/bash
# Locks the screen right after an AUTOMATIC login: the desktop (and
# ApolloVNCServer) is started, but the Linux password must be entered, here
# or with ApolloVNC. After a login with the password nothing is locked.
#
# Started at login by ~/.config/autostart/ApolloVNCLock.desktop (written by
# install-avnc / install-avnc-gui, needs the MATE screensaver).

export LC_ALL=C

# how did this session start? lightdm-autologin = without a password.
# Unknown: better lock once too often
service=$(loginctl show-session "$XDG_SESSION_ID" -p Service --value 2> /dev/null)
case "$service" in
	""|*autologin*) ;;
	*) exit 0 ;;
esac

# the screensaver may not be running yet: try it for about 30 seconds
for i in $(seq 100)
do
	mate-screensaver-command --lock > /dev/null 2>&1
	sleep 0.3
	mate-screensaver-command --query 2> /dev/null | grep -q "is active" && exit 0
done

text="ApolloVNC: the screen could NOT be locked after the automatic login."
echo "$text" >&2
zenity --warning --no-markup --title="ApolloVNC" --text="$text" 2> /dev/null
exit 1
