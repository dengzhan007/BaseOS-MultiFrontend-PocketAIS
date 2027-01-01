# Pocket AIS 联合复验交接单（2027-01-01 · Run #682 · R3 红灯真二分 + 免覆写 `uImage.lz4` + `melondsds` 60 帧闭环）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。仅当 OTA 切槽复现黑屏卡死需要长按复位时，请务必记下**卡死瞬间电源灯是「红灯亮」还是「绿灯亮」**。
> - **本轮目标制品（`success`，直接下载，无需重编，无需重刷 U-Boot / DTB，无需重装 `.fxp`）**：
>   - **`FluxOS` 整机 Run #682（`success`）**：`https://github.com/dengzhan007/FluxOS/actions/runs/53151171909`
>     - `FluxOS` `main @ 2c2703da599fcb47af58e233d3ca62893131ce21`（PR #257：`power-quiesce.sh` 在 `reboot -f` 前写 `/sys/devices/platform/power-leds/battery_threshold=101` + `sleep 0.6` 由 `led-3562` 主动点亮红灯/熄绿灯；`baseos-update` 新增只读 `uimage_matches_installed()`，内核 SHA-256 一致时跳过 `/dev/mmcblk1p1` RW 挂载与 7.3 MiB 覆写）
>     - `FluxUI` `main @ 94c4774349ff06e4d4060d1ecb716fbed3c2db80`（PR #216）
>     - 关键制品：`baseos-pocket-ais-update-682`（`.aisupd`）
>   - 注：若本交接单 PR 合入触发仅文档构建，仍直接下载 **Run #682**。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（升级前、入 Run #682 后、T1/T2 切槽后、T3 跑完后、终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. 禁止破坏用户 `/data/audio.conf`、`perf_profile="auto"` 及已装 `.fxp`。

## 1. 先刷入 Run #682（`A → B`，注：此步仍在旧 Run #675 槽位执行）

```bash
# 1. 下载 Run #682 升级包
mkdir -p /tmp/run682-verify/update
gh run download 53151171909 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-682 -D /tmp/run682-verify/update

# 2. 升级前记录 eMMC 写计数与当前槽位（预期 slot: A, e2b17092）
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 推送并应用 Run #682 .aisupd（A -> B，切入 PR #257 新代码）
AISUPD=$(ls /tmp/run682-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
adb wait-for-device
sleep 8
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
```

> 注：本步由旧 Run #675（`e2b17092`）执行，若触发旧版黑屏，手动长按复位后将直接进入新 `slot: B (2c2703da)`，继续执行第 2 节正式复验。

## 2. 自动化联合验收矩阵（T0–T3）

### T0 · `battery_threshold=101` 硬件红灯有效性前置实测（杜绝 NO-OP）
进入 **`slot: B`（`2c2703da`）** 后，先用 1 条命令验证 `led-3562` 是否真的响应 `battery_threshold=101` 切红灯，并在 1 秒后还原为 `20`：
```bash
adb shell "cat /sys/devices/platform/power-leds/battery_threshold; \
  echo 101 > /sys/devices/platform/power-leds/battery_threshold; \
  sleep 0.7; \
  echo -n 'AFTER_101: red='; cat /sys/class/leds/red/brightness; \
  echo -n 'AFTER_101: green='; cat /sys/class/leds/green/brightness; \
  echo 20 > /sys/devices/platform/power-leds/battery_threshold; \
  sleep 0.7; \
  echo -n 'RESTORED_20: red='; cat /sys/class/leds/red/brightness; \
  echo -n 'RESTORED_20: green='; cat /sys/class/leds/green/brightness"
```
- **预期**：`AFTER_101` 时 `red != 0`、`green == 0`（确认硬件红灯真实受控），`RESTORED_20` 恢复 `red == 0`、`green != 0`。

