#!/bin/sh
set -eu

folder=$(cd "${1:?usage: TAG=vVERSION tools/publish.sh FOLDER}" && pwd)
cd "$(dirname "$0")/.."
version=$(tools/version.sh)
if [ "${TAG:?}" != "v$version" ]; then
    echo "the tag is $TAG, but the version in cleanx/app/package.blood needs v$version" >&2
    exit 1
fi
if gh release view "$TAG" >/dev/null 2>&1; then
    echo "the release $TAG already exists" >&2
    exit 1
fi

cd "$folder"
set -- "cleanx-$version-1.x86_64.rpm" "cleanx_$version-1_amd64.deb" \
    "CleanX-$version-x86_64.AppImage" "CleanX-$version-windows-x86_64.zip"
for file in "$@"; do
    [ -s "$file" ] || { echo "$file is missing" >&2; exit 1; }
done
sha256sum "$@" > SHA256SUMS
case $version in *-*) set -- "$@" --prerelease ;; esac
gh release create "$TAG" SHA256SUMS "$@" --verify-tag --title "CleanX $version" --generate-notes
