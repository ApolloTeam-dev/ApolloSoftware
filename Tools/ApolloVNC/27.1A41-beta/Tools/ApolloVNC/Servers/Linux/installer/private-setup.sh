#!/bin/bash
# What encrypted sessions need from the system (see private.h), run as root by
# root-steps.sh and install-avnc:
# - the RAM folder ~/Downloads/ApolloVNC/private: a tmpfs in /etc/fstab. Videos
#   downloaded through Tor are only there without encryption, never on the disk
# - Ubuntu: a copy of bubblewrap that may create a sandbox for normal users
#
# Usage: private-setup.sh USER | --remove USER
# Exit code: 0 = ok, 1 = failed. @@WARN: see root-steps.sh

export LC_ALL=C
PATH=/usr/sbin:/usr/bin:/sbin:/bin

REMOVE=0
[ "$1" = "--remove" ] && { REMOVE=1; shift; }
user=$1
uid=$(id -u "$user" 2> /dev/null) && gid=$(id -g "$user") && home=$(getent passwd "$user" | cut -d: -f6)
[ "$(id -u)" = "0" ] && [ -n "$uid" ] && [ "$uid" != "0" ] && [ -d "$home" ] || { echo "@@WARN private-setup.sh: wrong user or no root rights"; exit 1; }

warn() { echo "@@WARN $*"; }
dir=$(realpath "$home")/Downloads/ApolloVNC/private
fstab=/etc/fstab
mark="# ApolloVNC: RAM folder for encrypted sessions of $user"
bwcopy=/usr/local/lib/apollovnc/bwrap
profile=/etc/apparmor.d/apollovnc-bwrap

# fstab without our two lines (the mark and the line after it)
others() { awk -v m="$mark" '$0 == m { getline; next } { print }' "$fstab"; }

# replace fstab by the text on stdin, with the same owner and mode
replace_fstab() {
	local new
	new=$(mktemp "$fstab.XXXXXX") || return 1
	if cat > "$new" && [ -s "$new" ] && chmod --reference="$fstab" "$new" && chown --reference="$fstab" "$new" && mv "$new" "$fstab"
	then
		systemctl daemon-reload 2> /dev/null
		return 0
	fi
	rm -f "$new"
	return 1
}

if [ $REMOVE -eq 1 ]
then
	rc=0
	if mountpoint -q "$dir"; then umount "$dir" || { warn "$dir is in use: it disappears at the next start."; }; fi
	if grep -qxF -- "$mark" "$fstab"; then others | replace_fstab || { warn "$fstab could not be changed."; rc=1; }; fi
	mountpoint -q "$dir" || rmdir "$dir" 2> /dev/null
	# still needed by another user?
	if ! grep -q '^# ApolloVNC: RAM folder for encrypted sessions of ' "$fstab"
	then
		if [ -e "$profile" ]; then apparmor_parser -R "$profile" 2> /dev/null; rm -f "$profile"; fi
		rm -f "$bwcopy"
		rmdir "${bwcopy%/*}" 2> /dev/null
	fi
	exit $rc
fi

# ---- the RAM folder ----
# as the user: root must not follow links in the home folder
runuser -u "$user" -- mkdir -p "$dir" || { warn "$dir could not be created."; exit 1; }
[ "$(realpath "$dir")" = "$dir" ] || { warn "$dir: there must be no links in this path."; exit 1; }

if mountpoint -q "$dir" && grep -qxF -- "$mark" "$fstab"
then
	echo "The RAM folder exists already: $dir"
else
	opts="rw,nosuid,nodev,noexec,size=60%,mode=0700,uid=$uid,gid=$gid"
	if ! mountpoint -q "$dir"
	then
		# noswap (Linux 6.4): the RAM is never written to the swap partition
		if mount -t tmpfs -o "$opts,noswap" tmpfs "$dir" 2> /dev/null
		then
			opts="$opts,noswap"
		elif mount -t tmpfs -o "$opts" tmpfs "$dir"
		then
			[ "$(wc -l < /proc/swaps)" -gt 1 ] && warn "This Linux kernel (older than 6.4) may write parts of the RAM folder to the swap partition."
		else
			warn "The RAM folder $dir could not be set up."
			exit 1
		fi
	elif findmnt -n -o OPTIONS --mountpoint "$dir" | grep -q noswap
	then
		opts="$opts,noswap"
	fi
	[ -e "$fstab.before-apollovnc" ] || cp -p "$fstab" "$fstab.before-apollovnc"
	esc=$(printf '%s' "$dir" | sed 's/\\/\\134/g; s/ /\\040/g; s/\t/\\011/g')
	if { others; printf '%s\n%s\n' "$mark" "tmpfs $esc tmpfs $opts,nofail 0 0"; } | replace_fstab
	then
		echo "RAM folder: $dir"
	else
		umount "$dir"
		warn "$fstab could not be changed: no RAM folder."
		exit 1
	fi
fi

# ---- the sandbox ----
sandbox_ok() { runuser -u "$user" -- "$1" --unshare-all --ro-bind / / true 2> /dev/null; }
if sandbox_ok bwrap || { [ -x "$bwcopy" ] && sandbox_ok "$bwcopy"; }
then
	echo "The sandbox works."
elif [ "$(cat /proc/sys/kernel/apparmor_restrict_unprivileged_userns 2> /dev/null)" = "1" ] && command -v bwrap > /dev/null
then
	# Ubuntu (23.10 and newer) only allows it to programs with a profile
	mkdir -p "${bwcopy%/*}" && install -m 755 "$(command -v bwrap)" "$bwcopy" &&
	cat > "$profile" <<EOP && apparmor_parser -r "$profile"
# ApolloVNC: its copy of bubblewrap may create a sandbox (downloads through Tor)
abi <abi/4.0>,
include <tunables/global>
profile apollovnc-bwrap $bwcopy flags=(unconfined) {
  userns,
}
EOP
	if sandbox_ok "$bwcopy"
	then
		echo "The sandbox works (with an AppArmor profile: $profile)."
	else
		warn "The sandbox for downloads through Tor does not work on this system: Get will refuse them in encrypted sessions."
	fi
else
	warn "The sandbox for downloads through Tor does not work on this system: Get will refuse them in encrypted sessions."
fi
exit 0
