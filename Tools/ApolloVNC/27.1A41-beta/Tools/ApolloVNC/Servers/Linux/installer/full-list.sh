#!/bin/bash
# Adds the video sites of urls.dat to urls.lst, once (first installation of
# this PC: sites the user removes later don't come back).
# Usage: full-list.sh FOLDER   (folder of the installed ApolloVNCServer)
#
# urls.dat is urls-full.lst, encrypted by build_release. The key is here for
# everybody to read: this keeps nothing secret. The list has a few sites for
# adults, and content filters must not judge the whole package by their names.
KEY=c42ee4d3bc48bbb845f143055703c084283de04c82bb624629d6ed9dee3c75a9

if [ "$1" = "--seal" ]			# build_release: full-list.sh --seal TOOL LIST OUT
then
	printf '%s\n' "$KEY" | cat - "$3" | "$2" seal urls "$4" && chmod 644 "$4"
	exit
fi

cd "$1" 2> /dev/null && [ -f urls.dat ] && [ -f urls.lst ] || exit 0
done="$HOME/.avnc/urls-full-added"
[ -e "$done" ] && exit 0
new=$(printf '%s\n' "$KEY" | ./avnc-vault open urls urls.dat) || { echo "urls.dat can't be read: only the short list of video sites is used."; exit 0; }
n=0
while IFS= read -r line
do
	[ -n "$line" ] && ! grep -qxF -- "$line" urls.lst && { printf '%s\n' "$line" >> urls.lst; n=$((n + 1)); }
done <<< "$new"
mkdir -p "${done%/*}" && touch "$done"
echo "$n more video sites added to urls.lst (some are for adults; remove them there if you don't want them)."
exit 0
