#!/bin/sh
set -eu
if [ "$#" -ne 2 ]; then
    echo "usage: $0 VA-source-dir configured-build-dir" >&2
    exit 2
fi
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -std=gnu11 -g -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -Wl,--wrap=ioctl,--wrap=mmap,--wrap=munmap,--wrap=close \
    -I"$1/src" -I"$2" $(pkg-config --cflags libva libdrm) \
    "$here/ring-test.c" -pthread -o "$tmp/ring-test"
"$tmp/ring-test"
