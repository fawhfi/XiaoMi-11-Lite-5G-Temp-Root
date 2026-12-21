#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODULE_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

: "${KERNEL_SRC:?Set KERNEL_SRC to the Xiaomi sm8350 5.4.147 kernel source tree}"
: "${KERNEL_OUT:?Set KERNEL_OUT to the prepared kernel build output directory (after modules_prepare)}"
: "${KSU_DIR:?Set KSU_DIR to the SukiSU-Nova v3.0.0 kernel/ dir patched with module/patches/renoir-5.4-compat.patch}"

if [[ -n "${CLANG_DIR:-}" ]]; then
  export PATH="${CLANG_DIR}/bin:${PATH}"
fi
SYMVERS="${SYMVERS:-$MODULE_DIR/config/Module.symvers}"
BUILD_LOG="${BUILD_LOG:-$KERNEL_OUT/sukisu_build.log}"
STRIP_BIN="${STRIP_BIN:-llvm-strip}"
STRIP_DEBUG="${STRIP_DEBUG:-1}"

MAKE_COMMON=(
  ARCH=arm64
  LLVM=1
  LLVM_IAS=1
  CROSS_COMPILE=aarch64-linux-gnu-
  CLANG_TRIPLE=aarch64-linux-gnu-
)

cp "$SYMVERS" "$KERNEL_OUT/Module.symvers"
make -C "$KERNEL_SRC" O="$KERNEL_OUT" "${MAKE_COMMON[@]}" M="$KSU_DIR" \
  CONFIG_KSU=m KBUILD_MODPOST_WARN=1 modules > "$BUILD_LOG" 2>&1 || {
    tail -n 160 "$BUILD_LOG"
    exit 1
  }
tail -n 60 "$BUILD_LOG"

if [[ -n "${OUT_KO:-}" ]]; then
  mkdir -p "$(dirname "$OUT_KO")"
  if [[ "$STRIP_DEBUG" == "1" ]]; then
    "$STRIP_BIN" --strip-debug -o "$OUT_KO" "$KSU_DIR/kernelsu.ko"
  else
    cp "$KSU_DIR/kernelsu.ko" "$OUT_KO"
  fi
  ls -l "$OUT_KO"
  sha256sum "$OUT_KO"
else
  ls -l "$KSU_DIR/kernelsu.ko"
fi
