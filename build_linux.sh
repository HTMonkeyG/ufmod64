#!/bin/sh
# build_linux.sh - build uFMOD x64 for Linux (ELF64, System V ABI)
#
# Run inside WSL or on a native Linux x86-64 machine:
#     bash build_linux.sh
#
# Requirements:
#     nasm, gcc, binutils (ar), libasound2-dev, libopenal-dev
#     fasm (optional, for the FASM objects; set FASM=/path/to/fasm)
#     python3 (optional, regenerates the platform .inc files)
#
# Outputs go to dist/linux/{nasm,fasm}: raw objects, static libraries and
# test executables.
set -eu

ROOT=$(cd "$(dirname "$0")" && pwd)
BUILD=${UFMOD_LINUX_BUILD:-${TMPDIR:-/tmp}/ufmod-linux-build}
DIST=${UFMOD_LINUX_DIST:-$ROOT/dist/linux}
NASM=${NASM:-nasm}
FASM=${FASM:-fasm}

say() { printf '%s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

command -v "$NASM" >/dev/null 2>&1 || die "nasm not found (set NASM=...)"
command -v gcc   >/dev/null 2>&1 || die "gcc not found"
command -v ar    >/dev/null 2>&1 || die "ar not found"

say "==> preparing $BUILD"
rm -rf "$BUILD"
mkdir -p "$BUILD"

cp "$ROOT"/src/eff.inc "$ROOT"/src/equs64.inc "$BUILD"/
cp "$ROOT"/src/nasm/core64_nasm.inc "$ROOT"/src/fasm/core64_fasm.inc "$BUILD"/
cp "$ROOT"/src/linux/*.inc "$ROOT"/src/linux/*.asm "$BUILD"/
cp "$ROOT"/tools/masm2nasm.py "$BUILD"/
cp "$ROOT"/test/play_linux.c "$BUILD"/

if command -v python3 >/dev/null 2>&1; then
    say "==> regenerating NASM/FASM platform sources"
    python3 "$BUILD/masm2nasm.py" --out "$BUILD/ufmod64_linux_nasm.inc" \
        "$BUILD/linux_defs64.inc" "$BUILD/linux_alloc64.inc" \
        "$BUILD/linux_play64a.inc" "$BUILD/linux_play64b.inc" \
        "$BUILD/linux_fill64.inc" "$BUILD/linux_api64.inc"
    python3 "$BUILD/masm2nasm.py" --dialect fasm --out "$BUILD/ufmod64_linux_fasm.inc" \
        "$BUILD/linux_defs64.inc" "$BUILD/linux_alloc64.inc" \
        "$BUILD/linux_play64a.inc" "$BUILD/linux_play64b.inc" \
        "$BUILD/linux_fill64.inc" "$BUILD/linux_api64.inc"
fi

cd "$BUILD"

say "==> NASM"
"$NASM" -f elf64 -DOSS    -o oss.o     nasm64_linux.asm
"$NASM" -f elf64 -DALSA   -o alsa.o    nasm64_linux.asm
"$NASM" -f elf64 -DOPENAL -o oal.o     nasm64_linux.asm

HAVE_FASM=0
if command -v "$FASM" >/dev/null 2>&1; then
    HAVE_FASM=1
    say "==> FASM"
    "$FASM" build_oss_linux.asm    oss_fasm.o
    "$FASM" build_alsa_linux.asm   alsa_fasm.o
    "$FASM" build_oal_linux.asm    oal_fasm.o
else
    say "warning: fasm not found; skipping FASM objects"
fi

say "==> static libraries"
ar rcs libufmod_oss.a  oss.o
ar rcs libufmod_alsa.a alsa.o
ar rcs libufmod_oal.a  oal.o
if [ "$HAVE_FASM" = 1 ]; then
    ar rcs libufmod_oss_fasm.a  oss_fasm.o
    ar rcs libufmod_alsa_fasm.a alsa_fasm.o
    ar rcs libufmod_oal_fasm.a  oal_fasm.o
fi

say "==> test executables (NASM)"
gcc -fno-pie -no-pie -O2 -DUSE_ALSA -o play_alsa_nasm play_linux.c alsa.o -lasound -lm -lpthread
gcc -fno-pie -no-pie -O2 -DUSE_OAL  -o play_oal_nasm  play_linux.c oal.o  -lopenal -lm -lpthread
gcc -fno-pie -no-pie -O2 -DUSE_OSS  -o play_oss_nasm  play_linux.c oss.o  -lpthread
if [ "$HAVE_FASM" = 1 ]; then
    say "==> test executables (FASM)"
    gcc -fno-pie -no-pie -O2 -DUSE_ALSA -o play_alsa_fasm play_linux.c alsa_fasm.o -lasound -lm -lpthread
    gcc -fno-pie -no-pie -O2 -DUSE_OAL  -o play_oal_fasm  play_linux.c oal_fasm.o  -lopenal -lm -lpthread
    gcc -fno-pie -no-pie -O2 -DUSE_OSS  -o play_oss_fasm  play_linux.c oss_fasm.o  -lpthread
fi

say "==> installing into $DIST"
mkdir -p "$DIST/nasm" "$DIST/fasm"
cp oss.o alsa.o oal.o libufmod_oss.a libufmod_alsa.a libufmod_oal.a \
   play_alsa_nasm play_oal_nasm play_oss_nasm "$DIST/nasm/"
if [ "$HAVE_FASM" = 1 ]; then
    cp oss_fasm.o alsa_fasm.o oal_fasm.o \
       libufmod_oss_fasm.a libufmod_alsa_fasm.a libufmod_oal_fasm.a \
       play_alsa_fasm play_oal_fasm play_oss_fasm "$DIST/fasm/"
fi
if [ -f "$ROOT/test/mini.xm" ]; then
    cp "$ROOT/test/mini.xm" "$DIST/nasm/"
    cp "$ROOT/test/mini.xm" "$DIST/fasm/"
fi

say "==> done"
say "    NASM objects: $DIST/nasm"
if [ "$HAVE_FASM" = 1 ]; then
    say "    FASM objects: $DIST/fasm"
fi
