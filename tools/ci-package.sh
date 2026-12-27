#!/bin/sh
set -eu

if [ "$#" -ne 2 ]; then
    echo "usage: tools/ci-package.sh rpm|deb|appimage OUTPUT_DIRECTORY" >&2
    exit 2
fi
format=$1
mkdir -p "$2"
output=$(cd "$2" && pwd)
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

appimagetool=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
appimagetool_sha=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
runtime=https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64
runtime_sha=617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46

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
        source=$("$program" --appimage-version 2>&1 | grep -Eo 'https://[^ ]+/commit/[0-9a-f]+')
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
home=/home/tester
runuser -u tester -- env HOME="$home" APPIMAGE_EXTRACT_AND_RUN=1 \
    VK_DRIVER_FILES="$(echo /usr/share/vulkan/icd.d/lvp_icd*.json)" \
    "$program" --data "$home/data" --headless-render "$home/window.png" --frames 30 /usr/share
if [ "$(head -c 8 "$home/window.png" | od -An -tx1 | tr -d ' ')" != 89504e470d0a1a0a ]; then
    echo "CleanX drew no window" >&2
    exit 1
fi