### T1 & T2 · 新系统（Run #682 `2c2703da`）双向 OTA 自动重启压测
备份 `/data/update/history`，连续执行 2 次全由新 PR #257 代码驱动的真实 OTA 切槽：
1. **T1（`B → A`）**：临时移除 `/data/update/history` 中 Run #682 对应 SHA 行，重新推送 `.aisupd` 执行 `baseos-update apply`，记录 `APPLY_S`、`RECONNECT_S` 及切槽后 `baseos-update status`（预期 `slot: A (2c2703da)`、`trial: none (committed)`）。
2. **T2（`A → B`）**：同法执行第二次 `baseos-update apply`，记录 `APPLY_S`、`RECONNECT_S` 及切槽后 `baseos-update status`（预期 `slot: B (2c2703da)`、`trial: none (committed)`）。
3. **核验免覆写 `uImage.lz4` 日志**：检查 `tail -n 40 /data/update/log`，确认出现 `already matches ...; skipping boot partition write`。
4. **若 T1 或 T2 任意一次复现黑屏挂死（T0 已确认红灯受控前提下）**：
   - **红灯亮（红亮绿灭）** → **100% 锁定 Linux `device_shutdown()` / `sys_reboot()` 挂死**；
   - **绿灯亮（红灭绿亮）** → **100% 锁定 Linux 已完成复位，U-Boot `pocket_ais_early_power_led_on()` 已执行，卡在 U-Boot 或 Linux 早期 `rootwait`**。

### T3 · `melondsds_libretro.so` 有效 Nintendo Logo CRC16（`0xCF56`）开源自制 `.nds` 60 帧出帧补测
- 优先检查 `/mnt/sdcard/Roms/NDS/`（或 `/mnt/sdcard/ROMS/NDS/`）是否已有可用 `.nds` ROM；若无，则在宿主机下载一份标准开源/公版自制 `.nds`（具有有效 Nintendo Logo CRC16 `0xCF56`，例如 devkitPro/libnds 示例或开源自制 NDS 测试 ROM）推送到 `/tmp/test_homebrew.nds`。
- 使用 `/mnt/sdcard/Cores/melondsds_libretro.so` 通过 `flux-libretro`（或 RetroArch headless/60 帧）试跑 60 帧，记录输出分辨率、非黑像素数 / 实际画面出帧、退出码与 `dmesg`（预期 `EXIT=0`、`no-segfault`、真实出帧）。
- 测试完成后删除 `/tmp/test_homebrew.nds`，不污染用户 ROM 目录。

## 3. 收尾清理与终检

- 清理 `/mnt/sdcard/*.aisupd`、临时备份文件与宿主机 `/tmp/run682-verify`；
- 确认 `/data/update/history` 保留 Run #682 SHA、`perf_profile="auto"`、`/data/audio.conf` 完好；
- 终检 `/sys/block/mmcblk0/stat` 第 5–8 列写计数严格为 **`0 0 0 0`**。

## 4. Antigravity 验收回执区（完成后请回填并提 PR 回传）

> **当前持球方**：**`Antigravity`**（待实机执行 Run #682 联合复验并回填下方回执表）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升入 Run #682 (`A → B`, 旧槽触发) & eMMC `0 0 0 0` | _待填_ | _升级前/后槽位、`2c2703da`、`mmcblk0/stat`_ |
| T0 · `battery_threshold=101` 红灯可控核验 | _待填_ | _`AFTER_101` 与 `RESTORED_20` 的 `red`/`green` 回读值_ |
| T1 · 新系统 `B → A` OTA 自动重启 (`PR #257`) | _待填_ | _`APPLY_S`、`RECONNECT_S`、`uImage.lz4` 跳过日志；如黑屏务必注明**红/绿灯**_ |
| T2 · 新系统 `A → B` OTA 自动重启 (`PR #257`) | _待填_ | _`APPLY_S`、`RECONNECT_S`、`uImage.lz4` 跳过日志；如黑屏务必注明**红/绿灯**_ |
| T3 · `melondsds_libretro.so` 有效 CRC16 `.nds` 60 帧出帧 | _待填_ | _ROM 来源、出帧分辨率/非黑像素、`EXIT=0`、`dmesg no-segfault`_ |
| 收尾清理与终检 eMMC `0 0 0 0` | _待填_ | _`/sys/fs/pstore`、终检 `mmcblk0/stat`_ |
