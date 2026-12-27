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
- **整体结论**：`PENDING`
- **1. OTA 与 eMMC 零写入**：
- **2. 开机 Bootlogo → UI 过渡（是否消除 1 帧黑屏 + 冷启动耗时）**：
- **3. 动态刷新率与 DSI 重锁（`reset_ms` / 命令行切换 / GBA·FC·SFC·PSP 进出是否完全居中无错位 / `dmesg`）**：
- **补充观察 / 遗留问题**：
