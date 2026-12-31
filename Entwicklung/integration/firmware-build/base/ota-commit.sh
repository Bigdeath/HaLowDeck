#!/bin/sh
set -eu
R=/tmp/jollywell; CONF=/conf/jollywell; BASE=/app/jollywell
[ -f "$R/trial-info" ] || exit 1
set -- $(cat "$R/trial-info")
[ "$#" = 2 ] || exit 1
"$BASE/ota-state" "$CONF" commit "$1" "$2"
echo 'COMMITTED'
