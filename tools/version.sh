#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
version=$(sed -nE 's/^ *version: "([0-9]+\.[0-9]+\.[0-9]+(-rc\.[0-9]+)?)"$/\1/p' cleanx/app/package.blood)
[ -n "$version" ] || { echo "the version in cleanx/app/package.blood is not X.Y.Z or X.Y.Z-rc.N" >&2; exit 1; }
echo "$version"
