#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh
[ $# -gt 0 ] || set -- windows core platform platform/disks scan access reader cleanup cleanup/live history look look/gallery app app/tour
for p in "$@"; do
    [ -f "cleanx/$p/package.blood" ] || { echo "no package cleanx/$p" >&2; exit 1; }
    echo "== $p"
    blood check "cleanx/$p"
    blood lint "cleanx/$p"
    blood test "cleanx/$p"
done
