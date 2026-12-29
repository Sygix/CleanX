#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh
out=${1:?usage: tools/build-reader.sh FILE}
BLOOD_CC=$(command -v clang) BLOOD_RELEASE_CC=libllvm blood build cleanx.reader.main --release -o "$out"
chmod 755 "$out"
[ "$(uname -s)" = Linux ] || exit 0
needed=$(readelf -d "$out" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
for lib in $needed; do
    case $lib in
        libc.so.6 | libm.so.6 | ld-linux-*) ;;
        *) echo "cleanx-reader runs as root and must not load $lib" >&2; exit 1 ;;
    esac
done
if readelf -d "$out" | grep -Eq '\((RPATH|RUNPATH)\)'; then
    echo "cleanx-reader runs as root and must not have a library path of its own" >&2
    exit 1
fi
