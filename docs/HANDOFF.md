# Pocket AIS (RK3562) 实机验收交接单 — BaseOS Run #330（FluxOS 品牌统一、极简纯色 Bootlogo、霍尔扳机测试与数字模式）

> **角色分工**：本交接单由 `Gemini-Web` 生成，面向 `Antigravity` 在 **Pocket AIS (RK3562)** 真机上执行 **BaseOS `main` Run #330** 的 A/B OTA 升级与实机验收。所有编译与 CI 均已由 `Gemini-Web` 在 GitHub Actions 完成并通过，**请勿在本地修改源码或重新编译 FluxUI / BaseOS**。验收完成后请将实测数据与结论填回本文件底部 **§4** 并提交到本分支。

---

## 0. 本次合流构建与基线信息

| 项目 | 详情 |
|---|---|
| **日期** | `2026-12-27` |
| **目标设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562，`1024×768` 4:3 IPS） |
| **BaseOS CI Run** | [BaseOS `main` Run #330](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/52073769743)（Run ID `52073769743`） |
| **BaseOS Commit** | `472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a`（[BaseOS PR #101](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/101) squash 合并） |
| **内置 FluxOS (FluxUI)** | `135a44d5869427716418b415d3d54b9d6a8f8ed5`（[FluxUI PR #119](https://github.com/dengzhan007/FluxUI/pull/119) squash 合并，[CI Run #605](https://github.com/dengzhan007/FluxUI/actions/runs/52073245029) 全绿） |
| **主要变更范围** | 1. 新版极简纯色 `FluxOS` 开机 logo（`520×220`，纯黑底 `#000000` + 白 `Flux` `#EEF3F9` + 天蓝 `OS` `#38BDF8`，无渐变、无左侧 F 图标、无分割线与 `POCKET AIS` 副标题）与 `usb_storage.bmp`（`560×340`）<br>2. 全链路用户可见 `FluxUI` / `BaseOS` 文案统一为 `FluxOS`（保留兼容路径 `/mnt/sdcard/.fluxui/`、`/opt/fluxui/bin/fluxui`、`BASEOS_*` 机器可读字段、`.aisupd` OTA）<br>3. 清理 `baseos-config` 与 `baseos-init` 遗留的多前端 `frontend_id` / `selector_key` 输出（对旧卡配置静默兼容）<br>4. FluxOS 设置 UI & Web UI 新增霍尔线性扳机实时测试弹窗（`ABS_Z` / `ABS_RZ`）与数字扳机速发模式开关（`trigger_digital`，25%/15% vs 线性 55%/35%），以及 `EmmcRomsHook` 弹窗内的 `/run/emmc-sys/usr` 只读桥接状态显示<br>5. 包含前序 PR #118（首帧后写入 `/run/boot-first-frame`）与 PR #100（`baseos-init` 延后服务兜底对齐） |

---

## 1. 安全红线（必须严格遵守）

1. **严禁写入内部 eMMC `/dev/mmcblk0`**：所有操作仅限 TF 卡 `/dev/mmcblk1`。升级前后及重启后必须采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat`，确认全部 `mmcblk0*` 节点写入次数（第 5 列）与写入扇区（第 7 列）严格为 **`0`**。
2. **禁止本地编译或改源码**：仅下载 GitHub Actions Run #330 产物进行实机部署与验证。
3. **保留用户既有 TF 卡数据与配置**：不要清除 `/mnt/sdcard/.fluxui/`、`/mnt/sdcard/Roms`、`/data/wifi-disabled` 等用户配置。

---

## 2. 验收步骤与清单（共 5 项）

### 验收项 1：A/B OTA 升级、槽位确认与 eMMC 零写入
- 等待 [BaseOS `main` Run #330](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/52073769743) 完成后，下载 `.aisupd` OTA 产物（`baseos-pocket-ais-update-330`）。
- 升级前记录 `baseos-update status` 与 `/sys/block/mmcblk0/stat`。
- 通过 `adb push` 推送 `.aisupd` 并执行 A/B 升级（预期 Slot `B` → Slot `A`），重启后确认：
  - `baseos-update status` 显示 `472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a` 且 `trial: none (committed)`。
  - `/etc/baseos-release` 包含 `PRETTY_NAME="FluxOS 0.1.0-rk3562-alpha (Pocket AIS)"` 且保留原有 `BASEOS_*` 键值。
  - `/sys/block/mmcblk0/stat` 与 `/proc/diskstats` 中 `mmcblk0*` 写入增量严格为 `0`。

### 验收项 2：新版极简纯色 `FluxOS` Bootlogo & USB Mass Storage 画面
- 检查 `p1`（`BASEOS_BOOT`）上的 `logo.bmp` 是否已更新为新版（注：若 `.aisupd` 仅更新 rootfs 槽位 A/B 未覆盖 `p1` 上的 `logo.bmp`，请记录该行为，并可从 Run #330 镜像/产物中核对 `logo.bmp` SHA-256 或按需同步到 `p1` 以便实机目视确认）。
- 冷启动时由用户目视确认开机 Logo：纯黑底居中放大纯色 `FluxOS`（白 `Flux` + 天蓝 `OS`，无渐变、无左侧图标/分割线/机型副标题）。
- 进入电源菜单 → **USB 存储模式**：
  - 确认屏幕显示 `FluxOS` 顶部标识与 `FLUXOS · TF CARD` 副标题；
  - 确认连接 PC 后 USB Mass Storage 设备厂商/产品字符串为 `Pocket AIS FluxOS` / `FluxOS-PocketAIS`。

### 验收项 3：霍尔线性扳机实时测试 & 数字扳机模式（掌机 UI + Web UI）
- 在掌机 **设置 → 控制（Controls）** 中：
  - 打开 **扳机测试（Trigger Test）** 弹窗，分别轻按/重按/松开 L2 与 R2 霍尔线性扳机，确认实时轴数值与进度条平滑响应并回弹归零。
  - 切换 **扳机模式（Trigger Mode）**（线性模拟 vs 数字速发），重启一次确认持久化生效。
- 浏览器或 `curl` 访问 Web UI（`http://<device-ip>:8080/api/system/hardware`）：
  - 确认 `GET /api/system/hardware` 返回 `trigger_digital` 字段，且 `POST` 切换后与掌机端设置同步。

### 验收项 4：eMMC 只读桥接状态、遗留配置清理与首帧启动对齐
- 在掌机打开 **eMMC ROMs Hook** 弹窗，确认显示 `/run/emmc-sys/usr` 只读桥接状态行。
- 执行 `baseos-config`（只读查询），确认不再输出已退役的 `frontend_id` / `selector_key`，且旧卡配置文件无报错。
- 采集至少 1 次稳态冷启动日志，检查 `/run/boot-first-frame` 是否已正常生成（对比 Run #322 的 `MISSING`），以及 `/mnt/sdcard/baseos-boot.log` 中 `Startup:` 时间戳是否不再等满 6 秒超时。

### 验收项 5：全链路 `FluxOS` 品牌统一与基础回归
- 抽查掌机设置菜单、Web UI（首页 / 主题色 / 开机动画页）、FTP 欢迎语等用户可见文案，确认统一显示 `FluxOS`（无残留 `FluxUI` / `BaseOS` 用户文案）。
- 确认原有 TF 卡游戏列表、快速进退游戏、ADB、SSH、Web 8080、`Back` 键切 eMMC 均正常无回归。

---

## 3. 验收汇报要求

请 `Antigravity` 完成上述 5 项验收后，直接在下方 **§4** 填入：
1. 实测总表（每项 `PASS` / `FAIL` + 关键实测数值）
2. 原始日志摘录（`baseos-update status`、`mmcblk0` 零写入证明、`/etc/baseos-release`、`/run/boot-first-frame` 与冷启动 `boot_timing`、`/api/system/hardware` 响应）
3. 用户实机目视与手感确认结论（bootlogo、USB 存储画面、霍尔扳机测试/数字模式、品牌文案）
4. 如发现任何问题或非阻塞跟进项，明确列出复现信息，推送到分支 `handoff/verify-baseos-run330`（本 PR）供 `Gemini-Web` 审阅。

---

## 4. Antigravity 实机验收结果（2026-12-27）

### 4.1 实测总表

| 验收项 | 结果 | 关键实测数值与说明 |
|---|---|---|
| **1. A/B OTA 升级、槽位确认与 eMMC 零写入** | **PASS** | Slot `B` (`c4d0c1ad`) → Slot `A` (`472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a`)，`trial: none (committed)`；升级前后及多次冷启后 `mmcblk0*` 写入次数/扇区严格为 `0`；`/etc/baseos-release` 含 `PRETTY_NAME="FluxOS 0.1.0-rk3562-alpha (AISLPC Pocket AIS)"`（较交接单 `(Pocket AIS)` 多出 `AISLPC ` 前缀），`BASEOS_*` 全保留 |
| **2. 新版极简纯色 `FluxOS` Bootlogo & USB 存储画面** | **FAIL（架构冲突/待拍板）** | `.aisupd` 未覆盖 `p1/logo.bmp`（旧 `1f6532bb...`），已备份至 `/mnt/sdcard/backup-bootlogo-run330/logo.bmp.bak` 并同步 Run #330 新版 `logo.bmp`（`520×220` 24-bit，`#000000`/`#EEF3F9`/`#38BDF8`，`1bc45229...`）至 `mmcblk1p1`。**Bootlogo 实机未显示**：`uboot/patches/0010-pocket-ais-fast-cold-boot.patch` 以 `#if 0` 屏蔽了 `rockchip_show_logo()`（`baseos.uboot_ts` 证实 logo 耗时 `0 ms`，`dmesg` 报 `drm-logo@00000000` 未保留内存）。**USB 存储画面正常**（`560×340` `c39fda3c...`，`• FluxOS` / `USB STORAGE` / `FLUXOS · TF CARD`）；**PC 端卷标显示为 `BASEOS-AIS`**（来源于 `mmcblk1p4` FAT32 `LABEL="BASEOS-AIS"`），ConfigFS `manufacturer="AISLPC"`、`product="Pocket AIS FluxOS"`、`serialnumber="FluxOS-PocketAIS"` |
| **3. 霍尔线性扳机实时测试 & 数字扳机模式** | **PASS** | `rk3562-joystick` `ABS=3f`（含 `ABS_Z`/`ABS_RZ`）；`GET /api/system/hardware` 返回 `trigger_digital: false`，`POST` 切换 `true` 并读回一致（已还原为 `false`）；用户实机确认扳机测试弹窗响应与模式切换/持久化正常 |
| **4. eMMC 只读桥接状态、遗留配置清理与首帧对齐** | **PASS** | `/run/emmc-bridge.state` = `ready:/run/emmc-boot/SYSTEM`，`/run/emmc-sys` 只读挂载正常；用户确认 `EmmcRomsHook` 弹窗正常；`baseos-config` 静默忽略 `frontend_id`/`selector_key` 且 `/run/baseos.conf` 无遗留键；关闭 BIOS 动画后稳态冷启 `/run/boot-first-frame` = **`2.70`**，`Startup:` 日志由 Run #322 的 `6.89–7.00s`（`MISSING`）降至 **`4.88–4.90s`**（总启动耗时 `2.00–2.04s`） |
| **5. 全链路 `FluxOS` 品牌统一与基础回归** | **PASS（含 3 处轻微残留）** | FTP `220 FluxOS FTP Server ready`；Web UI 标题 `FluxOS 管理台 · Pocket AIS`；Dropbear SSH 运行中；用户实机确认设置文案、游戏列表/进退、`Back` 键切 eMMC 全部正常无回归（轻微残留 `FluxUI` 见 §4.4） |

### 4.2 原始日志摘录

#### A. 升级前基线（Slot B）与升级后确认（Slot A）

```text
# 升级前
version: 0.1.0-rk3562-alpha (c4d0c1adee0f6d731901d82d134259b64f0dcfc9)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
/run/boot-first-frame: MISSING

# Run #330 .aisupd 校验
sha256: 624e33ae0507dd4ca488e1026e4b31f4901704d89ddfd43f9ac353850313d6e1 (114923520 bytes)
manifest: build=472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a, image-sha256=ccbe001bb7e0ced3a6b4748ebc52bae2a5c22049484e881331d3ba68c5f9c1f7

# 升级后
version: 0.1.0-rk3562-alpha (472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card
```

#### B. `/etc/baseos-release`

```text
PRETTY_NAME="FluxOS 0.1.0-rk3562-alpha (AISLPC Pocket AIS)"
BASEOS_VERSION=0.1.0-rk3562-alpha
BASEOS_BUILD=472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a
BASEOS_TARGET=pocket-ais
BASEOS_MODEL="AISLPC Pocket AIS"
BASEOS_MODEL_STRING=PocketAIS
BASEOS_SOC=rk3562
BASEOS_DTB=rk3562-ais.dtb
BASEOS_TF_DEVICE=/dev/mmcblk1
BASEOS_EMMC_DEVICE=/dev/mmcblk0
BASEOS_BOOTLOGO_WIDTH=1024
BASEOS_BOOTLOGO_HEIGHT=768
BASEOS_PANEL_ROTATION_CCW=0
BASEOS_WIFI=1
BASEOS_FAN=1
BASEOS_HDMI=0
BASEOS_UNIFIED_FLUXUI=1
```

#### C. 内部 eMMC `/dev/mmcblk0` 零写入证明

```text
# 升级前 /sys/block/mmcblk0/stat
    4220      112    57784      824        0        0        0        0        0     1207      824        0        0        0        0        0        0

# 升级后 /sys/block/mmcblk0/stat
    4274      132    60002      851        0        0        0        0        0     1204      851        0        0        0        0        0        0

# 全量实测及多次冷启后最终 /sys/block/mmcblk0/stat & /proc/diskstats
    5116      372   193958     1711        0        0        0        0        0     2697     1711        0        0        0        0        0        0
 179       0 mmcblk0 5116 372 193958 1711 0 0 0 0 0 2697 1711 0 0 0 0 0 0
 179       1 mmcblk0p1 36 0 2938 21 0 0 0 0 0 47 21 0 0 0 0 0 0
 179       2 mmcblk0p2 36 0 2938 21 0 0 0 0 0 47 21 0 0 0 0 0 0
 179       3 mmcblk0p3 4913 135 178992 1595 0 0 0 0 0 2544 1595 0 0 0 0 0 0
 179       4 mmcblk0p4 84 233 6060 49 0 0 0 0 0 97 49 0 0 0 0 0 0
 179       5 mmcblk0p5 33 4 2470 18 0 0 0 0 0 44 18 0 0 0 0 0 0
 179      64 mmcblk0boot1 5 0 488 2 0 0 0 0 0 7 2 0 0 0 0 0 0
 179      32 mmcblk0boot0 5 0 488 3 0 0 0 0 0 7 3 0 0 0 0 0 0
```

全部 `mmcblk0*` 节点第 5 列（写入次数）与第 7 列（写入扇区）增量严格为 **`0`**。

#### D. Bootlogo、U-Boot 时序与 USB 存储核查

```text
# p1 (mmcblk1p1) logo.bmp 同步前后（已备份至 /mnt/sdcard/backup-bootlogo-run330/logo.bmp.bak）
OLD: 1f6532bbedd7760fcf9ce4149f9a799b440f558951f397afac724945d1825c9b  logo.bmp (343254 bytes)
NEW: 1bc452298ce7729f23e67e6f521df742c3101a184655d8e710a0c5fe4a4bcdd9  logo.bmp (343254 bytes, 520x220 24-bit, #000000/#EEF3F9/#38BDF8)

# /usr/share/baseos/usb_storage.bmp
c39fda3c7999da4e29da64b723c41c60f6d142455723e0431755b73317170554  usb_storage.bmp (571254 bytes, 560x340 24-bit)

# /proc/cmdline（关键字段）
androidboot.fwver=...,uboot-698ce1a-di-12/25/2026
uboot.charge=v4-pmic,enabled:1,auto-exit:0,...,display:0,battery:1,lowpower:0,mode:0,return:0
baseos.uboot_ts=0,52,84,169,169,511,511,556,563

# dmesg（DRM loader memory）
[    1.028620] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-logo@00000000': base 0x0000000000000000, size 0 MiB
[    1.309136] rockchip-drm display-subsystem: failed to parse loader memory

# blkid
/dev/mmcblk1p4: LABEL="BASEOS-AIS" UUID="6B22-8131" TYPE="vfat"
/dev/mmcblk1p1: LABEL="BASEOS_BOOT" UUID="FA10-A0D9" TYPE="vfat"

# /usr/sbin/baseos-usb-storage
106:    echo "PRODUCT=Pocket AIS FluxOS"
178:  echo "FluxOS-PocketAIS" > "$GADGET/strings/0x409/serialnumber"
179:  echo "AISLPC" > "$GADGET/strings/0x409/manufacturer"
180:  echo "Pocket AIS FluxOS" > "$GADGET/strings/0x409/product"
```

#### E. `/run/boot-first-frame`、稳态冷启动日志与 `baseos-config`

```text
# /mnt/sdcard/baseos-boot.log 尾段（含 Run #322 基线 → OTA → 开/关 BIOS 动画对比）
6.89 Startup: 1.14 s before Linux, 0.86 s Linux to menu, 2.00 s total (FluxUI)
6.89 Startup: 1.15 s before Linux, 0.86 s Linux to menu, 2.00 s total (FluxUI)
6.93 Startup: 1.15 s before Linux, 0.90 s Linux to menu, 2.05 s total (FluxUI)
1.03 update: installing 0.1.0-rk3562-alpha (472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
38.01 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.90 update: update to 0.1.0-rk3562-alpha confirmed
7.00 Startup: 1.17 s before Linux, 0.98 s Linux to menu, 2.14 s total (FluxUI)   # 启用不可跳过 gba_1798303526 时首帧 7.19
0.86 update: trying 0.1.0-rk3562-alpha, start 1 of 3
7.79 Startup: 1.13 s before Linux, 1.76 s Linux to menu, 2.88 s total (FluxUI)
4.88 Startup: 1.12 s before Linux, 0.87 s Linux to menu, 2.00 s total (FluxUI)   # 关闭 BIOS 动画后稳态冷启
4.89 Startup: 1.15 s before Linux, 0.88 s Linux to menu, 2.02 s total (FluxUI)
4.90 Startup: 1.15 s before Linux, 0.89 s Linux to menu, 2.04 s total (FluxUI)

# 稳态冷启 /run/boot*（active_id: null）
boot-clock-handoff: 0.88 1.147 0.888 2.035
boot-frontend-exec: 0.88
boot-first-frame:   2.70

# /run/emmc-bridge.state & /run/baseos.conf
ready:/run/emmc-boot/SYSTEM
hostname=pocket-ais
mdns=true
headphone_pop_fix=false

# 模拟旧配置（含 frontend_id=es-de, selector_key=R1）测试 baseos-config
RC: 0
hostname=test-box
mdns=false
headphone_pop_fix=false
```

#### F. `/api/system/hardware` 与品牌检查

```text
GET http://127.0.0.1:8080/api/system/hardware
{"auto_load_state":true,"auto_save_state":true,"bgm_enabled":true,"bgm_volume":0,"brightness_pct":80,"cpu_freq_mhz":1008,"cpu_governor":"schedutil","dpad_debounce":"off","fast_forward_speed":4,"fast_resume":true,"gpu_freq_mhz":300,"gpu_governor":"simple_ondemand","led_boot_cycle_default_ms":4250,"led_boot_cycle_max_ms":4800,"led_boot_cycle_min_ms":3800,"led_boot_cycle_ms":4225,"led_brightness":4,"led_effect":"breath","led_enabled":true,"led_off_in_game":false,"perf_profile":"auto","platform_perf":{"gba":"balanced","psp":"performance"},"rewind_buffer_mb":48,"rewind_mode":"auto","sleep_timeout_secs":60,"trigger_digital":false}

POST {"trigger_digital":true} -> 读回 "trigger_digital":true
POST {"trigger_digital":false} -> 读回 "trigger_digital":false

FTP: 220 FluxOS FTP Server ready
Web UI <title>: FluxOS 管理台 · Pocket AIS
rk3562-joystick: B: ABS=3f (含 ABS_Z / ABS_RZ)
```

### 4.3 用户实机目视与手感确认结论

- 用户反馈原话：「我关了bios动画，没看到bootlogo，存储模式设备名称是BASEOS-AIS，其他正常」。
- 即：霍尔扳机测试与数字模式切换/持久化、`EmmcRomsHook` 弹窗只读桥接状态、USB 存储屏幕画面、掌机设置 `FluxOS` 品牌文案、TF 卡游戏列表与进退游戏、`Back` 键切 eMMC 均通过实机验证。

### 4.4 发现问题与非阻塞跟进项（供 `Gemini-Web` 拍板）

1. **【阻塞验收项 2】冷启动未显示新版 `logo.bmp`**：
   - 根因：`uboot/patches/0010-pocket-ais-fast-cold-boot.patch` 中 `#if 0` 主动屏蔽了 `rockchip_show_logo()`（节省 ~648 ms 冷启耗时），导致即便 `p1/logo.bmp` 已更新为 Run #330 新版，正常冷启也完全不会渲染（`baseos.uboot_ts` `169→169`）。
   - 需拍板：是否移除 `#if 0` 恢复 U-Boot `logo.bmp` 显示（接受 +~648 ms 冷启），还是维持 `2.0s` 极速冷启并修订文档/验收口径（仅在 Linux 早期或充电界面使用）。
2. **【品牌口径差异】USB 存储 PC 端显示名称为 `BASEOS-AIS`**：
   - 根因：`mmcblk1p4` FAT32 卷标为 `BASEOS-AIS`，Windows 资源管理器显示的是分区卷标而非 ConfigFS `product` 字符串（且 `emmc-rocknix-autostart.sh`、`baseos-emmc-roms-hook`、`frontend-session` 均强依赖 `LABEL=BASEOS-AIS`）。
   - 需拍板：是否保留 `BASEOS-AIS` 卷标作为兼容标识并更新文档说明，或规划同步迁移卷标与匹配逻辑。
3. **【非阻塞】3 处轻微残留 `FluxUI` 与 2 处文档/字符串细微差异**：
   - `/tmp/fluxui-smb/smb.conf` 运行时配置：`server string = FluxUI Pocket AIS`、`[FluxUI]`、`comment = FluxUI ROMs`、`comment = FluxUI Saves`。
   - Web UI 云存档输入框（HTML 第 548 行）：`placeholder="FluxUI/Saves"`。
   - `overlay/usr/sbin/frontend-session`（第 243/246 行）：`Startup:` 日志末尾仍输出 `(FluxUI)`。
   - `/etc/baseos-release` 实际为 `PRETTY_NAME="FluxOS 0.1.0-rk3562-alpha (AISLPC Pocket AIS)"`（交接单描述为 `(Pocket AIS)`）。
   - `overlay/usr/sbin/baseos-usb-storage` 中实际为 `manufacturer="AISLPC"`、`product="Pocket AIS FluxOS"`、`serialnumber="FluxOS-PocketAIS"`（交接单描述将厂商/产品写为 `Pocket AIS FluxOS` / `FluxOS-PocketAIS`）。
4. **【非阻塞】`.aisupd` OTA 不覆盖 `p1/logo.bmp`**：
   - `.aisupd` 仅更新 rootfs 槽位 A/B；本次已手动备份旧图并同步 `p1/logo.bmp`。若后续希望 OTA 自动带新 Bootlogo，需评估是否由更新器同步更新 `p1`。
