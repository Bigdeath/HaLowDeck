#!/bin/sh
# Build the next original HaLowDeck components only. No keys or OEM firmware needed.
set -eu
cd "$(dirname "$0")"
z=${ZIG:-zig}
version=$(cat VERSION)
base_build=$(cat BASE_BUILD)
grep -q "BASE_BUILD=$base_build$" integration/firmware-build/base/boot.sh
printf "%s\n" "$version" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-[a-z0-9.-]+)?$'
mkdir -p build/ota-bin build/extension/bin
export ZIG_GLOBAL_CACHE_DIR="${ZIG_GLOBAL_CACHE_DIR:-$PWD/build/zig-cache}" ZIG_LOCAL_CACHE_DIR="${ZIG_LOCAL_CACHE_DIR:-$PWD/build/zig-local}"
# Rebuild the remaining four components instead of relying on old binaries.
[ -n "${OEM_ROOTFS:-}" ] || { echo "Set OEM_ROOTFS to your own extracted root filesystem (uClibc for slot-runtime)." >&2; exit 2; }
L="$OEM_ROOTFS/lib"
for f in libpthread-0.9.33.2.so librt-0.9.33.2.so libuClibc-0.9.33.2.so libdl-0.9.33.2.so; do [ -f "$L/$f" ] || { echo "Missing compatible library: $f" >&2; exit 2; }; done
static(){ dst="$1"; shift; "$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s "$@" -o "$dst"; }
static build/ota-bin/settings-cli integration/jw_settings_cli.c integration/jw_config_store.c integration/jw_slot_config.c
static build/ota-bin/supervisor integration/jw_supervisor.c integration/jw_config_store.c integration/jw_slot_config.c
static build/ota-bin/live-source -DJW_RTSP_LIBRARY integration/rtsp_pull.c integration/h264_rtp.c integration/ldt-native-test/live_source.c
work=$(mktemp -d "$PWD/build/compile.XXXXXX")
trap 'rm -rf "$work"' EXIT
"$z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -Os -fPIC -fno-stack-protector -DJW_MIPS_UCLIBC -lc -c integration/ldt-native-test/slot_runtime.c -o "$work/slot.o"
"$z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -Os -fPIC -fno-stack-protector -DJW_MIPS_UCLIBC -lc -c integration/jw_media_gate.c -o "$work/gate.o"
"$z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -Os -fPIC -c integration/ldt-native-test/start.S -o "$work/start.o"
"$z" cc -target mipsel-linux-gnueabi.2.17 -mcpu=mips32r2 -nostdlib -Wl,-dynamic-linker,/lib/ld-uClibc.so.0 -Wl,-e,_start -Wl,--export-dynamic -Wl,--allow-shlib-undefined -Wl,--no-as-needed -s "$work/start.o" "$work/slot.o" "$work/gate.o" "$L/libpthread-0.9.33.2.so" "$L/librt-0.9.33.2.so" "$L/libuClibc-0.9.33.2.so" "$L/libdl-0.9.33.2.so" -o build/ota-bin/slot-runtime
"$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s src/rtsp.c src/mdq.c -o build/halowdeck-rtsp-mipsel
"$z" cc -target mipsel-linux-gnu.2.17 -mcpu=mips32r2 -Os -shared -fPIC -nostdlib -fno-stack-protector -Wl,-soname,libgv_onvif_rtsp.so src/onvif_shim.c -o build/libgv_onvif_rtsp.so
"$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s -DJW_RTSP_EMBED "-DHALOWDECK_VERSION=\"$version\"" -Isrc -Iintegration integration/jw_web_config.c integration/jw_config_store.c integration/jw_slot_config.c integration/jw_password.c integration/jw_crypto.c integration/jw_mqtt_settings.c integration/jw_ota_web.c src/native_service.c src/mdq.c src/rtsp.c src/maintenance_client.c -o build/ota-bin/web-config
"$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s -Iintegration integration/jw_mqtt_config.c integration/jw_mqtt_settings.c integration/jw_config_store.c integration/jw_slot_config.c -o build/ota-bin/mqtt-config
cp build/ota-bin/* build/extension/bin/
static build/extension/auth-cli integration/jw_auth_cli.c integration/jw_password.c integration/jw_crypto.c
cp integration/firmware-build/base/dhcp.sh integration/firmware-build/base/run-slots.sh build/extension/
"$z" build-obj -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -O ReleaseSmall -femit-bin=build/ed25519-mips.o integration/jw_ed25519.zig
"$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s -DXZ_DEC_SINGLE -Iintegration -Iintegration/third_party/xz integration/jw_ota_verify.c integration/jw_crypto.c integration/third_party/xz/xz_crc32.c integration/third_party/xz/xz_dec_lzma2.c integration/third_party/xz/xz_dec_stream.c build/ed25519-mips.o -o build/extension/ota-verify
"$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s "-DJW_BASE_VERSION=$base_build" integration/jw_ota_state.c -o build/extension/ota-state
"$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s integration/jw_ota_copy.c -o build/extension/ota-copy
cp integration/firmware-build/base/boot.sh integration/firmware-build/base/maintenance-watch.sh integration/firmware-build/base/ota-apply.sh integration/firmware-build/base/ota-commit.sh integration/firmware-build/base/ota-rollback.sh build/extension/
"$z" cc -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2 -Os -static -s -DJW_MAINT_STANDALONE -DXZ_DEC_SINGLE -Iintegration -Iintegration/third_party/xz src/maintenance.c integration/jw_crypto.c integration/third_party/xz/xz_crc32.c integration/third_party/xz/xz_dec_lzma2.c integration/third_party/xz/xz_dec_stream.c -o build/extension/maintenance-agent
# Only build the optional base-image SSH resource if a locally compiled
# Dropbear artifact from the pinned upstream and patch is supplied.
if [ -z "${DROPBEAR_RESOURCE:-}" ]; then
 echo "OTA artifacts complete; base image not complete (DROPBEAR_RESOURCE not supplied)."
 exit 0
fi
export DROPBEAR_RESOURCE
python3 - <<'PYRESOURCE' 
import hashlib,lzma,struct,os
from pathlib import Path
b=Path('build/extension/maintenance-agent').read_bytes();x=Path(os.environ['DROPBEAR_RESOURCE']).read_bytes();raw=lzma.decompress(x)
assert raw.startswith(b'\x7fELF') and len(raw)<512*1024
p=Path('build/extension/maintenance-agent');p.write_bytes(b+x+b'JWSH1BIN'+struct.pack('<II',len(raw),len(x))+hashlib.sha256(x).digest());p.chmod(0o755)
PYRESOURCE
cp build/ota-bin/settings-cli build/extension/bin/settings-cli
readelf -A build/libgv_onvif_rtsp.so | grep -q 'Hard float (double precision)'
