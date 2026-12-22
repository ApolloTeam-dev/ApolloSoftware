#!/bin/bash
# The steps of the graphical installer that need root (started by
# installer.py with pkexec, once): packages, Samba, firewall, autologin.
#
# Usage: root-steps.sh [--autologin=on|off] [--dry-run]
#        ApolloVNC password on stdin; without --autologin it is not touched
#
# Lines starting with @@ are for the window, all others go to its log:
#   @@STEP text   a new step        @@WARN text   goes on, shown at the end
#   @@FAIL text   stopped           @@DONE        everything finished

export LC_ALL=C DEBIAN_FRONTEND=noninteractive
PATH=/usr/sbin:/usr/bin:/sbin:/bin

AUTOLOGIN=; DRY=0
for a in "$@"; do
	case "$a" in
		--autologin=on|--autologin=off) AUTOLOGIN=${a#*=} ;;
		--dry-run) DRY=1 ;;
		*) echo "@@FAIL unknown option $a"; exit 1 ;;
	esac
done

step() { echo "@@STEP $*"; }
warn() { echo "@@WARN $*"; }
fail() { echo "@@FAIL $*"; exit 1; }
# run a command (dry run: only show it)
run()  { echo "+ $*"; [ $DRY -eq 1 ] || "$@" < /dev/null; }

# the user who started the installer: from pkexec, not from an argument
if [ $DRY -eq 1 ]; then uid=$(id -u); else uid=${PKEXEC_UID:-}; fi
[ -n "$uid" ] && [ "$uid" != "0" ] || fail "This script is started by install-avnc-gui (as a normal user)."
[ $DRY -eq 1 ] || [ "$(id -u)" = "0" ] || fail "No root rights."
user=$(getent passwd "$uid" | cut -d: -f1)
home=$(getent passwd "$uid" | cut -d: -f6)
[ -n "$user" ] && [ -d "$home" ] || fail "Unknown user (id $uid)."

IFS= read -r pw
[ ${#pw} -ge 1 ] && [ ${#pw} -le 8 ] || fail "The password must have 1 to 8 characters."

# another apt / the update manager may be running: wait up to 2 minutes
APT=(apt-get -y -o DPkg::Lock::Timeout=120 -o Dpkg::Options::=--force-confdef -o Dpkg::Options::=--force-confold)

step "Reading the package lists"
run "${APT[@]}" update || warn "The package lists could not be updated completely."

step "Installing the needed packages"
packages=(samba smbclient cifs-utils lhasa unzip xclip libx11-dev x11vnc ffmpeg)
command -v caja > /dev/null && packages+=(caja-share)
run "${APT[@]}" install "${packages[@]}" || fail "The packages could not be installed (see the details)."

step "Setting up the Samba share"
conf=/etc/samba/smb.conf
if [ $DRY -eq 1 ]
then
	echo "+ share [ApolloVNC] = $home for the user $user in $conf"
else
	[ -f "$conf" ] || fail "$conf is missing."
	# the file before the first change
	[ -e "$conf.before-apollovnc" ] || cp -p "$conf" "$conf.before-apollovnc"
	new=$(mktemp "$conf.XXXXXX") || fail "Can't write to /etc/samba."
	trap 'rm -f "$new"' EXIT
	# only the section [ApolloVNC] is replaced, everything else stays
	awk '/^[ \t]*\[/ { skip = (tolower($0) ~ /^[ \t]*\[[ \t]*apollovnc[ \t]*\]/) } !skip' "$conf" > "$new" &&
	cat >> "$new" <<EOS || fail "Can't write the Samba configuration."
[ApolloVNC]
    comment = Share the Magic of ApolloVNC ;-)
    path = $home
    read only = no
    browsable = yes
    guest ok = no
    valid users = $user
    create mask = 0775
EOS
	testparm -s "$new" > /dev/null 2>&1 || fail "The new Samba configuration is not valid, the old one was kept."
	chmod --reference="$conf" "$new" && chown --reference="$conf" "$new" && mv "$new" "$conf" ||
		fail "Can't write $conf."
fi

step "Setting the Samba password of $user"
if [ $DRY -eq 1 ]
then
	echo "+ smbpasswd -s -a $user"
else
	printf '%s\n%s\n' "$pw" "$pw" | smbpasswd -s -a "$user" || fail "The Samba password could not be set."
	pdbedit -L 2> /dev/null | cut -d: -f1 | grep -qxF -- "$user" || fail "Samba doesn't know the user $user."
fi

step "Starting Samba"
run systemctl enable smbd || warn "Samba may not start by itself after a reboot."
run systemctl restart smbd || fail "Samba could not be started."

if command -v ufw > /dev/null
then
	step "Opening the firewall"
	for r in samba 5555 5900/tcp; do
		run ufw allow "$r" || warn "The firewall rule for $r could not be added."
	done
else
	echo "No ufw firewall installed: no rules needed."
fi

step "Testing the Samba login"
if [ $DRY -eq 1 ]
then
	echo "+ smbclient //localhost/ApolloVNC (user $user)"
else
	ok=0
	for i in 1 2 3 4 5; do
		# the login data from a pipe: not in the process list
		smbclient //localhost/ApolloVNC -A <(printf 'username = %s\npassword = %s\n' "$user" "$pw") -c 'pwd' < /dev/null && { ok=1; break; }
		sleep 1
	done
	[ $ok -eq 1 ] || warn "The test login to the Samba share failed: the Amiga may not be able to use the share."
fi

# only our own file is written or removed, never the user's lightdm.conf
login=/etc/lightdm/lightdm.conf.d/50-apollovnc-autologin.conf
if [ "$AUTOLOGIN" = "on" ]
then
	step "Setting up the automatic login of $user"
	if [ $DRY -eq 1 ]
	then
		echo "+ autologin-user=$user in $login"
	elif ! { mkdir -p "${login%/*}" &&
		printf '%s\n' "# Automatic login, created by install-avnc-gui (delete this file to switch it off)" \
			"[Seat:*]" "autologin-user=$user" "autologin-user-timeout=0" > "$login" && chmod 644 "$login"; }
	then
		rm -f "$login"
		warn "The automatic login could not be set up."
	# another file may override ours: ask LightDM what it really uses
	elif ! lightdm --show-config 2>&1 | grep -qE "^([A-Z]+ +)?autologin-user=$user\$"
	then
		rm -f "$login"
		warn "The automatic login could not be set up: LightDM doesn't use the setting."
	fi
elif [ "$AUTOLOGIN" = "off" ]
then
	step "Switching off the automatic login"
	run rm -f "$login" || warn "$login could not be deleted."
fi
echo "@@DONE"
