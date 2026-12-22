# BaseOS Handoff — P0 排查：`baseos-poweroff` / `baseos-reboot` 半关机假死

- **Active Owner**: `Gemini-Web`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch**: `fix/p0-poweroff-reboot-hang`（基于 `main` `e684ad9f`）
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. 现象与关键线索

在 Pocket AIS（RK3562 / RK817 PMIC）实机上，以下两条路径均稳定复现**半关机假死**（屏幕、摇杆灯、绿色电源灯全部熄灭，但设备并未真正断电或重启，短按电源键无响应，必须长按电源键 5–6 秒强制硬断电；下次开机 `dmesg` 显示 `/data` `mmcblk1p3` 触发 ext4 journal recovery，且有时伴随 `/mnt/sdcard` `FAT-fs: Volume was not properly unmounted`）：

1. `baseos-reboot`（重启）：此前在 `5598d842`、`b7574269`、`5244313d` 上均复现，不依赖 USB 线。
2. FluxUI 菜单「关机」（`crates/flux-app/src/ui/sysinfo.rs:exec_power_command("/usr/sbin/baseos-poweroff")`）：在 PR #27 R5 实测中拔线复现（`usb-mv:23,dc-valid:0,sys-sts:2,on-src:128,online:0`）。
3. **关键对照**：通过 `adb shell 'nohup /usr/sbin/baseos-poweroff'` 执行时，设备能够**干净断电**且下次开机 `/data` **无** ext4 journal recovery。

---

## 2. 重点怀疑方向（需实机 1 轮免刷机定位）

1. **绿色电源灯熄灭 + `/data` 未干净卸载**：用户态 `power-quiesce.sh` 从未操作 `/sys/class/leds/green/brightness`，只有 Linux 内核 `kernel_restart()` / `kernel_power_off()` -> `device_shutdown()` -> `led_classdev_shutdown()` 会熄灭绿灯。这强烈暗示：
   - **嫌疑 A（内核 `device_shutdown()` / `machine_restart()` 卡死）**：`busybox reboot -f` 必然走内核重启路径；若某个驱动（如 `aic8800_fdrv` / `aic8800_bsp` Wi-Fi、DWC3 USB gadget 解绑后残留、DRM/panel 或 RK817/PSCI）在 `.shutdown()` 卡死，就会表现为屏/灯/绿灯全灭但 PMIC 未断电。
   - **嫌疑 B（`baseos-poweroff` 从 FluxUI 调用时未成功触发 RK817 `DEV_OFF`）**：`baseos-rk817-poweroff-prep` 依赖 `command -v i2cset` 及 I2C `0 0x20 0xf4`。若 FluxUI 进程环境的 `PATH` 缺少 `i2cset` 目录，或 `i2cset` 失败，就会掉进 `exec /bin/busybox poweroff -f`，撞上与嫌疑 A 相同的内核关机卡死；或者 `power-quiesce.sh` 自身在某一步阻塞直到 8s watchdog 强切（导致 `/data` 未 `remount,ro` 就强断电/重启）。
   - **嫌疑 C（进程/fd 持有导致 `remount,ro /data` 失败或子进程被杀）**：`flux-app` 同步调用 `baseos-poweroff` 时是否将某些 fd/进程组带入 `power_stop_holders`，导致 `power_quiesce` 未完成或 `/data` 卸载失败。

---

## 3. 本轮免刷机实机定位任务（Antigravity 执行）

**本轮不改镜像、不发 CI**，直接通过 `adb` 在当前 Pocket AIS 实机完成以下定位并回填第 4 节，随后将 `Active Owner` 改回 `Gemini-Web` 推送至 `fix/p0-poweroff-reboot-hang`：

1. **[静态环境核查（无需重启）]**：
   - 记录 `which i2cset i2cget`、`lsmod`（关注 `aic8800*` 等模块）、`cat /sys/kernel/config/usb_gadget/g1/UDC`、`i2cget -f -y 0 0x20 0xf4`、`i2cget -f -y 0 0x20 0x99`、`i2cget -f -y 0 0x20 0xa4`。
   - 记录运行中 `flux-app` 的 `PATH`（`tr '\0' '\n' < /proc/$(pidof flux-app)/environ | grep -E '^(PATH|HOME|PWD)='`）及打开的 `/data` / `/mnt/sdcard` 文件描述符摘要。
   - 核查设备 `/mnt/sdcard` 上 FluxUI `launch.sh` 中对 `PATH` 或退出清理的设置（如有）。
