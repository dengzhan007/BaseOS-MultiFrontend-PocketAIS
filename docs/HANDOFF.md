# HANDOFF · Pocket AIS 实机验收交接（PR #41：冲刺 2 秒内冷启方案 A+B+C）

- **Active Owner**: `Antigravity`（等待 `main` 分支 CI **Run #206** 完成后拉取产物实机验证，回填第 4 节并开 PR 交回 `Gemini-Web`；**严禁自行合并 PR**）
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
- [ ] **拔线纯净冷启 5 次**：彻底关机 → 拔掉 USB-C 线 → 按电源键冷启至 FluxUI 主界面，连续测 5 次（每次开机后插线通过 `adb` 抓取 `/tmp/baseos-boot.log` 与 `/proc/cmdline`）。
- [ ] **关键指标核对**：
  - 记录 5 次总冷启耗时（`before Linux` + `Linux to menu` = `total`）及**中位数**（目标 **`< 2.00 s`**，对比上轮基线 `2.09 s`）。
  - 记录 `baseos.uboot_ts` 9 段时间戳，重点核对：
    - `bli → chg`（第 3→4 项）：预期由 `83 ms` 降至 `~10–15 ms`（验证 `0011` `fast_skip` 生效）
    - `chg → kern`（第 4→6 项）：验证 `7.38 MiB` `uImage.lz4` 的加载耗时
    - `fdt → decomp`（第 7→8 项）：验证 LZ4 解压耗时
    - U-Boot Proper 总耗时（第 9 项，上轮 `589 ms`）
    - `Linux to menu`（上轮 `0.92 s`，验证方案 A C-init 并行挂载 + 去子进程收益）

### 2.2 关机插线离线充电验证（必测 · U-Boot `0011` 回归红线）
- [ ] **关机态直接插 USB-C 充电（不按电源键）**：设备彻底关机后插入 USB-C 电源，确认**正常进入关机充电动画**，电池图标、充电进度/电量显示正常，不会误触发 `fast_skip` 直接开机。
- [ ] **充电动画中长按电源键开机**：在关机充电动画界面长按电源键，确认正常启动进入 FluxUI 主界面。
- [ ] **插线关机态按电源键开机**：保持 USB-C 插入，关机后按电源键开机，确认快速跳过充电检测直接开机（记录该场景下的 `baseos.uboot_ts`）。

### 2.3 Stage 4B 瘦身内核硬件功能回归（必测）
- [ ] **显示与 GPU**：MIPI-DSI 1024×768 显示、背光调节、Mali-G52 渲染与帧率正常。
- [ ] **输入与外设**：十字键/摇杆/肩键/功能键、RK817 音频输出与音量调节、RGB 摇杆灯（`baseos-ledd`）正常。
- [ ] **存储与网络**：`/data` 与 `/mnt/sdcard` 自动挂载正常（确认 `/run/sdcard-mounted` 存在）、Wi-Fi 连接正常（`aic8800` / `rk915` 模块加载正常）、USB ADB 与 UMS 存储模式切换正常。
- [ ] **游戏运行与存档**：启动任意游戏并正常退出，确认音频、画面、自动存档无异常。

### 2.4 应急双启动回归（可选）
- [ ] 开机按住 `Back` 键进入 eMMC 原厂系统正常；开机按住 `HOME` 键进入应急 UMS 正常。

## 3. 上轮实机验收基线（BaseOS #40 / Run #201，已全项 PASS）
- 6 次纯净启动耗时：`2.11 s` / `2.09 s` / `2.14 s` / `2.07 s` / `2.09 s` / `2.09 s`（中位数 **`2.09 s`**，`1.17 s` before Linux + `0.92 s` Linux to menu）
- `baseos.uboot_ts=0,51,84,167,167,535,535,582,589`（U-Boot Proper **`589 ms`**，其中 `bli→chg = 83 ms`、`chg→kern = 368 ms`、`fdt→decomp = 47 ms`）
- `FluxUI` #84（主界面/游戏内电源菜单无 `START` 闪现、直接退出不闪回主界面）及软休眠均已 PASS。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署方式 & 测试包 / Commit**：
  - 方式 A（`.aisupd` + TF 卡 U-Boot）/ 方式 B（全量镜像）：
  - Run #206 产物 SHA256、`BASEOS_BUILD`、当前激活槽位（A/B）：
  - 确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 2 秒内纯净冷启实测（5 次拔线冷启）**：[ ] PASS（中位数 < 2.00 s） / [ ] 未达标（请附明细）
  - 5 次明细（`before Linux` + `Linux to menu` = `total`）：
    1.
    2.
    3.
    4.
    5.
  - 中位数：
  - `baseos.uboot_ts` / `uboot_abs_bi` / `uboot_kdtb_ts`：
- **2.2 关机插线离线充电回归**：[ ] PASS / [ ] FAIL
  - 关机插线充电动画：
  - 充电中长按电源键开机：
  - 插线按电源键冷启（附 `baseos.uboot_ts`）：
- **2.3 Stage 4B 内核硬件回归（显示/GPU/音频/手柄/LED/Wi-Fi/ADB/UMS/游戏）**：[ ] PASS / [ ] FAIL（备注：）
- **2.4 应急双启动（可选）**：[ ] PASS / [ ] SKIP / [ ] FAIL
- **发现的问题 / 日志摘要**：
