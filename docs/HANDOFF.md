# Pocket AIS (RK3562) 实机验收交接单 — FluxOS Run #351（冷启动压榨 + 平滑淡入交接 + RK3562 动态刷新率闭环）

> **角色分工**：所有编译与 CI 均已由 `Gemini-Web` 在 GitHub Actions 完成并通过，**请勿在本地修改源码或重新编译 FluxUI / FluxOS**。验收完成后请将实测数据与结论填回本文件底部 **§4** 并提交到本分支 `handoff/verify-fluxos-run351`。

---

## 0. 本次合流构建与基线信息

| 项目 | 详情 |
|---|---|
| **日期** | `2026-12-27` |
| **目标设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562，`1024×768` 4:3 IPS） |
| **FluxOS CI Run** | [FluxOS `main` Run #351](https://github.com/dengzhan007/FluxOS/actions/runs/52100720479)（Run ID `52100720479`，OTA 产物 `baseos-pocket-ais-update-351`） |
| **FluxOS Commit** | `1815db86367d467b10889fa25ecfb9864d569bcd`（含 P1 冷启动压榨 `5081cb114e00fac9cecbbe31ef0ad224f7f046e3` + [FluxOS PR #108](https://github.com/dengzhan007/FluxOS/pull/108) RK3562 动态刷新率内核 ABI） |
| **内置 FluxUI** | `9c2a66b72e55904adce5e367f82e4c91214a429f`（[FluxUI CI Run #613](https://github.com/dengzhan007/FluxUI/actions/runs/52097112106) 全绿，含 [PR #121](https://github.com/dengzhan007/FluxUI/pull/121) 平滑淡入交接 + [PR #123](https://github.com/dengzhan007/FluxUI/pull/123) 自动刷新率切换） |
| **主要变更范围** | 1. **P1 冷启动压榨**（FluxOS `5081cb11`）：内核 RCU expedite、电池/音频/DWC3 异步探测与初始化路径瘦身<br>2. **无闪烁 Bootlogo → UI 平滑淡入**（FluxUI PR #121）：修复 Run #335 目视的 `1 帧黑屏 → 1 帧 bootlogo` 闪断，实现 `smoothstep` 平滑淡入与残留 `FluxUI/Saves` 字符串清理<br>3. **RK3562 实时刷新率内核接口**（FluxOS PR #108）：新增 `/sys/kernel/baseos_panel/`（`refresh_mhz` / `stock_mhz` / `safe_min_mhz` / `safe_max_mhz` / `allow_unsafe` / `revert_ms` / `reset` / `info`），默认 7s 防黑屏自动回退，支持 `/data/baseos/panel-refresh.conf` 安全边界<br>4. **FluxUI 自动切频与全生命周期恢复**（FluxUI PR #123）：显示设置新增「自动切换刷新率」（默认开）；直启核心按 `core.fps()`、外置模拟器按平台/PAL-NTSC 区域表自动切频并清零 `revert_ms`；退回菜单、`HOME` 挂起、休眠、退出/重启/关机/USB 模式自动 `reset` 恢复原厂 `59.851 Hz` |

---

## 1. 安全红线（必须严格遵守）

1. **严禁写入内部 eMMC `/dev/mmcblk0`**：所有操作仅限 TF 卡 `/dev/mmcblk1`。升级前后及全部重启后必须采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat`，确认全部 `mmcblk0*` 节点写入次数（第 5 列）与写入扇区（第 7 列）严格为 **`0`**。
2. **禁止本地编译或改源码**：仅下载 GitHub Actions Run #351 产物进行实机部署与验证。
3. **保留用户既有 TF 卡数据与配置**：不要清除 `/mnt/sdcard/.fluxui/`、`/mnt/sdcard/Roms`、`/data/wifi-disabled` 等用户配置。

---

## 2. 验收步骤与清单（共 4 项）

### 验收项 1：A/B OTA 升级与 eMMC 零写入
- 等待 [FluxOS `main` Run #351](https://github.com/dengzhan007/FluxOS/actions/runs/52100720479) 完成后，下载 `.aisupd` OTA 产物（`baseos-pocket-ais-update-351`）。
- 升级前记录 `baseos-update status` 与 `/sys/block/mmcblk0/stat`。
- 通过 `adb push` 推送 `.aisupd` 执行 A/B 升级并重启，确认：
  - `baseos-update status` 显示 `1815db86367d467b10889fa25ecfb9864d569bcd` 且 `trial: none (committed)`。
  - `/sys/block/mmcblk0/stat` 与 `/proc/diskstats` 中 `mmcblk0*` 写入增量严格为 **`0`**。
  - 检查 `dmesg | grep -i baseos_panel` 与 `ls -la /sys/kernel/baseos_panel/`，记录初始 `cat /sys/kernel/baseos_panel/info`。

### 验收项 2：P1 冷启动压榨 & `fb0` Bootlogo → UI 平滑淡入（FluxOS `5081cb11` + FluxUI PR #121）
- 保持 **关闭 BIOS 开机动画** 状态，执行 2–3 次完整冷启动（`baseos-reboot`）：
  - **用户实机目视确认**：对比 Run #335 的 `bootlogo → 1 帧黑屏 → 1 帧 bootlogo → 前端 UI`，确认本次是否已消除黑闪/回闪并呈现顺滑淡入效果。
  - 采集 `/mnt/sdcard/baseos-boot.log` 末尾 `Startup:`、`/run/boot-first-frame`、`/run/boot-clock-handoff` 及稳定后 `fluxui` 的 `RssAnon`，对比 Run #335 基线（`Startup: 4.91–5.04`，`Linux to menu: 0.90–1.03s`，`total: 2.03–2.05s`，`first-frame: 2.70–2.86`）。

### 验收项 3：RK3562 `/sys/kernel/baseos_panel/` 实时刷新率与安全边界（FluxOS PR #108）
- **7 秒防黑屏自动回退测试**：向 `/sys/kernel/baseos_panel/refresh_mhz` 写入 `50000`（不改 `revert_ms`），观察屏幕是否正常显示，并确认约 7 秒后自动恢复到原厂 `stock_mhz`（预期 `59851`）。
- **关键频点稳定性测试**：依次测试 `50000`（50.000 Hz）、`59727`（59.727 Hz）、`60098`（60.098 Hz），确认无黑屏、闪屏、花屏、背光抖动或 DRM/VOP 内核报错；验证 `echo 1 > /sys/kernel/baseos_panel/reset` 可立即恢复原厂 `59851 mHz`。
- **安全边界校准（如有校准脚本）**：实测本机 1024×768 面板稳定工作的安全下限与上限（`SAFE_MIN_MHZ` / `SAFE_MAX_MHZ`），记录 `/data/baseos/panel-refresh.conf` 内容（如有写入）。

### 验收项 4：FluxUI 自动切频与全生命周期恢复（FluxUI PR #123）
- **设置项开关**：进入「显示设置」，确认「自动切换刷新率」位于蓝光过滤下方且默认开启；验证手动关闭时立即恢复原厂 `59851 mHz`，重新开启后继续下述测试。
- **直启游戏切频**：分别启动 GBA（预期 ~`59727 mHz`）、FC/SFC NTSC（预期 ~`60098 mHz`）及一款 PAL 50 Hz ROM（如有，预期 `50000 mHz`），运行 >10 秒期间读取 `/sys/kernel/baseos_panel/info` 与 `revert_ms`，确认：
  - 已切到目标频点且 `revert_ms` 为 `0`（10 秒后不回弹）；
  - 画面流畅无明显音画漂移或掉帧。
- **外置模拟器切频**：启动一款外置 RetroArch 或独立模拟器游戏，确认启动前已按平台/区域自动切频，退出后恢复 `59851 mHz`。
- **越界保护（如有 WS/WSC 等 >60.5 Hz ROM）**：确认安全回退原厂 `59851 mHz`，不黑屏。
- **全生命周期恢复原厂 `59851 mHz`**：逐项验证并读取 `info`：
  1. 退出游戏返回菜单 → 恢复 `59851`
  2. 游戏内 `HOME` 挂起回菜单 → 恢复 `59851`，再次切回游戏 → 自动切回目标频点
  3. 游戏内短按电源休眠 → 休眠前恢复 `59851`，唤醒后自动恢复目标频点
  4. 退出 FluxUI / 重启 / 关机前 → 恢复 `59851`

---

## 3. 验收汇报要求

请 `Antigravity` 完成上述 4 项验收后，直接在下方 **§4** 填入：
1. 实测总表（每项 `PASS` / `PARTIAL PASS` / `FAIL` + 关键实测数值）
2. 原始日志摘录（`baseos-update status`、`mmcblk0` 零写入证明、冷启动 `baseos-boot.log` 耗时对比、`baseos_panel/info` 各场景读数、相关 `dmesg`）
3. 用户实机目视确认结论（bootlogo 平滑淡入观感、各刷新率频点画面观感）
4. 推送到分支 `handoff/verify-fluxos-run351`（本 PR）供 `Gemini-Web` 审阅。

---

## 4. Antigravity 实机验收结果（待填写）

- **验收日期**：`待填`
- **构建产物**：`baseos-pocket-ais-update-351`（SHA-256：`待填`）
- **整体结论**：`待填`

### 4.1 实测总表

| 验收项 | 结果 | 关键实测数值与说明 |
|---|---|---|
| **1. A/B OTA 升级与 eMMC 零写入** | `待填` | |
| **2. P1 冷启动压榨 & Bootlogo 平滑淡入** | `待填` | |
| **3. `/sys/kernel/baseos_panel/` 内核切频与边界** | `待填` | |
| **4. FluxUI 自动切频与全生命周期恢复** | `待填` | |

### 4.2 原始日志摘录

```text
待填写
```

### 4.3 用户实机目视确认结论与异常记录

- 待填写
