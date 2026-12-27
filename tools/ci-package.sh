#!/bin/sh
set -eu

format=${1:?usage: tools/ci-package.sh rpm|deb|appimage OUTPUT_DIRECTORY}
output=${2:?usage: tools/ci-package.sh rpm|deb|appimage OUTPUT_DIRECTORY}
mkdir -p "$output"
output=$(cd "$output" && pwd)
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

appimagetool=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
appimagetool_sha=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
runtime=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
runtime_sha=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

version=$(tools/version.sh)
licenses=usr/share/licenses/cleanx
expected="usr/libexec/cleanx/cleanx usr/libexec/cleanx/libwgpu_native.so $licenses/CleanX.txt $licenses/Blood.txt
    $licenses/wgpu-native-LICENSE.APACHE $licenses/wgpu-native-LICENSE.MIT"

case $format in
    rpm | deb)
        if [ "$format" = rpm ]; then
            install_packages binutils rpm-build util-linux
            package=$output/cleanx-$version-1.x86_64.rpm
        else
            install_packages binutils
            package=$output/cleanx_$version-1_amd64.deb
        fi
        tools/package-linux.sh "$format" "$output"
        install_packages "$package"
        root=
        program=/usr/bin/cleanx
        expected="$expected usr/bin/cleanx usr/libexec/cleanx/cleanx-reader usr/share/applications/cleanx.desktop"
        ;;
    appimage)
        install_packages binutils ca-certificates curl file libfontconfig1 libharfbuzz0b libvulkan1 \
            libwayland-client0 libxcb-randr0 libxkbcommon0
        tools=$(mktemp -d)
        fetch "$appimagetool" "$appimagetool_sha" "$tools/appimagetool"
        fetch "$runtime" "$runtime_sha" "$tools/runtime"
        chmod +x "$tools/appimagetool"
        PATH=$tools:$PATH APPIMAGE_RUNTIME=$tools/runtime tools/package-linux.sh appimage "$output"
        program=$output/CleanX-$version-x86_64.AppImage
        (cd "$tools" && "$program" --appimage-extract >/dev/null)
        root=$tools/squashfs-root
        source=$("$program" --appimage-version 2>&1 | grep -Eo 'https://[^ ]+/commit/[0-9a-f]+') ||
            { echo "the AppImage does not name the commit of its runtime" >&2; exit 1; }
        if ! grep -qF "$source" "$root/$licenses/AppImage-runtime.txt"; then
            echo "packaging/linux/AppImage-runtime.txt does not name $source" >&2
            exit 1
        fi
        expected="$expected AppRun cleanx.desktop cleanx.svg $licenses/AppImage-runtime.txt"
        ;;
    *) echo "unknown package format: $format" >&2; exit 2 ;;
esac

for file in $expected; do
    [ -s "$root/$file" ] || { echo "$file is missing" >&2; exit 1; }
done
if ldd "$root"/usr/libexec/cleanx/* | grep -F 'not found'; then
    echo "the package does not bring every library it needs" >&2
    exit 1
fi

install_packages mesa-vulkan-drivers
useradd -m tester
picture=/home/tester/window.png
runuser -u tester -- env HOME=/home/tester APPIMAGE_EXTRACT_AND_RUN=1 \
    VK_DRIVER_FILES="$(echo /usr/share/vulkan/icd.d/lvp_icd*.json)" \
    "$program" --data /home/tester/data --headless-render "$picture" --frames 30 /usr/share
height=$((0x$(od -An -tx1 -j20 -N4 "$picture" | tr -d ' ')))
changes=$({ printf '\037\213\010\0\0\0\0\0\0\003'; tail -c +57 "$picture"; } | gzip -dc 2>/dev/null | tr -d '\0' | wc -c)
if [ "$height" -eq 0 ] || [ "$changes" -le $((height * 5)) ]; then
    echo "CleanX drew a picture of a single colour" >&2
    exit 1
fi
