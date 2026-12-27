# FluxOS Run #357 实机复测交接单（DSI 重锁消错位 + 开机消黑帧）

- **目标构建**：FluxOS `main` Run #357（[Workflow Run #357](https://github.com/dengzhan007/FluxOS/actions/runs/52108302649)，`success`）
- **FluxOS SHA**：`897d9dd8c2fd1f3973658363c27899d06a8f91f6`（已合入 [FluxOS PR #111](https://github.com/dengzhan007/FluxOS/pull/111)）
- **FluxUI SHA**：`b1184906877486b3de80fdeaf57d3e7b5f13d534`（已合入 [FluxUI PR #124](https://github.com/dengzhan007/FluxUI/pull/124)）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）

---

## 硬性红线
1. **绝对禁止触碰内部 eMMC `/dev/mmcblk0*`**（仅允许操作 TF 卡 `/dev/mmcblk1` 或通过 FluxOS A/B OTA 升级）。
2. 本次交接**仅做实机刷机/OTA 与验证采集**，不要在本地修改内核补丁或 Rust 源码；如发现异常，请保留完整 `dmesg` / 日志与现象并写回本文件底部推送到 `handoff/verify-fluxos-run357`。

---

## 复测项目清单

### 1. A/B OTA 升级与 eMMC 零写入确认
- 从 FluxOS Run #357（`52108302649`）下载最新 OTA 包，在实机执行 A/B OTA 升级并重启进入新槽位。
- 验证：
  - 当前槽位已切换至新构建，`uname -a` 为新编译内核时间戳。
  - `cat /sys/block/mmcblk0/stat` 第 5 列（写操作计数）严格为 `0`。

### 2. 修复 1 复测 — 开机 Bootlogo → UI 消除 1 帧黑屏闪屏（FluxUI PR #124）
- 连续冷启动 2–3 次，肉眼确认开机过渡是否由 Run #351 的「bootlogo → 1 帧黑屏 → 1 帧 bootlogo → 前端 UI」变为**完全平滑无缝的「bootlogo → 交叉淡入 → 前端 UI」**，无黑屏闪帧。
- 采集 `systemd-analyze` 与 FluxUI `boot_timing` 日志，确认冷启动耗时与 Run #351（`~1.92–1.98 s`）无明显回退。

### 3. 修复 2 复测 — MIPI-DSI 动态刷新率零画面水平错位 + `reset=1` 恢复 `revert_ms`（FluxOS PR #111）
- **3a. `reset=1` 恢复 `revert_ms` 验证**：
  ```sh
  echo 0 > /sys/kernel/baseos_panel/revert_ms
  echo 1 > /sys/kernel/baseos_panel/reset
  cat /sys/kernel/baseos_panel/revert_ms   # 预期输出 7000
  ```
- **3b. 内核原子 modeset 刷新率切换与 7 秒自动回滚验证**：
  ```sh
  echo 59727 > /sys/kernel/baseos_panel/refresh_mhz
  cat /sys/kernel/baseos_panel/info
  # 观察画面是否完全居中、无水平错位/卷绕（允许切换瞬间短暂 modeset 闪屏）
  # 等待 8 秒，确认自动回滚回 59851 且画面依然完全居中
  cat /sys/kernel/baseos_panel/refresh_mhz

  echo 50000 > /sys/kernel/baseos_panel/refresh_mhz
  # 观察 50 Hz 下画面是否完全居中无错位，8 秒后自动回滚回 59851
  ```
- **3c. FluxUI 自动切换端到端实机验证**：
  - 在 FluxUI 中依次启动 **GBA**（预期 `59728` mHz）、**FC/SFC**（预期 `60098` mHz）、**PSP**（预期 `59940` mHz）各 1 款游戏并退出返回前端：
    - 游戏运行中检查 `cat /sys/kernel/baseos_panel/refresh_mhz` 与 `revert_ms`（应为 `0`），肉眼确认画面**完全居中无水平错位**。
    - 退出游戏返回 FluxUI 后检查 `refresh_mhz` 恢复为 `59851`，肉眼确认前端 UI **完全居中无错位**。
- **3d. 内核日志检查**：
  - 执行 `dmesg | grep -iE 'baseos_panel|vop2|dsi|drm|warn|deadlock|error'`，确认无 DRM `WARN_ON`、无死锁、无 modeset commit 失败。

---

## 实机验收结果（Antigravity 填写）
- **验收日期**：`2026-12-27`
- **整体结论**：**`PARTIAL PASS`**
  - **PR #111（MIPI-DSI 原子重锁 + `reset=1` 恢复 `revert_ms`）**：**`PASS`**（Run #351 的持续水平卷绕错位已彻底消除，GBA/FC/SFC/PSP 进退全程正常，16 次原子 modeset 零 WARN/死锁/报错；但命令行切换期间存在约 `0.51 s` 黑闪，且完成前最后一次闪烁瞬间偏移并呈紫色）。
  - **PR #124（开机 Bootlogo → UI 消除 1 帧黑屏闪屏）**：**`FAIL`**（3 次冷启动耗时较 Run #351 更快，但 1 帧黑屏闪屏仍未消除）。
- **1. OTA 与 eMMC 零写入**：**`PARTIAL PASS`**（A/B OTA 本身 `PASS`，但 `baseos-update` 未同步更新 `p1` `/uImage.lz4`）
  - 下载产物：`baseos-pocket-ais-update-357`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`114944000` bytes，文件 SHA-256 `e76edf8fd09280d130ec5791d8939bfeaa95345e4586f35ba255c0a202411380`，manifest `build=897d9dd8c2fd1f3973658363c27899d06a8f91f6`，`image-sha256=826ed2eafb70fe957b3305b8239571b4e06553e18332dce8260b3fc4ed09c977`）。
  - 槽位切换：Slot B (`1815db86...`) → **Slot A** (`active LBA 294912, inactive LBA 819200, 524288 sectors`, `trial: none (committed)`, `payload: none on the card`)。
  - **关键处理 1（旧 override）**：设备上存在 Run #351 遗留的 `/data/fluxui-override/fluxui`（`d0a8ea7a...`），OTA 前已重命名为 `fluxui.run351.bak`，确认实机实际运行的是 Run #357 内置的 `/opt/fluxui/bin/fluxui`（SHA-256 `66a8732a25e5b043979069845105367b93f7a737fd6cb47e0924bae07b50c903`）。
  - **关键处理 2（`p1` 内核镜像未随 OTA 更新）**：`extlinux.conf` 引导 `LINUX /uImage.lz4`，但 `baseos-update` 仅更新 `p2` rootfs（Slot A 内 `.ko` 模块已为 Run #357 版本：`001cef8a` / `04f5cd31` / `d5bb7640` / `c6f4dff7`），导致首次进入 Slot A 时仍运行 Run #351 内核（`Sun Dec 27 10:15:21 UTC 2026`，实测 `reset=1` 后 `revert_ms` 仍为 `0`）。已将原 `/dev/mmcblk1p1/uImage.lz4`（`9c5aca12...`, `7633747` B）与 `extlinux.conf` 备份至 `/mnt/sdcard/backup-run351-kernel/`，并从 Run #357 `kernel-slim-internal-52108302649` 刷入新 `uImage.lz4`（`7633828` B，SHA-256 `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c`）至 `/dev/mmcblk1p1/uImage.lz4`；重启后 `uname -a` 确认新内核生效：`Linux pocket-ais 5.10.226 #1 SMP Sun Dec 27 12:27:40 UTC 2026 aarch64 Linux`。
  - **eMMC 零写入**：全程未触碰 `/dev/mmcblk0*`；`/sys/block/mmcblk0/stat` 第 5 列（写操作计数）与写扇区始终严格为 **`0`**：
    - 升级前基线：`4269 529 64369 1044 0 0 0 0 0 1497 1044 0 0 0 0 0 0`
    - 升级后 Slot A：`4223 78 56940 824 0 0 0 0 0 1157 824 0 0 0 0 0 0`
    - 更新 `p1/uImage.lz4` 后：`4223 78 56940 824 0 0 0 0 0 1157 824 0 0 0 0 0 0`
    - 冷启动 + 全部测试完成：`4323 163 66250 912 0 0 0 0 0 1387 912 0 0 0 0 0 0`
- **2. 开机 Bootlogo → UI 过渡（是否消除 1 帧黑屏 + 冷启动耗时）**：**`FAIL`（耗时达标且进一步缩短，1 帧黑屏闪屏未消除）**
  - **用户肉眼结论**：后 3 次冷启动均**未消除 1 帧黑屏闪屏**（配置确认：`bios_boot_anim = false`、`auto_refresh_rate = true`）。注：第 1 次冷启动意外进入了 eMMC 系统。
  - **冷启动耗时**（FluxOS 使用 BusyBox init，无 `systemd-analyze`，以下摘自 `/mnt/sdcard/baseos-boot.log` 与 `/tmp/fluxui.log`）：
    ```text
    # 更新 Run #357 uImage.lz4 后的 3 次稳态冷启动（较 Run #351 1.92–1.98 s 进一步提速）
    5.11 Startup: 0.97 s before Linux, 0.84 s Linux to menu, 1.81 s total (FluxOS)
    5.11 Startup: 0.97 s before Linux, 0.85 s Linux to menu, 1.81 s total (FluxOS)
    5.13 Startup: 0.97 s before Linux, 0.87 s Linux to menu, 1.84 s total (FluxOS)
    # 对比首次进 Slot A（OTA confirm 首次启动）
    7.00 Startup: 1.10 s before Linux, 2.23 s Linux to menu, 3.33 s total (FluxOS)
    # 第 3 次冷启动 FluxUI boot_timing 与内存
    FluxUI boot_timing: uptime_start=980ms uptime_ui=2880ms total=1913ms (pre_ui=14ms fb0=35ms sdl=1332ms canvas=133ms state=2ms assets=0ms audio=0ms sys_web=0ms first_render=50ms crossfade=343ms first_present=0ms)
    FluxUI boot_timing_detail: sdl_open=1332ms (dlopen=747ms sdl_init=135ms win_ctx=94ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=343ms first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=3ms text=1ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
    RssAnon: 79172 kB
    ```
    （`baseos.uboot_ts=0,52,84,108,108,264,264,308,316`、`fast_skip:33408`、`baseos.uboot_sd_uhs=sdr104,198,4`、`baseos.uboot_gpio=1:0:1:1`）
- **3. 动态刷新率与 DSI 重锁（`reset_ms` / 命令行切换 / GBA·FC·SFC·PSP 进出是否完全居中无错位 / `dmesg`）**：**`PASS`（核心缺陷修复通过；附命令行瞬态紫偏闪屏现象）**
  - **3a. `reset=1` 恢复 `revert_ms`**：**`PASS`**
    ```text
    after_set_0=0
    after_reset=7000
    ```
  - **3b. 命令行 `59727` / `50000` mHz 与 7 秒自动回滚**：**内核 `PASS` / 观感存在瞬态紫偏闪屏**
    - 首轮采集：
      - `59727 mHz`：`write_rc=0`, `dclk_hz=60873758`, `vpll_hz=608737579`, `revert_ms=7000`, `revert_pending=1` → `t=4s: 59727` → `t=9s: 59851`（`dclk_hz=61000000`, `revert_pending=0`）。
      - `50000 mHz`：`write_rc=0`, `dclk_hz=50960000`, `vpll_hz=509599999`, `revert_ms=7000`, `revert_pending=1` → `t=4s: 50000` → `t=9s: 59851`（`dclk_hz=61000000`, `revert_pending=0`）。
    - 重放供用户目视：
      - `set_59727=59727` → `after_59727_revert=59851`
      - `set_50000=50000` → `after_50000_revert=59851`
    - **用户目视原文**：「**切换的时候画面有个黑闪，完成前的最后一次闪烁画面偏移，且发紫。**」
  - **3c. FluxUI 自动切换端到端（GBA / FC / SFC / PSP 进出）**：**`PASS`**
    - **用户目视原文**：「**游戏进退画面都正常**」（4 款游戏运行中及退出回前端均居中无水平错位）。
    - 后台 `/tmp/panel-watch.log` 完整采样（含重放 3b 与 3c）：
      ```text
      [96.10]  current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
      [133.28] current_mhz=59727 dclk_hz=60873758 vpll_hz=608737579 revert_ms=7000 revert_pending=0
      [134.31] current_mhz=59727 dclk_hz=60873758 vpll_hz=608737579 revert_ms=7000 revert_pending=1
      [141.47] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
      [143.52] current_mhz=50000 dclk_hz=50960000 vpll_hz=509599999 revert_ms=7000 revert_pending=1
      [150.67] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
      # GBA: N 逆转裁判3[简] CGP小组.gba (mGBA, fps=59.7275Hz)
      [235.45] current_mhz=59728 dclk_hz=60874778 vpll_hz=608747779 revert_ms=0 revert_pending=0
      [243.58] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
      # FC: 星际战士.nes (FCEUmm, fps=60.0998Hz)
      [253.81] current_mhz=60100 dclk_hz=61253920 vpll_hz=612539199 revert_ms=0 revert_pending=0
      [258.92] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
      # SFC: 超级玛利欧 耀西岛.sfc (Snes9x 2010, fps=60.0985Hz)
      [266.07] current_mhz=60098 dclk_hz=61251882 vpll_hz=612518819 revert_ms=0 revert_pending=0
      [270.14] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
      # PSP: 1521 - 战神-奥林匹斯之链 (ppsspp_libretro.so, fps=59.9401Hz)
      [281.34] current_mhz=59940 dclk_hz=61090848 vpll_hz=610908479 revert_ms=0 revert_pending=0
      [292.53] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
      ```
  - **3d. `dmesg` 检查**：**`PASS`**
    - 全程共 **16 次**原子 modeset（`59727`/`50000` 各 2 轮含回滚 + GBA/FC/SFC/PSP 进出各 1 轮），每次均为完整干净的 `vop2_crtc_atomic_disable` → `vop2_crtc_atomic_enable` → `dw_mipi_dsi_bridge_atomic_enable`（单次耗时约 `0.51 s`），**零 DRM `WARN_ON`、零死锁、零 modeset commit 失败**。
    - 摘录：
      ```text
      [    1.135542] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)
      [   40.228053] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_disable] Crtc atomic disable vp0
      [   40.262320] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
      [   40.741486] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
      [   47.954556] baseos_panel: auto-reverting refresh rate to stock 59851 mHz
      [   48.016259] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_disable] Crtc atomic disable vp0
      [   48.050518] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
      [   48.531453] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
      ...（其余 14 次完全一致，无 WARN/deadlock/error）
      [  292.594798] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_disable] Crtc atomic disable vp0
      [  292.628354] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
      [  293.111224] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
      ```
    - 仅有的非致命启动信息：`failed to reserve memory for node 'drm-logo@00000000'` / `'drm-cubic-lut@00000000'`、`failed to parse loader memory`、`platform regulatory.0: Direct firmware load for regulatory.db failed with error -2`（均为既往基线固有信息）。
- **补充观察 / 遗留问题**：
  1. **【P0 / 待续修】开机 1 帧黑屏闪屏仍存在**：FluxUI PR #124 延后清 `fb0` 并未消除该闪屏（当前 `fb0=35ms, sdl=1332ms, first_render=50ms, crossfade=343ms, handoff_present=343ms, first_present=0ms`）。建议上游排查 `kmsdrm` 初始化 / 首个 `eglSwapBuffers` 期间的 plane 切换或 CRTC blanking。
  2. **【P1 / 架构缺口】A/B OTA 未更新 `p1` `/uImage.lz4`**：`baseos-update` 仅切换 `p2` rootfs，不更新 `extlinux.conf` 实际引导的 `/dev/mmcblk1p1/uImage.lz4`，导致内核补丁（如 PR #111）必须额外手动同步 `uImage.lz4`，且易与 `p2` 内 `.ko` 模块版本错配。建议后续将 `uImage.lz4` 纳入 OTA 事务（或做原子 A/B 切换）。
  3. **【P1 / 偶发回退】重启及偶发冷启动掉入 eMMC**：本次实测中，OTA 前 `reboot` 软重启以及后续「第 1 次冷启动」均回退进了内置 eMMC（而 `/proc/cmdline` 显示 `baseos.uboot_gpio=1:0:1:1`，非 Back 键误触，`baseos.uboot_sd_uhs=sdr104,198,4`）。高度怀疑是 Linux SDR104 1.8V 锁存导致 BootROM/SPL 在 TF 卡未彻底掉电复位时探测失败并回退 `mmc0`。
  4. **【P2 / 体验优化】命令行切频瞬态紫偏闪屏**：原子 modeset（~`0.51 s`）虽彻底修复了持续水平错位，但用户在 `59727`/`50000` 切换瞬间看到黑闪且「完成前最后一次闪烁画面偏移、发紫」（可能是 DSI Video Mode 恢复首帧 DDIC 重同步瞬态）。若后续改用 vblank 同步调 `vtotal`（VFP porch）或缩短/遮罩背光重锁窗口，可进一步提升观感。
  5. **现场清理提示**：`/data/fluxui-override/fluxui.run351.bak` 与 `/mnt/sdcard/backup-run351-kernel/` 均保留作回滚备份，未删除用户数据。
