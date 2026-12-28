# FluxOS Run #391 纯只读真机诊断交接单（红灯/电量失真根因锁定 + 冷启/热启回退 eMMC 复现采集）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成纯只读真机采集并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #391（Slot `B`，`BASEOS_BUILD=80877c727571a0acc22d5037254e988af8e44117`，`Linux pocket-ais 5.10.226 #1 SMP Sun Dec 27 12:27:40 UTC 2026 aarch64`）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`，内置 eMMC `/dev/mmcblk0`）
- **采集日期**：`2026-12-28`
- **硬性约束核验**：
  - 全程**零本地编译、零代码改动、零修改 `/data` 或系统配置、零直接推送 `main`**。
  - 拔/插 USB-C 临时采样脚本仅写入 RAM `/tmp`（`tmpfs`），拉取日志后已立即 `rm -f /tmp/diag_usb.sh /tmp/diag_usb.log`。
  - **绝对未触碰/写入内置 eMMC `/dev/mmcblk0*`**；全程 **7 次**（基线 + 热启 #1–#3 + 冷启 #1–#3）抓取 `/sys/block/mmcblk0/stat`，第 5–8 列写入计数严格为 **`0 / 0 / 0 / 0`**。
  - 最终 `/sys/block/mmcblk0/stat` 原始输出：
    ```text
        4256      150    60002      862        0        0        0        0        0     1197      862        0        0        0        0        0        0
    ```
  - 附注：`/dev/mmcblk0p3` 仅按系统默认 `ro` 挂载于 `/run/emmc-boot`。

---

## 核心结论汇总

| 诊断项 | 结论 | 关键证据 |
| :--- | :--- | :--- |
| **问题 1：电源灯有时变红** | **100% 锁定：`rk817-battery` 电量识别异常导致 `led-3562` 判为低电亮红灯** | 1) 肉眼电源灯**持续红灯**（UI 电量显示 **`0%`**）；冷启时肉眼明确观察到**「按电源键先亮绿灯 → 熄灭 → 变红灯」**，与内核 `~1.24s` 加载 `led-3562 power-leds` 时读到 `capacity: -1%`（`< battery_threshold=20`）熄绿亮红完全吻合。<br>2) `/sys/class/power_supply/battery/uevent` 全程上报 **`CAPACITY=0`、`CAPACITY_LEVEL=Critical`**、`CHARGE_COUNTER=0/1/2`，而**实际电池电压高达 `4.215–4.267 V`（近满电）**，插电时 `Charging`（`+35~+324 mA`），拔电时 `Discharging`（`-483~-490 mA`）。<br>3) 基线启动 `dmesg` 曾出现 `rk817-bat: dsoc force calib: 99980 -> 100`；每次启动均打印 `fb_temperature / energy_mode / zero_reserve_dsoc / low_power_sleep missing!`、`power_dc2otg / sample_res missing!`（尽管 DT `battery` 节点下实际存在 `sample_res = 0x0a`）。<br>4) 拔/插 USB-C 对照采样（76 帧）中 `red=255 / green=0`、`capacity=0 / -1%` 全程不变，排除单纯充电状态切换误亮红灯。 |
| **问题 2：冷启/热启掉进内置 eMMC** | **本轮 6/6（3 热 + 3 冷）全部正常进入 FluxOS，未复现回退 eMMC** | 3 次热启（插 USB-C）与 3 次冷启（#1 插 USB-C，#2/#3 纯电池冷启后插 USB-C）均进入 FluxOS，未按 Back 键。全程 `mmc1` 稳定协商为 **`SDR104 / 198 MHz / 1.80 V`**（`vccio_sd=1800mV`、`vcc_sd=3300mV`）；`baseos.uboot_sd_uhs` 波动于 `sdr104,198,3` / `sdr104,198,4`，内核 `tuned phase` 分布于 `33 / 37 / 47`。 |
| **额外现场反馈：bootlogo 黑闪** | **用户在冷启过程中反馈「这几次开机 bootlogo 黑闪还在」** | 只读检查 `/data/flux-drm-handoff.mode` 为 **`<absent>`**，当前 Run #391 仍处于默认 `pageflip` 模式。 |
| **附带驱动细节** | `led-3562` sysfs 数值不一致 & 无 `trigger` 文件 | `/sys/class/leds/red` 与 `green` 均无 `trigger` 节点；`red/max_brightness=1`，但实际读取 `red/brightness=255`。 |

