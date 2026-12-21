#!/usr/bin/env bash
set -euo pipefail

: "${KERNEL_SRC:?Set KERNEL_SRC to the Xiaomi sm8350 5.4.147 kernel source tree}"
: "${KERNEL_OUT:?Set KERNEL_OUT to the kernel build output directory}"

mkdir -p "$KERNEL_OUT/security/selinux"
if [[ ! -f "$KERNEL_OUT/security/selinux/flask.h" ]] || [[ ! -f "$KERNEL_OUT/security/selinux/av_permissions.h" ]]; then
  GH_DIR="$KERNEL_OUT/scripts/selinux/genheaders"
  mkdir -p "$GH_DIR"
  gcc -O2 -std=gnu89 \
    -I"$KERNEL_SRC/scripts/selinux/genheaders" \
    -I"$KERNEL_SRC/include/uapi" \
    -I"$KERNEL_SRC/include" \
    -I"$KERNEL_SRC/security/selinux/include" \
    -o "$GH_DIR/genheaders" "$KERNEL_SRC/scripts/selinux/genheaders/genheaders.c"
  "$GH_DIR/genheaders" "$KERNEL_OUT/security/selinux/flask.h" "$KERNEL_OUT/security/selinux/av_permissions.h"
fi
ls -l "$KERNEL_OUT/security/selinux/flask.h" "$KERNEL_OUT/security/selinux/av_permissions.h"