2. **[分阶段落盘追踪（定位卡死精确步骤）]**：
   - 用临时追踪脚本（放 `/tmp/trace-quiesce.sh`，不动 rootfs）复制 `power-quiesce.sh` 逻辑，在每个关键步骤前后向 `/data/p0-trace.log` 追加时间戳并 `sync`：
     `start` → `emmc_bridge` → `fan_stop` → `led_stop` → `stop_holders` → `random_seed` → `swapoff` → `usb_unbind` → `submounts` → `before_remount_ro` →（如 `remount,ro /data` 失败，记录 `mount` 返回码和持有 `/data` 的 PID/comm）→ `after_remount_ro`（若已 RO 则记录在 `/tmp` 或 `kmsg`，至少确认是否到达 `before_remount_ro`）→ `before_rk817_or_reboot`。
   - 分别观测并记录：
     - **Case 1（`baseos-reboot`）**：运行带追踪的重启，若复现半关机假死，强制开机后读取 `/data/p0-trace.log` 与 `dmesg | grep -E 'mmcblk1p3|FAT-fs|rk817|uboot'`。
     - **Case 2（FluxUI 菜单「关机」）**：对比观察 `baseos-poweroff` 收到时的 `PATH`、`$PPID`、以及是否执行到 `baseos-rk817-poweroff-prep --poweroff`（可先用 `mount --bind /tmp/trace-poweroff /usr/sbin/baseos-poweroff` 临时挂载，重启自动失效、零写入 rootfs）。
3. **[关键隔离实验（如 Case 1 证实已走到 `busybox reboot -f` 仍假死）]**：
   - 实验 3A：在 `busybox reboot -f` 前先 `ip link set wlan0 down; rmmod aic8800_fdrv aic8800_bsp 2>/dev/null`，观察 `busybox reboot -f` 是否立刻干净重启。
   - 实验 3B：不解绑 `g1/UDC` 直接走 `remount,ro` + `busybox reboot -f`，观察是否仍假死（排除 DWC3 UDC unbind 副作用）。
   - 实验 3C：在 `baseos-poweroff` 路径确认 `PATH=/usr/sbin:/sbin:/usr/bin:/bin` 后执行 `baseos-rk817-poweroff-prep --poweroff`（拔掉 USB 与插着 USB 对比），记录 `i2cset` 返回码与是否立刻物理断电。

*(测试完成后清理 `/data/p0-trace.log` 临时文件。)*

---

## 4. P0 Root-Cause Diagnostic Report（Antigravity 回填）

> **测试环境**：`BASEOS_BUILD=dd9b307e398db1f0c0387e02e28da7f53184d548`、`Linux pocket-ais 5.10.226 #1 SMP Tue Dec 22 05:17:20 UTC 2026 aarch64 Linux`；未写入 rootfs 或 `/dev/mmcblk0`；测毕已清理 `/data/p0-trace.log`。

