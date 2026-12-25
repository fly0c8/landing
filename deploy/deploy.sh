#!/usr/bin/env bash
# Builds the committed version (HEAD) of the homepage and publishes it to runwayperformance.com.
#
# Files are uploaded to a staging directory and swapped in with a rename, so
# visitors never load a mix of old and new files. The previous version is kept
# in /var/www/landing.prev. Needs Emscripten and CMake.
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
OUT=build-web

if [ -n "$(git status --porcelain)" ]; then
	echo "ERROR: uncommitted changes; commit them first." >&2
	exit 1
fi

GEN=()
command -v ninja >/dev/null && GEN=(-G Ninja)
rm -rf "$OUT" # no leftovers of removed files
emcmake cmake -S . -B "$OUT" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release
cmake --build "$OUT" -j

echo "Uploading $(git rev-parse --short HEAD) to $HOST ..."
ssh "$HOST" "rm -rf $WEB_ROOT.new && mkdir -p $WEB_ROOT.new"
tar -c -C "$OUT/site" . | ssh "$HOST" "tar -x --no-same-owner -C $WEB_ROOT.new"
ssh "$HOST" "set -e
	test -s $WEB_ROOT.new/index.html && test -s $WEB_ROOT.new/app.wasm
	find $WEB_ROOT.new -type d -exec chmod 755 {} + && find $WEB_ROOT.new -type f -exec chmod 644 {} +
	rm -rf $WEB_ROOT.prev
	if [ -d $WEB_ROOT ]; then mv $WEB_ROOT $WEB_ROOT.prev; fi
	mv $WEB_ROOT.new $WEB_ROOT"

# Verify the live site serves exactly what was just built.
bad=0
while IFS= read -r -d '' f; do
	if ! curl -fsS "$URL/$f" | cmp -s - "$OUT/site/$f"; then
		echo "ERROR: $URL/$f does not match the local build" >&2
		bad=1
	fi
done < <(cd "$OUT/site" && find . -type f -printf '%P\0')
[ "$bad" = 0 ] || exit 1
echo "Deployed: $URL/"