---

## 采集项 A：电源灯状态、触发器、电池与 GPIO（FluxOS 基线 + 拔插 USB-C 对照）

> 现场状态（基线）：**已插 USB-C**，用户肉眼确认电源灯为**红色**，UI 电量显示 **`0%`**。

### A.1 LED 节点与触发器

#### 节点列表与值（`/sys/class/leds/*`）
```text
---LEDS_LS---
lrwxrwxrwx    1 root     root             0 Dec 28 04:54 /sys/class/leds/green -> ../../devices/platform/power-leds/leds/green
lrwxrwxrwx    1 root     root             0 Dec 28 04:54 /sys/class/leds/red -> ../../devices/platform/power-leds/leds/red

=== /sys/class/leds/green ===
battery_threshold: 20
brightness: 0
max_brightness: 1
cat: can't open '/sys/class/leds/green/trigger': No such file or directory

=== /sys/class/leds/mmc0:: ===
brightness: 0
max_brightness: 255
cat: can't open '/sys/class/leds/mmc0::/trigger': No such file or directory

=== /sys/class/leds/red ===
battery_threshold: 20
brightness: 255
max_brightness: 1
cat: can't open '/sys/class/leds/red/trigger': No such file or directory
```

#### `/sys/devices/platform/power-leds/` 状态与 DT 属性
```text
---POWER_LEDS_STATUS---
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
---POWER_LEDS_GPIO---
red 1
green 0
---POWER_LEDS_BATTERY_THRESHOLD---
red: 20
green: 20
---DT---
/proc/device-tree/power-leds/compatible: "led-3562"
/proc/device-tree/power-leds/battery-threshold: 00 00 00 14 (20)
/proc/device-tree/power-leds/led-green/: gpios label name
/proc/device-tree/power-leds/led-red/: gpios label name on-below-threshold
led-red/gpios:   00 00 00 bf 00 00 00 01 00 00 00 00
led-green/gpios: 00 00 00 bf 00 00 00 00 00 00 00 00
```

### A.2 电池与充电状态（`/sys/class/power_supply/*`）

#### 基线 `uevent`（`uptime < 1 min`，已插 USB-C）
```text
=== /sys/class/power_supply/ac ===
POWER_SUPPLY_NAME=ac
POWER_SUPPLY_TYPE=Mains
POWER_SUPPLY_ONLINE=0
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_VOLTAGE_MAX=4350000
POWER_SUPPLY_CURRENT_MAX=2000000
=== /sys/class/power_supply/battery ===
POWER_SUPPLY_NAME=battery
POWER_SUPPLY_TYPE=Battery
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=49000
POWER_SUPPLY_VOLTAGE_NOW=4245000
POWER_SUPPLY_HEALTH=Good
POWER_SUPPLY_CAPACITY=0
POWER_SUPPLY_CAPACITY_LEVEL=Critical
POWER_SUPPLY_TEMP=188
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
POWER_SUPPLY_CHARGE_FULL_DESIGN=3675000
POWER_SUPPLY_TIME_TO_FULL_NOW=0
=== /sys/class/power_supply/usb ===
POWER_SUPPLY_NAME=usb
POWER_SUPPLY_TYPE=USB
POWER_SUPPLY_ONLINE=1
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_VOLTAGE_MAX=4350
POWER_SUPPLY_CURRENT_MAX=2000
```

#### 基线随时间复查（`uptime = 51.38s / 92.69s`，已插 USB-C）
- `51.38s`：`VOLTAGE_NOW=4245000`、`CURRENT_NOW=47000`、`CAPACITY=0`、`CAPACITY_LEVEL=Critical`、`CHARGE_COUNTER=1`、`red=255 green=0`
- `~60s`：`VOLTAGE_NOW=4261000`、`CURRENT_NOW=256000`、`CAPACITY=0`、`CAPACITY_LEVEL=Critical`、`red=255 green=0`
- `92.69s`：`VOLTAGE_NOW=4263000`、`CURRENT_NOW=255000`、`CAPACITY=0`、`CAPACITY_LEVEL=Critical`、`CHARGE_COUNTER=1`、`power-leds/status`: `capacity: -1%`、`red=255 green=0`

