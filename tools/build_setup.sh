#!/usr/bin/env bash
# Makes the Windows installer, a setup.exe with the steps Windows' have, from windows/setup.nsi and a folder with the
# programs and their THIRD_PARTY_NOTICES.txt. With NSIS where it is installed, or else in a container, with podman or
# docker.
#
#   tools/build_setup.sh <folder> <setup.exe>
set -euo pipefail

if [[ $# -ne 2 ]]; then
    printf 'usage: %s <folder> <setup.exe>\n' "$0" >&2
    exit 2
fi
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
programs="$(cd "$1" && pwd)"
output="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"

if command -v makensis >/dev/null; then
    makensis -V2 -WX -DSOURCE="$root" -DPROGRAMS="$programs" -DOUTPUT="$output" "$root/windows/setup.nsi"
else
    engine="$(command -v podman || command -v docker || true)"
    if [[ -z "$engine" ]]; then
        echo "NSIS, podman or docker is required" >&2
        exit 1
    fi
    work="$(mktemp -d)"
    trap 'rm -rf "$work"' EXIT
    "$engine" run --rm -v "$root:/src:ro,Z" -v "$programs:/programs:ro,Z" -v "$work:/work:Z" \
        -e "NAME=$(basename "$output")" \
        docker.io/library/ubuntu:24.04 bash -euc '
        export DEBIAN_FRONTEND=noninteractive
        apt-get update -qq
        apt-get install -qq -y --no-install-recommends nsis >/dev/null
        makensis -V2 -WX -DSOURCE=/src -DPROGRAMS=/programs -DOUTPUT="/work/$NAME" /src/windows/setup.nsi
        chmod -R a+rwX /work
    '
    cp "$work/$(basename "$output")" "$output"
fi
