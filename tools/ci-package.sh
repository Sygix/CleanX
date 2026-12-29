#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

step=${1:-} format=${2:-}
image=ubuntu:24.04
index="--volume /var/lib/apt/lists --volume $ubuntu:$ubuntu:ro --volume $mirrors:$mirrors:ro"
case $step:$format in
    *:rpm) image=registry.fedoraproject.org/fedora:45 index="--volume /var/cache/libdnf5" ;;
    prove:appimage)
        programs=$(mktemp -d)
        fetch https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
            ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0 "$programs/appimagetool"
        fetch https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
            2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d "$programs/runtime"
        chmod +x "$programs/appimagetool"
        export PATH="$programs:$PATH" APPIMAGE_RUNTIME="$programs/runtime"
        ;;
esac

case $step in
    prepare)
        try_again docker pull -q "$image"
        docker run --detach --name "$format" --volume "$PWD:/cleanx:ro" $index --workdir /cleanx $image sleep infinity
        docker exec "$format" tools/ci-prove.sh prepare "$format"
        ;;
    prove)
        tools/package-linux.sh "$format" packages
        docker run --rm --volumes-from "$format" --workdir /cleanx $image tools/ci-prove.sh install "$format" &
        docker exec "$format" tools/ci-prove.sh draw "$format"
        wait $!
        ;;
    *) echo "usage: tools/ci-package.sh prepare|prove rpm|deb|appimage" >&2; exit 2 ;;
esac
