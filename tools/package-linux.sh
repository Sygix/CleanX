#!/bin/sh
set -eu
umask 022

if [ "$#" -ne 2 ]; then
    echo "Usage: $0 rpm|deb|appimage OUTPUT_DIRECTORY" >&2
    exit 2
fi

format=$1
glibc=2.38
case "$format" in
    rpm|deb|appimage) ;;
    *) echo "Unknown package format: $format" >&2; exit 2 ;;
esac
if [ "$(uname -s):$(uname -m)" != Linux:x86_64 ]; then
    echo "These packages require a Linux x86-64 build" >&2
    exit 1
fi

if [ "$format" = appimage ] && [ -n "${APPIMAGE_RUNTIME:-}" ]; then
    APPIMAGE_RUNTIME=$(realpath -e -- "$APPIMAGE_RUNTIME")
fi

mkdir -p "$2"
output=$(cd "$2" && pwd)
cd "$(dirname "$0")/.."
version=$(tools/version.sh)
sortable=$(echo "$version" | tr - "~")

for file in dist/cleanx dist/cleanx-reader dist/libwgpu_native.so; do
    needed=$(objdump -T "$file" | sed -nE 's/.*\(?GLIBC_([0-9.]+).*/\1/p' | sort -V | tail -1)
    if [ -z "$needed" ] || [ "$(printf '%s\n' "$needed" "$glibc" | sort -V | tail -1)" != "$glibc" ]; then
        echo "$file needs glibc ${needed:-of an unknown version}, the packages promise $glibc" >&2
        exit 1
    fi
done

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

root=$work/payload
programs=$root/usr/libexec/cleanx
licenses=$root/usr/share/licenses/cleanx
install -d "$programs" "$licenses"
install -m 0755 dist/cleanx dist/libwgpu_native.so "$programs/"
install -m 0644 dist/licenses/*.txt dist/licenses/wgpu-native-LICENSE.* "$licenses/"

if [ "$format" != appimage ]; then
    install -d "$root/usr/bin" "$root/usr/share/applications"
    install -m 0755 dist/cleanx-reader "$programs/"
    install -m 0644 packaging/linux/cleanx.desktop "$root/usr/share/applications/"
    ln -s ../libexec/cleanx/cleanx "$root/usr/bin/cleanx"
fi

case "$format" in
    rpm)
        mkdir -p "$work/rpm/SOURCES"
        tar -czf "$work/rpm/SOURCES/cleanx-$sortable-payload.tar.gz" -C "$root" usr
        rpmbuild -bb --define "_topdir $work/rpm" --define "cleanx_version $sortable" packaging/linux/cleanx.spec
        package=cleanx-$version-1.x86_64.rpm
        mv "$work/rpm/RPMS/x86_64/cleanx-$sortable-1.x86_64.rpm" "$output/$package"
        ;;
    deb)
        install -d "$root/DEBIAN" "$root/usr/share/doc/cleanx"
        install -m 0644 packaging/linux/copyright "$root/usr/share/doc/cleanx/"
        cat > "$root/DEBIAN/control" <<EOF
Package: cleanx
Version: $sortable-1
Section: utils
Priority: optional
Architecture: amd64
Maintainer: Sygix <17769298+Sygix@users.noreply.github.com>
Depends: libc6 (>= $glibc), libgcc-s1, libwayland-client0, libxcb1, libxcb-randr0, libxkbcommon0 (>= 0.8.0), libharfbuzz0b, libfontconfig1, libfreetype6, libvulkan1
Recommends: pkexec
Homepage: https://github.com/Sygix/CleanX
Description: Analyze disk usage and clean up files
 Explore disk usage as a list and a treemap, find the largest files, and
 review items before moving them to the trash.
EOF
        package=cleanx_${version}-1_amd64.deb
        dpkg-deb --build --root-owner-group "$root" "$work/$package"
        mv "$work/$package" "$output/"
        ;;
    appimage)
        sed 's/^Icon=drive-harddisk$/Icon=cleanx/' packaging/linux/cleanx.desktop > "$root/cleanx.desktop"
        install -m 0644 packaging/linux/cleanx.svg "$root/"
        install -m 0644 packaging/linux/AppImage-runtime.txt "$licenses/"
        ln -s usr/libexec/cleanx/cleanx "$root/AppRun"
        package=CleanX-$version-x86_64.AppImage
        set -- --no-appstream
        if [ -n "${APPIMAGE_RUNTIME:-}" ]; then
            set -- "$@" --runtime-file "$APPIMAGE_RUNTIME"
        fi
        APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 VERSION=$version \
            appimagetool "$@" "$root" "$work/$package"
        mv "$work/$package" "$output/"
        ;;
esac

echo "$output/$package is ready"
