#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

tag=v0.0.19
commit=2d107f137191b2c89b36998034017627a48fbf34
packages="abi bsqlite ui verify walk"

stamp="$commit $(cat patches/*.patch | cksum)"

if [ "$(cat pkg/.commit 2>/dev/null || true)" != "$stamp" ]; then
    src=$(mktemp -d)
    trap 'rm -rf "$src"' EXIT
    git -c advice.detachedHead=false clone -q --depth 1 --branch "$tag" --filter=blob:none --sparse \
        https://github.com/anomalyco/blood.git "$src"
    [ "$(git -C "$src" rev-parse HEAD)" = "$commit" ] || { echo "$tag is not $commit" >&2; exit 1; }
    for p in $packages; do set -- "$@" "pkg/$p"; done
    git -C "$src" sparse-checkout set "$@"
    rm -rf pkg
    mkdir pkg
    for p in $packages; do cp -R "$src/pkg/$p" pkg/; done
    cp "$src/LICENSE" pkg/LICENSE
    for f in patches/*.patch; do patch -s -p1 < "$f"; done
    echo "$stamp" > pkg/.commit
fi

[ "$(uname -s)" = Linux ] || exit 0

wgpu=${WGPU_NATIVE:-}
if [ -z "$wgpu" ] && command -v brew >/dev/null; then wgpu=$(brew --prefix wgpu-native); fi
headers=$wgpu/include
[ -f "$headers/webgpu.h" ] || headers=$headers/webgpu
[ -f "$headers/webgpu.h" ] || { echo "wgpu-native 29 not found: brew install wgpu-native, or set WGPU_NATIVE" >&2; exit 1; }
rm -rf .toolchain
mkdir -p .toolchain/bin .toolchain/include/webgpu .toolchain/licenses
find "$wgpu/" -maxdepth 1 -name 'LICENSE*' -exec cp -L {} .toolchain/licenses/ \;
cp -L "$headers/webgpu.h" "$headers/wgpu.h" .toolchain/include/webgpu/
cat > .toolchain/bin/clang <<EOF
#!/bin/sh
exec $(command -v clang) -Qunused-arguments -DUI_LINUX_HAS_WGPU=1 -I"$PWD/.toolchain/include" -L"$wgpu/lib" -Wl,-rpath,'\$ORIGIN' -Wl,-rpath,"$wgpu/lib" "\$@"
EOF
chmod +x .toolchain/bin/clang
