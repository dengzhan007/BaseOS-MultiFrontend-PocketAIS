# Pocket AIS 实机验收交接单（2027-01-01 · Run #691 · 原位 5 分区裸 `boot_fit` + RK3562 `dw_wdt` 看门狗）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。仅当极端情况需要人工长按复位时，记下电源灯颜色（红/绿）。
> - **本轮目标制品（直接下载，无需重编）**：
>   - **`FluxOS` 整机 Run #691**：`https://github.com/dengzhan007/FluxOS/actions/runs/53162031962`
>     - `FluxOS` `main @ 54b81ec5b1a599b4022375b040cf836bc5480dee`（PR #261：原位复用 128 MiB 引导窗口为 `p1` 64 MiB 静态只读 FAT32 + `p5` 32 MiB×2 裸 A/B `boot_fit`；U-Boot `0014-pocket-ais-boot-fit.patch`；`patch-dtb-overclock.py` 启用 `snps,dw-wdt`；`power-quiesce.sh` 重启前上膛 `/dev/watchdog0` + 3 行红灯真解）
>     - 需下载的 3 个制品：
>       1. `baseos-pocket-ais-update-691`（含 `boot.fit` 的 `.aisupd`）
>       2. `baseos-pocket-ais-uboot-boot-691`（含新 `rk3562-uboot-16m.bin` 与 `boot.fit`）
>       3. `baseos-pocket-ais-image-691`（用于宿主机切出精准 64 MiB `static-64m-boot.vfat`，保证 `p1` FAT32 BPB 与 64 MiB 分区边界严格一致）
>   - 注：若本交接单 PR 合入触发仅文档构建，仍直接下载 **Run #691**。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。刷写 U-Boot 与迁移 GPT 时目标设备必须严格锁定 `/dev/mmcblk1`。
2. 验收全程（升级前、刷 U-Boot 后、迁移 `boot_fit` 后、T2/T3 切槽后、终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. 禁止破坏用户 `/data/audio.conf`、`perf_profile="auto"`、已装 `.fxp` 及 `/mnt/sdcard/Roms`、`/mnt/sdcard/Saves`。

## 1. 下载 Run #691 制品并升入新根文件系统（旧 4 分区模式 `B → A`）

```bash
# 0. 确认 Run #691 已 success 后下载制品
gh run watch 53162031962 -R dengzhan007/FluxOS --exit-status
mkdir -p /tmp/run691-verify/{update,uboot,image}
gh run download 53162031962 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-691 -D /tmp/run691-verify/update
gh run download 53162031962 -R dengzhan007/FluxOS -n baseos-pocket-ais-uboot-boot-691 -D /tmp/run691-verify/uboot
gh run download 53162031962 -R dengzhan007/FluxOS -n baseos-pocket-ais-image-691 -D /tmp/run691-verify/image

# 从整卡镜像切出精确 64 MiB 静态 FAT32 p1（LBA 32768..163839 = 16M..80M）
unzip -o /tmp/run691-verify/image/baseos-pocket-ais-*.img.zip -d /tmp/run691-verify/image
IMG_FILE=$(ls /tmp/run691-verify/image/baseos-pocket-ais.img | head -n 1)
dd if="$IMG_FILE" of=/tmp/run691-verify/static-64m-boot.vfat bs=1M skip=16 count=64 status=none
ls -l /tmp/run691-verify/static-64m-boot.vfat  # 必须严格 67108864 bytes

# 1. 升级前记录 eMMC 写计数与当前槽位
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status && gptslot /dev/mmcblk1 geometry"

# 2. 推送并应用 Run #691 .aisupd（进入带新 gptslot/gptgrow/baseos-migrate-bootfit/power-quiesce.sh 的根文件系统）
AISUPD=$(ls /tmp/run691-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply"
adb wait-for-device
sleep 8
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
```

## 2. 刷写带 `pocket_bootfit` 的新 U-Boot 并执行原位无损迁移（T0）

