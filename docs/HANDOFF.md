# HANDOFF · Pocket AIS 实机验收交接（PR #41：冲刺 2 秒内冷启方案 A+B+C）

- **Active Owner**: `Gemini-Web`（PR #41 方案 A+B+C 已在 Run #208 实机验收完毕并开 PR 交回；发现 U-Boot `0011` 两个 RK817 寄存器 Bug 导致 2.2 FAIL，且拔线冷启中位数未达 `< 2.00 s`；**未合并 PR**）
- **基线版本**：
  - `BaseOS-MultiFrontend-PocketAIS` `main` @ `d6bff922`（已合入 #41 方案 A+B+C）：
    - **方案 A（Userspace）**：`baseos-init.c` 纯 C 内联 `baseos-config --defer-shadow`、并行拉起 `baseos-udevd --daemon` 与 `/data` + `/mnt/sdcard` 挂载并写 `/run/sdcard-mounted` 标记；`boot-log.sh` 与 `frontend-session` 消除冗余 `mountpoint` 和 `$(seconds)` 子进程 fork
    - **方案 B（U-Boot + FAT32）**：`0011-pocket-ais-fast-charge-skip.patch` 在拔线冷启（`PMIC_SYS_STS 0xF0 bit1==0`）或电源键主动开机（`RK817_ON_SOURCE 0xAE bit7==1 && bit6==0`）时跳过 `fg_rk817` 探测与 `fuel_gauge_update_get_soc()`（预计省 ~65–70 ms），保留关机插线离线充电完整路径；`build-image.sh` 将 `/boot` 改为 4 KiB 簇（`mkfs.vfat -F 32 -s 8`）
    - **方案 C（Kernel Stage 4B 瘦身）**：`pocket-ais-slim.fragment` 裁剪 `LOGO`、`KVM/VIRTUALIZATION`、`AUDIT`、LSM、`HIBERNATION/KEXEC`、`VIRTIO`、`BLK_DEV_RAM/NBD/SR`、`SND_USB/OSS/SEQ`、`EXT2/3` 及未使用外设，`Image` 降至 `17,027,584 B`（`16.24 MiB`），`uImage.lz4` 降至 `7,733,529 B`（`7.38 MiB`，较原厂 `36.48 MiB` 缩减 55.48%）
  - `FluxUI` `main` @ `7bfe8ac8`（#84 已在 Run #201 实机 PASS）
- **目标 CI 产物（`main` @ `d6bff922`）**：
  - `Build Pocket AIS (RK3562)` **Run #206**（`51614442963`）：
    - `baseos-pocket-ais-update-206`（`.aisupd` A/B 升级包，含新 `baseos-init` / 脚本 / Stage 4B 内核与 Wi-Fi `.ko`）
    - `baseos-pocket-ais-uboot-boot-206`（含新 `rk3562-uboot-16m.bin`、`uImage.lz4`、`*.ko`）
    - `baseos-pocket-ais-image-206`（全量 TF 卡镜像，额外包含 4 KiB FAT32 `/boot`）
  - 独立验证参考：`U-Boot & SPL` **Run #89**（`51614442935`）、`Slim Kernel` **Run #15**（`51614443119`）
- **Safety Boundary**：**严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作（所有 `dd` / 刷写仅限 TF 卡 `/dev/mmcblk1`）；禁止直推 `main`；未经用户明确确认禁止合并 PR。**

## 1. 部署方式（本次需同时更新 `.aisupd` 与 U-Boot）

> 本次改动同时涉及 U-Boot（`0011` 补丁）、内核（Stage 4B）和用户态（`baseos-init`）。仅升级 `.aisupd` 不会更新 TF 卡前 16 MiB 的 U-Boot 扇区，因此请按以下二选一部署：

- **方式 A（推荐，保数据无损验证 A + B(U-Boot) + C）**：
  1. 下载 Run #206 的 `baseos-pocket-ais-update-206`（`.aisupd`），推送并执行 A/B 升级与确认。
  2. 下载 Run #206 的 `baseos-pocket-ais-uboot-boot-206` 中的 `rk3562-uboot-16m.bin`，确认目标设备为 TF 卡 **`/dev/mmcblk1`**（**绝不能是 `/dev/mmcblk0`**）后按既有流程刷写前 16 MiB U-Boot 区域并 `sync`。
  3. 备注：方式 A 保留原 `/boot` FAT32 簇大小；若想同时测 4 KiB 簇加速，可选方式 B。
