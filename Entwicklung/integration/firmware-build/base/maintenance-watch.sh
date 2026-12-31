#!/bin/sh
# Independent from extension boot and OTA; parent survives web failure.
child=''
stop(){ if [ -n "$child" ]; then kill "$child" 2>/dev/null; wait "$child" 2>/dev/null; fi; exit 0; }
trap stop 1 2 15
while true; do
  /app/jollywell/maintenance-agent /conf/jollywell >/tmp/halowdeck-maintenance.log 2>&1 &
  child=$!
  wait "$child"
  child=''
  sleep 2
done
