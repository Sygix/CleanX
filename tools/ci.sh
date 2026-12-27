#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. tools/ci-machine.sh

app="app app/tour"
look="look look/gallery history"
fedora="git unzip findutils binutils util-linux clang lld"
fedora_window="wayland-devel libxcb-devel libxkbcommon-devel libxkbcommon-x11-devel freetype-devel harfbuzz-devel
    fontconfig-devel google-noto-sans-fonts mesa-vulkan-drivers"
ubuntu="git unzip binutils ca-certificates curl clang-20 lld-20 libwayland-dev libxcb1-dev libxcb-randr0-dev libxkbcommon-dev
    libxkbcommon-x11-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev"
case ${1:-} in
    static) packages=$fedora work="tools/check.sh --static" ;;
    app) packages="$fedora $fedora_window" work="tools/check.sh --test $app" ;;
    look) packages="$fedora $fedora_window" work="tools/check.sh --test $look" ;;
    rest) packages=$fedora work="tools/check.sh --test --except $app $look" ;;
    build) packages=$ubuntu work=tools/build.sh PATH=/usr/lib/llvm-20/bin:$PATH ;;
    *) echo "usage: tools/ci.sh static|app|look|rest|build" >&2; exit 2 ;;
esac

blood=https://github.com/anomalyco/blood/releases/download/v0.0.25/blood-0.0.25-linux-x86_64.tar.gz
blood_sha=0c5e90877eda2a174500dbe02f37b35b0c5e771a7e60919b3eb42cb517fd7e84
wgpu=https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip
wgpu_sha=95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a
wgpu_licenses=https://raw.githubusercontent.com/gfx-rs/wgpu-native/6aed50955d934ac36049ba8d002034841633ae02
wgpu_apache_sha=a6cba85bc92e0cff7a450b1d873c0eaa2e9fc96bf472df0247a26bec77bf3ff9
wgpu_mit_sha=c7fea58d1cfe49634cd92e54fc10a9d871f4b275321a4cd8c09e449122caaeb4

install_packages $packages

mkdir -p /opt/blood /opt/wgpu
fetch "$blood" "$blood_sha" /tmp/blood.tar.gz
fetch "$wgpu" "$wgpu_sha" /tmp/wgpu.zip
fetch "$wgpu_licenses/LICENSE.APACHE" "$wgpu_apache_sha" /opt/wgpu/LICENSE.APACHE
fetch "$wgpu_licenses/LICENSE.MIT" "$wgpu_mit_sha" /opt/wgpu/LICENSE.MIT
tar -xzf /tmp/blood.tar.gz -C /opt/blood
unzip -q /tmp/wgpu.zip -d /opt/wgpu
PATH=$(dirname "$(find /opt/blood -type f -name blood | head -1)"):$PATH
export PATH WGPU_NATIVE=/opt/wgpu

useradd -m tester
chown -R tester .
runuser -u tester -- env HOME=/home/tester sh -c "tools/setup.sh && $work"