- **静态环境核查**：
  - `which i2cset i2cget`：`/usr/sbin/i2cset`、`/usr/sbin/i2cget`（**实为失效软链！**）
    - `/usr/sbin/i2c{detect,dump,get,set} -> /bin/busybox`
    - `BusyBox v1.36.1 (2025-11-23 14:32:18 UTC)` `busybox --list | grep -i i2c` **为空**，直接执行 `i2cset` / `i2cget` 均报 `applet not found`（退出码 `127`）。
    - 根因在构建脚本：`build-tools.sh` 使用 Alpine `busybox-static`（未编译 `i2c*` applets），但 `build-rootfs.sh` 仍无条件执行 `link_bb /usr/sbin ... i2cdetect i2cdump i2cget i2cset`。
    - 内核已开启 `CONFIG_I2C_CHARDEV=y` 且 `/dev/i2c-0`、`/dev/i2c-4` 存在；stock eMMC OS（`/run/emmc-sys/usr/sbin/i2c{detect,dump,get,set,transfer}`）含独立 `i2c-tools`，BaseOS 自身缺失。
  - `lsmod`：`aic8800_fdrv 462848 0`、`aic8800_bsp 86016 1 aic8800_fdrv`；`rfkill0`（`phy0`）`state=1`。
  - `flux-app` 进程 `PATH` / `fd` 摘要（`fluxui` PID 277）：
    - `PATH=/sbin:/usr/sbin:/bin:/usr/bin`、`HOME=/`、`PWD=/mnt/sdcard/Frontends/fluxui`。
    - `fd`：`0 -> /dev/console`、`1/2 -> /tmp/fluxui.log`、`8 -> /dev/dri/card0`、`9 -> /dev/dma_heap/system-uncached`、`10 -> /dev/mali0`、`4/5/6/18/19/20 -> /dev/input/event*`、`14/22/24/26 -> /dmabuf:` 及若干 socket，**无** `/data` 或 `/mnt/sdcard` 打开句柄。
    - `launch.sh` 未修改 `PATH`；`cleanup()` 在 `/run/baseos-shutting-down` 存在时跳过 `baseos-led restore`。
    - **旁路观察**：`smbd`（PID 558 / 546）运行于 `chroot /run/emmc-sys` 并继承了 `fluxui` 的 `/dev/dma_heap/system-uncached`（`fd 9`）；`baseos-emmc-bridge unmount` 仅执行 `umount -l`，`power_holders()` 也仅匹配 `/mnt/sdcard*` 与 `/data*`，不会终止 `smbd`。
  - RK817 寄存器（因 `i2cget` 不可用，改从 `/sys/kernel/debug/regmap/0-0020/registers` 读取）与 `g1/UDC`：
    - `0x99`（`POWER_EN_SAVE0`）= `0x7f`、`0xa4`（`POWER_EN_SAVE1`）= `0x07`、`0xf4`（`SYS_CFG3`）= `0x18`。
    - `sh -x /usr/sbin/baseos-rk817-poweroff-prep` 证实：`command -v i2cset` 通过，随后所有 `i2cset` 调用静默失败（被 `2>/dev/null || :` 吞掉），上述寄存器**完全未变**（`rcS:131` 的 `--clear-only` 与 `baseos-poweroff` 的 `--poweroff` 均为 **100% 静默 no-op**）。
    - `g1/UDC` = `fe500000.usb`（`baseos_ums/UDC` 不存在）。
    - 本次会话**初始开机**（测试前上一次关机/异常退出后）`dmesg`：`rk808 0-0020: source: on=0x80, off=0x04`（PWRKEY 长按强制断电）、`EXT4-fs (mmcblk1p3): INFO: recovery required on readonly filesystem`、`FAT-fs (mmcblk1p4): Volume was not properly unmounted`、`uboot.charge=...mode:11,usb-mv:23,dc-valid:0,sys-sts:2,on-src:128,online:0,return:0`。

- **Case 1（`baseos-reboot` 追踪结果，插 USB）**：**未复现假死，均干净重启**
  - `/tmp/trace-reboot.sh`（分阶段落盘 `/data/p0-trace.log`）：
    - `[749.41] start mode=reboot ppid=1 path=/run/ewdbd/bin:/sbin:/usr/sbin:/bin:/usr/bin`
    - `[750.36→750.92] emmc_bridge rc=0` → `[750.94→750.96] fan_stop` → `[750.97] led_stop`
    - `[750.99→753.37] stop_holders_pids=[219 258 277]`（`frontend-sessio` 响应 `SIGTERM`；`sh`=`launch.sh` 与 `fluxui` 超 1s 后被 `kill -9`）
    - `[753.45] after_led_wait waited=0 ledd_alive=no` → `[753.49] vcc_led_off` → `[753.51] random_seed` → `[753.58] swapoff`
    - `[753.61→753.65] usb_unbind`（`g1/UDC` 原值 `fe500000.usb`）→ `[753.69] submounts=[]`
    - `[753.75] remount_ro /mnt/sdcard rc=0 err=[]` → `[753.77] before_remount_ro /data`（总耗时 `4.36s`，未触发 8s watchdog）。
    - 下次开机 `dmesg`：`EXT4-fs (mmcblk1p3)` **无** journal recovery；`uboot.charge=...mode:0,return:0`。
  - 原版 `/usr/sbin/baseos-reboot`（指定 `PATH=/sbin:/usr/sbin:/bin:/usr/bin`）：同样**干净重启并自动重连 ADB**，下次开机 `EXT4-fs (mmcblk1p3)` **无** journal recovery；`uboot.charge=...mode:0,return:0`。
  - 备注：`FAT-fs (mmcblk1p4): Volume was not properly unmounted` 在每次开机均持续出现，说明 dirty bit 系此前异常断电残留（`mount -o remount,ro` 不会清除磁盘上既有的 dirty bit）。

