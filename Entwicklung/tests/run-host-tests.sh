#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -O2 -DJW_TEST src/rtsp.c src/mdq.c -o build/halowdeck-rtsp-host
cc -std=c99 -O2 -DJW_RTSP_EMBED -Isrc -Iintegration integration/jw_web_config.c integration/jw_config_store.c integration/jw_slot_config.c integration/jw_password.c integration/jw_crypto.c integration/jw_mqtt_settings.c integration/jw_ota_web.c src/native_service.c src/mdq.c src/rtsp.c src/maintenance_client.c -o build/host/jw-web-config
cc -std=c99 -O2 -Iintegration integration/jw_auth_cli.c integration/jw_password.c integration/jw_crypto.c -o build/host/jw-auth-cli
cc -std=c99 -O2 -Iintegration integration/jw_mqtt_config.c integration/jw_mqtt_settings.c integration/jw_config_store.c integration/jw_slot_config.c -o build/host/jw-mqtt-config
JW_TEST_BIN_DIR="$PWD/build/host" python3 tests/test_mqtt_config.py
python3 tests/test_native_web.py
python3 tests/test_stream.py
python3 tests/test_dual_stream.py
python3 tests/test_release_signatures.py