- **方式 B（全量镜像，完整验证 A + B(U-Boot + 4 KiB FAT32) + C）**：
  - 使用 Run #206 的 `baseos-pocket-ais-image-206` 全量写入测试 TF 卡。
- **部署后版本确认**：
  ```sh
  adb shell 'cat /etc/baseos-release; cat /proc/cmdline; uname -a'
  ```
  确认 `BASEOS_BUILD=d6bff922f357b48a355d48604e3010f1df668837` 且 `uImage.lz4` 尺寸为 `7,733,529` 字节。

## 2. 核心验收清单

### 2.1 2 秒内纯净冷启实测（必测 · 核心目标）
- [x] **拔线纯净冷启 5 次**：彻底关机 → 拔掉 USB-C 线 → 按电源键冷启至 FluxUI 主界面，连续测 5 次（每次开机后插线通过 `adb` 抓取 `/tmp/baseos-boot.log` 与 `/proc/cmdline`）。
- [x] **关键指标核对**：
  - 记录 5 次总冷启耗时（`before Linux` + `Linux to menu` = `total`）及**中位数**（目标 **`< 2.00 s`**，对比上轮基线 `2.09 s`）。
  - 记录 `baseos.uboot_ts` 9 段时间戳，重点核对：
    - `bli → chg`（第 3→4 项）：预期由 `83 ms` 降至 `~10–15 ms`（验证 `0011` `fast_skip` 生效）
    - `chg → kern`（第 4→6 项）：验证 `7.38 MiB` `uImage.lz4` 的加载耗时
    - `fdt → decomp`（第 7→8 项）：验证 LZ4 解压耗时
    - U-Boot Proper 总耗时（第 9 项，上轮 `589 ms`）
    - `Linux to menu`（上轮 `0.92 s`，验证方案 A C-init 并行挂载 + 去子进程收益）

### 2.2 关机插线离线充电验证（必测 · U-Boot `0011` 回归红线）
- [x] **关机态直接插 USB-C 充电（不按电源键）**：实测**FAIL**——插入 USB-C 后误触发 `fast_skip` 直接开机进入 FluxUI，未进入充电动画（已实机读取 RK817 寄存器定位根因）。
- [ ] **充电动画中长按电源键开机**：因未进入充电动画无法测试（BLOCKED）。
- [ ] **插线关机态按电源键开机**：因关机插线直接开机无法测试（BLOCKED；仅记录到重启动/插线冷启两笔 `baseos.uboot_ts`）。

### 2.3 Stage 4B 瘦身内核硬件功能回归（必测）
- [x] **显示与 GPU**：MIPI-DSI 1024×768 显示、背光调节、Mali-G52 渲染与帧率正常。
- [x] **输入与外设**：十字键/摇杆/肩键/功能键、RK817 音频输出与音量调节、RGB 摇杆灯（`baseos-ledd`）正常。
- [x] **存储与网络**：`/data` 与 `/mnt/sdcard` 自动挂载正常（确认 `/run/sdcard-mounted` 存在）、Wi-Fi 连接正常（`aic8800` / `rk915` 模块加载正常）、USB ADB 与 UMS 存储模式切换正常。
- [x] **游戏运行与存档**：启动任意游戏并正常退出，确认音频、画面、自动存档无异常。

### 2.4 应急双启动回归（可选）
- [ ] 开机按住 `Back` 键进入 eMMC 原厂系统正常；开机按住 `HOME` 键进入应急 UMS 正常。

