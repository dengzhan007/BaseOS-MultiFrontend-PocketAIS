# Pocket AIS (RK3562) 实机验收结果 — BaseOS Run #322（单系统直启 & 精简启动链）

> **角色分工**：本交接单记录 `Antigravity` 在 **Pocket AIS (RK3562)** 真机上对 **BaseOS Run #322**（`main@c4d0c1ad` / [PR #97](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/97)，内置 FluxUI `main@81218231`）执行 A/B OTA 升级与全部 5 项实机验收的结果、原始日志、用户实机确认反馈及 eMMC 零写入证明，供 `Gemini-Web` 审阅。

---

## 0. 安全与环境信息

| 项目 | 详情 |
|---|---|
| **验收日期** | `2026-12-27` |
| **设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562，`1024×768` 4:3） |
| **BaseOS CI Run** | [BaseOS `main` Run #322](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/52044507999)（Run ID `52044507999`，`5/5` 全绿） |
| **BaseOS Build** | `7571cd8fd5f2527917d41be219cb3fe51cba8e1b`（Run #314）→ **`c4d0c1adee0f6d731901d82d134259b64f0dcfc9`**（Run #322） |
| **OTA 产物** | `baseos-pocket-ais-update-322`（Artifact ID `17949634213`，zip `114,514,154` B）<br>`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,933,760` B，本地及设备端 SHA-256 均为 `a84f6c4089b8c9b8bc14d05491b2ea3914734ce2c979dcbdfcc36ac818d66de3`） |
| **内置 FluxUI** | `main@81218231`（`perf(launch): eliminate cold-boot sleep, steady-state bezel loop, and wrapper shell process (#117)`）；`/opt/fluxui/bin/fluxui`（`10,854,128` B）SHA-256 `26fbc53b0405cdc89fed0feb3d7b3e2ae2c75e4879b8c8a73ef6da3b758b3be8` → **`f37ffd22d06b343097edcb88cb45927f418bdbd1b525d18571a6301d8ab6390e`** |
| **槽位变化** | 槽位 `A`（LBA `294912`）经 `.aisupd` A/B 升级至槽位 **`B`**（`active LBA 819200, inactive LBA 294912, 524288 sectors`，`trial: none (committed)`，`/data/update/state` 已清理，`payload: none on the card`） |
| **eMMC 安全红线** | 全程仅操作 TF 卡 `/dev/mmcblk1`，**零写入 `/dev/mmcblk0`**；未在本地修改源码或重新编译 FluxUI / BaseOS |
| **总体结论** | **全部 PASS**（附 2 项非阻塞后续跟进项，见 §4） |

---

## 1. 实测总表

| 编号 | 验收项 | 结论 | 关键实测数值与说明 |
|---|---|---|---|
| **1** | **A/B OTA 升级、槽位自动确认与 eMMC 零写入** | **PASS** | • Slot `A` → Slot `B`，`trial: none (committed)`，写入校验耗时 `37.27s`（`2.33 → 39.60`）。<br>• `/data/update/history` 新增 `b97728b6c6d520fa84c6b02faa057c03d649c0290916b1b96a199a160d2e48ba 0.1.0-rk3562-alpha c4d0c1adee0f6d731901d82d134259b64f0dcfc9`。<br>• OTA 前、OTA 后及 2 次冷启动后 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat` 全部 `mmcblk0*` 节点写入次数与写入扇区严格为 **`0`**（增量 `0`）。 |
| **2** | **冷启动耗时采集（2 次重启，对比 Run #314）** | **PASS** | • 稳态冷启动 #2：`boot-frontend-exec=0.85s`（vs Run #314 `0.90s`，`-50ms`）、`FluxUI uptime_start=990ms`（vs Run #314 `1200–1310ms`，**`-210~320ms`**）、`uptime_ui=7210ms`（vs Run #314 `7390–7540ms`，**`-180~330ms`**）、`boot_anim dropped=0 / actual_fps=60.0`。<br>• 冷启动 #1 出现一次 TF 卡 rootfs 挂载抖动（`mmcblk1p2` `922ms`、`dlopen=1240ms`），已完整记录于 §2.2。 |
| **3** | **单系统直启、进程树与精简文件检查** | **PASS** | • `fluxui`（PID `214`）父进程直接为 `/bin/sh /usr/sbin/frontend-session`（PPID `199`），中间**无** `/bin/sh /opt/fluxui/launch.sh` 壳层。<br>• 5 个已退役多前端脚本（`baseos-frontend-discovery`、`baseos-frontend-manager`、`baseos-frontend-compat`、`baseos-frontend-paths`、`boot-selector-held`）在 `/usr/sbin/` 中全部确认**不存在**。 |
| **4** | **延后硬件初始化与服务就绪** | **PASS** | • 音频：`card 0: rockchip-rk817`，`PATH=SPK HP_JACK=0 VOL=43%`，`baseos-rk817-audio watch` 常驻。<br>• ZRAM：`/dev/zram0 partition 524284 0 100`（512 MiB LZ4），`baseos-init done` 后约 `0.4s` 就绪。<br>• `/data`：`ext4 (rw,noatime)`；风扇：`MODE=smart PWM=0 SMART=0 RPM=0`；PMIC：`rk817-pmic cleared POWER_EN_SAVE0/1`。<br>• ADB（`ewdbd`）、SSH（`dropbear`，`SSH-2.0-dropbear_2024.85`）、Web API（`8080`）、FTP（`21`）、SMB（`445`）均正常在线。<br>• Wi-Fi：用户原配置 `/data/wifi-disabled=1`（保留未改动），驱动模块与加载脚本均完整存在。 |
| **5** | **基础交互与人工复核** | **PASS** | • Web API `/api/status` 返回 `game_count: 27`、`platform_count: 46`；`/usr/sbin/baseos-usb-storage`、`/usr/sbin/baseos-poweroff`、`/usr/sbin/baseos-reboot` 均存在且 FluxUI 含 `/data/usb-storage-next-boot` 触发路径。<br>• **用户实机确认**（BIOS 开机音效、快速进退游戏、电源菜单 USB 存储入口、`Back` 键切 eMMC）：「**都没问题**」。 |

---

## 2. 原始采集数据与日志

### 2.1 `baseos-update status` 与 `/dev/mmcblk0` 零写入对比

```text
=== OTA 前 (Run #314, Slot A) ===
version: 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card
mmcblk0: 4213 119 57784 822 0 0 0 0 0 1194 822 0 0 0 0 0 0

=== OTA 后 (Run #322, Slot B) ===
version: 0.1.0-rk3562-alpha (c4d0c1adee0f6d731901d82d134259b64f0dcfc9)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
mmcblk0: 4233 99 57784 818 0 0 0 0 0 1190 818 0 0 0 0 0 0

=== 全部验收结束 (2 次冷启动后) ===
/sys/block/mmcblk0/stat:  4240 92 57784 823 0 0 0 0 0 1184 823 0 0 0 0 0 0
mmcblk0p1..p5 / boot0 / boot1 第 5 列 (writes) 与第 7 列 (sectors) 全部为 0
```

### 2.2 冷启动时间戳对比表（`baseos-reboot` 完整 SoC 重启）

| 启动轮次 | `baseos-init start → done` | `/run/boot-frontend-exec` | `/run/boot-first-frame` | `boot-clock-handoff`（pre / post / total） | `FluxUI uptime_start` | `FluxUI uptime_ui`（含 `4.1s` 开机动画） | `sdl`（`dlopen`）/ `first_render` |
|---|---:|---:|---|---|---:|---:|---|
| **Run #314 基线**（Slot A） | `1030.375 → 1030.531` (`155.6ms`) | `0.90 s`（尾日志 `0.89–1.02s`，偶发 `1.35s`） | 无 | `1.08 / 0.90 / 1.99 s`（典型） | `1200–1310 ms` | `7390–7540 ms` | `1423–1490ms` / `49–50ms` |
| **Run #322 OTA 首启**（Slot B） | `1.786 → 1.990` (`203.9ms`) | `0.95 s` | `MISSING` | `1.156 / 0.957 / 2.113 s` | `1010 ms` | `7190 ms` | `1412ms` (`786ms`) / `51ms` |
| **Run #322 冷启动 #1** | `2.602 → 2.765` (`163.0ms`) | `1.69 s` \* | `MISSING` | `1.145 / 1.695 / 2.840 s` | `1820 ms` | `8470 ms` | `1901ms` (`1240ms`) / `49ms` |
| **Run #322 冷启动 #2**（稳态） | `1.775 → 1.925` (`150.1ms`) | **`0.85 s`** | `MISSING` | `1.138 / 0.859 / 1.997 s` | **`990 ms`** | **`7210 ms`** | `1464ms` (`789ms`) / `49ms` |

\* 冷启动 #1 离群系 TF 卡 `mmcblk1p2`（rootfs）挂载耗时 `922ms`（`1.644769 → 2.566383`；对比冷启动 #2 仅 `75ms`：`1.645171 → 1.719890`）及 `dlopen` 偶发升至 `1240ms` 所致。

### 2.3 关键原始日志摘录

```text
# /mnt/sdcard/baseos-boot.log (tail)
2.33 update: installing 0.1.0-rk3562-alpha (c4d0c1adee0f6d731901d82d134259b64f0dcfc9) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
39.60 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.87 update: update to 0.1.0-rk3562-alpha confirmed
6.99 Startup: 1.16 s before Linux, 0.96 s Linux to menu, 2.11 s total (FluxUI)
0.82 update: trying 0.1.0-rk3562-alpha, start 1 of 3
7.72 Startup: 1.15 s before Linux, 1.70 s Linux to menu, 2.84 s total (FluxUI)
6.89 Startup: 1.14 s before Linux, 0.86 s Linux to menu, 2.00 s total (FluxUI)

# 冷启动 #2 dmesg
[    1.774563] baseos: rk3562 baseos-init start
[    1.924661] baseos: rk3562 baseos-init done
[    2.326612] zram0: detected capacity change from 0 to 536870912
[    2.338028] baseos: rk817-pmic cleared POWER_EN_SAVE0/1
[    2.686296] baseos: usb adb (ewdbd) bound to fe500000.usb

# 冷启动 #2 /tmp/fluxui.log（仅离线跳过 NTP，无 error/warn/panic）
FluxUI GPU: ARM / Mali-G52 | GL_VERSION=OpenGL ES 3.2 v1.g29p1-12eac0.d6e9c0f8499d70cc285f3f0ca2ede780 (requested ES 3.0)
FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0
FluxUI boot_anim: id=gba_1798303526 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4116ms actual_fps=60.0 recv_ms=2 present_ms=3659 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=990ms uptime_ui=7210ms total=6221ms (pre_ui=14ms fb0=38ms sdl=1464ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4650ms first_present=0ms)
```

---

## 3. 单系统直启进程树与精简脚本核验

```text
fluxui pid=214 ppid=199 cmd=/opt/fluxui/bin/fluxui --platforms /opt/fluxui/config/platforms.toml --games /mnt/sdcard/Roms
parent pid=199 cmd=/bin/sh /usr/sbin/frontend-session

ABSENT: /usr/sbin/baseos-frontend-discovery
ABSENT: /usr/sbin/baseos-frontend-manager
ABSENT: /usr/sbin/baseos-frontend-compat
ABSENT: /usr/sbin/baseos-frontend-paths
ABSENT: /usr/sbin/boot-selector-held
```

---

## 4. 发现的非阻塞后续跟进项

1. **【跨仓衔接】FluxUI `81218231` 尚未写入 `/run/boot-first-frame`**
   - `strings /opt/fluxui/bin/fluxui | grep -i boot-first-frame` 为空，3 次启动 `/run/boot-first-frame` 均为 `MISSING`。
   - 当前影响：
     - `frontend-session` 每次均等满 `24 × 0.25s = 6s` 超时后才向 `/mnt/sdcard/baseos-boot.log` 写入 `Startup:`（即时间戳 `6.89 / 6.99 / 7.72`）；
     - `baseos-init` 的 `spawn_deferred_services()` 回退至 `boot-frontend-exec` 后 `400ms` 触发 ZRAM / PMIC / fan。
   - 建议后续在 FluxUI 首帧 `SwapWindow` 成功后写入 `/run/boot-first-frame`（如当前 uptime），即可精准对齐首帧后落盘与延后服务触发时机。
2. **【既有提示】TF 卡 FAT32 脏标记**
   - `dmesg` 出现 `[    1.901752] FAT-fs (mmcblk1p4): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.`（非本次升级引入，空闲时可按需做 `fsck`）。
