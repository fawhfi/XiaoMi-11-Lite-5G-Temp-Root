#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LOADER_DIR="${LOADER_DIR:-$SCRIPT_DIR}"
OUT_DIR="${OUT_DIR:-$LOADER_DIR}"

if [[ -n "${CLANG_DIR:-}" ]]; then
  export PATH="${CLANG_DIR}/bin:${PATH}"
fi
CC="${CC:-clang}"

mkdir -p "$OUT_DIR"
"$CC" --target=aarch64-linux-gnu -O2 -fno-builtin -nostdlib -static -fuse-ld=lld \
  -Wl,-e,_start -o "$OUT_DIR/absloader" "$LOADER_DIR/loader.c"

ls -l "$OUT_DIR/absloader"
file "$OUT_DIR/absloader" || true