## 3. 上轮实机验收基线（BaseOS #40 / Run #201，已全项 PASS）
- 6 次纯净启动耗时：`2.11 s` / `2.09 s` / `2.14 s` / `2.07 s` / `2.09 s` / `2.09 s`（中位数 **`2.09 s`**，`1.17 s` before Linux + `0.92 s` Linux to menu）
- `baseos.uboot_ts=0,51,84,167,167,535,535,582,589`（U-Boot Proper **`589 ms`**，其中 `bli→chg = 83 ms`、`chg→kern = 368 ms`、`fdt→decomp = 47 ms`）
- `FluxUI` #84（主界面/游戏内电源菜单无 `START` 闪现、直接退出不闪回主界面）及软休眠均已 PASS。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署方式 & 测试包 / Commit**：
  - 方式 A（保数据无损升级）：同时更新 `.aisupd` A/B 升级包 + TF 卡 `/dev/mmcblk1p1/uImage.lz4` + TF 卡 `/dev/mmcblk1` 扇区 `64..32767`（`rk3562-uboot-16m.bin`）；原 U-Boot 与 `uImage.lz4` 已备份至 `/mnt/sdcard/backup-uboot-pr41/`（`uboot-before-pr41.bin`、`uImage.lz4.before-pr41`）。
  - 说明：原 Run #206（`51614442963`）因 PR #42 合入 `main` 被取消，本次使用接替的最新 `main` 构建 **`Build Pocket AIS (RK3562)` Run #208**（`51614801608`，`main` @ `0e9acd61944c643c3b42f510a33bd9853645c348`）。
  - Run #208 产物校验与回读一致：
    - `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,780,160 B`，SHA256 `9d4ccb97875d88ed0f4def4e2847d4d6e7911f707d1c82059c9df696b750e73c`）
    - `rk3562-uboot-16m.bin`（`16,744,448 B`，SHA256 `3e39f8e32e8fc276fd474c6fce1ac853a0888a9f5da2334619a2edc234a71ecf`，写入 `/dev/mmcblk1` 回读一致）
    - `uImage.lz4`（`7,733,530 B`，SHA256 `23b39d02b2054aad1d919ef4cb25f07ae95294543967f1eb28a9b34b4f3ab556`，写入 `/dev/mmcblk1p1` 回读一致）
  - 槽位与版本：`slot B` → **`slot A`**（`active LBA 294912, inactive LBA 819200, 524288 sectors`），`trial: none (committed)`，`BASEOS_BUILD=0e9acd61944c643c3b42f510a33bd9853645c348`，内核 `Linux pocket-ais 5.10.226 #1 SMP Thu Dec 24 15:29:42 UTC 2026 aarch64 Linux`。
  - 确认零写入 `/dev/mmcblk0`：[x] 是
- **2.1 2 秒内纯净冷启实测（5 次拔线冷启）**：[ ] PASS（中位数 < 2.00 s） / [x] 未达标（请附明细）
  - 5 次拔线纯净冷启明细（来自 `/mnt/sdcard/baseos-boot.log`，`before Linux` + `Linux to menu` = `total`）：
    1. `1.27 s` + `1.57 s` = **`2.84 s`**（第 1 次 `Linux to menu` 离群毛刺，类似上轮曾出现的 `1.55 s`）
    2. `1.24 s` + `0.90 s` = **`2.14 s`**
    3. `1.24 s` + `0.92 s` = **`2.16 s`**
    4. `1.18 s` + `0.90 s` = **`2.08 s`**
    5. `1.17 s` + `0.87 s` = **`2.05 s`**
  - 中位数：5 次拔线冷启总耗时中位数 **`2.14 s`**（`before Linux` 中位数 `1.24 s` + `Linux to menu` 中位数 `0.90 s`；剔除第 1 次毛刺后 4 次中位数 **`2.11 s`**；未突破 `< 2.00 s`）。
  - 对比插线启动样本（同轮 Run #208，供上游对照分析）：
    - 升级确认重启（#0，USB 插线，`f0=0xc0, f5=0x80`）：`1.10 s` + `0.95 s` = **`2.04 s`**，`baseos.uboot_ts=0,51,83,107,107,460,460,505,513`（U-Boot Proper **`513 ms`**，较上轮 `589 ms` 省 **`76 ms`**；`bli→chg = 24 ms`、`chg→kern = 353 ms`、`fdt→decomp = 45 ms`）
    - 关机插 USB-C 误直启（#6，`f0=0xc0, f5=0x40`）：`1.11 s` + `0.90 s` = **`2.00 s`**，`baseos.uboot_ts=0,51,84,107,107,470,470,515,522`（U-Boot Proper **`522 ms`**，较上轮省 **`67 ms`**；`bli→chg = 23 ms`、`chg→kern = 363 ms`、`fdt→decomp = 45 ms`）
  - `uboot_abs_bi` / `uboot_kdtb_ts`：`baseos.uboot_abs_bi=436`、`baseos.uboot_kdtb_ts=39,12`（两次插线样本完全一致）。
  - **关键观察**：`0011` + Stage 4B + 方案 A 均产生了明确收益（`bli→chg` 从 `83 ms` 降至 **`23–24 ms`**、`Linux to menu` 中位数从 `0.92 s` 降至 **`0.90 s`**、最佳 **`0.87 s`**，插线启动已贴近 **`2.00 s`**）；但**拔线冷启**下 `before Linux` 为 `1.17–1.27 s`，比插线启动（`1.10–1.11 s`）多出 ~70–160 ms（疑似无外接供电时 PMIC/DDR/SD 卡冷上电建立耗时差异，或 `baseos-boot.log` 首拍锚点波动）。另：本次方式 A 未刷 4 KiB FAT32 `/boot`。