#### DT `i2c@ff200000/pmic@20/battery` 关键属性
```text
virtual_power:   00 00 00 00 (0)
design_capacity: 00 00 0e 5b (3675)
design_qmax:     00 00 0f ca (4042)
sample_res:      00 00 00 0a (10)
monitor_sec:     00 00 00 05 (5)
max_soc_offset:  00 00 00 3c (60)
```
（节点内同时存在 `bat_res`、`ocv_table`、`power_off_thresd`、`rockchip,charger-detect-source`、`rockchip,charger-detect-timeout-ms`、`rockchip,usb-input-init`、`sleep_enter_current`、`sleep_exit_current`、`sleep_filter_current`、`zero_algorithm_vol`。）

### A.3 GPIO 与 Pinmux 状态（`/sys/kernel/debug/gpio` & `pinmux-pins`）
```text
gpiochip0: GPIOs 0-31, parent: platform/ff260000.gpio, gpio0:
 gpio-5   (                    |vcc_sd              ) out lo ACTIVE LOW
 gpio-7   (                    |hp-det              ) in  lo
 gpio-8   (                    |enable              ) out hi
 gpio-11  (                    |reset               ) out hi ACTIVE LOW
 gpio-20  (                    |reset               ) out hi ACTIVE LOW
 gpio-21  (                    |BTN_L3              ) in  hi ACTIVE LOW
 gpio-22  (                    |BTN_R3              ) in  hi ACTIVE LOW
 gpio-23  (                    |led-vcc             ) out hi   # 注意：后续闲置时变为 out lo，拔 USB 瞬间恢复 out hi

gpiochip1: GPIOs 32-63, parent: platform/ff620000.gpio, gpio1:
 gpio-55  (                    |BTN_L1              ) in  hi ACTIVE LOW
 gpio-56  (                    |BTN_DPAD_UP         ) in  hi ACTIVE LOW
 gpio-59  (                    |BTN_SELECT          ) in  hi ACTIVE LOW
 gpio-60  (                    |BTN_HOME            ) in  hi ACTIVE LOW
 gpio-61  (                    |BTN_R1              ) in  hi ACTIVE LOW
 gpio-62  (                    |BTN_A               ) in  hi ACTIVE LOW
 gpio-63  (                    |BTN_START           ) in  hi ACTIVE LOW

gpiochip2: GPIOs 64-95, parent: platform/ff630000.gpio, gpio2:
 gpio-64  (                    |BTN_FN              ) in  hi ACTIVE LOW

gpiochip3: GPIOs 96-127, parent: platform/ffac0000.gpio, gpio3:
 gpio-96  (                    |led1                ) out lo
 gpio-97  (                    |led0                ) out hi
 gpio-103 (                    |rumble              ) out lo
 gpio-104 (                    |fan-vcc             ) out hi
 gpio-115 (                    |spk-con             ) out hi
```
```text
---PINMUX---
pin 8 (gpio0-8):   ffb10000.dsi.0 gpio0:8 function vcc-led group lcd-powerctrl-gpio
pin 23 (gpio0-23): led-vcc gpio0:23 function vcc-led group led-en-gpio
pin 58 (gpio1-26): ff670000.serial (GPIO UNCLAIMED) function stick-led-mcu group mcu-uart-tx
pin 60 (gpio1-28): play_joystick gpio1:60 function btns group btn-pins
pin 64 (gpio2-0):  play_joystick gpio2:64 function btns group btn-pins
pin 96 (gpio3-0):  (MUX UNCLAIMED) gpio3:96
pin 97 (gpio3-1):  (MUX UNCLAIMED) gpio3:97
```

### A.4 拔掉 / 插回 USB-C 对照采样（RAM `/tmp`，每秒 1 帧，共 76 帧）

