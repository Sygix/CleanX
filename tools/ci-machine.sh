try_install() {
    if command -v dnf >/dev/null; then
        dnf -q -y install --setopt=install_weak_deps=False "$@"
    else
        [ -n "${updated:-}" ] || apt-get -qq update || return
        updated=yes
        DEBIAN_FRONTEND=noninteractive apt-get -qq -y install -o Dpkg::Options::=--force-unsafe-io --no-install-recommends "$@"
    fi
}

install_packages() {
    for wait in 10 30 60 0; do
        try_install "$@" >/dev/null && return 0
        updated=
        sleep "$wait"
    done
    return 1
}

fetch() {
    curl -fsSL --retry 5 --retry-all-errors -o "$3" "$1"
    echo "$2  $3" | sha256sum -c --quiet || { echo "$1 is not the expected file" >&2; return 1; }
}
