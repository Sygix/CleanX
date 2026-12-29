#!/bin/sh
set -eu

package=$(realpath -e "${1:?usage: tools/ci-prove.sh PACKAGE}")
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

licenses=usr/share/licenses/cleanx
expected="usr/libexec/cleanx/cleanx usr/libexec/cleanx/libwgpu_native.so $licenses/CleanX.txt $licenses/Blood.txt
    $licenses/wgpu-native-LICENSE.APACHE $licenses/wgpu-native-LICENSE.MIT"

case $package in
    *.rpm | *.deb)
        try_install "$package" >/dev/null
        root=
        program=/usr/bin/cleanx
        expected="$expected usr/bin/cleanx usr/libexec/cleanx/cleanx-reader usr/share/applications/cleanx.desktop"
        ;;
    *.AppImage)
        install_packages libfontconfig1 libharfbuzz0b libvulkan1 libwayland-client0 libxcb-randr0 libxkbcommon0
        chmod +x "$package"
        program=$package
        extracted=$(mktemp -d)
        (cd "$extracted" && "$program" --appimage-extract >/dev/null)
        root=$extracted/squashfs-root
        source=$("$program" --appimage-version 2>&1 | grep -Eo 'https://[^ ]+/commit/[0-9a-f]+') ||
            { echo "the AppImage does not name the commit of its runtime" >&2; exit 1; }
        if ! grep -qF "$source" "$root/$licenses/AppImage-runtime.txt"; then
            echo "packaging/linux/AppImage-runtime.txt does not name $source" >&2
            exit 1
        fi
        expected="$expected AppRun cleanx.desktop cleanx.svg $licenses/AppImage-runtime.txt"
        ;;
    *) echo "unknown package: $package" >&2; exit 2 ;;
esac

for file in $expected; do
    [ -s "$root/$file" ] || { echo "$file is missing" >&2; exit 1; }
done
if ldd "$root"/usr/libexec/cleanx/* | grep -F 'not found'; then
    echo "the package does not bring every library it needs" >&2
    exit 1
fi

install_packages gzip mesa-vulkan-drivers util-linux
useradd -m tester
picture=/home/tester/window.png
runuser -u tester -- env HOME=/home/tester APPIMAGE_EXTRACT_AND_RUN=1 \
    VK_DRIVER_FILES="$(echo /usr/share/vulkan/icd.d/lvp_icd*.json)" \
    "$program" --data /home/tester/data --headless-render "$picture" --frames 30 /usr/share
rows() {
    { printf '\037\213\010\0\0\0\0\0\0\003'; tail -c +57 "$picture"; } | gzip -dc 2>/dev/null
}
if [ "$(tail -c +38 "$picture" | head -c 4)" != sRGB ] || [ "$(tail -c +51 "$picture" | head -c 4)" != IDAT ] ||
    [ "$(rows | head -c 1 | od -An -tu1 | tr -d ' ')" != 1 ]; then
    echo "the picture is no longer written as this check expects: compare it with write_png in pkg/ui/linux" >&2
    exit 1
fi
height=$((0x$(od -An -tx1 -j20 -N4 "$picture" | tr -d ' ')))
if [ "$(rows | tr -d '\0' | wc -c)" -le $((height * 5)) ]; then
    echo "CleanX drew a picture of a single colour" >&2
    exit 1
fi
