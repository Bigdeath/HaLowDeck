CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror
DENSEFLAGS = $(CFLAGS) -Wno-misleading-indentation
ZIG ?= zig
MIPS_TARGET = -target mipsel-linux.3.10.14-musleabi -mcpu=mips32r2
RISCV_TARGET = -target riscv64-linux.5.4.61-musl
NATIVE = h264_rtp.c rtsp_pull.c
RELAY = $(NATIVE) jw_crypto.c jw_relay.c
all: replay test_h264 rtsp_pull jw_relay test_crypto libjw_ldt_probe.so libldt_stub.so test_ldt_probe
replay: h264_rtp.c h264_rtp.h replay.c
	$(CC) $(CFLAGS) h264_rtp.c replay.c -o $@
test_h264: h264_rtp.c h264_rtp.h test_h264.c
	$(CC) $(CFLAGS) h264_rtp.c test_h264.c -o $@
rtsp_pull: $(NATIVE) h264_rtp.h rtsp_pull.h
	$(CC) $(DENSEFLAGS) $(NATIVE) -o $@
jw_relay: $(RELAY) h264_rtp.h rtsp_pull.h jw_crypto.h
	$(CC) $(DENSEFLAGS) -DJW_RTSP_LIBRARY $(RELAY) -o $@
test_crypto: jw_crypto.c test_crypto.c jw_crypto.h
	$(CC) $(CFLAGS) jw_crypto.c test_crypto.c -o $@
libjw_ldt_probe.so: ldt_probe.c
	$(CC) $(CFLAGS) -fPIC -shared $< -ldl -o $@
libldt_stub.so: test_ldt_probe_stub.c
	$(CC) $(CFLAGS) -fPIC -shared $< -o $@
test_ldt_probe: test_ldt_probe.c libldt_stub.so
	$(CC) $(CFLAGS) $< -L. -lldt_stub -Wl,-rpath,'$$ORIGIN' -o $@
check: all
	./test_h264
	./test_crypto
	python3 test_real_video.py
	python3 test_rtsp_pull.py
	python3 test_native_rtsp.py
	python3 test_relay.py
	LD_PRELOAD=./libjw_ldt_probe.so ./test_ldt_probe >probe-out.txt 2>probe-log.txt
	cat probe-out.txt probe-log.txt
	! grep -Eq 'private-camera|secret-password|dummy' probe-log.txt
cross:
	mkdir -p cross
	$(ZIG) cc $(MIPS_TARGET) -Os -static -s $(NATIVE) -o cross/jollywell-rtsp-mipsel
	$(ZIG) cc $(RISCV_TARGET) -Os -static -s $(NATIVE) -o cross/jollywell-rtsp-riscv64
	$(ZIG) cc $(MIPS_TARGET) -Os -static -s -DJW_RTSP_LIBRARY $(RELAY) -o cross/jollywell-relay-mipsel
	$(ZIG) cc $(RISCV_TARGET) -Os -static -s -DJW_RTSP_LIBRARY $(RELAY) -o cross/jollywell-relay-riscv64
	$(ZIG) cc -target riscv64-linux-gnu.2.27 -Os -fPIC -shared -s ldt_probe.c -ldl -o cross/libjw_ldt_probe-riscv64.so
	file cross/jollywell-* cross/libjw_ldt_probe-riscv64.so
clean:
	rm -f replay test_h264 rtsp_pull jw_relay test_crypto libjw_ldt_probe.so libldt_stub.so test_ldt_probe probe-out.txt probe-log.txt
.PHONY: all check cross clean
