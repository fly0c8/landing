#!/usr/bin/env bash
# Publishes the committed version (HEAD) of the homepage to runwayperformance.com.
#
# Files are uploaded to a staging directory and swapped in with a rename, so
# visitors never load a mix of old and new files. The previous version is kept
# in /var/www/landing.prev. Everything in the repository except deploy/ and
# dotfiles is published.
#
# One-time server setup (already done): the runwayperformance.com block in
# /etc/caddy/Caddyfile serves /var/www/landing as static files.
#
#   deploy/deploy.sh
#   HOST=user@host URL=https://host deploy/deploy.sh
set -euo pipefail
cd "$(dirname "$0")/.."

HOST=${HOST:-root@runwayperformance.com}
URL=${URL:-https://runwayperformance.com}
WEB_ROOT=/var/www/landing
FILES=(. ':!deploy' ':!.*')

if [ -n "$(git status --porcelain -- "${FILES[@]}")" ]; then
	echo "ERROR: uncommitted changes in the homepage files; commit them first." >&2
	exit 1
fi

echo "Uploading $(git rev-parse --short HEAD) to $HOST ..."
ssh "$HOST" "rm -rf $WEB_ROOT.new && mkdir -p $WEB_ROOT.new"
git archive HEAD -- "${FILES[@]}" | ssh "$HOST" "tar -x --no-same-owner -C $WEB_ROOT.new"
ssh "$HOST" "set -e
	test -s $WEB_ROOT.new/index.html
	find $WEB_ROOT.new -type d -exec chmod 755 {} + && find $WEB_ROOT.new -type f -exec chmod 644 {} +
	rm -rf $WEB_ROOT.prev
	if [ -d $WEB_ROOT ]; then mv $WEB_ROOT $WEB_ROOT.prev; fi
	mv $WEB_ROOT.new $WEB_ROOT"

# Verify the live site serves exactly what was committed.
bad=0
while IFS= read -r -d '' f; do
	if ! curl -fsS "$URL/$f" | cmp -s - <(git show "HEAD:$f"); then
		echo "ERROR: $URL/$f does not match the commit" >&2
		bad=1
	fi
done < <(git ls-files -z -- "${FILES[@]}")
[ "$bad" = 0 ] || exit 1
echo "Deployed: $URL/"
