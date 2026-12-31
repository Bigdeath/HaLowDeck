#!/bin/sh
# Local authenticated owner action; RAM upload -> signed internal inactive slot.
# Never touch other config files or original firmware/recordings.
set -eu
BASE=/app/jollywell
CONF=/conf/jollywell
R=/tmp/jollywell
UPLOAD="$R/ota-upload"
INT="$CONF/ota-internal"
grep -q ' /conf jffs2 rw[, ]' /proc/mounts || { echo 'Interner Speicher nicht beschreibbar'; exit 1; }
[ -d "$INT" ] && [ ! -L "$INT" ] && [ -d "$UPLOAD" ] && [ ! -L "$UPLOAD" ] && [ -f "$BASE/trusted-key.bin" ] || exit 1
mkdir "$R/ota-install.lock" || exit 1
trap 'rmdir "$R/ota-install.lock"' 0
set -- $("$BASE/ota-state" "$CONF" inactive)
[ "$#" = 2 ] || exit 1
slot="$1";floor="$2";case "$slot" in 1) target=slot-a.jwu;;2) target=slot-b.jwu;;*) exit 1;;esac
version=$("$BASE/ota-verify" "$UPLOAD/update.jwu" "$BASE/trusted-key.bin" "$floor" --inspect-internal)
case "$version" in ''|*[!0-9]*) exit 1;;esac
status=$("$BASE/ota-state" "$CONF" status)
set -- $status
[ "$#" = 8 ] || exit 1
active=${1#active=};av=${2#version=};previous=${3#previous=};pending=${5#pending=}
[ "$pending" = 0 ] && [ "$active" != "$slot" ] || exit 1
# Confirm last known-good active internal package before retiring an inactive
# previous package. The immutable base is always the last fallback.
case "$active" in
 0) ;;
 1|2) if [ "$active" = 1 ]; then old=slot-a.jwu;else old=slot-b.jwu;fi
      [ "$("$BASE/ota-verify" "$INT/$old" "$BASE/trusted-key.bin" "$((av-1))" --inspect-internal)" = "$av" ] || exit 1 ;;
 *) exit 1;;
esac
if [ "$previous" = "$slot" ];then "$BASE/ota-state" "$CONF" discard-previous "$slot"; fi
# Only a verified new package and explicit Apply action may replace the
# inactive named file. Never delete or overwrite the active package.
[ ! -L "$INT/$target" ] || exit 1
if [ -e "$INT/$target" ];then [ -f "$INT/$target" ] || exit 1;rm "$INT/$target";fi
"$BASE/ota-copy" "$UPLOAD" update.jwu "$INT" "$target" --internal
check=$("$BASE/ota-verify" "$INT/$target" "$BASE/trusted-key.bin" "$floor" --inspect-internal)
[ "$version" = "$check" ] || exit 1
"$BASE/ota-state" "$CONF" prepare "$slot" "$version"
echo "PENDING $version"
