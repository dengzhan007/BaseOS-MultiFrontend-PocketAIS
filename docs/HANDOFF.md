# FluxOS 冷启动 `< 1.5s` 专项：分阶段耗时采样交接单（对标 PaperPlaneOS 拆解口径）

- **Active Owner**: `Antigravity`（仅执行本地真机冷启采样与日志回传；**严禁本地编译、严禁修改仓库源码、严禁直接推送 `main`、严禁自行 merge PR**）
- **参考对标（PaperPlaneOS 实测拆解）**：
  - 口径：从通电 SoC 硬件计数器（`cntvct_el0`，含 Boot ROM）到前端菜单首帧。
  - PaperPlaneOS 实测：RK3326（A10 Mini V4）**Bootloader `0.8s` + Linux 到首帧 `0.8s` = `1.5–1.6s`**；H700（RG34XX）**Bootloader `0.9s` + Linux 到首帧 `0.6s` = `1.5–1.6s`**。
  - 核心思路：① Bootloader 极简直出；② Linux 内核精简 + 异步/延后慢 `initcall`；③ 静态 `/init` 零多余串行等待；④ DRM/KMS 直出前端，所有非首帧依赖后置到首帧之后。
- **FluxOS 当前基线**：总冷启稳态 `1.94–2.05s`（距离 `< 1.5s` 需再压缩 `450–550ms`），基于 `main` 最新构建（建议直接用机内已有的 Run #411 / `1cb0cd34` 或最新 `b2ed6087` 构建，**无需重编**）。
- **交接日期**：`2026-12-28`

## 硬性约束
- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次冷启后均需核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程零本地编译、零源码改动；若为抓 `initcall_debug` 临时修改了 TF 卡 p1 的 `/extlinux/extlinux.conf`，采样结束后**必须立即还原**并验证还原成功。

## 采样任务清单

### 1. 常规冷启基线采样（连续 2 次真冷启，不改 `extlinux.conf`）
每次关机后等待 `>= 10s` 按开机键冷启，进入菜单后通过 adb 采集：
1. **内核命令行与 U-Boot `0005` 阶段时间戳**：
   ```sh
   cat /proc/cmdline
   ```
   重点提取以下字段并换算各段耗时（单位 ms）：
   - `baseos.uboot_abs_bi`（通电 Boot ROM + SPL → 进入 `board_init`）
   - `baseos.uboot_ts=bi,kdtb,bli,chg,logo,kern,fdt,decomp,boot`（相对 `board_init` 的累计 ms）
   - `baseos.uboot_kdtb_ts=read,live`（`kernel_dtb` 读取与解析耗时）
2. **Linux 内核 + `baseos-init` + `FluxUI` 首帧时间锚点**：
   ```sh
   dmesg | grep -iE 'baseos-init|flux|drm|vop2|dsi|panel|mmc|rk817|joystick|led-3562|Freeing unused'
   cat /run/boot-frontend-exec /run/boot-first-frame 2>/dev/null || true
   ls -l --full-time /run/boot-* /run/sdcard-mounted 2>/dev/null || true
   cat /proc/uptime
   ```
   （若 `/run/boot-first-frame` 或 `/tmp`/`/var/log` 有 FluxUI 启动打点日志，一并抓取。）
3. **eMMC 安全核查**：
   ```sh
   cat /sys/block/mmcblk0/stat
   ```

### 2. Linux 内核 `initcall_debug` 慢路径抓包（1 次临时冷启，采完立即还原）
1. 挂载 TF 卡 p1（`/dev/mmcblk1p1`），备份 `/extlinux/extlinux.conf` 后，仅在 `APPEND` 行临时追加 `initcall_debug ignore_loglevel`（或仅追加 `initcall_debug` 避免串口/日志刷屏拖慢，**优先仅加 `initcall_debug`**）。
2. 冷启一次后采集 Top 30 最慢 `initcall`（按 `after N usecs` 降序）：
   ```sh
   dmesg | grep -E 'initcall .* returned .* after [0-9]+ usecs' | sort -t' ' -k8 -nr | head -n 40
   ```
   同时记录本次 `dmesg` 中 `Freeing unused kernel memory`、`baseos: rk3562 baseos-init start`、`baseos: rk3562 baseos-init done` 的时间戳。
3. **立即还原** `/extlinux/extlinux.conf` 为备份版本、`sync`、卸载 p1，并核对 `diff` 为空。

### 3. Userspace 首帧关键路径核查（可选，顺手采集）
核查 `baseos-init` 到 `FluxUI` 首帧之间是否存在可后置或并行的阻塞项：
- `baseos-init` 中 `mount_tf_p4()`、`baseos-udevd`、`fbsplash`、`usr-lib.sqfs` 挂载各自的耗时或顺序日志。
- `FluxUI` 进程启动到 `first_frame` 的内部阶段日志（如加载字体、扫 ROM、EGL/DRM 初始化等，若有日志路径一并附原始输出）。

## 回传要求
将上述原始输出按三段汇总表整理：
1. **Boot ROM + SPL + U-Boot 段**（`uboot_abs_bi` + `uboot_ts` 逐段差值）
2. **Linux 内核段**（`0.0s` → `baseos-init start`，附 Top 20 慢 `initcall`）
3. **Userspace → 首帧段**（`baseos-init start` → `baseos-init done` → `FluxUI` 首帧）

更新到本文件并提 PR，由 `Gemini-Web` 基于实测大头制定精准压缩方案（优先零风险内核/U-Boot/Userspace 压榨，严禁未经确认触碰 eMMC）。
