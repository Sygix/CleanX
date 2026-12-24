#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh
rm -rf dist
mkdir -p dist/licenses
blood build cleanx.app.main --release -o dist/cleanx
tools/build-reader.sh dist/cleanx-reader
cp LICENSE dist/licenses/CleanX.txt
cp pkg/LICENSE dist/licenses/Blood.txt
if [ "$(uname -s)" = Linux ]; then
    lib=$(ldd dist/cleanx | awk '$1 == "libwgpu_native.so" { print $3 }')
    [ -f "$lib" ] || { echo "cleanx is not linked to wgpu-native" >&2; exit 1; }
    cp -L "$lib" dist/
    for f in .toolchain/licenses/LICENSE*; do cp "$f" "dist/licenses/wgpu-native-${f##*/}"; done
fi
echo "dist/cleanx is ready"
