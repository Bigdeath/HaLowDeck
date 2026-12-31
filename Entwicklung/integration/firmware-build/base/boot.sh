#!/bin/sh
# OEM daemon starts independently. This service is optional and fail-closed.
umask 077
set -f
BASE=/app/jollywell; CONF=/conf/jollywell; R=/tmp/jollywell; INT="$CONF/ota-internal"; BASE_BUILD=8
echo 'HaLowDeck startup: checking mounts'
grep -q ' /conf jffs2 rw[, ]' /proc/mounts || { echo 'Missing writable config mount'; exit 0; }
grep -q ' /tmp tmpfs ' /proc/mounts || exit 0
[ ! -L "$CONF" ] || exit 0
[ -d "$CONF" ] || mkdir "$CONF" || exit 0
chmod 700 "$CONF" || exit 0
[ ! -L "$INT" ] || exit 0
[ -d "$INT" ] || mkdir "$INT" || exit 0
chmod 700 "$INT" || exit 0
[ ! -L "$R" ] || exit 0
[ -d "$R" ] || mkdir "$R" || exit 0
mkdir -p "$R/runtime" "$R/stage" "$R/ota-upload" || exit 0
echo "HaLowDeck startup: settings"
"$BASE/bin/settings-cli" "$CONF" init || echo "Settings init fehlgeschlagen; Wartung bleibt unabhängig." >&2
echo "HaLowDeck startup: OTA state"
"$BASE/ota-state" "$CONF" init || echo "OTA init fehlgeschlagen; starte feste Basis ohne OTA." >&2
web='';mq='';slots='';wip='';broker='';selected=0;selected_version=$BASE_BUILD;mode=active
stop_pid(){ [ -z "$1" ] || { kill "$1" 2>/dev/null || true; wait "$1" 2>/dev/null || true; }; }
stop_all(){ stop_pid "$web";stop_pid "$mq";stop_pid "$slots";web='';mq='';slots='';wip='';broker=''; }
clear_stage(){
 for n in settings-cli web-config mqtt-config slot-runtime live-source supervisor VERSION; do rm -f "$R/stage/bin/$n"; done
 rmdir "$R/stage/bin" 2>/dev/null || true
 rm -f "$R/trial-info"
}
trap 'stop_all;clear_stage;rm -f "$R/selected-info" "$R/selected-info.new"' 0
trap 'exit 0' 1 2 15
select_payload(){
 P="$BASE/bin"; selected=0;selected_version=$BASE_BUILD;mode=active
 clear_stage
 info=$("$BASE/ota-state" "$CONF" begin) || return
 set -- $info
 [ "$#" = 3 ] || return
 case "$1" in trial|active) mode="$1";;*) return;;esac
 case "$2" in 0) return;;1) pkg=slot-a.jwu;;2) pkg=slot-b.jwu;;*) return;;esac
 case "$3" in ''|*[!0-9]*) return;;esac
 [ "$3" -gt "$BASE_BUILD" ] || return
 if [ -d "$INT" ] && [ ! -L "$INT" ] && [ -f "$BASE/trusted-key.bin" ] && mkdir "$R/stage/bin" &&
    "$BASE/ota-verify" "$INT/$pkg" "$BASE/trusted-key.bin" "$(($3-1))" --stage-internal "$R/stage/bin" >/dev/null &&
    [ "$(cat "$R/stage/bin/VERSION")" = "$3" ]; then
   P="$R/stage/bin";selected="$2";selected_version="$3"
   [ "$mode" != trial ] || echo "$selected $selected_version" > "$R/trial-info"
 else
   clear_stage
   if [ "$mode" = trial ]; then if "$BASE/ota-state" "$CONF" fail "$2" "$3"; then select_payload; return; fi; fi
   mode=active
 fi
}
publish_selection(){
 # /tmp tmpfs, no persistent OTA-state mutation. The web service reports
 # actually selected code independently of the stored active slot.
 echo "$selected $selected_version" > "$R/selected-info.new" &&
 mv -f "$R/selected-info.new" "$R/selected-info"
}
echo "HaLowDeck startup: select base/payload"
select_payload
publish_selection
echo "HaLowDeck startup: service loop"
ticks=0;slot_backoff=0;web_backoff=0;mq_backoff=0;sd_backoff=0
while true; do
 # Optional update only after a fully verified immutable-base state transition.
 st=$("$BASE/ota-state" "$CONF" status 2>/dev/null) || st=''
 if [ "$mode" = trial ]; then
   if echo "$st" | grep -q "^active=$selected version=$selected_version .* pending=0 "; then mode=active;rm -f "$R/trial-info";
   elif [ "$ticks" -ge 300 ] || ! echo "$st" | grep -q " pending=$selected pending_version=$selected_version attempted=1 "; then
     "$BASE/ota-state" "$CONF" fail "$selected" "$selected_version" 2>/dev/null || true
     stop_all;select_payload;publish_selection;ticks=0
   fi
 elif echo "$st" | grep -q ' pending=[12] .* attempted=0 '; then stop_all;select_payload;publish_selection;ticks=0
 elif [ "$selected" -ne 0 ] && ! echo "$st" | grep -q "^active=$selected version=$selected_version "; then stop_all;select_payload;publish_selection;ticks=0
 elif [ "$selected" -eq 0 ] && [ "$sd_backoff" -eq 0 ] &&
      echo "$st" | grep -q '^active=[12] version=[0-9][0-9]* .* pending=0 ' &&
      [ -d "$INT" ] && [ ! -L "$INT" ]; then
   # The immutable base stays usable until the committed INTERNAL slot
   # is fully verified. Retry invalid or temporarily unavailable packages
   # with backoff; the SD card is never consulted for boot.
   sd_backoff=5
   select_payload
   if [ "$selected" -ne 0 ]; then
     stop_all;publish_selection;ticks=0;slot_backoff=0;web_backoff=0;mq_backoff=0
   fi
 fi
 ipaddr=$(ifconfig wlan0 2>/dev/null | sed -n 's/.*inet addr:\([0-9.]*\).*/\1/p')
 case "$ipaddr" in 192.168.*|10.*|172.*) ;; *) ipaddr='';;esac
 if [ "$ipaddr" != "$wip" ]; then stop_pid "$web";web='';wip="$ipaddr";web_backoff=0;fi
 if [ -n "$web" ] && ! kill -0 "$web" 2>/dev/null; then wait "$web" 2>/dev/null || true;web='';web_backoff=5;fi
 if [ -z "$web" ] && [ -n "$wip" ] && [ -f "$CONF/web-auth" ] && [ "$web_backoff" -eq 0 ]; then "$P/web-config" "$wip" 8765 "$CONF" --password >/tmp/halowdeck-web.log 2>&1 & web=$!;fi
 newbroker='';[ ! -f "$CONF/mqtt-settings" ] || newbroker=$(md5sum "$CONF/mqtt-settings")
 if [ "$newbroker" != "$broker" ]; then stop_pid "$mq";mq='';broker="$newbroker";mq_backoff=0;fi
 if [ -n "$mq" ] && ! kill -0 "$mq" 2>/dev/null; then wait "$mq" 2>/dev/null || true;mq='';mq_backoff=5;fi
 if [ -z "$mq" ] && [ -n "$broker" ] && [ "$mq_backoff" -eq 0 ]; then "$P/mqtt-config" --configured "$CONF" >/dev/null 2>&1 & mq=$!;fi
 if [ -n "$slots" ] && ! kill -0 "$slots" 2>/dev/null; then wait "$slots" 2>/dev/null || true;slots='';slot_backoff=10;fi
 if [ -z "$slots" ] && [ -n "$wip" ] && [ "$slot_backoff" -eq 0 ] && grep -q '^slot/[234]/enabled/set=ON$' "$CONF/settings"; then "$BASE/run-slots.sh" "$P" >/dev/null 2>&1 & slots=$!;fi
 [ "$web_backoff" -eq 0 ] || web_backoff=$((web_backoff-1))
 [ "$mq_backoff" -eq 0 ] || mq_backoff=$((mq_backoff-1))
 [ "$slot_backoff" -eq 0 ] || slot_backoff=$((slot_backoff-1))
 [ "$sd_backoff" -eq 0 ] || sd_backoff=$((sd_backoff-1))
 ticks=$((ticks+1));sleep 2
done
