# FluxOS Run #407 真机 OTA 升级与双项联合验收回传交接单（`led-3562` 绿灯常亮 **PASS**；`rk817` 冷启持久保持 `47%` 不掉回，**确认 `CHARGE_COUNTER=1` 为 `charge_count` 而非 `pre_cap`**）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成零编译、零代码改动真机 OTA 与双项联合验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` **Run #407**（`run_id=52238355619`，commit `2c64aa1a656d9530ed041c2c9242d7c81988b7fb`，Slot `B`，`BASEOS_BUILD=2c64aa1a656d9530ed041c2c9242d7c81988b7fb`，内核 `Linux pocket-ais 5.10.226 #1 SMP Mon Dec 28 06:20:21 UTC 2026 aarch64`）
- **升级前基线**：Slot `A`，`BASEOS_BUILD=bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798`（Run #401）
- **OTA 升级包**：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`122603520` bytes，SHA-256 `2f860aa36d12245ce6b2773ebf88d26913e098f513f7373f4ec3d40c92701cea`；`uimage-size=7634515`，`uimage-sha256=c9d33540d0e6b1b52dc81ed79b2e689255ab5413abdd6d5aa3f6c31cf1603bc6`）
- **验证日期**：`2026-12-28`
- **硬性约束核验**：
  - 全程**零本地编译、零代码改动、零直接推送 `main`、未自行 merge PR**。
  - **绝对未触碰/写入内置 eMMC `/dev/mmcblk0*`**；OTA 首启及冷启复查 `/sys/block/mmcblk0/stat` 第 5–8 列写入严格为 **`0 / 0 / 0 / 0`**。

---

## 核心结论汇总

| 验收项 | 结果 | 关键证据 |
| :--- | :--- | :--- |
| **1. OTA 升级与基础确认** | **PASS** | `BASEOS_BUILD=2c64aa1a656d9530ed041c2c9242d7c81988b7fb`，内核 `Mon Dec 28 06:20:21 UTC 2026`，Slot `B`（`active LBA 819200, inactive LBA 294912, 524288 sectors`），`trial: none (committed)`，eMMC `/sys/block/mmcblk0/stat` 第 5–8 列全程 **`0 / 0 / 0 / 0`**。 |
| **2. `led-3562` 电源灯验收** | **PASS** | 首启与真冷启 `dmesg` 均确认延迟重试后绑定 **`battery`**（而非 `usb`）：`battery power supply not ready, retrying in poll` → `bound power supply: battery`。<br>`/sys/devices/platform/power-leds/status` 为 `capacity: 46%` → `47%`、`red: 0`、`green: 1`；`/sys/class/leds/green/brightness=255`、`red/brightness=0`；**用户肉眼确认机身电源灯绿灯常亮、红灯熄灭**。 |
| **3. `rk817` 电量与库仑计持久性** | **PASS（持久不掉回）；未命中 `dsoc/cap self-heal`（原因已定位）** | 1) **OTA 前 → 首启 → 关机断电 ~121s 真冷启**：`CAPACITY` 由 `45%` → `46%` → `47%`，冷启后稳定保持 **`47%`**，未掉回 `0%` 或 `29%`；`VOLTAGE_NOW` 全程 `4.259–4.265V`。<br>2) **未命中 `dsoc/cap self-heal`**（已确认 `BAT_INFO` 为无条件 `pr_info`，非 `dbg_level` 过滤）。<br>3) **根因定位（临时开 `dbg_level=1` 抓单周期后恢复 `0`）**：实际硬件库仑计与剩余容量**已经健康满电**（首启 `capacity = 3672` / `remain_cap = 3675000` / `FCC = 3675` / `rsoc = 100000`；冷启 `remain_cap = 3670996` / `rsoc = 99891`），并非 `<= 5 mAh`；而 **`POWER_SUPPLY_CHARGE_COUNTER=1` 在 Rockchip `rk817_battery.c` 中返回的是 `battery->charge_count`（充放电次数计数器），不是 `pre_cap`（mAh）**，所以它恒为 `1` 属正常现象。<br>4) 当前仅剩 `dsoc`（`46100` → `47100`）仍落后于 `rsoc`（`99891` / `100000`），正通过 `CHARGE_FINISH:dsoc<100` 慢速向上追平（`23% → 28% → 29% → 39% → 45% → 46% → 47%`）。 |

