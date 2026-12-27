# Pocket AIS (RK3562) 联合实机验收回传 — FluxOS PR #108 + FluxUI PR #121 & #123

> **Current Owner**: `Gemini-Web`（`Antigravity` 已完成真机部署与联合验收并交回上游处理；**未修改任何业务源码，未合并 PR**）
> **安全红线**：全部部署与备份仅写入 TF 卡 `/dev/mmcblk1`（`p1`/`p2`/`p3`/`p4`），**严禁且未向内置 eMMC `/dev/mmcblk0` 写入任何数据**。

---

## 0. 本次验收基线与构建产物

| 项目 | 详情 |
|---|---|
| **日期** | `2026-12-27` |
| **目标设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562，`1024×768` 4:3 IPS） |
| **FluxOS Commit / PR** | `1815db86367d467b10889fa25ecfb9864d569bcd`（[FluxOS PR #108](https://github.com/dengzhan007/FluxOS/pull/108)） |
| **FluxOS CI Run** | [Build Pocket AIS (RK3562) Run #349](https://github.com/dengzhan007/FluxOS/actions/runs/52093295957)（`52093295957`） |
| **内核产物** | `kernel-slim-internal-52093295957/uImage.lz4`（SHA-256 `9c5aca12fa70e4e531b089f9c368aa99fef94165ab5999a8743581199032b3c2`），已部署至 `/dev/mmcblk1p1/uImage.lz4`（旧内核与 `extlinux.conf` 已备份至 `/mnt/sdcard/backup-pre-pr108/`） |
| **FluxUI Commit / PR** | `9c2a66b72e55904adce5e367f82e4c91214a429f`（含 [FluxUI PR #121](https://github.com/dengzhan007/FluxUI/pull/121) + [FluxUI PR #123](https://github.com/dengzhan007/FluxUI/pull/123)） |
| **FluxUI CI Run** | [FluxUI CI Run `52097112106`](https://github.com/dengzhan007/FluxUI/actions/runs/52097112106) |
| **FluxUI 部署路径** | `/data/fluxui-override/fluxui`（SHA-256 `d0a8ea7a4ccdf77ea6b749f46dca2160e62848f844b541d8e28bb1e54eaa308e`，经 `/opt/fluxui/launch.sh` 优先加载） |
| **A/B 升级状态** | `baseos-update status`: `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`, `trial: none (committed)` |

---

## 1. 验收总览

| 验收项 | 结论 | 核心发现 |
|---|---|---|
| **环境与部署确认** | **通过（附 1 项环境差异）** | `baseos_panel` sysfs 节点与 `baseos-refresh` 工具齐全；`/proc/cmdline` 尚未包含 PR #107 的 `rcupdate.rcu_expedited=1 mitigations=off`（U-Boot fast-path bootargs 优先于 `extlinux.conf`） |
| **一、冷启动交接与平滑淡入（FluxUI PR #121）** | **耗时通过 / 视觉仍闪黑 / 软重启异常** | 冷启动速度达 **`1.88 s`**（`1.01 s` + `0.87 s`）；**用户目视淡入仍与此前一致：先黑屏一下，再显示 bootlogo 淡入 UI**；软重启曾出现黑屏亮红灯（及首次 `sync; reboot` 回落 eMMC） |
| **二、RK3562 实时刷新率与安全边界（FluxOS PR #108）** | **❌ 阻塞级异常（P0）** | 7s 自动回退、1 mHz 精度、`reset`、越界拦截全部**数值通过**；但**在线调用 `clk_set_rate(pll_vpll)` 会导致物理屏幕水平错位 / 左右半屏卷绕颠倒**（即使仅调 `-0.124 Hz` 到 `59727 mHz` 也会复现，必须强制关机冷启恢复） |
| **三、FluxUI 自动切频与生命周期恢复（FluxUI PR #123）** | **软件逻辑通过 / 受 PR #108 硬件缺陷波及** | GBA (`59728`)、FC (`60100`)、PSP (`59940`) 切频与 `revert_ms=0` 保持、退出/HOME 挂起/软休眠恢复 `59851` 均精准执行；但因 PR #108 调频引发物理屏偏/卷绕，未完成极限校准与剩余项 |

---

## 2. 验收项详细记录

### 2.1 部署与初始环境确认

```text
BASEOS_VERSION=0.1.0-rk3562-alpha
BASEOS_BUILD=1815db86367d467b10889fa25ecfb9864d569bcd
Linux pocket-ais 5.10.226 #1 SMP Sun Dec 27 10:15:21 UTC 2026 aarch64 Linux

# dmesg | grep -i baseos_panel
[    1.259639] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)

# ls -la /sys/kernel/baseos_panel/
allow_unsafe  info  refresh_mhz  reset  revert_ms  safe_max_mhz  safe_min_mhz  stock_mhz

# cat /sys/kernel/baseos_panel/info (初始)
stock_mhz=59851
current_mhz=59851
dclk_hz=61000000
vpll_hz=610000000
stock_dclk_hz=61000000
stock_vpll_hz=610000000
div=10
htotal=1274
vtotal=800
frame_pixels=1019200
safe_min_mhz=49500
safe_max_mhz=60500
allow_unsafe=0
revert_ms=7000
revert_pending=0
```

- 配套工具 `/usr/sbin/baseos-refresh`（2582 B）与 `/usr/sbin/baseos-refresh-calibrate`（2601 B）均已就位；`/data/baseos/panel-refresh.conf` 不存在。
- 附注：`/proc/cmdline` 未包含 PR #107 添加的 `rcupdate.rcu_expedited=1 mitigations=off`（`extlinux.conf` 已更新，但被 U-Boot fast-path bootargs 覆盖）。
- 附注：交接前掌机已断开/关机，未补抓最终 `/sys/block/mmcblk0/stat`，但本轮全部写入操作均显式针对 `/dev/mmcblk1p1` / `/dev/mmcblk1p2`（`baseos-update` A/B 槽位） / `/data`（`mmcblk1p3`） / `/mnt/sdcard`（`mmcblk1p4`）。

### 2.2 验收项一：冷启动交接与平滑淡入（FluxUI PR #121）

| 指标 | 第 1 次冷启动 | 第 2 次冷启动 |
|---|---|---|
| `baseos-boot.log` | `4.93 Startup: 1.09 s before Linux, 0.92 s Linux to menu, 2.02 s total (FluxOS)` | `5.13 Startup: 1.01 s before Linux, 0.87 s Linux to menu, 1.88 s total (FluxOS)` |
| `fluxui.log` `total` | `1910ms` (`uptime_start=980ms`, `uptime_ui=2880ms`) | `1925ms` (`uptime_start=1000ms`, `uptime_ui=2920ms`) |
| `pre_ui` / `fb0` / `sdl` | `12ms` / `35ms` / `1324ms` | `13ms` / `36ms` / `1326ms` |
| `handoff_present` | `347ms` | `331ms` |
| `canvas` / `first_render` / `crossfade` | `140ms` / `49ms` / `343ms` | `142ms` / `59ms` / `343ms` |
| `VmRSS` / `RssAnon` / `RssFile` | `139356 kB` / `79208 kB` / `60148 kB` | `139636 kB` / `79200 kB` / `60436 kB` |

- **用户实机目视结论**：
  - 未触碰刷新率接口时，画面居中显示正常。
  - **交接与淡入未达到零黑屏**：「淡入和之前一样，先黑屏一下再显示 bootlogo 淡入 UI」。
- **重启异常（单独记录）**：
  - 首次 `adb shell 'sync; reboot'` 后设备进入内置 eMMC 系统，完全断电冷启后正常进入 TF 卡 FluxOS 并完成升级；
  - 后续在 FluxUI 内重启出现**黑屏亮红灯**，需强制关机再开机方恢复正常 TF 卡引导。
- *未执行项*：因排查 P0 屏偏问题并进入交接，未做第 3 次冷启动。

### 2.3 验收项二：RK3562 内核实时刷新率与安全边界（FluxOS PR #108）

#### （1）自动化 sysfs 与保护机制 — 数值通过
- **7 秒自动回退（`50000 mHz`，未改 `revert_ms=7000`）**：
  - 写入前：`current_mhz=59851`, `vpll_hz=610000000`, `revert_ms=7000`, `revert_pending=0`
  - `t+1s`：`current_mhz=50000`, `dclk_hz=50960000`, `vpll_hz=509599999`, `revert_pending=1`
  - `t+4s`：`current_mhz=50000`, `revert_pending=1`
  - `t+8.5s`：`current_mhz=59851`, `dclk_hz=61000000`, `vpll_hz=610000000`, `revert_pending=0`
  - `dmesg`：`[   43.171368] baseos_panel: auto-reverting refresh rate to stock 59851 mHz`
- **频点精度与 `reset`**：
  - `50000` → `current_mhz=50000` (`dclk=50960000`, `vpll=509599999`) → `reset` 后立即回 `59851`
  - `59727` → `current_mhz=59727` (`dclk=60873758`, `vpll=608737579`) → `reset` 后立即回 `59851`
  - `60098` → `current_mhz=60098` (`dclk=61251882`, `vpll=612518819`) → `reset` 后立即回 `59851`
- **越界拦截（`allow_unsafe=0`）**：
  - `49000`、`61000`、`75470` 均被内核拒绝（返回错误，保持 `59851 mHz`）。

#### （2）❌ P0 阻塞级异常：在线 `clk_set_rate(pll_vpll)` 引发物理屏幕水平错位 / 左右半屏卷绕
- **用户实机现象**：
  - 第 1 轮（经历 `50000` 测试 + GBA/FC/PSP 自动切频后）：**货架和游戏画面都偏左，菜单内容被裁切到左边**；即使已恢复 `59851 mHz` 仍不恢复，强制关机冷启后立即恢复正常。
  - 第 2 轮（最小复现，强制关机冷启确认画面完全正常后，**仅写入一次 `59727 mHz`**，仅 `-0.124 Hz` / `-0.207%`）：**画面算偏右，但更像是左右两部分颠倒（水平卷绕）**。
- **最小复现命令**：
  ```sh
  # 强制关机冷启进入菜单（肉眼确认完全居中正常）
  echo 60000 > /sys/kernel/baseos_panel/revert_ms
  echo 59727 > /sys/kernel/baseos_panel/refresh_mhz
  # 立即出现物理屏幕水平错位/左右半屏卷绕，恢复 59851 后亦无法自愈，需强制关机冷启
  ```
- **排除软件/FluxUI 渲染证据**：
  - `--dump-frame` 导出的 `07-gallery-main.png`（`cover-gallery` 货架）左右完全对称居中；`Saves/fc/星际战士.resume.state.png` 帧数据正常。
  - `/sys/kernel/debug/dri/0/state`：`crtc-pos=1024x768+0+0`、`src-pos=1024.000000x768.000000+0.000000+0.000000`、`H: 1024 1114 1194 1274`、`V: 768 784 792 800`。
  - FluxUI PR #121 `sdl2/gles2.rs` 未修改 `(self.gl.viewport)(0, 0, self.win_w, self.win_h)`。
- **根因定位**：
  - `baseos_panel_refresh.c` 在 VOP2 与 DW-MIPI-DSI **持续扫描输出**时直接调用 `clk_set_rate(g_panel.vpll, ...)`。
  - RK3562 `pll_rk3328` 调频时会将 `pll_vpll` 临时切入 `24 MHz` slow mode 再重锁，造成 `dclk_vop` 瞬时大幅抖动/失锁，导致 VOP2/DSI TX 行缓冲或 MIPI-DSI 面板 TCON 水平同步相位锁死在错误偏移上（每次调频或 `reset` 回切都会再次触发）。
- **未执行项**：因最小步进 `59727 mHz` 已严重花屏/卷绕，未执行 `baseos-refresh-calibrate` 极限校准，未生成 `/data/baseos/panel-refresh.conf`。

### 2.4 验收项三：FluxUI 自动切频与生命周期恢复（FluxUI PR #123）

`/tmp/panel_watch.log` 实测轨迹：

```text
[88.30s]  current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=7000 revert_pending=0  (菜单初始)
[248.26s] current_mhz=59728 dclk_hz=60874778 vpll_hz=608747779 revert_ms=0    revert_pending=0  (直启 GBA: mgba, fps=59.7275Hz)
[276.30s] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=0    revert_pending=0  (HOME 挂起回菜单)
[285.21s] current_mhz=59728 dclk_hz=60874778 vpll_hz=608747779 revert_ms=0    revert_pending=0  (切回 GBA)
[295.61s] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=0    revert_pending=0  (退出 GBA 返回菜单)
[305.73s] current_mhz=60100 dclk_hz=61253920 vpll_hz=612539199 revert_ms=0    revert_pending=0  (直启 FC: fceumm, fps=60.0998Hz)
[325.36s] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=0    revert_pending=0  (退出 FC 返回菜单)
[335.77s] current_mhz=59940 dclk_hz=61090848 vpll_hz=610908479 revert_ms=0    revert_pending=0  (PSP: 实际走直启 ppsspp_libretro.so, fps=59.9401Hz)
[363.27s] current_mhz=59851 dclk_hz=61000000 vpll_hz=610000000 revert_ms=0    revert_pending=0  (退出 PSP 返回菜单)
```

- **结论**：PR #123 的目标刷新率计算、`revert_ms=0` 解除防黑屏定时器、持续 >10s 不回弹、`HOME` 挂起/恢复与退出恢复 `59851` 全部正确；第 2 轮 FluxUI 触发软休眠（`using soft sleep to keep ADB connected`）时亦观察到 `59727`（`revert_pending=1`）被静默重置回 `59851`。
- **缺测 / 未覆盖项**：
  - TF 卡无 **PAL (E/EU) 50 Hz ROM** 与 **WS/WSC >60.5 Hz ROM**。
  - 外置模拟器（`emmc_bridge`）：本次 PSP 实际走直启 `ppsspp_libretro.so`，未测 `emmc_bridge` 独立模拟器路径（卡上 `SATURN` 可作为后续验证样本）。
  - 「显示设置」手动关闭/重开、游戏内短按电源休眠/唤醒、退出 FluxUI/关机前恢复因受 PR #108 P0 屏偏影响暂停，未单独抓全。
  - 当前 TF 卡 `/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml` 仍为 `auto_refresh_rate = true`（未擅自改动）。

---

## 3. 给上游 `Gemini-Web` 的修复建议

1. **P0 — FluxOS PR #108 调频导致水平错位 / 左右半屏卷绕**：
   - 严禁在 VOP2/DSI 持续扫描输出时直接走 `clk_set_rate(pll_vpll)`（会切 slow mode 丢同步相位）；
   - 建议优先评估：**方案 A** — VOP2 `vtotal`（VFP）动态消隐调节（零 PLL 失锁风险，适合 `50 / 59.727 / 59.940 / 60.098 Hz`）；**方案 B** — `REFDIV/FBDIV/POSTDIV` 不变时在 VBLANK 期间无毛刺直写 `FRACDIV`（不进 slow mode）；**方案 C** — 仅在 CRTC/DSI 停启（modeset）窗口内调整 `pll_vpll`；
   - 修复前建议 FluxUI 临时将 `auto_refresh_rate` 默认值改为 `false`（或在设置项标注实验性），避免用户进游戏立即触发画面卷绕。
2. **P1 — FluxUI PR #121 冷启动仍「先黑屏一下再显示 bootlogo 淡入 UI」**：
   - 需继续排查 KMSDRM `SDL_CreateWindow` / 首次 `eglSwapBuffers` / 接管 CRTC 瞬间是否主动清屏或切换了空 buffer（`handoff_present=331–347ms` 之前的黑屏窗口）。
3. **P1 — 软重启黑屏亮红灯 & 偶发回落 eMMC**：
   - 核查 U-Boot 热重启时序与 TF 卡重新枚举稳定性（本轮首次 `sync; reboot` 落入 eMMC，后续软重启出现黑屏亮红灯，强制断电冷启均正常）。
4. **P2 — `extlinux.conf` 启动参数未生效**：
   - 若要让 PR #107 的 `rcupdate.rcu_expedited=1 mitigations=off` 生效，需同步检查/更新 U-Boot fast-path bootargs。