```bash
# 1. 推送新 U-Boot、boot.fit 与 64 MiB 静态 boot.vfat 到 /tmp
adb push /tmp/run691-verify/uboot/rk3562-uboot-16m.bin /tmp/rk3562-uboot-16m.bin
adb push /tmp/run691-verify/uboot/boot.fit /tmp/boot.fit
adb push /tmp/run691-verify/static-64m-boot.vfat /tmp/static-64m-boot.vfat

# 2. 刷写 U-Boot 到 TF 卡 /dev/mmcblk1（seek=64，严禁触碰 mmcblk0）并做 SHA-256 回读校验
UBOOT_SHA=$(sha256sum /tmp/run691-verify/uboot/rk3562-uboot-16m.bin | awk '{print $1}')
UBOOT_BYTES=$(wc -c < /tmp/run691-verify/uboot/rk3562-uboot-16m.bin | tr -d ' ')
adb shell "dd if=/tmp/rk3562-uboot-16m.bin of=/dev/mmcblk1 bs=512 seek=64 conv=notrunc,fsync && sync && echo 3 > /proc/sys/vm/drop_caches 2>/dev/null || true"
adb shell "dd if=/dev/mmcblk1 bs=512 skip=64 count=$(( (UBOOT_BYTES + 511) / 512 )) 2>/dev/null | head -c $UBOOT_BYTES | sha256sum"
echo "EXPECTED_UBOOT_SHA=$UBOOT_SHA"

# 3. 确认 U-Boot SHA-256 一致后，执行原位无损迁移（写入 A/B 双槽 boot.fit + 64M p1 + 原子更新 GPT）
adb shell "baseos-migrate-bootfit /tmp/boot.fit /tmp/static-64m-boot.vfat"
adb shell "gptslot /dev/mmcblk1 geometry && cat /sys/block/mmcblk0/stat"

# 4. 重启进入裸 boot_fit + dw_wdt 引导的新系统
adb shell "baseos-reboot"
adb wait-for-device
sleep 8
adb shell "gptslot /dev/mmcblk1 geometry && baseos-update status && ls -la /mnt/sdcard/Roms /data/audio.conf && cat /sys/block/mmcblk0/stat"
```

- **T0 预期**：
  - 重启自动进入系统（由 U-Boot `pocket_bootfit` 直接裸读 `p5` FIT 启动，无需人工干预）。
  - `gptslot /dev/mmcblk1 geometry` 输出包含 `BOOT_FIT_BASE=163840`、`BOOT_FIT_SECTORS=65536`、`BOOT_FIT_ACTIVE_START` 与当前 `SLOT_ACTIVE` 对齐（A=`163840` / B=`229376`）。
  - 运行 `gptgrow /dev/mmcblk1` 返回退出码 `1`（幂等且不会误扩 `p5`）。
  - `/mnt/sdcard/Roms`、`/mnt/sdcard/Saves`、`/data/audio.conf`、已装 `.fxp` 完好无损。

## 3. T1 · RK3562 `dw_wdt` 硬件看门狗与红灯逻辑核验

```bash
adb shell "ls -la /dev/watchdog* && \
  cat /sys/class/watchdog/watchdog0/identity /sys/class/watchdog/watchdog0/timeout 2>/dev/null || true; \
  dmesg | grep -iE 'wdt|watchdog' | tail -n 10; \
  grep -nE 'battery_threshold|watchdog0' /usr/share/baseos/power-quiesce.sh"
```

- **T1 预期**：
  - `/dev/watchdog0` 存在，`dmesg` / `sysfs` 识别到 `dw_wdt`（`ffa60000.watchdog`），且不要手动向 `/dev/watchdog0` 写测试字节（避免在验收中途触发硬件复位）。
  - `power-quiesce.sh` 同时具备 `battery_threshold=0` 红灯解锁 3 行方案与仅重启路径触发 `/dev/watchdog0`（关机路径绝不触发）。

## 4. T2 & T3 · 5 分区裸 `boot_fit` 双向 OTA 压测（零 FAT32 `p1` 写入）

