# FluxOS Run #411 真机 OTA 验收回传交接单（`0004` 单次 VPLL 锁定刷新率部分复现偏移 + `0010` `rk817` 电量持久与 `led-3562` 常绿 **PASS**）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成零编译、零代码改动真机 OTA 与全项验收并回传；**未直接推送 `main`、未自行 merge PR**）
- **目标构建**：FluxOS `main` **Run #411**（`run_id=52245690967`，`https://github.com/dengzhan007/FluxOS/actions/runs/52245690967`，commit `1cb0cd34d8746537b05c1a734f37228bc23a8058`，PR #135 squash 合并）
  - **Slot**：`A`（`active LBA 294912, inactive LBA 819200, 524288 sectors`，`trial: none (committed)`）
  - **内核**：`Linux pocket-ais 5.10.226 #1 SMP Mon Dec 28 07:35:45 UTC 2026 aarch64 Linux`
- **升级前基线**：Run #407（`2c64aa1a656d9530ed041c2c9242d7c81988b7fb`，Slot `B`）
- **OTA 升级包**：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`122624000` bytes，本地与机内 SHA-256 一致：`acc47d995da87cfbff119b55e3bdff10cf3a0bd587b8b384354a4c7679142a2f`）
- **验证日期**：`2026-12-28`
- **硬性约束核验**：
  - 全程**零本地编译、零源码改动、零直接推送 `main`、未自行 merge PR**。
  - **绝对未触碰/写入内置 eMMC `/dev/mmcblk0*`**；OTA 前、OTA 首启、热重启、>=60s 真冷启每次检查 `/sys/block/mmcblk0/stat` 第 5–8 列写入严格为 **`0 / 0 / 0 / 0`**。

---

## 核心结论汇总

| 验收项 | 结果 | 关键证据与肉眼结论 |
| :--- | :--- | :--- |
| **1. OTA 升级与基础确认** | **PASS** | Run #411 `completed/success` 后下载并校验 SHA-256（`acc47d995da87cfbff119b55e3bdff10cf3a0bd587b8b384354a4c7679142a2f`）；推卡执行 `baseos-update apply` 后自动重启进入 Slot `A`，`BASEOS_BUILD=1cb0cd34d8746537b05c1a734f37228bc23a8058`，`trial: none (committed)`；eMMC `/sys/block/mmcblk0/stat` 第 5–8 列全程 **`0 / 0 / 0 / 0`**。 |
| **2. `0004` 实时刷新率单次 VPLL 锁定** | **PARTIAL / FAIL（`50000` mHz 仍偏移偏紫；`55000` mHz 与回退/重启正常）** | 1) **基线**：`stock_mhz=59851`，`dclk_hz=61000000`，`vpll_hz=610000000`，`div=10`，安全范围 `49500–60500`。<br>2) **档位 1 — `50000` mHz**：`info` 显示 `current_mhz=50000`、`dclk_hz=50960000`、`vpll_hz=611519999`（`vpll/dclk ≈ 12`），`dmesg` 无报错。**用户肉眼确认：出现水平偏移，色彩异常偏紫**。7s 后自动回退 `59851`（`baseos_panel: auto-reverting refresh rate to stock 59851 mHz`）。<br>3) **档位 2 — `55000` mHz**：`info` 显示 `current_mhz=55000`、`dclk_hz=56056000`、`vpll_hz=672671999`（`vpll/dclk ≈ 12`），`dmesg` 无报错。**用户肉眼确认：画面正常（无水平偏移、无偏紫）**；回退至 `59851` 后画面正常。<br>4) **热重启 (`baseos-reboot`)**：恢复默认 `current_mhz=59851`（`dclk_hz=61000000`, `vpll_hz=610000000`），用户确认画面正常。 |
| **3. `0010` `rk817` `dsoc`/`rsoc` 对齐与真冷启** | **PASS（电量健康收敛；未命中 `>=25000` 触发条件属预期）** | 1) 等待 Run #411 编译期间电量已由 `71%` 充至 `90%`（OTA 首启 `93%`，热重启与真冷启 `95%`）。<br>2) 临时开启 `dbg_level=1` 抓单周期（随后立即恢复 `0`）：`FCC=3675`、`remain_cap=3675000`、`dsoc=93100`、`rsoc=100000`。因 `abs(rsoc - dsoc) = 6900 < 25000` 阈值，未触发紧急对齐日志（符合 `0010` 补丁设计），继续通过 `CHARGE_FINISH:dsoc<100` 平滑收敛。<br>3) **>= 60s 断电真冷启**（`07:50:14Z` 后关机断电拔线，约 `07:52:00Z` 开机，断电窗口 > 60s）：`CAPACITY=95%`、`VOLTAGE_NOW=4264000`，持久不掉回。 |
| **4. `led-3562` 电源灯** | **PASS** | 首启与真冷启 `dmesg` 均在延迟重试后绑定 `battery`（`bound power supply: battery`）；`power-leds/status` `green: 1, red: 0`（`green/brightness=255, red/brightness=0`）；**用户肉眼确认绿灯常亮、红灯熄灭**。 |

