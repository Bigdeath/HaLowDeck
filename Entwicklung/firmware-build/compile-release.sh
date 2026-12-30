#!/bin/sh
# Build only JollyWell extension binaries. OEM libraries are link-time inputs
# for its private LDT ABI; they are not included in the update payload.
set -eu
cd "$(dirname "$0")/.."
Z="${ZIG:-zig}"
[ -n "${OEM_ROOTFS:-}" ] || { echo "Set OEM_ROOTFS to your own extracted root filesystem" >&2; exit 2; }
L="$OEM_ROOTFS/lib"
for f in libpthread-0.9.33.2.so librt-0.9.33.2.so libuClibc-0.9.33.2.so libdl-0.9.33.2.so; do [ -f "$L/$f" ] || { echo "Missing compatible OEM library: $f" >&2; exit 2; }; done
out="$PWD/build/extension"; mkdir -p "$out/bin"
cp firmware-build/base/*.sh "$out/"
target=mipsel-linux.3.10.14-musleabi
static(){ dst="$1";shift;"$Z" cc -target "$target" -mcpu=mips32r2 -Os -static -s "$@" -o "$dst"; }
static "$out/bin/settings-cli" jw_settings_cli.c jw_config_store.c jw_slot_config.c
static "$out/bin/web-config" jw_web_config.c jw_config_store.c jw_slot_config.c jw_password.c jw_crypto.c jw_mqtt_settings.c jw_ota_web.c
static "$out/bin/mqtt-config" jw_mqtt_config.c jw_config_store.c jw_slot_config.c jw_mqtt_settings.c
static "$out/bin/live-source" -DJW_RTSP_LIBRARY rtsp_pull.c h264_rtp.c ldt-native-test/live_source.c
static "$out/bin/supervisor" jw_supervisor.c jw_config_store.c jw_slot_config.c
static "$out/auth-cli" jw_auth_cli.c jw_password.c jw_crypto.c
static "$out/ota-state" jw_ota_state.c
static "$out/ota-copy" jw_ota_copy.c
static "$PWD/build/halowdeck-recv" -I. tools/uart/receive_app.c jw_crypto.c
static "$PWD/build/halowdeck-backup" -I. tools/uart/send_backup.c jw_crypto.c
work=$(mktemp -d "$PWD/build/compile.XXXXXX")
trap 'rm -rf "$work"' 0
"$Z" build-obj jw_ed25519.zig -target "$target" -mcpu=mips32r2 -O ReleaseSmall -lc -femit-bin="$work/ed25519.o"
static "$out/ota-verify" jw_ota_verify.c jw_crypto.c "$work/ed25519.o"
"$Z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -Os -fPIC -fno-stack-protector -DJW_MIPS_UCLIBC -lc -c ldt-native-test/slot_runtime.c -o "$work/slot.o"
"$Z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -Os -fPIC -fno-stack-protector -DJW_MIPS_UCLIBC -lc -c jw_media_gate.c -o "$work/gate.o"
"$Z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -Os -fPIC -c ldt-native-test/start.S -o "$work/start.o"
"$Z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -nostdlib -Wl,-dynamic-linker,/lib/ld-uClibc.so.0 -Wl,-e,_start -Wl,--export-dynamic -Wl,--allow-shlib-undefined -Wl,--no-as-needed -s "$work/start.o" "$work/slot.o" "$work/gate.o" "$L/libpthread-0.9.33.2.so" "$L/librt-0.9.33.2.so" "$L/libuClibc-0.9.33.2.so" "$L/libdl-0.9.33.2.so" -o "$out/bin/slot-runtime"
chmod 755 "$out/"*.sh "$out/"auth-cli "$out/"ota-* "$out/bin/"*
file "$out/"auth-cli "$out/"ota-verify "$out/bin/"*