备份 `/data/update/history`，在 **5 分区 `boot_fit` 模式下** 连续执行 2 次真实 OTA 切槽（`当前槽 → 对侧槽 → 切回当前槽`）：
1. **T2（第一次切槽）**：临时移除 `/data/update/history` 中 Run #691 SHA 行，推送 Run #691 `.aisupd` 到 `/mnt/sdcard/` 并执行 `baseos-update apply`，记录 `APPLY_S`、`RECONNECT_S`、切槽前后 `gptslot /dev/mmcblk1 geometry`（确认 `SLOT_ACTIVE` 与 `BOOT_FIT_ACTIVE_START` 同步翻转）与 `baseos-update status`。
2. **T3（第二次切槽）**：同法再切回原槽位，记录 `APPLY_S`、`RECONNECT_S` 与翻转后几何信息。
3. **核验零 FAT32 写入日志**：检查 `/mnt/sdcard/baseos-boot.log` 中两次 OTA 日志，确认走的是 `boot_fit` 路径（`written and verified raw boot.fit` 或 `inactive boot_fit slot ... already matches ...; skipping raw write`），**全程不出现** `mount_boot_rw` / `uImage.lz4` 写入。

## 5. 收尾清理与终检

- 清理 `/mnt/sdcard/*.aisupd`、`/tmp/rk3562-uboot-16m.bin`、`/tmp/boot.fit`、`/tmp/static-64m-boot.vfat`、`/data/update/history.bak.*` 及宿主机 `/tmp/run691-verify`；
- 确认 `/data/update/history` 保留 Run #691 SHA、`perf_profile="auto"`、`/data/audio.conf`、`fxp/installed.json` 完好；
- 终检 `/sys/block/mmcblk0/stat` 第 5–8 列写计数严格为 **`0 0 0 0`**。

## 6. Antigravity 验收回执区（完成后请回填并提 PR 回传）

