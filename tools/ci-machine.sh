export DEBIAN_FRONTEND=noninteractive NEEDRESTART_SUSPEND=1
ubuntu=/etc/apt/sources.list.d/ubuntu.sources
mirrors=/etc/apt/apt-mirrors.txt
apt="apt-get -qq -o Dir::Etc::SourceList=$ubuntu -o Dir::Etc::SourceParts=- -o Acquire::Languages=none
    -o Acquire::IndexTargets::deb::CNF::DefaultEnabled=false -o Acquire::Retries=5
    -o APT::Update::Error-Mode=any -o Dpkg::Options::=--force-unsafe-io"

try_again() {
    for wait in 10 30 60 0; do
        "$@" && return 0
        sleep "$wait"
    done
    return 1
}

update_packages() {
    if command -v apt-get >/dev/null; then
        $apt update
    else
        dnf -q makecache
    fi
}

install_packages() {
    if command -v apt-get >/dev/null; then
        $apt -y install --no-install-recommends "$@"
    else
        index=$(mktemp -d)
        cp -a /var/cache/libdnf5/. "$index"
        dnf -q -y install --setopt=cachedir="$index" --setopt=install_weak_deps=False "$@"
    fi >/dev/null
}

fetch() {
    curl -fsSL --retry 5 --retry-all-errors -o "$3" "$1"
    echo "$2  $3" | sha256sum -c --quiet || { echo "$1 is not the expected file" >&2; return 1; }
}