### 给 `Gemini-Web` 的下一步建议
1. **`led-3562`（补丁 `0011`）已可正式收口**：`dmesg`、sysfs 与肉眼在 OTA 首启与 ~121s 真冷启下均 **PASS**。
2. **修正对 `CHARGE_COUNTER=1` 的假设**：`POWER_SUPPLY_CHARGE_COUNTER` 在 `rk817_battery.c` 映射的是 `battery->charge_count`（充放电次数），不是 `pre_cap`。后续无需再以 `CHARGE_COUNTER <= 5` 作为库仑计损坏判据。
3. **关于 `dsoc`（`47%`）与 `rsoc`（`~100%`）的追平策略（可选优化）**：目前硬件库仑计与电压均正常满电（`4.264V`、`remain_cap ≈ 3671 / 3675 mAh`、`rsoc = 99891`），`dsoc` 因 `abs(ocv_soc - pre_soc) ≈ 53% < 80%` 未触发 `force calib`，正在靠 `CHARGE_FINISH:dsoc<100` 逐步爬升。可评估：
   - 保持现状让它继续充电自然收敛至 `100%`；或
   - 若希望开机更快对齐真实电量，后续可在 `0010` 补丁中基于 `dsoc` 与 `rsoc` / `ocv_soc` 的实际差值（例如 `pwroff_min > 0` 且 `abs(ocv_soc - pre_soc)` 阈值调低）做一次性校正，避免误碰 `charge_count`。

---

## 汇总表

| 阶段 | Slot / 构建 | RTC | `CAPACITY` / `V_NOW` / `I_NOW` / `CHARGE_COUNTER` | 内部状态 (`dbg_level=1` 单周期) | `led-3562` 绑定与状态 | 肉眼灯色 | `mmcblk0/stat` 5–8 列 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| OTA 前基线 | `A` / `bd60ee7d` | — | `45` / `4265000` / `3000` / `1` | — | `capacity: -1%`, `red: 1`, `green: 0` | 红灯 | `0 0 0 0` |
| **OTA 首启** (`uptime=18.5s`) | `B` / `2c64aa1a` | `06:32:18` | `46` / `4259000` / `-12000` / `1` | `cap=3672`, `remain_cap=3675000`, `FCC=3675`, `dsoc=46100`, `rsoc=100000` | `bound power supply: battery`；`capacity: 46%`, `red: 0`, `green: 1`, `green=255 red=0` | — | `0 0 0 0` |
| 关机前快照 | `B` / `2c64aa1a` | `06:33:28` | `47` / `4263000` / — / `1` | — | `capacity: 47%`, `red: 0`, `green: 1`, `green=255 red=0` | **绿灯常亮、红灯熄灭** | `0 0 0 0` |
| **真冷启复查**（断电 **~121s**，`uptime=15.63s`） | `B` / `2c64aa1a` | `06:35:45` | `47` / `4264000` / `37000` / `1` | `cap=3670996`, `remain_cap=3670996`, `FCC=3675`, `dsoc=47100`, `rsoc=99891` | `bound power supply: battery`；`capacity: 47%`, `red: 0`, `green: 1`, `green=255 red=0` | **绿灯常亮、红灯熄灭** | `0 0 0 0` |

*(注：关机前 `RTC=06:33:28`，冷启 `uptime=15.63s` 时 `RTC=06:35:45`，折算开机时刻约 `06:35:29`，断电时长约 **121 秒 ≥ 60 秒**。)*

---

## 原始日志与证据

### 0. OTA 前基线（Slot `A`，`bd60ee7d`）
```text
version: 0.1.0-rk3562-alpha (bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=3000
POWER_SUPPLY_VOLTAGE_NOW=4265000
POWER_SUPPLY_CAPACITY=45
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
    4207      125    57728      799        0        0        0        0        0     1184      799        0        0        0        0        0        0
```

### 1. Run #407 OTA 校验与首启（Slot `B`，`2c64aa1a`）
```text
2f860aa36d12245ce6b2773ebf88d26913e098f513f7373f4ec3d40c92701cea  /mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
Linux pocket-ais 5.10.226 #1 SMP Mon Dec 28 06:20:21 UTC 2026 aarch64 Linux
BASEOS_BUILD=2c64aa1a656d9530ed041c2c9242d7c81988b7fb
version: 0.1.0-rk3562-alpha (2c64aa1a656d9530ed041c2c9242d7c81988b7fb)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
---STAT---
    4256      150    60002      852        0        0        0        0        0     1230      852        0        0        0        0        0        0
---DMESG_RK817---
[    1.288391] rk817-battery rk817-battery: DMA mask not set
[    1.288395] rk817-charger rk817-charger: DMA mask not set
[    1.288455] rk817-charger rk817-charger: power_dc2otg missing!
[    1.288459] rk817-charger rk817-charger: sample_res missing!
[    1.288515] rk817-battery rk817-battery: fb_temperature missing!
[    1.288520] rk817-battery rk817-battery: energy_mode missing!
[    1.288526] rk817-battery rk817-battery: zero_reserve_dsoc missing!
[    1.288533] rk817-battery rk817-battery: low_power_sleep missing!
[    3.712134] baseos: rk817-pmic cleared POWER_EN_SAVE0/1
（未出现 dsoc/cap self-heal 或 dsoc force calib）
---DMESG_LED---
[    1.344503] led-3562 power-leds: red registered (below threshold)
[    1.344598] led-3562 power-leds: green registered (above threshold)
[    1.344624] led-3562 power-leds: battery power supply not ready, retrying in poll
[    1.344630] led-3562 power-leds: led-3562 loaded (2 LEDs)
[    1.867099] led-3562 power-leds: bound power supply: battery
---BAT---
POWER_SUPPLY_NAME=battery
POWER_SUPPLY_TYPE=Battery
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=-12000
POWER_SUPPLY_VOLTAGE_NOW=4259000
POWER_SUPPLY_HEALTH=Good
POWER_SUPPLY_CAPACITY=46
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_TEMP=188
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
POWER_SUPPLY_CHARGE_FULL_DESIGN=3675000
POWER_SUPPLY_TIME_TO_FULL_NOW=0
---LED_STATUS---
capacity: 46%
red: 0 (threshold 20, below)
green: 1 (threshold 20, above)
---LEDS_SYS---
green=255 red=0
```