> **当前持球方**：**`Gemini-Web`**（已实机全项验收 **PASS**，回传验收并等待审阅合并）  
> **验收时间**：`2027-01-02 00:05–00:18 +08:00`  
> **目标 Run**：`dengzhan007/FluxOS` Run #691 (`53162031962`, `main @ 54b81ec5b1a599b4022375b040cf836bc5480dee`)

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升入 Run #691（旧 4 分区 `.aisupd`）& eMMC `0 0 0 0` | **PASS** | 升级前：`2c2703da`，`SLOT_ACTIVE=B (819200)`，`mmcblk0` 写计数 `0 0 0 0`；推送 `.aisupd`（`140257280 B`，SHA `8a4eff94...c78d9`）；`baseos-update apply` `APPLY_S=117.3s`, `RECONNECT_S=10.2s`；升入 `54b81ec5` 槽位 `A (294912)`、`trial: none (committed)`；`baseos-boot.log` 记录 `Startup: 2.17s before Linux, 1.18s Linux to menu, 3.35s total`；`mmcblk0/stat` 第 5–8 列 `0 0 0 0`。 |
| T0 · 刷写新 U-Boot + `baseos-migrate-bootfit` 原位无损迁移 & `gptgrow` 幂等 | **PASS** | 宿主机切出 `static-64m-boot.vfat`（`67108864 B`, `FAT32`, `totSec32=131072`, SHA `0d284fc6...d9f975`）；`rk3562-uboot-16m.bin`（`16744448 B`，含 `pocket_bootfit`/`boot_fit`，与镜像 `seek=64` 一致）写入 `/dev/mmcblk1 seek=64` 后回读 SHA-256 严格一致 `401045807808d16ca4acaebb5c6b7fcb27d1bf773ada19b82ed86cd06d0f31a6`；`baseos-migrate-bootfit` 校验双槽 `boot.fit`（`7780987 B`, FDT `d00dfeed`, SHA `b26c94ec...0300aa`）后写入 64 MiB `p1` 并原子迁移 GPT（`p1=32768/131072`, `p5=163840/65536`, `p2=294912/524288`, `p3=1343488/524288`, `p4=1867776/28508157`）；`gptgrow /dev/mmcblk1` 输出 `p4 already fills disk` 并返回 **`GPTGROW_RC=1`**；`baseos-reboot` 自动从裸 `boot_fit` 重启上线（`BOOT_FIT_BASE=163840`, `BOOT_FIT_SECTORS=65536`, `BOOT_FIT_ACTIVE_START=163840`, `SLOT_ACTIVE=A`, `Startup: 1.31s before Linux, 1.90s Linux to menu, 3.21s total`）；`Roms` (26 项)、`Saves` (22 项)、`/data/audio.conf` 完好，`mmcblk0` `0 0 0 0`。 |
| T1 · RK3562 `dw_wdt` (`/dev/watchdog0`) 生效 & 红灯代码核验 | **PASS** | `/dev/watchdog0`（`crw------- 245, 0`）与 `/dev/watchdog`（`10, 130`）就绪；`/sys/class/watchdog/watchdog0 -> ../../devices/platform/ffa60000.watchdog/watchdog/watchdog0`；`uevent` 确认为 `DRIVER=dw_wdt`、`OF_FULLNAME=/watchdog@ffa60000`、`OF_COMPATIBLE_0=snps,dw-wdt`、`status=okay`（注：5.10 内核未编 `CONFIG_WATCHDOG_SYSFS`，故无 `identity`/`timeout` 属性文件，未手写触发 `/dev/watchdog0`）；`power-quiesce.sh` 第 `112`/`259` 行写入 `battery_threshold=0` 解锁 `led-3562`，第 `122`/`264` 行仅在非 `poweroff-requested` 分支（重启路径）执行 `printf '1' > /dev/watchdog0`（关机路径绝不触发）。 |
| T2 · 5 分区裸 `boot_fit` 首次 OTA 切槽（同步翻 `p2`+`p5`，零 `p1` 写入） | **PASS** | `A → B`：`APPLY_S=113.3s`, `RECONNECT_S=10.1s`, `uptime=14.79s`；`SLOT_ACTIVE=B (819200)` 与 `BOOT_FIT_ACTIVE_START=229376`（`INACTIVE=163840`）同步翻转，`trial: none (committed)`；`baseos-boot.log`：`283.13 update: inactive boot_fit slot (LBA 229376) already matches b26c94ec17cf7e5f63363209a0a4130c7ae430a8ef4ada951f3f35dc590300aa; skipping raw write`，全程无 `mount_boot_rw`/`uImage.lz4`；`Startup: 1.29s before Linux, 2.51s Linux to menu, 3.79s total`；`mmcblk0` `0 0 0 0`。 |
| T3 · 5 分区裸 `boot_fit` 二次 OTA 切槽（切回原槽，零 `p1` 写入） | **PASS** | `B → A`：`APPLY_S=58.9s`, `RECONNECT_S=10.1s`, `uptime=14.81s`；`SLOT_ACTIVE=A (294912)` 与 `BOOT_FIT_ACTIVE_START=163840`（`INACTIVE=229376`）同步翻转，`trial: none (committed)`；`baseos-boot.log`：`80.91 update: inactive boot_fit slot (LBA 163840) already matches b26c94ec17cf7e5f63363209a0a4130c7ae430a8ef4ada951f3f35dc590300aa; skipping raw write`，全程无 `mount_boot_rw`/`uImage.lz4`；`Startup: 1.28s before Linux, 1.20s Linux to menu, 2.47s total`；`mmcblk0` `0 0 0 0`。 |
| 收尾清理与终检 eMMC `0 0 0 0` | **PASS** | 已删除设备端 `/mnt/sdcard/*.aisupd`、`/tmp/rk3562-uboot-16m.bin`、`/tmp/boot.fit`、`/tmp/static-64m-boot.vfat`、`/data/update/history.bak.*` 及宿主机 `%TEMP%\run691-verify`；`/data/update/history`（103 行）保留 `54b81ec5b1a599b4022375b040cf836bc5480dee`；`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml` 保留 `perf_profile = "auto"`；`/data/audio.conf`（`VOLUME=33 / VOLUME_SPK=33 / VOLUME_HP=72`）、`fxp/installed.json`（`3063 B`）、`Roms` (26)、`Saves` (22) 完好；终检 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 0 0 0`**（`4139 193 57804 772 0 0 0 0 0 1210 772 ...`）。 |

### 备注
- **无 `CONFIG_WATCHDOG_SYSFS`**：当前 5.10 内核未编译 `identity`/`timeout` sysfs 属性文件，但 `/dev/watchdog0` (`245:0`) 与 `platform/ffa60000.watchdog` (`dw_wdt`, `snps,dw-wdt`, `status=okay`) 均已实机生效；未向 `/dev/watchdog0` 写入测试字节，避免验收中途意外硬件复位。
- **日志细节**：T2/T3 后 `baseos-boot.log` 末尾呈现 `confirmed` → `Startup` → `trying ... start 1 of 3` 的微秒级刷盘先后顺序（无功能异常，`baseos-update status` 均正常显示 `trial: none (committed)`）。
