#!/bin/sh
set -eu

mkdir -p "${1:?usage: tools/ci-package.sh OUTPUT_DIRECTORY}"
output=$(cd "$1" && pwd)
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

appimagetool=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
appimagetool_sha=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
runtime=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
runtime_sha=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

programs=$(mktemp -d)
fetch "$appimagetool" "$appimagetool_sha" "$programs/appimagetool"
fetch "$runtime" "$runtime_sha" "$programs/runtime"
chmod +x "$programs/appimagetool"
export PATH="$programs:$PATH" APPIMAGE_RUNTIME="$programs/runtime"

running=
for format in rpm deb appimage; do
    tools/package-linux.sh "$format" "$output" &
    running="$running $!"
done
for process in $running; do wait "$process"; done
