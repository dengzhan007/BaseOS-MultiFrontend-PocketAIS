# BaseOS Handoff — P0 排查：`baseos-poweroff` / `baseos-reboot` 半关机假死

- **Active Owner**: `Antigravity`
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

## 4. P0 Root-Cause Diagnostic Report（Antigravity 回填区）

- **静态环境核查**：
  - `which i2cset i2cget`：`<pending>`
  - `lsmod`：`<pending>`
  - `flux-app` 进程 `PATH` / `fd` 摘要：`<pending>`
  - RK817 寄存器（`0xf4` / `0x99` / `0xa4`）与 `g1/UDC`：`<pending>`
- **Case 1（`baseos-reboot` 追踪结果）**：`<pending>`
- **Case 2（FluxUI 菜单「关机」追踪结果）**：`<pending>`
- **隔离实验（3A / 3B / 3C）结论**：`<pending>`
- **初步根因结论与修复建议**：`<pending>`
