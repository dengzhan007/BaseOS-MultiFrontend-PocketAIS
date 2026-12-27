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

## 4. Antigravity 实机验收结果

- **验收日期**：`2026-12-27`
- **构建产物**：`baseos-pocket-ais-update-351`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`114944000` bytes；文件 SHA-256：`3255289AD377822517AC35692F811F629047E9FADD1D3FD6E196F91B6A8AE04D`；manifest `image-sha256`：`bb54fb9e3af8689dbd850e22af8e4883dd008094af3e1514d5f3bfa5d7d330c2`）
- **整体结论**：**`PARTIAL PASS`**（A/B OTA + eMMC 零写入 + P1 冷启动压榨耗时 + 内核 sysfs ABI/7s 自动回退 + FluxUI 自动切频逻辑全部通过；但存在 **2 个上游待修问题**：① **严重**：`baseos_panel_refresh.c` live 改 `pll_vpll` 导致 MIPI-DSI 水平卷绕移位，休眠唤醒才能重锁恢复；② **目视未修复**：`bootlogo → UI` 黑帧闪断仍存在。）

### 4.1 实测总表

| 验收项 | 结果 | 关键实测数值与说明 |
|---|---|---|
| **1. A/B OTA 升级与 eMMC 零写入** | **`PASS`** | Slot A (`aee46e55...`) → **Slot B** (`bb54fb9e...`, active LBA `819200`, `trial: none (committed)`), build `1815db86367d467b10889fa25ecfb9864d569bcd`。`/opt/fluxui/bin/fluxui` 与既有 `/data/fluxui-override/fluxui` SHA-256 完全一致（`d0a8ea7a4ccdf77ea6b749f46dca2160e62848f844b541d8e28bb1e54eaa308e`，均含 `baseos_panel`）。全过程 `mmcblk0*` 写入次数/扇区严格为 **`0`**。 |
| **2. P1 冷启动压榨 & Bootlogo 平滑淡入** | **`PARTIAL PASS`** | **耗时达标**：`bios_boot_anim = false` 下 3 次冷启动 `Startup: 1.08–1.10 s before Linux, 0.83–0.88 s Linux to menu, 1.92–1.98 s total`（对比 Run #335 基线 `Linux to menu: 0.90–1.03 s`、`total: 2.03–2.05 s`），`first_frame: 2.86–2.91`，`RssAnon: 79152–79184 kB`。<br>**淡入未达标**：用户目视确认 **仍存在黑帧闪断**（`boot_timing` 显示 `fb0=26–36ms sdl=1312–1342ms ... crossfade=343ms`）。 |
| **3. `/sys/kernel/baseos_panel/` 内核切频与边界** | **`PARTIAL PASS`** | sysfs ABI、7s 自动回退（写 `50000` → `t=4s` 保持 → `t=8s` `dmesg` 打印 `auto-reverting refresh rate to stock 59851 mHz`）、`50000`/`59727`/`60098` 切换、`reset`、越界拦截（`62000` + `allow_unsafe=0` 返回 `Invalid argument`）均通过，无 DRM/VOP/DSI 报错；可见 `50000 mHz` 7s 回退期间用户未观察到黑屏/闪烁/抖动。<br>**缺陷 ①（严重）**：`clk_set_rate(g_panel.vpll, ...)` 无 vblank 同步/DSI 重锁，导致物理屏持续**水平卷绕移位**（见 §4.3）。<br>**缺陷 ②（次要）**：`reset_store()` 未将 `revert_ms` 恢复为 `7000`（FluxUI 设为 `0` 后，退出游戏 `reset` 仍停留在 `0`）。未运行 `baseos-refresh-calibrate` 校准边界（未生成 `/data/baseos/panel-refresh.conf`）。 |
| **4. FluxUI 自动切频与全生命周期恢复** | **`PARTIAL PASS`** | **逻辑通过、视觉受缺陷 ① 阻塞**：<br>• 「显示设置 → 自动切换刷新率」位于蓝光过滤下方且默认开启（`auto_refresh_rate = true`）。<br>• GBA `黄金太阳2`（`mGBA`, `59.7275 Hz`）→ `current_mhz=59728`, `dclk=60874778`, `revert_ms=0`；`HOME` 挂起回菜单 → 恢复 `59851`。<br>• FC `星际战士.nes`（`FCEUmm`, `60.0998 Hz`）、SFC `超级玛利欧 耀西岛.sfc`（`Snes9x 2010`, `60.0985 Hz`）：均触发水平移位。<br>• PSP `战神-奥林匹斯之链`（实走 `/mnt/sdcard/Cores/ppsspp_libretro.so`, `59.9401 Hz`）→ `current_mhz=59940`, `dclk=61090848`, `revert_ms=0`；退出后恢复 `59851`。<br>• 未测项：卡上无 PAL 50 Hz 及 WS/WSC >60.5 Hz 测试 ROM；PSP 走了 libretro override 而非外置 `emmc_bridge`；未单独做“手动关闭开关→回 59851”与“游戏内休眠唤醒恢复目标频点”（用户已确认菜单态休眠唤醒可清除移位）。 |

