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
if [ $# -eq 0 ] || [ "$1" = --except ]; then
    except=" $* "
    set --
    for p in windows core platform scan access reader cleanup cleanup/live history look look/gallery app app/tour; do
        case $except in *" $p "*) ;; *) set -- "$@" "$p" ;; esac
    done
fi
for p in "$@"; do
    [ -f "cleanx/$p/package.blood" ] || { echo "no package cleanx/$p" >&2; exit 1; }
    shift
    set -- "$@" "cleanx/$p"
done

if [ $static = yes ]; then
    echo "== check"
    blood check "$@"
    echo "== lint"
    blood lint "$@"
fi
if [ $tests = yes ]; then
    for p in "$@"; do
        echo "== $p"
        blood test "$p"
    done
fi
