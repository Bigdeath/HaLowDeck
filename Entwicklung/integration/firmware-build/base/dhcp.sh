#!/bin/sh
# Only virtual camera DHCP; never replaces original routes or DNS.
case "$interface" in jwslot2) metric=502;; jwslot3) metric=503;; jwslot4) metric=504;; *) exit 1;; esac
R=/tmp/jollywell/runtime
[ -d "$R" ] && [ -f "$R/original-ip" ] || exit 1
case "$1" in
 deconfig) [ ! -f "$R/ip.$interface" ] || echo 1 > "$R/changed.$interface"; exit 0;;
 bound|renew) ;;
 *) exit 0;;
esac
case "$ip" in 192.168.133.*) ;; *) exit 1;; esac
[ "$ip" != "$(cat "$R/original-ip")" ] && [ "$ip" != 192.168.133.1 ] || exit 1
if [ -f "$R/ip.$interface" ]; then
 [ "$ip" = "$(cat "$R/ip.$interface")" ] || echo 1 > "$R/changed.$interface"
 exit 0
fi
ip addr add "$ip/32" dev "$interface" && ifconfig "$interface" broadcast 192.168.133.255 && ip route add 192.168.133.0/24 dev "$interface" src "$ip" metric "$metric" && echo "$ip" > "$R/ip.$interface"
