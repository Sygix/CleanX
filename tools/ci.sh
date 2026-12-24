#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

blood=https://github.com/anomalyco/blood/releases/download/v0.0.19/blood-0.0.19-linux-x86_64.tar.gz
blood_sha=1ed9c1a22f26a5de04901a0cd2ac4e5dc86fc74dc1151231d30cc01f88a1b9c8
wgpu=https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip
wgpu_sha=95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a

install() {
    for wait in 10 30 60 0; do
        dnf -q -y install --setopt=install_weak_deps=False "$@" >/dev/null && return 0
        sleep "$wait"
    done
    return 1
}
install git unzip findutils binutils util-linux clang lld wayland-devel libxcb-devel libxkbcommon-devel \
    libxkbcommon-x11-devel freetype-devel harfbuzz-devel fontconfig-devel \
    google-noto-sans-fonts mesa-vulkan-drivers

mkdir -p /opt/blood /opt/wgpu
curl -fsSL --retry 5 --retry-all-errors -o /tmp/blood.tar.gz "$blood"
curl -fsSL --retry 5 --retry-all-errors -o /tmp/wgpu.zip "$wgpu"
echo "$blood_sha  /tmp/blood.tar.gz
$wgpu_sha  /tmp/wgpu.zip" | sha256sum -c --quiet
tar -xzf /tmp/blood.tar.gz -C /opt/blood
unzip -q /tmp/wgpu.zip -d /opt/wgpu
PATH=$(dirname "$(find /opt/blood -type f -name blood | head -1)"):$PATH
export PATH WGPU_NATIVE=/opt/wgpu

useradd -m tester
chown -R tester .
runuser -u tester -- env HOME=/home/tester sh -c 'tools/setup.sh && tools/build-reader.sh .toolchain/cleanx-reader && tools/check.sh'