### 给 `Gemini-Web` 的诊断线索（`0004` `50000` mHz 仍水平偏移 + 偏紫）
- `50000` mHz 出现**水平偏移 + 色彩偏紫**，而 `55000` mHz 却完全正常：
  - 注意 `dmesg` 中每次 `vop2_crtc_atomic_enable` 仍打印 `for vp0 dclk: 61000000`（`adjusted_mode->crtc_clock * 1000` 的日志是打印在 `baseos_panel_refresh_dclk_hz` 之前还是之后可确认），但 `baseos_panel/info` 显示 `dclk_hz=50960000` 时 `vpll_hz=611519999`（`div=12`），`dclk_hz=56056000` 时 `vpll_hz=672671999`（`div=12`）。
  - 两者同样是 `div=12` 且无报错，但 `50.96 MHz` dclk（或 `50 Hz` 刷新率）下出现**水平偏移 + 偏紫（典型 MIPI DSI PHY lane 时钟 / HS timing 或像素时钟与 DSI-Link 408×4 Mbps 带宽不匹配导致同步错位/色道错位）**，而 `56.056 MHz` / `55 Hz` 正常。

---

## 原始日志与证据

### 0. OTA 前基线（Slot `B`，`2c64aa1a`）
```text
Linux pocket-ais 5.10.226 #1 SMP Mon Dec 28 06:20:21 UTC 2026 aarch64 Linux
BASEOS_BUILD=2c64aa1a656d9530ed041c2c9242d7c81988b7fb
version: 0.1.0-rk3562-alpha (2c64aa1a656d9530ed041c2c9242d7c81988b7fb)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
---STAT---
    4235       97    57728      818        0        0        0        0        0     1180      818        0        0        0        0        0        0
---BAT---
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=2000
POWER_SUPPLY_VOLTAGE_NOW=4265000
POWER_SUPPLY_CAPACITY=90
POWER_SUPPLY_CAPACITY_LEVEL=High
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
---LED---
capacity: 90%
red: 0 (threshold 20, below)
green: 1 (threshold 20, above)
```

### 1. Run #411 `.aisupd` 校验与 OTA 首启（Slot `A`，`1cb0cd34`）
```text
Local SHA256:  ACC47D995DA87CFBFF119B55E3BDFF10CF3A0BD587B8B384354A4C7679142A2F (122624000 bytes)
Device SHA256: acc47d995da87cfbff119b55e3bdff10cf3a0bd587b8b384354a4c7679142a2f  /mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd

 07:46:58 up 0 min,  0 users,  load average: 0.37, 0.08, 0.02
Mon Dec 28 07:46:58 UTC 2026
Linux pocket-ais 5.10.226 #1 SMP Mon Dec 28 07:35:45 UTC 2026 aarch64 Linux
BASEOS_BUILD=1cb0cd34d8746537b05c1a734f37228bc23a8058
version: 0.1.0-rk3562-alpha (1cb0cd34d8746537b05c1a734f37228bc23a8058)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card
---STAT---
    4246      160    60002      841        0        0        0        0        0     1220      841        0        0        0        0        0        0
```