### 4.2 原始日志摘录

```text
=== 1. OTA STATUS & HISTORY ===
version: 0.1.0-rk3562-alpha (1815db86367d467b10889fa25ecfb9864d569bcd)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
/data/update/history tail:
  aee46e55f3b489716e8cfaff984cef5912ee569f65843cb76d329884ecf889e8 0.1.0-rk3562-alpha 1815db86367d467b10889fa25ecfb9864d569bcd
  bb54fb9e3af8689dbd850e22af8e4883dd008094af3e1514d5f3bfa5d7d330c2 0.1.0-rk3562-alpha 1815db86367d467b10889fa25ecfb9864d569bcd

=== FLUXUI BINARY CHECK ===
d0a8ea7a4ccdf77ea6b749f46dca2160e62848f844b541d8e28bb1e54eaa308e  /opt/fluxui/bin/fluxui  (strings baseos_panel: 1)
d0a8ea7a4ccdf77ea6b749f46dca2160e62848f844b541d8e28bb1e54eaa308e  /data/fluxui-override/fluxui  (strings baseos_panel: 1)

=== FINAL eMMC ZERO-WRITE PROOF (/sys/block/mmcblk0/stat & /proc/diskstats) ===
    4265      148    63984      978        0        0        0        0        0     1427      978        0        0        0        0        0        0
 179       0 mmcblk0 4265 148 63984 978 0 0 0 0 0 1427 978 0 0 0 0 0 0
 179       1 mmcblk0p1 13 0 981 7 0 0 0 0 0 17 7 0 0 0 0 0 0
 179       2 mmcblk0p2 13 0 981 7 0 0 0 0 0 17 7 0 0 0 0 0 0
 179       3 mmcblk0p3 4201 81 59856 945 0 0 0 0 0 1374 945 0 0 0 0 0 0
 179       4 mmcblk0p4 23 67 1598 12 0 0 0 0 0 24 12 0 0 0 0 0 0
 179       5 mmcblk0p5 5 0 488 3 0 0 0 0 0 4 3 0 0 0 0 0 0
 179      64 mmcblk0boot1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
 179      32 mmcblk0boot0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
(升级前 / 升级后 / 3次冷启动后 / 全部测试后第 5、7 列均严格为 0)

=== 2. COLD BOOT TIMINGS (bios_boot_anim = false) ===
Boot 1: 5.15 Startup: 1.10 s before Linux, 0.88 s Linux to menu, 1.98 s total (FluxOS) | first_frame=2.91 | handoff=0.87 1.102 0.880 1.982 | RssAnon=79168 kB
        boot_timing: uptime_start=1020ms uptime_ui=2910ms total=1899ms (pre_ui=13ms fb0=36ms sdl=1312ms canvas=139ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=343ms first_present=0ms)
Boot 2: 5.12 Startup: 1.09 s before Linux, 0.85 s Linux to menu, 1.94 s total (FluxOS) | first_frame=2.86 | handoff=0.84 1.087 0.850 1.937 | RssAnon=79184 kB
        boot_timing: uptime_start=960ms uptime_ui=2860ms total=1904ms (pre_ui=13ms fb0=26ms sdl=1328ms canvas=138ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=343ms first_present=0ms)
Boot 3: 5.10 Startup: 1.08 s before Linux, 0.83 s Linux to menu, 1.92 s total (FluxOS) | first_frame=2.87 | handoff=0.83 1.084 0.832 1.915 | RssAnon=79152 kB
        boot_timing: uptime_start=960ms uptime_ui=2870ms total=1919ms (pre_ui=13ms fb0=26ms sdl=1342ms canvas=138ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=343ms first_present=0ms)

=== 3. /sys/kernel/baseos_panel/ ABI & 7s REVERT ===
[    1.256608] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)
stock_mhz=59851 safe_min_mhz=49500 safe_max_mhz=60500 allow_unsafe=0 revert_ms=7000
7s auto-revert test:
  t0:  current_mhz=50000 dclk_hz=50960000 vpll_hz=509599999 revert_ms=7000 revert_pending=1
  t4s: current_mhz=50000 revert_pending=1
  t8s: current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_pending=0
  dmesg: [   40.813738] baseos_panel: auto-reverting refresh rate to stock 59851 mHz
Presets + reset:
  50000 -> dclk_hz=50960000 vpll_hz=509599999 div=10 -> reset -> 59851
  59727 -> dclk_hz=60873758 vpll_hz=608737579 div=10 -> reset -> 59851
  60098 -> dclk_hz=61251882 vpll_hz=612518819 div=10 -> reset -> 59851
Out-of-range (62000, allow_unsafe=0): REJECTED_OK: sh: write error: Invalid argument
Visible 50000 mHz 7s revert (post-PSP):
  t0:  current_mhz=50000 dclk_hz=50960000 vpll_hz=509599999 revert_ms=7000 revert_pending=1
  t8s: current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0
  dmesg: [   80.904395] baseos_panel: auto-reverting refresh rate to stock 59851 mHz

=== 4. FLUXUI AUTO-REFRESH & SHIFT DIAGNOSTICS ===
GBA (mGBA, 59.7275Hz): current_mhz=59728 dclk_hz=60874778 vpll_hz=608747779 revert_ms=0 revert_pending=0
GBA HOME suspend -> menu: current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=0 revert_pending=0
  clk_summary: pll_vpll=610000000, dclk_vop=61000000
  dri/0/summary: Video Port0 ACTIVE, Display mode 1024x768p60, clk[61000] real_clk[61000],
                 H: 1024 1114 1194 1274, V: 768 784 792 800,
                 Esmart0-win0 src/dst pos[0, 0] rect[1024 x 768], offset: 0
Sleep/wake recovery dmesg:
  [  249.833033] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_disable] Crtc atomic disable vp0
  [    0.203492] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
  [    0.682108] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
FC  (FCEUmm, 60.0998Hz) & SFC (Snes9x 2010, 60.0985Hz): both triggered smaller horizontal wrap-around shift
PSP (ppsspp_libretro.so, 59.9401Hz): current_mhz=59940 dclk_hz=61090848 vpll_hz=610908479 revert_ms=0 revert_pending=0
PSP exit -> menu: current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=0 revert_pending=0
```

