# Third-Party Notices

This repository contains adaptation code, build scripts, documentation, and a 5.4 compatibility patch for Xiaomi 11 Lite 5G (`renoir`, `5.4.147-qgki-ga2bfd24da692`). No upstream source tarballs, manager APKs, signing keys, or proprietary Xiaomi firmware images are vendored here.

## Upstream References & Licenses

- **SukiSU-Nova v3.0.0** ([`SukiSU-Nova/SukiSU-Nova`](https://github.com/SukiSU-Nova/SukiSU-Nova), `kernel/` LKM source, `KSU_VERSION=35000`, `UAPI 6`)
  - License: **GNU General Public License v2.0** (see [`LICENSE`](LICENSE))
  - The compatibility patch `module/patches/renoir-5.4-compat.patch` is generated against upstream SukiSU-Nova v3.0.0 `kernel/` and is distributed under GPL-2.0.
  - Note: SukiSU-Nova manager APK (`com.sukisu.nova`, `versionCode=35000`, cert SHA-256 `947ae944f3de4ed4c21a7e4f7953ecf351bfa2b36239da37a34111ad29993eef`) is licensed separately by upstream (GPL-3.0) and is **not** included in this repository or its releases.

- **RootMyA52S** (`exploit/` KGSL UAF / `addr_limit` exploit chain adapted for `renoir`)
  - License: **Apache License 2.0**
  - Files in `exploit/` derive from RootMyA52S with `targets/renoir/target.h` offsets and KASLR slide validation adapted for Xiaomi `renoir`.

- **CVE-2023-33107_xperia** (CVE-2023-33107 analysis / reference)
  - License: **Apache License 2.0**

- **k40-kernelsu-repo** (`loader/loader.c` reference design for `absloader` kallsyms symbol patching)
  - License: **GNU General Public License v2.0**

- **Xiaomi sm8350 kernel source** (`android_kernel_xiaomi_sm8350`, commit `828abb51dd43c85662919f6823619503e4a41158`)
  - License: **GNU General Public License v2.0** (external build dependency, not included here)

- **Android NDK / AOSP clang-r383902b1**
  - External build dependencies, not included here.
