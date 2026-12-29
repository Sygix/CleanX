#!/bin/sh
set -eu

folder=$(cd "${1:?usage: TAG=vVERSION tools/publish.sh FOLDER}" && pwd)
cd "$(dirname "$0")/.."
version=$(tools/version.sh)
if [ "${TAG:?}" != "v$version" ]; then
    echo "the tag is $TAG, but the version in cleanx/app/package.blood needs v$version" >&2
    exit 1
fi
releases=$(gh release list --limit 1000 --json tagName --jq '.[].tagName')
if echo "$releases" | grep -xF -e "$TAG" -e "$version" >&2; then
    echo "this version already has a release" >&2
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
tagged=$(git ls-remote origin "refs/tags/$TAG" "refs/tags/$TAG^{}")
if ! echo "$tagged" | grep "^${GITHUB_SHA:?}" >/dev/null; then
    echo "the tag $TAG is no longer on the commit $GITHUB_SHA, which made these files" >&2
    exit 1
fi
gh release create "$TAG" SHA256SUMS "$@" --verify-tag --title "CleanX $version" --generate-notes
