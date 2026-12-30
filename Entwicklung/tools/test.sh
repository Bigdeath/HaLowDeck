#!/bin/sh
# Native regression suite; uses temporary host binaries and synthetic fixtures.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d)
trap 'rm -rf "$T"' 0
export JW_TEST_BIN_DIR="$T"
CC="${CC:-cc}"
ZIG="${ZIG:-zig}"
cc_test(){ out="$1"; shift; "$CC" -std=c99 -O2 "$@" -o "$T/$out"; }
make check
cc_test jw-settings-cli jw_settings_cli.c jw_config_store.c jw_slot_config.c
cc_test jw-auth-cli jw_auth_cli.c jw_password.c jw_crypto.c
cc_test jw-ota-state jw_ota_state.c
cc_test jw-ota-copy jw_ota_copy.c
cc_test jw-mqtt-config jw_mqtt_config.c jw_config_store.c jw_slot_config.c jw_mqtt_settings.c
cc_test jw-web-config jw_web_config.c jw_config_store.c jw_slot_config.c jw_password.c jw_crypto.c jw_mqtt_settings.c jw_ota_web.c
"$ZIG" build-obj jw_ed25519.zig -target native -O ReleaseSmall -lc -femit-bin="$T/ed25519.o"
cc_test jw-ota-verify jw_ota_verify.c jw_crypto.c "$T/ed25519.o"
cc_test jw-rtsp-keepalive rtsp_pull.c h264_rtp.c
cc_test config-store test_config_store.c jw_config_store.c jw_slot_config.c
"$T/config-store"
cc_test slot-config test_slot_config.c jw_slot_config.c
"$T/slot-config"
cc_test media-gate test_media_gate.c jw_media_gate.c
"$T/media-gate"
cc_test stream-switch test_stream_switch.c jw_stream_switch.c
"$T/stream-switch"
mkdir "$T/sd-volume"
cc_test sd-io "-DJW_OTA_MOUNTS=\"$T/mounts\"" "-DJW_OTA_SD=\"$T/sd-volume\"" test_sd_io.c
"$T/sd-io"
for file in test_ota_copy.py test_ota_verify.py test_ota_state.py test_ota_stage.py test_web_config.py test_web_password.py test_mqtt_config.py test_web_ota_mqtt.py test_gvffs_ota.py test_boot_policy.py; do python3 "$file"; done
python3 tests/test_provision.py
python3 tests/test_run_slots.py
python3 tests/test_uart_transport.py
node test_web_ui_drafts.js
node test_web_ui_ota_restart.js
if [ -n "${CHROMIUM_PATH:-}" ]; then node test_web_ui.js; node test_halowdeck_ui.js; fi