> 用户肉眼反馈：**拔掉与插回全程一直是红色，UI 电量显示 `0%`**。

| 阶段 | Sample / `uptime` | `usb_online` / `status` | `v` (uV) / `cur` (uA) / `cc` | `cap` / `lvl` / `power-leds` | `red` / `green` | `gpio-23 (led-vcc)` / `96` / `97` |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| 插电（拔前） | `#0` (`169.61s`) | `1` / `Charging` | `4266000` / `+254000` / `1` | `0` / `Critical` / `-1%` | `255` / `0` | `lo` / `lo` / `hi` |
| 插电（拔前） | `#5` (`174.87s`) | `1` / `Charging` | `4266000` / `+253000` / `1` | `0` / `Critical` / `-1%` | `255` / `0` | `lo` / `lo` / `hi` |
| **拔电瞬间** | `#16` (`186.45s`) | `0` / `Discharging` | `4266000` / `+253000` / `1` | `0` / `Critical` / `-1%` | `255` / `0` | **`hi`** / `lo` / `hi` |
| **纯电池** | `#20` (`190.60s`) | `0` / `Discharging` | `4218000` / `-487000` / `1` | `0` / `Critical` / `-1%` | `255` / `0` | `hi` / `lo` / `hi` |
| **纯电池** | `#25` (`195.77s`) | `0` / `Discharging` | `4216000` / `-490000` / `1` | `0` / `Critical` / `-1%` | `255` / `0` | `hi` / `lo` / `hi` |
| **纯电池** | `#30` (`200.94s`) | `0` / `Discharging` | `4215000` / `-483000` / `1` | `0` / `Critical` / `-1%` | `255` / `0` | `hi` / `lo` / `hi` |
| **插回瞬间** | `#32` (`203.02s`) | `1` / `Charging` | `4215000` / `-483000` / `1` | `0` / `Critical` / `-1%` | `255` / `0` | `hi` / `lo` / `hi` |
| **插回后** | `#34` (`205.08s`) | `1` / `Charging` | `4246000` / `+35000` / **`2`** | `0` / `Critical` / `-1%` | `255` / `0` | `hi` / `lo` / `hi` |
| **插回后** | `#39–#69` (`210–241s`) | `1` / `Charging` | `4247000–4248000` / `+39000–+45000` / `2` | `0` / `Critical` / `-1%` | `255` / `0` | `hi` / `lo` / `hi` |
| **插回闲置** | `#74–#75` (`246.47–247.52s`) | `1` / `Charging` | `4247000` / `+39000` / `2` | `0` / `Critical` / `-1%` | `255` / `0` | **`lo`** / `lo` / `hi` |

---

## 采集项 B：TF 卡 UHS/供电状态与冷启/热启复现统计

### B.1 基线启动参数、`mmc1/ios`、`regulator_summary` 与 `dmesg`

#### `/proc/cmdline`
```text
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,280,280,324,331 baseos.uboot_abs_bi=1951374756 baseos.uboot_kdtb_ts=39,13 baseos.uboot_sd_uhs=sdr104,198,4
```

#### `/sys/kernel/debug/mmc1/ios`（`caps=0x40080007`、`caps2=0x004c0000`、`clock=200000000`）
```text
clock:		200000000 Hz
actual clock:	198000000 Hz
vdd:		21 (3.3 ~ 3.4 V)
bus mode:	2 (push-pull)
chip select:	0 (don't care)
power mode:	2 (on)
bus width:	2 (4 bits)
timing spec:	6 (sd uhs SDR104)
signal voltage:	1 (1.80 V)
driver type:	0 (driver type B)
```

#### `/sys/kernel/debug/regulator/regulator_summary`（筛选）
```text
    vccio_sd                      2    2      0 unknown  1800mV     0mA  1800mV  3300mV
       vccio_sd                   0                                 0mA     0mV     0mV
 vcc_sd                           1    2      0 unknown  3300mV     0mA  3300mV  3300mV
    vcc_sd                        0                                 0mA     0mV     0mV
```

