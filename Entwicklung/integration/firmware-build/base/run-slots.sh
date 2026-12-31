#!/bin/sh
# Service-side launcher, original interfaces and services never modified.
set -eu
[ "$#" = 1 ] || exit 2
P="$1"; CONF=/conf/jollywell; R=/tmp/jollywell/runtime
case "$P" in /app/jollywell/bin|/tmp/jollywell/stage/bin) ;; *) exit 2;; esac
grep -q ' /tmp tmpfs ' /proc/mounts || exit 1
"$P/settings-cli" "$CONF" validate || exit 1
grep -q '^slot/[234]/enabled/set=ON$' "$CONF/settings" || exit 0
# Each installation owns its virtual identities. No shared or default PIN.
# This file is created by the PC provisioning tool, never shipped in Git.
[ -f "$CONF/slot-identities" ] && [ ! -L "$CONF/slot-identities" ] || exit 1
IFS=' ' read -r pin mac2 mac3 mac4 extra < "$CONF/slot-identities" || exit 1
[ -z "$extra" ] || exit 1
case "$pin" in ''|*[!0-9]*) exit 1;;esac
[ "${#pin}" = 6 ] || exit 1
for mac in "$mac2" "$mac3" "$mac4"; do
 echo "$mac" | grep -Eq '^02(:[0-9a-f]{2}){5}$' || exit 1
done
[ "$mac2" != "$mac3" ] && [ "$mac2" != "$mac4" ] && [ "$mac3" != "$mac4" ] || exit 1
original=$(ifconfig hg0 2>/dev/null | sed -n 's/.*inet addr:\([0-9.]*\).*/\1/p')
case "$original" in 192.168.133.*) ;; *) exit 1;; esac
[ "$original" != 192.168.133.1 ] || exit 1
for d in jwslot2 jwslot3 jwslot4 jwtest0; do if ip link show "$d" >/dev/null 2>&1; then exit 1; fi; done
created='';pids='';sup=''
cleanup(){
 [ -z "$sup" ] || { kill "$sup" 2>/dev/null || true; wait "$sup" 2>/dev/null || true; }
 for p in $pids; do kill "$p" 2>/dev/null || true; done
 sleep 1
 for d in $created; do ip link delete "$d" 2>/dev/null || true; done
}
trap cleanup 0
trap 'exit 1' 1 2 15
umask 077
rm -f "$R/ip.jwslot2" "$R/ip.jwslot3" "$R/ip.jwslot4" "$R/changed.jwslot2" "$R/changed.jwslot3" "$R/changed.jwslot4" "$R/wanted"
echo "$original" > "$R/original-ip"
for n in 2 3 4; do
 case "$n" in 2) mac="$mac2";;3) mac="$mac3";;4) mac="$mac4";;esac
 iface=jwslot$n
 ip link add link hg0 name "$iface" type macvlan mode bridge
 created="$created $iface"
 ip link set "$iface" address "$mac"; ip link set "$iface" up
 udhcpc -i "$iface" -f -n -t 2 -T 3 -s /app/jollywell/dhcp.sh -R &
 pids="$pids $!"
 i=0
 while [ ! -s "$R/ip.$iface" ] && [ "$i" -lt 7 ]; do sleep 1; i=$((i+1)); done
 [ -s "$R/ip.$iface" ] || exit 1
done
p2=$(cat "$R/ip.jwslot2");p3=$(cat "$R/ip.jwslot3");p4=$(cat "$R/ip.jwslot4")
[ "$p2" != "$p3" ] && [ "$p2" != "$p4" ] && [ "$p3" != "$p4" ] || exit 1
JW_MULTI_STREAM=1 LD_LIBRARY_PATH=/app/lib:/lib "$P/supervisor" "$CONF" "$R" "$P/slot-runtime" "$P/live-source" 192.168.133.1 "$pin" "$p2,$p3,$p4" --service &
sup=$!
while kill -0 "$sup" 2>/dev/null; do
 [ ! -e "$R/changed.jwslot2" ] && [ ! -e "$R/changed.jwslot3" ] && [ ! -e "$R/changed.jwslot4" ] || break
 current=$(ifconfig hg0 2>/dev/null | sed -n 's/.*inet addr:\([0-9.]*\).*/\1/p')
 [ "$current" = "$original" ] || break
 if [ -r /sys/class/net/hg0/carrier ] && [ "$(cat /sys/class/net/hg0/carrier)" = 0 ]; then break; fi
 sleep 2
done
