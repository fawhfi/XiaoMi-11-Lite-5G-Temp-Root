# XiaoMi 11 Lite 5G (`renoir`) 临时 Root 与 SukiSU-Nova v3.0.0 LKM

> [!NOTE]
> **当前版本：`v1.0.0`（已完成 4 项 5.4.147 审计修复并通过离线静态/反汇编独立验证）**
>
> 本版本已合入第 5.1 节的全部 4 项修复、同步更新 `module/patches/renoir-5.4-compat.patch`（36 文件，零本地路径），并在 Release 中附带 `--strip-debug` 后的 `kernelsu.ko`、`absloader`、`renoir_probe` 与 `sha256sums.txt`。加载前仍请严格核对 SHA-256、确认 `kptr_restrict == 0` 并先执行 `--dry` 预检。

> 基于 **`CVE-2023-33107`**（Qualcomm Adreno KGSL UAF）临时提权链路与 **SukiSU-Nova `v3.0.0`**（非 GKI `5.4.147`）内核模块的完整适配方案。全程仅驻留当前开机内存，**不修改 `boot` / `vendor_boot` 等任何系统分区，重启即完全恢复**。

![Device](https://img.shields.io/badge/Device-Xiaomi%2011%20Lite%205G%20(renoir)-orange)
![Kernel](https://img.shields.io/badge/Kernel-5.4.147--qgki%20(Non--GKI)-blue)
![Exploit](https://img.shields.io/badge/Exploit-CVE--2023--33107%20(KGSL%20UAF)-red)
![LKM](https://img.shields.io/badge/LKM-SukiSU--Nova%20v3.0.0%20(35000)-green)
![License](https://img.shields.io/badge/License-GPL--2.0-lightgrey)

---

## ⚠️ 安全声明与使用前提

本项目仅面向**自有设备安全研究与调试学习**。使用前请务必确认以下约束：

- **内核级漏洞利用**：目标内核开启了 `CONFIG_PANIC_ON_OOPS=y`，任何时序异常、内存不足或非法地址都会直接触发 **kernel panic 重启**。请提前备份重要数据。
- **单次开机最多运行一次 `renoir_probe`**：若提权失败，**必须重启设备后再试**；同一开机周期内二次运行极易 panic。
- **后台忙等线程**：提权成功后会保留一个阻塞的 `engine` 子进程维持内核读写原语，可能占用一个 CPU 核心；使用完或不再需要时重启即可清理。
- **内存要求**：启动前请关闭多余后台应用，确保保留 **≥ 1200 MiB** 可用内存。
- **禁止卸载模块**：切勿对已加载的 `kernelsu.ko` 执行 `rmmod`；需要退出请直接重启。
- **禁止混用**：切勿在同一开机周期内与旧版 xxKSU 等其他 KernelSU 实现同时加载。
- **仓库内容边界**：本仓库仅含适配源码、5.4.147 兼容补丁、构建脚本与文档；**不包含**官方小米固件镜像、上游源码压缩包、管理器 APK、签名密钥（`.jks`）或构建工具链。

---

## 1. 目标环境与配套版本

| 项目 | 数值 / 说明 |
| --- | --- |
| **机型** | Xiaomi 11 Lite 5G（`renoir` / M2101K9C，Android 12） |
| **固件指纹** | `Xiaomi/renoir/renoir:12/SKQ1.211006.001/V13.0.14.0.SKICNXM:user/release-keys` |
| **安全补丁级别（SPL）** | `2022-11-01` |
| **目标内核** | `5.4.147-qgki-ga2bfd24da692`（`CONFIG_PANIC_ON_OOPS=y`、`CONFIG_CFI_CLANG=y`、`CONFIG_CFI_CLANG_SHADOW=y`） |
| **临时 Root 漏洞** | **`CVE-2023-33107`**（Qualcomm Adreno KGSL SVM 映射竞争 UAF） |
| **LKM 版本** | SukiSU-Nova `v3.0.0`（`KSU_VERSION=35000`，`KERNEL_SU_UAPI_VERSION=6`） |
| **配套管理器（需自行获取）** | 包名 `com.sukisu.nova` · `versionCode=35000` · 证书 SHA-256 `947ae944f3de4ed4c21a7e4f7953ecf351bfa2b36239da37a34111ad29993eef` |

> 如需图形界面管理 root 授权，请自行从 SukiSU-Nova 上游 Release 下载与上述**包名 / 版本号 / 签名证书 SHA-256** 完全一致的管理器 APK 安装（建议先装管理器再加载模块，便于首次扫描缓存 UID）。

### GitHub Release 产物与校验清单（`v1.0.0`）

| 附件 | 大小 | SHA-256 | 用途 |
| --- | --- | --- | --- |
| `kernelsu.ko` | `551,816 B` | `45653a112ab18992b5a5d2812ded46e557674e6f67cf1e9c005de5956e236530` | 适配 `renoir` 5.4.147、修复 4 项审计缺陷并 `--strip-debug` 的 SukiSU-Nova LKM |
| `absloader` | `7,880 B` | `24be26d537dfb9da96fa4e31855b601897004ebcccfc7de16542b0a3fbe23847` | 无外部依赖的静态 aarch64 加载器（按 `/proc/kallsyms` 修补未导出符号） |
| `renoir_probe` | `110,680 B` | `5ccc94484244e5267b68c617fc694aa9301b2bcaf01447656a645d7fdaaee8a0` | `CVE-2023-33107` 临时 root 利用程序（v5） |
| `sha256sums.txt` | — | — | Release 附件 SHA-256 校验文件（含以上三项文件） |

---

## 2. 技术原理与架构总览

本方案分为两个独立阶段：**阶段一**利用 `CVE-2023-33107` 获取临时内核读写与父 shell root；**阶段二**通过 `absloader` 将已针对 `renoir` 5.4.147 完成 CFI/偏移/锁安全适配的 SukiSU-Nova LKM 动态加载进内存。

```mermaid
flowchart LR
    A["ADB Shell (uid=2000)"] --> B["renoir_probe (CVE-2023-33107)"]
    B --> C["KGSL UAF + 4GiB 预释放回收"]
    C --> D["4000 子进程回收 UAF 页 -> addr_limit KERNEL_DS"]
    D --> E["KASLR slide 强校验 (init_task + init_cred)"]
    E --> F["内核态 SELinux Permissive + 父 Shell cred 提权"]
    F --> G["kptr_restrict=0 -> absloader 修补 41 个未导出符号"]
    G --> H["init_module(kernelsu.ko) -> SukiSU-Nova LKM 生效"]
```

| 阶段 | 核心机制 | `renoir` 关键适配点 |
| --- | --- | --- |
| **1. `CVE-2023-33107` 触发** | Qualcomm Adreno KGSL 竞争释放物理页造成 UAF | 300 次时序扫描，双策略延时（`race_go` / `started`）；保留 `--layout` 安全诊断模式 |
| **2. 页回收与原语** | 制造内存压力触发 KGSL pool shrink 后回收为 `task_struct` | 先映射触碰 4096 MiB 并**在 fork 前全部释放**，再 fork 4000 子进程构造 `addr_limit` R/W 引擎 |
| **3. 提权落地** | 校验 KASLR 偏移后改写 `selinux_state` 与父 shell `cred` | 同时校验 `init_task`（`0xffffffc012bf8680`）与 `init_cred`（`0xffffffc012c05220`）双地址；使用实测 `task_struct` 步长 `0x10c0` |
| **4. LKM 符号重定位** | `absloader` 读入 `.ko` 与 `/proc/kallsyms`，以 `SHN_ABS` 填补未导出符号 | 精确字符串匹配避免误命中 `.cfi_jt`/`.llvm.*`；依赖 `CONFIG_ARM64_MODULE_PLTS=y` 跨越 ±128 MiB 跳板 |
| **5. SukiSU-Nova 运行** | 5.4.147 非 GKI 兼容与 CFI 跳转表对齐 | 修复了 SELinux 策略锁、Seccomp、`pagefault_disabled` 偏移、`mount_hide` CFI 查找与 `x19` 寄存器破坏（详见第 5 节） |

---

## 3. 目录结构

```text
.
├── docs/                       # 漏洞分析、小米分支记录与临时 root v5 详细说明
│   ├── CVE-2023-33107_analysis.md
│   ├── renoir_temp_root_readme.txt
│   └── xiaomi_branches.md
├── exploit/                    # renoir_probe 源码（源自 RootMyA52S）与构建脚本
│   ├── build.sh
│   ├── build_renoir.cmd        # 参数化 Windows NDK 构建脚本（依赖 NDK_DIR）
│   └── src/targets/renoir/target.h
├── loader/                     # absloader 源码与参数化静态编译脚本
│   ├── loader.c
│   └── build_loader.sh
├── module/
│   ├── config/                 # renoir.config、Module.symvers、fix_config.py
│   ├── patches/                # renoir-5.4-compat.patch（面向 SukiSU-Nova v3.0.0 kernel/）
│   └── scripts/                # 参数化构建、头文件生成与符号校验脚本
├── LICENSE                     # GNU General Public License v2.0
└── THIRD_PARTY_NOTICES.md      # 上游来源与开源协议说明
```

---

## 4. 真机使用说明

### 4.1 推送文件并校验完整性

从 GitHub Release 下载 `renoir_probe`、`absloader`、`kernelsu.ko` 后执行：

```cmd
adb devices
adb push renoir_probe /data/local/tmp/renoir_probe
adb push absloader /data/local/tmp/absloader
adb push kernelsu.ko /data/local/tmp/sukisu-kernelsu.ko
adb shell chmod 755 /data/local/tmp/renoir_probe /data/local/tmp/absloader
adb shell ls -l /data/local/tmp/sukisu-kernelsu.ko /data/local/tmp/absloader /data/local/tmp/renoir_probe
adb shell sha256sum /data/local/tmp/sukisu-kernelsu.ko /data/local/tmp/absloader /data/local/tmp/renoir_probe
```

> 请核对 `/data/local/tmp/sukisu-kernelsu.ko` **确实存在**，且三项 SHA-256 与第 1 节表格完全一致。

### 4.2 （可选）安全布局诊断

在消耗本机唯一一次竞态机会前，可先运行只读布局检查（不进入 race / guard）：

```sh
adb shell "cd /data/local/tmp && ./renoir_probe --layout"
```

预期：`uaf_gpu` 等于 `0x7001ff000`，`ph_gpu` 等于 `0x704204000`，无 racer 的 control overlap mmap 返回 `MAP_FAILED` / `errno=12`。

### 4.3 运行 `CVE-2023-33107` 获取临时 Root

打开一个**交互式** `adb shell`（⚠️ **切勿**使用 `adb shell "单条命令"` 形式，且运行期间不要关闭此窗口）：

```sh
adb shell
```

关闭手机多余后台应用后，在该交互式 shell 内执行：

```sh
cd /data/local/tmp
rm -f /data/local/tmp/krw_progress /data/local/tmp/renoir.log
./renoir_probe > /data/local/tmp/renoir.log 2>&1 &
```

等待 1~5 分钟，查看进度：

```sh
cat /data/local/tmp/krw_progress
```

出现 `endgame: DONE` 后，在**同一个 shell** 中检查（⚠️ 只有启动 `renoir_probe` 的父 shell 会被提权，提示符通常仍显示为 `$`）：

```sh
id
cat /sys/fs/selinux/enforce
cat /proc/self/attr/current
```

预期：`uid=0(root)` 且 `/sys/fs/selinux/enforce` 为 `0`（Permissive）。

### 4.4 预检（`--dry`）并加载 SukiSU-Nova LKM

仍在同一个 root shell 中执行：

```sh
# 1. 关闭内核指针脱敏，并必须回读确认结果为 0！
echo 0 > /proc/sys/kernel/kptr_restrict
cat /proc/sys/kernel/kptr_restrict

# 2. 只读干跑预检（不调用 init_module）
/data/local/tmp/absloader /data/local/tmp/sukisu-kernelsu.ko --dry
```

> ⚠️ **必须确认 `cat /proc/sys/kernel/kptr_restrict` 输出为 `0`！** `absloader` 不会检查地址是否为 `0x0`；如果 `kptr_restrict` 非 `0`，未导出符号会被静默填成 `0x0`，正式加载会直接 panic。

确认 `--dry` 输出 `undef=222`、`missing=0`（`181` 导出 + `41` 补丁符号）且 `dry run, not loading` 后，正式加载：

```sh
rm -f /data/local/tmp/ksu-init.log
/data/local/tmp/absloader /data/local/tmp/sukisu-kernelsu.ko
```

**模块参数与 `absloader` 限制**：
- 本模块**没有**旧版 xxKSU 的 `k40_skip` 参数，**不要**传 `k40_skip=2`。
- `keep_permissive` 默认为 `1`（true），即 late-load 时保持 SELinux Permissive；如需切回 Enforcing 可传 `keep_permissive=0`。
- 其它支持参数：`allow_shell`、`norc`、`bundled`、`preinit`、`spoof_release`、`spoof_version`。
- ⚠️ `absloader` 当前实现仅保留**最后一个**参数（多参数会相互覆盖），请一次最多只传一个参数。

### 4.5 验证结果

```sh
cat /proc/modules | grep kernelsu
cat /data/local/tmp/ksu-init.log
cat /sys/fs/selinux/enforce
dmesg | grep -iE "KernelSU|SukiSU|hook_manager|dispatcher|selinux" | tail -n 40
```

预期：`absloader` 输出 `init_module -> 0`，`/proc/modules` 可见 `kernelsu`，`/sys/fs/selinux/enforce` 为 `0`。打开 SukiSU-Nova 管理器应显示 `35000-6`（UAPI 6）、`Permissive`、`Seccomp 已停用`。

### 4.6 重启后重新加载

由于未修改任何分区，每次重启后内存状态与 LKM 均会消失。重启后按顺序重新执行（文件若仍在 `/data/local/tmp/` 可跳过 push）：

```sh
adb shell
# 以下在交互式 shell 内执行：
cd /data/local/tmp
rm -f /data/local/tmp/krw_progress /data/local/tmp/renoir.log
./renoir_probe > /data/local/tmp/renoir.log 2>&1 &
# 等待 cat /data/local/tmp/krw_progress 出现 endgame: DONE 后：
id && cat /sys/fs/selinux/enforce
echo 0 > /proc/sys/kernel/kptr_restrict && cat /proc/sys/kernel/kptr_restrict
rm -f /data/local/tmp/ksu-init.log
/data/local/tmp/absloader /data/local/tmp/sukisu-kernelsu.ko
```

---

## 5. 5.4.147 兼容补丁与审计修复说明

`module/patches/renoir-5.4-compat.patch` 基于上游 SukiSU-Nova `v3.0.0` 的 `kernel/` 目录生成（含从上游 `uapi/` 同步到 `include/uapi/` 的 8 个头文件），零硬编码本地路径。

### 5.1 已修复并验证的 4 项 5.4.147 审计问题（`v1.0.0`）

| 级别 | 位置 | 根因 | 修复与验证状态 |
| --- | --- | --- | --- |
| **CRITICAL** | `selinux/rules.c`（`apply_kernelsu_rules` / `handle_sepolicy`） | 原 `< 5.10` 路径使用非 `_irq` 的 `write_lock` + `preempt_enable()` 持锁运行 `GFP_KERNEL` 分配并篡改调用者 CPU 亲和性；而 5.4.147 `services.c` 读路径可在 IRQ/软中断上下文持有 `read_lock(&policy_rwlock)`，存在死锁/看门狗复位风险 | **✅ 已修复**：改用 `ksu_sepolicy_mutex` + `read_lock_irqsave` 调用零分配/零睡眠的 `policydb_write` 快照 + `kConfigOff=20` Android netlink flag 修正 + 锁外 `policydb_read` 修改与 `new_db->len` 更新 + `write_lock_irqsave` 校验 `latest_granting` 后原子换入 + 锁外 `policydb_destroy` 与 `reset_avc_cache` |
| **HIGH** | `include/util.h` & `kernel_compat.h`（7 个调用点） | 源码树头文件编出的 `task_struct.pagefault_disabled` 偏移为 `0xb00`（`#2816`），而真机 `vmlinux.elf` 实测为 `0xb10`（`#2832`）；在 `stop_machine` 关中断路径下缺页会直接 panic，并误改 `+0xb00` 字段 | **✅ 已修复**：针对 `CONFIG_ARM64 && 5.4.147` 新增 `ksu_pagefault_{disable,enable}`（`preempt_{disable,enable}` + `current + 0xb10` + `barrier()`）及 `access_ok()`；反汇编验证全部 7 个函数共 **`32` 处 `#2832`、`0` 处 `#2816`** |
| **HIGH** | `feature/mount_hide.c` + `infra/symbol_resolver.c` | `mounts_open` 等函数向 `p->show` 填入 `.cfi_jt` 跳板地址，而符号解析器返回非 `.cfi_jt` 真实函数地址，导致 `p->show != expected` 恒成立、`mount_hide` 静默失效 | **✅ 已修复**：`lookup_symbol_variant_cb` 支持 `$` LTO 后缀并在 `mod` 时停止（`< 6.6`），在 `CONFIG_CFI_CLANG`（`USE_KCFI=0`）下匹配 `show_{vfsmnt,mountinfo,vfsstat}*.cfi_jt`（`0xffffffc011492110/10c/108`） |
| **MEDIUM** | `core/init.c`（`kernelsu_init_early`） | 裸汇编直接 `mov x19, x30` 破坏了 callee-saved 寄存器 `x19`，而 `do_one_initcall` 依赖 `x19` 保存 initcall 函数指针 | **✅ 已修复**：反汇编确认已使用 16 字节对齐栈帧 `stp x19, x30, [sp, #-0x10]!` / `ldp x19, x30, [sp], #0x10` 完整保存并恢复 |

### 5.2 其余 5.4.147 基础适配

- **Seccomp 5.4 适配**：`< 5.9` 清除 `TIF_SECCOMP` 并将 `seccomp.mode = 0`，防止访问不存在的 `filter_count` 与误按构建树 `sizeof(task_struct)=0xfc0` 拷贝（真机 `0x10c0`）；跳过管理器 `prctl` / `seccomp` 拦截避免杀掉 `__NR_reboot` supercall。
- **ARM64 巨页修补**：`hook/arm64/patch_memory.c` 补齐 `< 5.6` 缺失的 `pud_sect` / `pmd_sect` 检查，使只读 2 MiB section 映射（如 `sys_call_table`）可正常通过 `FIX_TEXT_POKE0` 修补。
- **缺失接口兼容**：`do_mount` 实现 `path_mount`、`ksyscall(umount, ...)` 实现 `path_umount`、`archdata.clock_mode`、`TWA_RESUME`、`linux/kernel.h` 等；`feature/selinux_hide.c` 在 `< 5.10` 安全回退为 no-op。
- **SELinux 保护参数**：`core/init.c` 默认 `keep_permissive=1`，避免临时 root 加载模块后意外切回 Enforcing。

---

## 6. 常见故障排查

| 现象 / 报错 | 原因 | 解决方法 |
| --- | --- | --- |
| `read module fail -2 /data/local/tmp/sukisu-kernelsu.ko` | `-2` 即 `-ENOENT`：文件不存在于该路径（常见于漏执行 `adb push`、推送成了旧文件名 `kernelsu.ko` 或命令末尾带隐藏 `\r`） | 重新 `adb push kernelsu.ko /data/local/tmp/sukisu-kernelsu.ko`，并用 `ls -l` 与 `sha256sum` 确认 |
| `kptr_restrict` 未清零直接加载导致 panic | `absloader` 不检查解析结果是否为 `0x0`，非 `0` 时全部未导出符号变 `0x0` | 加载前务必执行 `echo 0 > /proc/sys/kernel/kptr_restrict && cat /proc/sys/kernel/kptr_restrict` 确认输出 `0` |
| `absloader` 传入多个参数后前一个不生效 | `loader.c` 仅保存最后一个非选项参数 | 一次只传一个模块参数；如需 `keep_permissive=0` 不要同时再拼其它参数 |
| 报错找不到参数 `k40_skip` | 沿用了旧版 xxKSU 的加载命令 | SukiSU-Nova 不存在 `k40_skip` 参数，去掉 `k40_skip=2` |
| `renoir_probe` 结束后当前窗口仍不是 `uid=0` | 使用了非交互 `adb shell "..."` 或在另一个新开窗口检查 `id` | 必须在**启动 `renoir_probe` 的同一个交互式 shell** 中检查 `id`（提示符仍可能显示 `$`） |
| `renoir_probe` 提示 `markers=0` 或 race 失败 | 内存压力不足或竞态未命中 | **必须先重启手机**，清理后台保留 ≥ 1200 MiB 可用内存后重试一次 |
| `init_module` 返回失败或需反馈日志 | 未知运行态问题 | 保存 `absloader --dry` 与正式输出、`/data/local/tmp/ksu-init.log`、`dmesg \| grep -iE "KernelSU\|SukiSU\|hook\|ksu\|selinux\|cfi"`、`/sys/fs/selinux/enforce` 与 `/proc/modules` |

---

## 7. 从源码复现构建

所有脚本均通过环境变量传入本地路径，无硬编码用户名或目录。

### 7.1 构建 `kernelsu.ko`（Linux / WSL）

外部依赖：
- 小米 sm8350 5.4.147 内核源码（commit `828abb51dd43c85662919f6823619503e4a41158`）
- AOSP `clang-r383902b1`（clang 11.0.2, build `6877366`）
- 上游 SukiSU-Nova `v3.0.0` 的 `kernel/` 目录

```bash
export CLANG_DIR=/path/to/clang-r383902b1
export KERNEL_SRC=/path/to/android_kernel_xiaomi_sm8350
export KERNEL_OUT=/path/to/renoir_out
export KSU_DIR=/path/to/SukiSU-Nova-v3.0.0/kernel

# 1. 准备内核配置与生成头文件（仅首次）
mkdir -p "$KERNEL_OUT"
cp module/config/renoir.config "$KERNEL_OUT/.config"
python3 module/config/fix_config.py "$KERNEL_OUT/.config"
bash module/scripts/gen_compile_h.sh
bash module/scripts/prepare_selinux_headers.sh
make -C "$KERNEL_SRC" O="$KERNEL_OUT" ARCH=arm64 LLVM=1 LLVM_IAS=1 \
  CROSS_COMPILE=aarch64-linux-gnu- CLANG_TRIPLE=aarch64-linux-gnu- \
  olddefconfig modules_prepare

# 2. 对干净的上游 kernel/ 应用 5.4.147 兼容补丁
patch -d "$KSU_DIR" -p1 < module/patches/renoir-5.4-compat.patch

# 3. 编译并 --strip-debug 输出 kernelsu.ko
OUT_KO=./kernelsu.ko bash module/scripts/build_sukisu.sh

# 4. 对照从自身设备 boot.img 导出的 vmlinux.elf 校验符号（需 MISSING 0）
VMLINUX_ELF=/path/to/vmlinux.elf python3 module/scripts/check_sukisu_symbols.py ./kernelsu.ko
```

### 7.2 构建 `absloader`（Linux / WSL）

```bash
CLANG_DIR=/path/to/clang-r383902b1 bash loader/build_loader.sh
```

### 7.3 构建 `renoir_probe`（Windows + Android NDK r27+）

```cmd
set NDK_DIR=C:\path\to\android-ndk-r27
exploit\build_renoir.cmd
```

---

## 8. 开源许可与致谢

- 本仓库适配代码与补丁遵循 **GNU GPL v2.0**（见 [`LICENSE`](LICENSE)）。
- 完整上游来源与协议声明见 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)：
  - [SukiSU-Nova](https://github.com/SukiSU-Nova/SukiSU-Nova)（`v3.0.0` `kernel/` GPL-2.0）
  - RootMyA52S（Apache-2.0，`exploit/` KGSL UAF 链路基础）
  - CVE-2023-33107_xperia（Apache-2.0，漏洞分析参考）
  - k40-kernelsu-repo（GPL-2.0，`absloader` 参考实现）