#### 关键 `dmesg`（基线 `rk817` / `led-3562` / `mmc1` / `dwmmc`）
```text
[    1.174270] rk808 0-0020: chip id: 0x8170
[    1.210204] vccio_sd: supplied by vcc_sys
[    1.216556] rk817-battery rk817-battery: DMA mask not set
[    1.216629] rk817-charger rk817-charger: DMA mask not set
[    1.216673] rk817-battery rk817-battery: fb_temperature missing!
[    1.216678] rk817-battery rk817-battery: energy_mode missing!
[    1.216684] rk817-battery rk817-battery: zero_reserve_dsoc missing!
[    1.216692] rk817-battery rk817-battery: low_power_sleep missing!
[    1.216695] rk817-charger rk817-charger: power_dc2otg missing!
[    1.216699] rk817-charger rk817-charger: sample_res missing!
[    1.251848] rk817-bat: dsoc force calib: 99980 -> 100
[    1.274570] dwmmc_rockchip ff880000.mmc: No normal pinctrl state
[    1.274574] dwmmc_rockchip ff880000.mmc: No idle pinctrl state
[    1.274676] dwmmc_rockchip ff880000.mmc: IDMAC supports 32-bit address mode.
[    1.274699] dwmmc_rockchip ff880000.mmc: Using internal DMA controller.
[    1.274711] dwmmc_rockchip ff880000.mmc: Version ID is 270a
[    1.274778] dwmmc_rockchip ff880000.mmc: DW MMC controller at irq 46,32 bit host data width,256 deep fifo
[    1.275877] led-3562 power-leds: red registered (below threshold)
[    1.276001] led-3562 power-leds: green registered (above threshold)
[    1.276022] led-3562 power-leds: charge monitoring enabled
[    1.276028] led-3562 power-leds: led-3562 loaded (2 LEDs)
[    1.288594] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.346855] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.657545] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 33
[    1.657611] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.659573] mmcblk1: mmc1:1234 SA16G 14.5 GiB
[    1.663533]  mmcblk1: p1 p2 p3 p4
```

### B.2 热重启 3 次 + 冷启动 3 次复现统计表

| 轮次 | 启动方式 | USB-C 状态 | 按 Back 键 | 进入系统 | 电源灯颜色（肉眼 / sysfs） | `uboot_sd_uhs` | `mmc1/ios` | `tuned phase` | `fast_skip` / `uboot_abs_bi` | `uboot_ts` | `battery`（采样时） |
| :--- | :--- | :--- | :---: | :---: | :--- | :--- | :--- | ---: | :--- | :--- | :--- |
| 基线 | 已有会话 | 全程插着 | 否 | **FluxOS** | 红 / `red=255 green=0` | `sdr104,198,4` | `SDR104 / 198MHz / 1.80V` | `33` | `33408` / `1951374756` | `0,52,84,108,108,280,280,324,331` | `cap=0 (-1%), 4.245→4.266V, cc=1` |
| **热启 #1** | `baseos-reboot` | 全程插着 | 否 | **FluxOS** | 未逐次目测 / `red=255 green=0` | `sdr104,198,4` | `SDR104 / 198MHz / 1.80V` | `37` | `49280` / `436` | `0,51,84,107,107,429,429,473,481` | `cap=0 (-1%), 4.236V, -153mA, cc=1` |
| **热启 #2** | `baseos-reboot` | 全程插着 | 否 | **FluxOS** | 未逐次目测 / `red=255 green=0` | `sdr104,198,3` | `SDR104 / 198MHz / 1.80V` | `47` | `49280` / `436` | `0,51,84,107,107,423,423,467,474` | `cap=0 (-1%), 4.264V, +282mA, cc=0` |
| **热启 #3** | `baseos-reboot` | 全程插着 | 否 | **FluxOS** | 红（热启结束后目测） / `red=255 green=0` | `sdr104,198,3` | `SDR104 / 198MHz / 1.80V` | `47` | `49280` / `436` | `0,51,84,107,107,423,423,467,474` | `cap=0 (-1%), 4.267V, +324mA, cc=0` |
| **冷启 #1** | 关机等 5s 冷启 | 开机时插着 | 否 | **FluxOS** | **先绿→灭→红** / `red=255 green=0` | `sdr104,198,4` | `SDR104 / 198MHz / 1.80V` | `47` | `33408` / `1947102315` | `0,52,84,108,108,265,265,309,316` | `cap=0 (-1%), 4.245V, +42mA, cc=1` |
| **冷启 #2** | 关机等 5s 冷启 | 拔线冷启，进系统后插 | 否 | **FluxOS** | **先绿→灭→红** / `red=255 green=0` | `sdr104,198,3` | `SDR104 / 198MHz / 1.80V` | `47` | `33408` / `1949965627` | `0,51,84,107,107,264,264,308,315` | `cap=0 (-1%), 4.245V, +44mA, cc=1` |
| **冷启 #3** | 关机等 5s 冷启 | 拔线冷启，进系统后插 | 否 | **FluxOS** | **先绿→灭→红** / `red=255 green=0` | `sdr104,198,3` | `SDR104 / 198MHz / 1.80V` | `47` | `33408` / `3573463265` | `0,51,84,107,107,264,264,308,315` | `cap=0 (-1%), 4.244V, +46mA, cc=1` |

