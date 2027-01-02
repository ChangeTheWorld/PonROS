#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BUILD_DIR=${1:-${BUILD_DIR:-/tmp/onutik-build}}
OUT=$BUILD_DIR/pon
KERNEL_SRC=${KERNEL_SRC:-/usr}
mkdir -p "$OUT"
make -C "$ROOT/src" OUT="$OUT" KERNEL_SRC="$KERNEL_SRC" CC="${CC:-aarch64-linux-gnu-gcc}" clean all
install -m 0755 "$ROOT/start.sh" "$ROOT/apply.sh" "$OUT/"
install -m 0644 "$ROOT/pon.conf.default" "$OUT/"