首启临时 `dbg_level=1` 单周期采样（采完已恢复 `0`）：
```text
[   83.285160] rk817-bat: xxxxxxxxxxxxx capacity = 3672
[   83.285181] rk817-bat: CHARGE_FINISH:dsoc<100,dsoc=46100
[   83.285192] rk817-bat: battery->age_adjust_cap = 33620
[   83.285807] rk817-bat: charge finish...
[   83.285857] rk817-bat: info: voltage = 4263
[   83.285867] rk817-bat: info: voltage_sys = 4582
[   83.285878] rk817-bat: info: current = 2
[   83.285888] rk817-bat: info: FCC = 3675
[   83.285900] rk817-bat: info: remain_cap = 3675000
[   83.285969] rk817-bat: info: remain_cap = 3675000
[   83.285980] rk817-bat: info: dsoc = 46100, dsoc/1000 = 46
[   83.285990] rk817-bat: info: rsoc = 100000
```

关机前快照：
```text
RTC=2026-12-28 06:33:28
BAT_CAP=47 V=4263000 CC=1
LED=capacity: 47% red: 0 (threshold 20, below) green: 1 (threshold 20, above)
BRIGHT=green:255 red:0
MMC0_STAT=    4256      150    60002      852        0        0        0        0        0     1230      852        0        0        0        0        0        0
```

### 2. 关机断电 ~121s 后真冷启复查（Slot `B`，`2c64aa1a`）
```text
RTC=2026-12-28 06:35:45
UPTIME=15.63 47.93
RELEASE=BASEOS_BUILD=2c64aa1a656d9530ed041c2c9242d7c81988b7fb
version: 0.1.0-rk3562-alpha (2c64aa1a656d9530ed041c2c9242d7c81988b7fb)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
---STAT---
    4235       97    57728      818        0        0        0        0        0     1180      818        0        0        0        0        0        0
---DMESG_RK817---
[    1.179786] rk817-battery rk817-battery: DMA mask not set
[    1.179794] rk817-charger rk817-charger: DMA mask not set
[    1.179847] rk817-charger rk817-charger: power_dc2otg missing!
[    1.179851] rk817-charger rk817-charger: sample_res missing!
[    1.179904] rk817-battery rk817-battery: fb_temperature missing!
[    1.179909] rk817-battery rk817-battery: energy_mode missing!
[    1.179915] rk817-battery rk817-battery: zero_reserve_dsoc missing!
[    1.179923] rk817-battery rk817-battery: low_power_sleep missing!
[    3.573574] baseos: rk817-pmic cleared POWER_EN_SAVE0/1
（未出现 dsoc/cap self-heal 或 dsoc force calib）
---DMESG_LED---
[    1.237171] led-3562 power-leds: red registered (below threshold)
[    1.237236] led-3562 power-leds: green registered (above threshold)
[    1.237258] led-3562 power-leds: battery power supply not ready, retrying in poll
[    1.237263] led-3562 power-leds: led-3562 loaded (2 LEDs)
[    1.759534] led-3562 power-leds: bound power supply: battery
---BAT---
POWER_SUPPLY_NAME=battery
POWER_SUPPLY_TYPE=Battery
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=37000
POWER_SUPPLY_VOLTAGE_NOW=4264000
POWER_SUPPLY_HEALTH=Good
POWER_SUPPLY_CAPACITY=47
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_TEMP=188
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
POWER_SUPPLY_CHARGE_FULL_DESIGN=3675000
POWER_SUPPLY_TIME_TO_FULL_NOW=4
---LED_STATUS---
capacity: 47%
red: 0 (threshold 20, below)
green: 1 (threshold 20, above)
---LEDS_SYS---
green=255 red=0
---DBG_SAMPLE---
[   21.718686] rk817-bat: xxxxxxxxxxxxx capacity = 3670996
[   21.729551] rk817-bat: info: voltage = 4264
[   21.729572] rk817-bat: info: current = 38
[   21.729581] rk817-bat: info: FCC = 3675
[   21.729592] rk817-bat: info: remain_cap = 3670996
[   21.729665] rk817-bat: info: remain_cap = 3670996
[   21.729677] rk817-bat: info: dsoc = 47100, dsoc/1000 = 47
[   21.729686] rk817-bat: info: rsoc = 99891
```
- 用户肉眼确认：**机身电源灯为绿灯常亮、红灯熄灭**。
