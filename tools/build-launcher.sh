#!/bin/sh
set -eu

CC="${CC:-i686-w64-mingw32-gcc}"
command -v "$CC" >/dev/null 2>&1 || {
    echo "ERROR: $CC is not installed." >&2
    exit 1
}
mkdir -p build
"$CC" -std=c99 -Os -Wall -Wextra -Werror \
    -march=pentium3 -mtune=pentium3 -mno-sse2 -mfpmath=387 \
    -D_WIN32_WINNT=0x0501 -DWINVER=0x0501 -static -mwindows -municode \
    -Wl,--major-subsystem-version,5,--minor-subsystem-version,1 \
    -o build/RetroLaunch.exe \
    src/app/main.c src/profiles/profile.c src/platform/paths.c \
    src/platform/storage_win32.c src/minecraft/metadata.c src/download/hash.c \
    src/java/java.c src/minecraft/rules.c src/platform/log.c \
    -Iinclude -ladvapi32 -lshell32 -lcomctl32 -luser32
cp resources/RetroLaunch.exe.manifest build/RetroLaunch.exe.manifest
python3 tools/verify-pe.py build/RetroLaunch.exe
python3 tools/verify-instruction-set.py build/RetroLaunch.exe
