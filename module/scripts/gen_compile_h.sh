#!/usr/bin/env bash
set -euo pipefail

: "${KERNEL_OUT:?Set KERNEL_OUT to the kernel build output directory}"

mkdir -p "$KERNEL_OUT/include/generated"
cat > "$KERNEL_OUT/include/generated/compile.h" <<'EOF'
/* This file is auto generated, version 1 */
/* SMP PREEMPT */
#define UTS_MACHINE "aarch64"
#define UTS_VERSION "#1 SMP PREEMPT Tue Nov 8 14:57:07 CST 2022 f2fs-hash:f382d8c851a"
#define LINUX_COMPILE_BY "builder"
#define LINUX_COMPILE_HOST "m1-xm-ota-bd368.bj.idc.xiaomi.com"
#define LINUX_COMPILER "Android (6877366 based on r383902b1) clang version 11.0.2 (https://android.googlesource.com/toolchain/llvm-project b397f81060ce6d701042b782172ed13bee898b79), LLD 11.0.2 (https://android.googlesource.com/toolchain/llvm-project b397f81060ce6d701042b782172ed13bee898b79)"
EOF
ls -l "$KERNEL_OUT/include/generated/compile.h"