- **Case 2（FluxUI 菜单「关机」追踪结果，拔 USB）**：**用户目视干净断电，未复现假死**
  - 通过 `mount --bind /tmp/trace-poweroff.sh /usr/sbin/baseos-poweroff` 零写入 rootfs 追踪（重启自动解除绑定）。
  - `/data/p0-trace.log`：
    - `[124.88] start mode=poweroff ppid=276 path=/sbin:/usr/sbin:/bin:/usr/bin`
    - `[124.92→125.00] emmc_bridge rc=0` → `[125.02→125.05] fan_stop` → `[125.07] led_stop`
    - `[125.09→127.22] stop_holders_pids=[217 257 276]`（全部响应 `SIGTERM`，`stop_holders_done_after=7`）
    - `[127.28] after_led_wait waited=0 ledd_alive=no` → `[127.33] vcc_led_off` → `[127.36] random_seed` → `[127.44] swapoff`
    - `[127.46→127.51] usb_unbind`（`g1/UDC` 原值 `fe500000.usb`）→ `[127.57] submounts=[]`
    - `[127.63] remount_ro /mnt/sdcard rc=0 err=[]` → `[127.65] before_remount_ro /data`（总耗时 `2.77s`，未触发 8s watchdog）。
  - 重启回连后 `dmesg`：
    - `rk808 0-0020: source: on=0x80, off=0x08`（干净 `DEV_OFF`，对比首次开机异常时的 `off=0x04`）。
    - `EXT4-fs (mmcblk1p3)` **无** journal recovery。
    - `uboot.charge=...mode:11,usb-mv:23,dc-valid:0,sys-sts:2,on-src:128,online:0,return:0`。
    - `/sys/kernel/debug/regmap/0-0020/registers` 仍为 `99: 7f / a4: 07 / f4: 18`（确认未走用户态 `i2cset`，完全靠 `exec /bin/busybox poweroff -f` → 内核 `rk808_pm_power_off()`）。

- **隔离实验（3A / 3B / 3C）结论**：
  - **3A / 3B**：因本轮 Case 1 与 Case 2 均未复现假死（且均是在 `aic8800_fdrv` 已加载、`g1/UDC` 正常解绑的情况下通过），未触发 `rmmod aic8800*` 与跳过 `g1/UDC` 解绑的隔离实验。
  - **3C**：已实测 BaseOS BusyBox 缺失 `i2cset`/`i2cget`（exit `127`），`baseos-rk817-poweroff-prep --poweroff` 无法执行 I2C 写操作，故未在当前镜像直接执行基于 `i2cset` 的断电测试。

- **初步根因结论与修复建议**：
  1. **100% 实锤缺陷（必须修复）**：`build-rootfs.sh` 为 Alpine `busybox-static` 创建了不存在的 `i2c{detect,dump,get,set}` 软链，导致 `baseos-rk817-poweroff-prep` 在**启动清位（`rcS:131`）与关机断电（`baseos-poweroff`）两端都 100% 空跑**。建议在 BaseOS 新增静态 C 小工具（直接走内核 `/dev/i2c-0` `I2C_SMBUS` ioctl，无需额外依赖）或编译静态 `i2c-tools`，并移除失效的 BusyBox `i2c*` 软链；同时让 `baseos-rk817-poweroff-prep` 失败时向 `/dev/kmsg` 显式报错而非静默 `2>/dev/null || :`。
  2. **关于偶发半关机假死（仍需保留观测）**：本轮追踪中 `Case 1`（插 USB 重启）、原版 `baseos-reboot`、`Case 2`（拔 USB FluxUI 关机）均正常完成（`2.77s..4.36s`，`/data` 均干净），但初始开机记录了 `off=0x04` + `/data` ext4 recovery，说明**此前确实发生过内核关机/重启卡死或强切**。重点怀疑方向仍为：
     - 未经追踪脚本每步 `sync` 延迟时，**`power-quiesce.sh` → `exec reboot -f / poweroff -f` 之间的时序竞态**（注意 `trace-quiesce.sh` 每步加了 `/bin/sync`，客观上给 `baseos-ledd`、`dwc3`、`mmc` 留出了额外落盘/收敛时间）。
     - **遗留未杀进程**：`smbd`（`chroot /run/emmc-sys`）持有 `/dev/dma_heap/system-uncached` 且未被 `power_stop_holders()` / `baseos-emmc-bridge unmount` 处理；建议在 `power-quiesce.sh` 停止 holder 时一并清理 `emmc-sys` 内的残余进程（如 `smbd`）。
     - **建议补齐可观测性**：修复 `baseos-rk817-poweroff-prep` 的真实 I2C 能力后，在 `power-quiesce.sh` 的 `remount,ro` 前后与 `before_rk817_or_reboot` 保留轻量 `/dev/kmsg` + 可选持久化日志开关；若后续复现 `off=0x04` 半关机假死，再直接针对 `3A`（`rmmod aic8800*`）与 `3B`（跳过 `g1/UDC` 解绑）做压测复现。
  3. **次要项**：`mmcblk1p4`（`/mnt/sdcard`）FAT dirty bit 长期残留，可在后续维护中视情况执行一次 `fsck.vfat` 或在确认安全的前提下于 `rcS` 增加非阻塞脏位检查。
