#!/bin/sh
# Local authenticated owner action; never touches recording directories.
set -eu
BASE=/app/jollywell
CONF=/conf/jollywell
SD=/mnt/sdcard/JollyWell
R=/tmp/jollywell
grep -q '^/dev/mmcblk[^ ]* /mnt/sdcard [^ ]* rw[, ]' /proc/mounts || { echo 'Keine beschreibbare SD-Karte'; exit 1; }
[ -d "$SD" ] && [ ! -L "$SD" ] && [ -f "$BASE/trusted-key.bin" ] && [ -d "$R" ] || exit 1
mkdir "$R/ota-install.lock" || exit 1
trap 'rmdir "$R/ota-install.lock"' 0
set -- $("$BASE/ota-state" "$CONF" inactive)
[ "$#" = 2 ] || exit 1
slot="$1"; floor="$2";case "$slot" in 1) target=slot-a.jwu;;2) target=slot-b.jwu;;*) exit 1;;esac
version=$("$BASE/ota-verify" "$SD/update.jwu" "$BASE/trusted-key.bin" "$floor" --inspect)
case "$version" in ''|*[!0-9]*) exit 1;;esac
"$BASE/ota-copy" "$SD" update.jwu "$SD" "$target"
check=$("$BASE/ota-verify" "$SD/$target" "$BASE/trusted-key.bin" "$floor" --inspect)
[ "$version" = "$check" ] || exit 1
"$BASE/ota-state" "$CONF" prepare "$slot" "$version"
echo "PENDING $version"
