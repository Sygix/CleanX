#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

static=no build=no tested=
[ $# -gt 0 ] || set -- help
for part in "$@"; do
    case $part in
        static) static=yes ;;
        build) build=yes ;;
        app | look | rest) tested="$tested $(tools/packages.sh "$part")" ;;
        *) echo "usage: tools/ci.sh [static] [app] [look] [rest] [build]" >&2; exit 2 ;;
    esac
done
if [ "$(id -u)" = 0 ]; then
    echo "run this as an ordinary user: several tests check nothing when root runs them" >&2
    exit 1
fi

packages="clang-20 lld-20 libwayland-dev libxcb1-dev libxcb-randr0-dev libxkbcommon-dev libxkbcommon-x11-dev
    libfreetype-dev libharfbuzz-dev libfontconfig-dev"
llvm=/usr/lib/llvm-20
gcc=/usr/lib/gcc/x86_64-linux-gnu/13
lock=/tmp/packages.lock

blood=https://github.com/anomalyco/blood/releases/download/v0.0.25/blood-0.0.25-linux-x86_64.tar.gz
blood_sha=0c5e90877eda2a174500dbe02f37b35b0c5e771a7e60919b3eb42cb517fd7e84
wgpu=https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip
wgpu_sha=95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a
wgpu_licenses=https://raw.githubusercontent.com/gfx-rs/wgpu-native/6aed50955d934ac36049ba8d002034841633ae02
wgpu_apache_sha=a6cba85bc92e0cff7a450b1d873c0eaa2e9fc96bf472df0247a26bec77bf3ff9
wgpu_mit_sha=c7fea58d1cfe49634cd92e54fc10a9d871f4b275321a4cd8c09e449122caaeb4

flock -o "$lock" sudo sh -euc ". tools/ci-machine.sh; try_again update_packages; try_again install_packages $(echo $packages)" &
installation=$!

sudo install -d -o "$(id -un)" /opt/blood /opt/wgpu /opt/llvm
fetch "$blood" "$blood_sha" /tmp/blood.tar.gz &
blood_fetched=$!
fetch "$wgpu" "$wgpu_sha" /tmp/wgpu.zip
fetch "$wgpu_licenses/LICENSE.APACHE" "$wgpu_apache_sha" /opt/wgpu/LICENSE.APACHE
fetch "$wgpu_licenses/LICENSE.MIT" "$wgpu_mit_sha" /opt/wgpu/LICENSE.MIT
wait $blood_fetched
tar -xzf /tmp/blood.tar.gz -C /opt/blood
unzip -q /tmp/wgpu.zip -d /opt/wgpu
cat > /opt/llvm/clang-20 <<END
#!/bin/sh
exec flock -s $lock $llvm/bin/clang --gcc-install-dir=$gcc "\$@"
END
chmod +x /opt/llvm/clang-20
ln -s clang-20 /opt/llvm/clang
PATH=/opt/llvm:$llvm/bin:$(dirname "$(find /opt/blood -type f -name blood | head -1)"):$PATH
export PATH WGPU_NATIVE=/opt/wgpu
tools/setup.sh

[ "$static" = no ] || tools/check.sh --static
[ "$build" = no ] || tools/build.sh
wait "$installation"
[ -n "$tested" ] || exit 0
library=/usr/lib/x86_64-linux-gnu/libLLVM.so.20.1
[ -f "$library" ] || { echo "$library is missing: Blood would compile the tests with clang and not say so" >&2; exit 1; }
BLOOD_TEST_CC=libllvm BLOOD_LIBLLVM=$library tools/check.sh --test $tested
