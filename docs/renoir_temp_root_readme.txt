renoir (M2101K9C) CVE-2023-33107 临时 root 测试版（v5）
 target kernel: 5.4.147-qgki-ga2bfd24da692
 target SPL:    2022-11-01
 device:        Xiaomi/renoir/renoir:12/SKQ1.211006.001/V13.0.14.0.SKICNXM:user/release-keys

这是基于 RootMyA52S 的 KGSL 漏洞链移植到 renoir 的测试程序。
它使用 renoir vmlinux 推导的 task_struct/cred 偏移与 KASLR 地址。
目前尚未在 renoir 真机上验证，可能失败或触发 kernel panic/重启。

重要风险
========
1. 这是内核漏洞利用，失败可能直接 panic 重启；请先备份重要数据。
2. 一次启动最多运行一次。失败后必须重启再试，第二次运行可能 panic。
3. 成功后会留下一个阻塞的 engine 子进程；它会让一个 CPU 核心忙等。
   使用完 root 后建议重启清理。
4. 需要至少约 1200 MiB 可用内存；先关闭后台应用。
5. 物理机壳/散热注意，不要长时间让设备发热运行。

v5 变化
========
v4 已经成功走到 scan/addr_limit/endgame：
  race won -> pressure released -> children ready=4000 ->
  scan n=16 -> engine ok -> endgame start。

失败只发生在 endgame 的 KASLR slide 合理性检查：
  实际 init_task 运行时地址 0xffffffd51e5f8680，
  链接时 init_task        0xffffffc012bf8680，
  两者差值（即真实 slide）为 0x150ba00000。
同时 real_cred 也给出完全相同的 slide：
  0xffffffd51e605220 - 0xffffffc012c05220 = 0x150ba00000。
之前沿用的 A52s 代码只允许 +-0x40000000，所以误判为 implausible。

v5 改用强校验：
  init_task_runtime == EG_INIT_TASK + slide
其中 EG_INIT_TASK = 0xffffffc012bf8680。
这项校验同时验证 init_task 和 init_cred 两个链接地址，避免盲目放宽范围。
通过后会继续清 SELinux、patch 父 shell/自身 cred。

v4 变化
========
v3 在 4000 子进程 + 2560MiB 持续占用压力下仍然是 markers=0。
问题可能不是压力不够，而是持续占用压力的匿名页本身占住了释放出来的 UAF 页，
让子进程的 task_struct 无法回收它们；或者是压力还没有触发 KGSL pool shrink。

v4 改成：
  1. 先映射并触碰 4096MiB 压力（32MiB 块，最多 160 块），触发内存回收/KGSL shrink；
  2. 在所有子进程 fork 之前调用 release_kgsl_pressure()，把压力全部释放；
  3. 再 fork 4000 个子进程，让 task_struct 分配从刚释放的页中回收。

运行 v4 时建议保留 scan diagnostics：
   KGSL_SCAN_DIAGNOSTICS=1 ./renoir_probe > /data/local/tmp/renoir.log 2>&1 &

v3 变化
========
真机日志显示 race 已经在 attempt 41（wait_started=1, delay=64us）命中；
失败点在 scan：markers=0，说明 192 MiB 内存压力 + 2000 个子进程没有把
释放的 UAF 页回收成子进程 task_struct。

v3 把回收阶段参数提高到：
   g_child_count   = 4000   (原 2000)
   g_pressure_bytes= 2560 MiB (原 192 MiB)
   最大压力块数     = 96 个 32MiB
并保留 v2 的 300 次 race 时序尝试与 --layout 诊断模式。

v2 变化
========
1. race 尝试从 40 次增加到 300 次。
2. 每次延迟在 0..2000 微秒之间扫描，并交替尝试“从 race_go 计时”和
   “等 racer 线程 started 后再计时”两种策略。
3. renoir.log 每次 race lost 会额外打印 racer_us（racer ioctl 的耗时）。
4. 增加 --layout 安全诊断模式：只分配/映射 KGSL 对象，不创建骗局 SVM 区域，
   也不进入 race/guard。可以用来确认 USE_CPU_MAP 是否让 uaf_gpu 等于
   0x7001ff000、ph_gpu 等于 0x704204000，以及无 racer 时 overlap mmap 的 errno。

v2 安全诊断（不消耗 guard，可在当前启动中运行）
================================================
   cd /data/local/tmp
   ./renoir_probe --layout > /data/local/tmp/layout.log 2>&1
   cat /data/local/tmp/layout.log

正常情况下 uaf_gpu 应等于 uaf_base=0x7001ff000，
ph_gpu 应等于 ph_base=0x704204000；
无 racer 的 control overlap mmap 预计为 MAP_FAILED、errno=12
（与已有 UAF GPU 映射重叠）。把这两行发回来即可判断布局。

使用方法
========
0. 先把 renoir_probe 下载到 platform-tools 目录。
1. 连接设备并打开一个“交互式”adb shell；不要在 adb shell "命令" 这种一次性 shell 里运行。

   adb push renoir_probe /data/local/tmp/renoir_probe
   adb shell chmod 755 /data/local/tmp/renoir_probe
   adb shell

2. 在出现的 adb shell 提示符下执行（注意末尾的 &，必须后台运行）：

   cd /data/local/tmp
   ./renoir_probe > /data/local/tmp/renoir.log 2>&1 &

3. 不要关闭这个 adb shell。等待 1~5 分钟。
   可以查看进度：

   cat /data/local/tmp/krw_progress

   当看到类似 "endgame: DONE" 后，在这个同一个 shell 里检查：

   id
   cat /sys/fs/selinux/enforce
   cat /proc/self/attr/current

   成功时 id 应为 uid=0(root)，/sys/fs/selinux/enforce 应为 0。
   shell 的 SELinux 标签仍是 u:r:shell:s0，因为这是临时 root，
   不是切换成 su 域；SELinux 已被置为 permissive。

4. 注意：只有启动 renoir_probe 的那个父 shell 会变成 root。
   新开的 adb shell 仍然是 uid=2000。必须用原来的 shell 操作。

5. 使用完后重启设备即可清除所有内存中的提权状态。

如果失败
========
把下面的日志发回来：
   /data/local/tmp/krw_progress
   /data/local/tmp/renoir.log
同时说明最后一次看到哪一行，以及设备是否重启过。

已通过本机静态推导的关键偏移：
   task_struct size / stride : 0x10c0
   addr_limit                : 0x8
   tasks                     : 0x550
   pid / tgid                : 0x650 / 0x654
   real_cred / cred          : 0x800 / 0x808
   comm                      : 0x818
   group_leader              : 0x690
   thread.cpu_context        : 0xca0
   selinux_state             : 0xffffffc012d89000
   init_cred                 : 0xffffffc012c05220
   cred ids / caps           : 0x04 / 0x30
   cap_last_cap              : 37

这个版本实现的是：KGSL UAF -> addr_limit KERNEL_DS engine ->
内核态 SELinux permissive -> 读取父 shell 的 cred 并改成 uid0/full caps。
不修改 init，不加载内核模块，不依赖 Samsung DEFEX，也不需要重启前持久化。