- **全 7 轮 `/proc/cmdline` 中 `baseos.uboot_gpio=` 均为 `1:0:1:1`**。
- **全 7 轮 `regulator_summary` 均为 `vccio_sd 1800mV` / `vcc_sd 3300mV`**。
- **热启 vs 冷启 `uboot` 时间戳差异观察**：
  - 3 次热启：`fast_skip:49280`、`uboot_abs_bi=436`、`uboot_ts` 第 5→6 段（下标 4→5）耗时 **`316–322ms`**。
  - 基线 + 3 次冷启：`fast_skip:33408`、`uboot_abs_bi ~1.95e9 / 3.57e9`、`uboot_ts` 第 5→6 段耗时 **`157–172ms`**。
- **全 7 轮 `mmcblk0/stat` 原文（第 5–8 列写入严格为 `0 / 0 / 0 / 0`）**：
  ```text
  基线:        4230      102    57728      853        0        0        0        0        0     1207      853        0        0        0        0        0        0
  热启 #1:     3960       90    26760      590        0        0        0        0        0      800      590        0        0        0        0        0        0
  热启 #2:     4145      138    46242      759        0        0        0        0        0     1014      759        0        0        0        0        0        0
  热启 #3:     4131      148    44962      745        0        0        0        0        1     1030      745        0        0        0        0        0        0
  冷启 #1:     4266      140    60002      860        0        0        0        0        0     1204      860        0        0        0        0        0        0
  冷启 #2:     4265      141    60002      852        0        0        0        0        0     1220      852        0        0        0        0        0        0
  冷启 #3:     4256      150    60002      862        0        0        0        0        0     1197      862        0        0        0        0        0        0
  ```

---

## 交回 `Gemini-Web` 的排查建议与待拍板项

1. **红灯 & `0%` 电量问题（高优先级）**：建议直接排查 `rk817-battery` 驱动/DT 配置为何在 `4.215–4.267 V` 实际高电压下输出 `CAPACITY=0` / `CHARGE_COUNTER=0..2`，以及 `led-3562` 的 `power-leds/status` 为何显示 `capacity: -1%`（是读取返回 `-1` / 负值还是未初始化时即触发 `< 20` 阈值点亮红灯），同时核查基线日志中的 `rk817-bat: dsoc force calib: 99980 -> 100` 与 `missing!` 提示。
2. **冷启/热启回退 eMMC 问题**：本轮 6/6 未复现；若需进一步定位，建议结合现场后续偶发复现时的肉眼现象（区分 BootROM 读卡失败直进原厂 vs U-Boot 回退 `mmc0`），并关注热启 `uboot_ts` 第 5→6 段多出的 `~150ms` 与 `baseos.uboot_sd_uhs` 重试次数（`3` / `4`）。
3. **bootlogo 黑闪附注**：用户反馈本轮冷启仍见 bootlogo 黑闪；确认 `/data/flux-drm-handoff.mode` 为 `<absent>`（Run #391 默认 `pageflip`）。
