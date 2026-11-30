#!/bin/sh
# Cross-compile the bridge (and with --tests the ARM test helpers) with Zig 0.13.0.
# Linux, macOS, WSL and CI. Windows PowerShell: scripts/build.ps1.
# Target: webOS 4 ARMv7 (Cortex-A9, soft-float, glibc 2.24, /lib/ld-linux.so.3).
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
ZIG=${ZIG:-zig}
cd "$ROOT"
"$ZIG" version | grep -qx '0.13.0' || echo "warning: tested with Zig 0.13.0, found $("$ZIG" version)" >&2
mkdir -p dist build
# PIC avoids copy relocations for glibc data symbols in Zig's glibc stubs.
CC="$ZIG cc -target arm-linux-gnueabi.2.24 -mcpu=cortex_a9 -fPIC -O2 -g -std=c11 -Wall -Wextra -Werror"
$CC -pie -I include src/bridge.c src/pcm_ring.c src/audio_output.c src/tv_volume.c \
    -o dist/lg-pcm-usb -ldl -lpthread -lm
if [ "${1:-}" = --tests ]; then
    $CC -pie -I include tests/test_ring.c src/pcm_ring.c -o build/test-ring -lpthread
    $CC -shared tests/mock_capture.c -o build/libhal_audio_pcm.so.2 -lpthread
fi
sha256sum dist/lg-pcm-usb 2>/dev/null || shasum -a 256 dist/lg-pcm-usb
