#!/bin/bash
# The steps of the graphical uninstaller that need root (started by
# uninstaller.py with pkexec, once). Packages are never removed.
#
# Usage: uninstall-root.sh [options] [--dry-run]     only what is asked for:
#   --autologin    the automatic login set up by the graphical installer
#   --server       our Samba share, firewall rules and the RAM folder
#   --samba-login  with --server: the user's Samba password and the firewall
#                  rule for Samba too
#   --sudo-rights  the sudo rights added by install-avnc
#   --woe          WiFi-over-Ethernet (WoE.sh install)
#
# Lines starting with @@ are for the window, see root-steps.sh

export LC_ALL=C
PATH=/usr/sbin:/usr/bin:/sbin:/bin

AUTOLOGIN=0; SERVER=0; LOGIN=0; SUDO=0; WOE=0; DRY=0
for a in "$@"; do
	case "$a" in
		--autologin) AUTOLOGIN=1 ;;
		--server) SERVER=1 ;;
		--samba-login) LOGIN=1 ;;
		--sudo-rights) SUDO=1 ;;
		--woe) WOE=1 ;;
		--dry-run) DRY=1 ;;
		*) echo "@@FAIL unknown option $a"; exit 1 ;;
	esac
done

step() { echo "@@STEP $*"; }
warn() { echo "@@WARN $*"; }
fail() { echo "@@FAIL $*"; exit 1; }
# run a command (dry run: only show it)
run()  { echo "+ $*"; [ $DRY -eq 1 ] || "$@" < /dev/null; }

# replace the file $1 by the text on stdin, with the same owner and mode
replace() {
	local new
	new=$(mktemp "$1.XXXXXX") || return 1
	if cat > "$new" && { [ "$2" != "samba" ] || testparm -s "$new" > /dev/null 2>&1; } &&
		chmod --reference="$1" "$new" && chown --reference="$1" "$new" && mv "$new" "$1"
	then
		return 0
	fi
	rm -f "$new"
	return 1
}

# the user who started the uninstaller: from pkexec, not from an argument
if [ $DRY -eq 1 ]; then uid=$(id -u); else uid=${PKEXEC_UID:-}; fi
[ -n "$uid" ] && [ "$uid" != "0" ] || fail "This script is started by the uninstaller (as a normal user)."
[ $DRY -eq 1 ] || [ "$(id -u)" = "0" ] || fail "No root rights."
user=$(getent passwd "$uid" | cut -d: -f1)
home=$(getent passwd "$uid" | cut -d: -f6)
[ -n "$user" ] && [ -n "$home" ] || fail "Unknown user (id $uid)."

if [ $SERVER -eq 1 ]
then
	step "Removing the Samba share"
	conf=/etc/samba/smb.conf
	# the lines of our section only
	section() { awk '/^[ \t]*\[/ { on = (tolower($0) ~ /^[ \t]*\[[ \t]*apollovnc[ \t]*\]/) } on' "$conf" 2> /dev/null; }
	if [ -z "$(section)" ]
	then
		echo "There is no share [ApolloVNC]."
	elif ! section | sed -n 's/^[ \t]*path[ \t]*=[ \t]*//p' | grep -qxF -- "$home"
	then
		warn "The Samba share ApolloVNC belongs to another user or was changed: it was kept."
	elif [ $DRY -eq 1 ]
	then
		echo "+ remove the share [ApolloVNC] from $conf"
	elif awk '/^[ \t]*\[/ { skip = (tolower($0) ~ /^[ \t]*\[[ \t]*apollovnc[ \t]*\]/) } !skip' "$conf" | replace "$conf" samba
	then
		# our backup is not needed when nothing else has changed since
		cmp -s "$conf" "$conf.before-apollovnc" && rm -f "$conf.before-apollovnc"
	else
		warn "The Samba share could not be removed from $conf."
	fi

	if [ $LOGIN -eq 1 ]
	then
		step "Removing the Samba password of $user"
		if [ $DRY -eq 1 ]
		then
			echo "+ smbpasswd -x $user"
		elif pdbedit -L 2> /dev/null | cut -d: -f1 | grep -qxF -- "$user"
		then
			run smbpasswd -x "$user" || warn "The Samba password could not be removed."
		fi
	fi
	if systemctl is-active --quiet smbd
	then
		run systemctl restart smbd || warn "Samba could not be restarted."
	fi

	step "Removing the RAM folder"
	run /bin/bash "$(dirname "${BASH_SOURCE[0]}")/private-setup.sh" --remove "$user" || warn "The RAM folder could not be removed from /etc/fstab."

	if command -v ufw > /dev/null
	then
		step "Removing the firewall rules"
		rules=(5555 5900/tcp)
		[ $LOGIN -eq 1 ] && rules+=(samba)
		for r in "${rules[@]}"; do
			run ufw delete allow "$r" || warn "The firewall rule for $r could not be removed."
		done
	fi
fi

login=/etc/lightdm/lightdm.conf.d/50-apollovnc-autologin.conf
if [ $AUTOLOGIN -eq 1 ]
then
	step "Switching off the automatic login"
	if grep -qxF -- "autologin-user=$user" "$login" 2> /dev/null
	then
		run rm -f "$login" || warn "$login could not be deleted."
	elif [ -e "$login" ]
	then
		warn "The automatic login belongs to another user: it was kept."
	fi
fi

if [ $SUDO -eq 1 ]
then
	step "Removing the sudo rights added by install-avnc"
	run rm -f "/etc/sudoers.d/apollovnc-$uid" || warn "The sudo rights could not be removed."
fi

if [ $WOE -eq 1 ]
then
	step "Removing WiFi-over-Ethernet"
	run rm -f /usr/local/sbin/WoE_run || warn "/usr/local/sbin/WoE_run could not be deleted."
	conf=/etc/dnsmasq.conf
	start="# --- WoE CONFIG START ---"; end="# --- WoE CONFIG END ---"
	# only a complete block (sed would delete up to the end of the file)
	if grep -qxF -- "$start" "$conf" 2> /dev/null && grep -qxF -- "$end" "$conf"
	then
		if [ $DRY -eq 1 ]
		then
			echo "+ remove the WoE block from $conf"
		elif sed "/^$start\$/,/^$end\$/d" "$conf" | replace "$conf"
		then
			if grep -qE '^[[:space:]]*[^#[:space:]]' "$conf" || ls /etc/dnsmasq.d/*.conf > /dev/null 2>&1
			then
				run systemctl restart dnsmasq || warn "dnsmasq could not be restarted."
			else
				# not used for anything else
				run systemctl disable --now dnsmasq || warn "dnsmasq could not be stopped."
			fi
		else
			warn "The WoE settings could not be removed from $conf."
		fi
	fi
	# Ubuntu: WoE.sh replaced systemd-resolved by a fixed name server
	if grep -qi '^ID=ubuntu' /etc/os-release && [ ! -L /etc/resolv.conf ] &&
		[ "$(cat /etc/resolv.conf 2> /dev/null)" = "nameserver 8.8.8.8" ]
	then
		run systemctl enable --now systemd-resolved
		if [ $DRY -eq 1 ] || { systemctl is-active --quiet systemd-resolved && [ -e /run/systemd/resolve/stub-resolv.conf ]; }
		then
			run ln -sf ../run/systemd/resolve/stub-resolv.conf /etc/resolv.conf || warn "/etc/resolv.conf could not be restored."
		else
			warn "systemd-resolved could not be started: the name server 8.8.8.8 stays in /etc/resolv.conf."
		fi
	fi
fi
echo "@@DONE"