- **2.2 关机插线离线充电回归**：[ ] PASS / [x] FAIL
  - 关机插线充电动画：**FAIL**——彻底关机后不按电源键直接插入 USB-C，**直接开机进入 FluxUI 主界面**，未进入关机充电动画；`/proc/cmdline` 实录 `uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:49159,display:-19`（`49159 = 0xC007`）。
  - 充电中长按电源键开机：**BLOCKED**（未进入充电动画，无法测试）。
  - 插线按电源键冷启：**BLOCKED**（关机插线即直接开机，无法独立测试）；参考升级重启（`f0=0xc0, f5=0x80`）`baseos.uboot_ts=0,51,83,107,107,460,460,505,513` 与插线冷启（`f0=0xc0, f5=0x40`）`baseos.uboot_ts=0,51,84,107,107,470,470,515,522`。
- **2.3 Stage 4B 内核硬件回归（显示/GPU/音频/手柄/LED/Wi-Fi/ADB/UMS/游戏）**：[x] PASS / [ ] FAIL（备注：用户实机确认「其他正常」；自动化核验全部通过——`ARM / Mali-G52` OpenGL ES 3.2、`/dev/dri/card0`+`/dev/fb0`+背光 `204/255`、`rockchip-rk817` 声卡、`evdev=3`、`/run/baseos-led.sock`、`/run/sdcard-mounted`、`aic8800_bsp`+`aic8800_fdrv` `Not tainted`、`wlan0` `192.168.10.110/24`、电池 `100% Full 4253 mV` `usb/online=1`。）
- **2.4 应急双启动（可选）**：[ ] PASS / [x] SKIP / [ ] FAIL
- **发现的问题 / 日志摘要**：
  1. **【阻断缺陷 · U-Boot `0011` 两个 RK817 寄存器 Bug】** 实机通过 `/sys/kernel/debug/regmap/0-0020/registers` 读取验证：
     - 电源键重启插线态：`f0: c0`、`f5: 80`、`ae: 07`
     - 关机插 USB-C 直启态：`f0: c0`、`f5: 40`、`ae: 07`
     - **Bug 1**：RK817 `PMIC_SYS_STS (0xF0)` 的 `PLUG_IN_STS` 是 **bit6 (`0x40`)**，不是 bit1（`0x02` 为保留位恒为 `0`），导致 `!(sys_sts & 0x02)` 恒为真，离线充电被永久跳过。
     - **Bug 2**：RK817 的 `ON_SOURCE` 寄存器地址是 **`0xF5`**（`bit7=ON_PWRON`, `bit6=ON_PLUG_IN`），`0xAE` 实际是 `TS_ADC_K`。
     - **建议修复（`uboot/patches/0011-pocket-ais-fast-charge-skip.patch`）**：
       ```c
       int sys_sts = pmic_reg_read(priv->pmic, 0xf0);
       int on_src = pmic_reg_read(priv->pmic, 0xf5);
       bool unplugged = (sys_sts >= 0) && !(sys_sts & 0x40);
       bool pwron_boot = (on_src >= 0) && (on_src & 0x80) && !(on_src & 0x40);
       ```
       修复后：`f0=0xc0, f5=0x40`（关机插线）会正常进入充电动画；拔线冷启与插线按电源键冷启（`f5=0x80`）仍保留 `fast_skip` 加速（`bli→chg ~23 ms`）。
  2. **冷启耗时摘要**：`/tmp/fluxui.log` 无崩溃或错误（仅离网初期 SNTP 跳过，随后 `wlan0` 正常连上）。当前设备保留在 Run #208 `slot A`（`0e9acd61`），回滚备份完好位于 `/mnt/sdcard/backup-uboot-pr41/`。
