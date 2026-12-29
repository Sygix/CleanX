#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

sudo sed -i 's/^https:/http:/' "$mirrors"
nearest=$(head -1 "$mirrors" | cut -f1)
for try in 1 2 3 4 5 6 7 8; do
    curl -fsS --max-time 1 -o /dev/null "$nearest/dists/noble/main/binary-amd64/Packages.gz" && continue
    echo "the packages will not come from $nearest" >&2
    sudo sed -i '1{$!d}' "$mirrors"
    break
done
