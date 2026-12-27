#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/env.sh

static=yes
tests=yes
case ${1:-} in
    --static) tests=no; shift ;;
    --test) static=no; shift ;;
esac
if [ $# -eq 0 ]; then
    packages=$(tools/packages.sh)
    set -- $packages
fi
for p in "$@"; do
    p=cleanx/${p#cleanx/}
    [ -f "$p/package.blood" ] || { echo "no package $p" >&2; exit 1; }
    shift
    set -- "$@" "$p"
done

if [ $static = yes ]; then
    echo "== check"
    blood check "$@"
    echo "== lint"
    blood lint "$@"
fi
if [ $tests = yes ]; then
    echo "== test $*"
    blood test "$@" --slowest 5
fi
