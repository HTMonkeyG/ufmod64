#!/bin/sh
# run_tests_linux.sh - run the uFMOD x64 Linux test executables
#
# Usage: bash run_tests_linux.sh [song.xm] [seconds]
# ALSA is exercised on the "null" PCM device; OpenAL on the OpenAL Soft
# null backend.  OSS is run only when /dev/dsp exists.
set -eu

ROOT=$(cd "$(dirname "$0")" && pwd)
DIST=${UFMOD_LINUX_DIST:-$ROOT/dist/linux}
XM=${1:-$ROOT/test/mini.xm}
SECS=${2:-2}

[ -f "$XM" ] || { echo "error: XM file not found: $XM" >&2; exit 1; }
[ -d "$DIST/nasm" ] || { echo "error: run build_linux.sh first" >&2; exit 1; }

run_dir() {
    dir=$1
    echo "===== $dir ====="
    cd "$DIST/$dir"
    cp "$XM" song.xm
    echo "--- ALSA ---"
    ./play_alsa_"$dir" song.xm "$SECS"
    echo "--- OpenAL ---"
    ALSOFT_DRIVERS=null ./play_oal_"$dir" song.xm "$SECS"
    if [ -c /dev/dsp ]; then
        echo "--- OSS ---"
        ./play_oss_"$dir" song.xm "$SECS"
    else
        echo "--- OSS skipped (no /dev/dsp) ---"
    fi
}

run_dir nasm
if [ -d "$DIST/fasm" ] && [ -x "$DIST/fasm/play_alsa_fasm" ]; then
    run_dir fasm
fi

echo "all Linux tests passed"
