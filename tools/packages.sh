#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

packages=
for file in cleanx/*/package.blood cleanx/*/*/package.blood; do
    package=${file%/package.blood}
    case $package in
        cleanx/app | cleanx/app/*) group=app ;;
        cleanx/look | cleanx/look/* | cleanx/history) group=look ;;
        *) group=rest ;;
    esac
    if [ "${1:-$group}" = "$group" ]; then packages="$packages $package"; fi
done
[ -n "$packages" ] || { echo "no package in the group $1" >&2; exit 1; }
echo "${packages# }"