### 2. 首启 `rk817` + `led-3562` 与 `dbg_level=1` 单周期（已恢复 `0`）
```text
---DMESG_RK817_LED---
[    1.294733] rk817-battery rk817-battery: DMA mask not set
[    1.294803] rk817-charger rk817-charger: DMA mask not set
[    1.350494] led-3562 power-leds: red registered (below threshold)
[    1.350557] led-3562 power-leds: green registered (above threshold)
[    1.350576] led-3562 power-leds: battery power supply not ready, retrying in poll
[    1.350580] led-3562 power-leds: led-3562 loaded (2 LEDs)
[    1.872996] led-3562 power-leds: bound power supply: battery
[    6.153915] baseos: rk817-pmic cleared POWER_EN_SAVE0/1
---BAT---
POWER_SUPPLY_VOLTAGE_NOW=4265000
POWER_SUPPLY_CAPACITY=93
POWER_SUPPLY_CAPACITY_LEVEL=Full
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
---LED---
capacity: 93%
red: 0 (threshold 20, below)
green: 1 (threshold 20, above)
255
0

---DBG_LEVEL=1 SINGLE CYCLE (restored dbg_level=0)---
dbg_level=0
[   47.449119] rk817-bat: xxxxxxxxxxxxx capacity = 3675
[   47.449141] rk817-bat: CHARGE_FINISH:dsoc<100,dsoc=93100
[   47.449809] rk817-bat: info: voltage = 4266
[   47.449819] rk817-bat: info: voltage_sys = 4582
[   47.449829] rk817-bat: info: FCC = 3675
[   47.449841] rk817-bat: info: remain_cap = 3675000
[   47.449948] rk817-bat: info: dsoc = 93100, dsoc/1000 = 93
[   47.449958] rk817-bat: info: rsoc = 100000
```

### 3. `0004` `baseos_panel` 刷新率测试与热重启

#### 基线
```text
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
[    1.241620] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)
```

#### 档位 1：`50000` mHz（肉眼：**水平偏移，色彩异常偏紫**）
```text
=== info ===
stock_mhz=59851
current_mhz=50000
dclk_hz=50960000
vpll_hz=611519999
div=10
revert_pending=1

=== auto-revert ===
[   99.472919] baseos_panel: auto-reverting refresh rate to stock 59851 mHz
current_mhz=59851, dclk_hz=61000000, vpll_hz=610000000, revert_pending=0
```

#### 档位 2：`55000` mHz（肉眼：**画面正常**）
```text
=== info ===
stock_mhz=59851
current_mhz=55000
dclk_hz=56056000
vpll_hz=672671999
div=10
revert_pending=1

=== dmesg ===
[  156.633664] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_disable] Crtc atomic disable vp0
[  156.667409] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
[  157.146199] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
[  164.326257] baseos_panel: auto-reverting refresh rate to stock 59851 mHz
```

#### 热重启（`baseos-reboot`，肉眼：**画面正常**）
```text
Mon Dec 28 07:50:14 UTC 2026
---STAT---
    3788       71     7960      464        0        0        0        0        0      570      464        0        0        0        0        0        0
---PANEL---
stock_mhz=59851, current_mhz=59851, dclk_hz=61000000, vpll_hz=610000000, revert_pending=0
[    1.225074] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)
```

### 4. `>= 60s` 断电真冷启复查（肉眼：**绿灯常亮、红灯熄灭，画面正常**）
```text
uptime: 50.98 182.41
date -u: Mon Dec 28 07:52:51 UTC 2026 (开机约 07:52:00 UTC，距 07:50:14Z 断电窗口 >= 60s)
BASEOS_BUILD=1cb0cd34d8746537b05c1a734f37228bc23a8058
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
---STAT---
    4264      142    60002      853        0        0        0        0        0     1204      853        0        0        0        0        0        0
---DMESG---
[    1.123074] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)
[    1.232947] led-3562 power-leds: battery power supply not ready, retrying in poll
[    1.754807] led-3562 power-leds: bound power supply: battery
[    3.607331] baseos: rk817-pmic cleared POWER_EN_SAVE0/1
---BAT---
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=31000
POWER_SUPPLY_VOLTAGE_NOW=4264000
POWER_SUPPLY_CAPACITY=95
POWER_SUPPLY_CAPACITY_LEVEL=Full
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
---LED---
capacity: 95%
red: 0 (threshold 20, below)
green: 1 (threshold 20, above)
255
0
```