### 4.3 用户实机目视确认结论与异常记录

1. **Bootlogo → UI 淡入（验收项 2）**：用户确认 **仍是黑帧闪断**（未消除 Run #335 的闪烁观感）。
2. **Live VPLL 切频导致 MIPI-DSI 水平卷绕移位（验收项 3/4 严重缺陷）**：
   - **GBA（`59728 mHz`）**：进游戏前正常；启动后画面**向右偏移约 1/3 屏多并卷绕到左侧**，无黑边、无闪烁。`HOME` 退回菜单后，内核时钟与 VOP2 `dri/0/summary` 均已完全回到原厂（`61 MHz` / `pos[0,0]`），但**物理屏仍保持移位**。
   - **休眠唤醒后立即恢复**：因 `vop2_crtc_atomic_disable` → `vop2_crtc_atomic_enable` + `dw_mipi_dsi_bridge_atomic_enable` 重建了 DSI 行同步相位。
   - **FC / SFC（`~60.099 Hz`）与 PSP 战神（`59940 mHz`）**：均同样发生水平移位（FC/SFC 移位幅度约为一条边，小于 GBA）。
   - **根因定位（只读查阅 `kernel/patches/0004-pocket-ais-baseos-panel-refresh.patch`）**：`baseos_panel_refresh.c` 在任意时刻直接调用 `clk_set_rate(g_panel.vpll, target_vpll_hz)`，无 vblank 同步、无 VOP2/DSI blanking 或重锁保护，导致 RK3562 MIPI-DSI Video Mode 行同步相位滑移。建议上游改为 **仅调整 `vtotal`（VFP porch）/ vblank 同步切换** 或 **切换时执行受控 VOP2/DSI disable→enable 重锁**，并在 `reset_store()` 中一并恢复 `g_panel.revert_ms = BASEOS_DEF_REVERT_MS`。
3. **可见 `50000 mHz` 7s 自动回退（验收项 3）**：用户目视报告“没看出任何变化”（无黑屏、闪烁或抖动）。注：执行前刚退出 PSP 战神，建议后续修复移位缺陷后再补测冷态干净屏幕上的 `50000` / `59727` / `60098` 观感与 `baseos-refresh-calibrate`。
4. **显示设置开关（验收项 4）**：用户确认「自动切换刷新率」位于蓝光过滤下方且默认开启（建议在修复移位缺陷前，临时在设备设置里关闭以避免日常游玩移位）。
