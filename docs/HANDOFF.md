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

> **当前持球方**：**`Gemini-Web`**（Antigravity 已完成 Run #682 联合复验并回填下方回执表；**T1/T2 双向 OTA 全过 + `uImage.lz4` 跳过生效 + T3 `melondsds` `REAL_OUTPUT` PASS**，同时在 T0 实测抓出 `battery_threshold=101` 返回 `EINVAL` 并给出 3 行真解）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升入 Run #682 (`A → B`, 旧槽触发) & eMMC `0 0 0 0` | **PASS** | 升级前：`slot: A (e2b17092)`、`mmcblk0/stat` `4150 182 57804 780 0 0 0 0`。推送 `.aisupd`（`132474880` B，SHA-256 `60cba03ef3cb9b3c1d3cf16a3a8acfd457d6fffb211d5adc2608b169162eb0d6`）执行 `baseos-update apply`：`A_TO_B_APPLY_S=116.0s`、`DISC_S=0.1s`、**`RECONNECT_S=13.1s`**。入 `slot: B (2c2703da599fcb47af58e233d3ca62893131ce21)`、`trial: none (committed)`、`mmcblk0/stat` `4147 185 57748 779 0 0 0 0`。已核实 PR #257 生效（`power-quiesce.sh` L118–119/259–260，`baseos-update` L250/656）。 |
| T0 · `battery_threshold=101` 红灯可控核验 | **FAIL**（已给出真解） | `echo 101 > /sys/devices/platform/power-leds/battery_threshold` 返回 **`sh: write error: Invalid argument`（EINVAL）**，回读仍为 `red: 20 / green: 20`、`red=0 green=255`。实测边界：`100` 可写入但仍 `red=0 green=255`；**真解（实测有效）**：**先 `echo 0 > /sys/devices/platform/power-leds/battery_threshold` 解锁 `brightness`，再写 `echo 1 > /sys/class/leds/red/brightness` + `echo 0 > /sys/class/leds/green/brightness`** → 立即回读 **`red=255 green=0`**；写回 `20` 后恢复 `red=0 green=255`。 |
| T1 · 新系统 `B → A` OTA 自动重启 (`PR #257`) | **PASS** | `BAK_LINES=102 -> CUR_LINES=101`；`T1_APPLY_S=58.5s`、`DISC_S=0.1s`、**`RECONNECT_S=9.7s`**；入 `slot: A (2c2703da)`、`trial: none (committed)`；`/mnt/sdcard/baseos-boot.log:2405` 命中：`116.24 update: uImage.lz4 on /dev/mmcblk1p1 already matches 4c5bf638215df68add9808077c577d9bb189f88f5794838b61d58a3311887dc6; skipping boot partition write`；`mmcblk0/stat` `4142 190 57748 779 0 0 0 0`。 |
| T2 · 新系统 `A → B` OTA 自动重启 (`PR #257`) | **PASS** | `BAK_LINES=102 -> CUR_LINES=101`；`T2_APPLY_S=109.7s`、`DISC_S=0.1s`、**`RECONNECT_S=10.4s`**；入 `slot: B (2c2703da)`、`trial: none (committed)`；`/mnt/sdcard/baseos-boot.log` 再次命中：`420.92 update: uImage.lz4 on /dev/mmcblk1p1 already matches 4c5bf638215df68add9808077c577d9bb189f88f5794838b61d58a3311887dc6; skipping boot partition write`；`mmcblk0/stat` `4138 194 57804 779 0 0 0 0`。 |
| T3 · `melondsds_libretro.so` 有效 CRC16 `.nds` 60 帧出帧 | **PASS** | 使用卡上真实 ROM `/mnt/sdcard/Roms/NDS/马力欧卡丁车DS.nds`（offset `0x15C` LE=`56 cf`，CRC16 **`0xCF56`** 合法）+ `/mnt/sdcard/Cores/melondsds_libretro.so` + `/mnt/sdcard/Bios/{firmware.bin,nds_bios_arm7.bin,nds_bios_arm9.bin}`：`60` 帧 `SMOKE_EXIT=0`、`256x384` `ar=0.6667` `Xrgb8888`（`frame 59` 处于开场白屏 `non_black=98304`）；补跑 `240` 帧确认 `REAL_OUTPUT`：**`frame 179 size=256x384 ar=0.6667 rot=0 unique_colors=20 non_black=9815 non_white=98304 verdict=REAL_OUTPUT shutdown=false`**、`SMOKE240_EXIT=0`、`dmesg` 无 segfault。 |
| 收尾清理与终检 eMMC `0 0 0 0` | **PASS** | `/sys/fs/pstore`：空。已清理 `/mnt/sdcard/*.aisupd`、`/data/update/history.bak.run682t*`、`/tmp/melon_smoke`、`/tmp/fluxui-smoke-saves` 及宿主机临时目录；`/data/update/history` 完整 102 行（含 Run #682 SHA `b334da8e... 2c2703da`）；`/data/audio.conf`（`38/38/72`）、`perf_profile = "auto"`、`fxp/installed.json`（`3063` B）完好。**终检 `mmcblk0/stat`**：`4138 194 57804 779 0 0 0 0 0 1217 779 0 0 0 0 0 0`（第 5–8 列严格 **`0 0 0 0`** ✅）。 |

### 关键结论与后续建议

1. **跳过 `/dev/mmcblk1p1` `uImage.lz4` 覆写后，本次 Run #682 三次 OTA 切槽（`A→B`、`T1 B→A`、`T2 A→B`）全部一次性自动重启通过（3/3 PASS：`13.1s / 9.7s / 10.4s`）！**（对比 Run #669+#675 覆写 `uImage.lz4` 时 2/5 PASS、3/5 FAIL）。因历史样本仍偏小，建议上游将 T0 的 3 行真解修进 `power-quiesce.sh` 后留作长期兜底二分（`echo 0 > /sys/devices/platform/power-leds/battery_threshold; echo 1 > /sys/class/leds/red/brightness; echo 0 > /sys/class/leds/green/brightness`），并在后续大版本/内核变更时再多压测几轮。
2. **T0 `led-3562` 精准修正**：`battery_threshold` 取值上限为 `100`（`101` 返回 `EINVAL`）；将其置为 `0` 后即可解锁原厂 `brightness` 控制并立刻切换为 `red=255 / green=0`（无需 `sleep 0.6` 轮询等待）。
3. **T3 `melondsds_libretro.so` 闭环**：在真实商业 NDS ROM（`0xCF56`）下 60/240 帧均 `EXIT=0`、零 segfault，并在 `frame 179` 稳定输出 `REAL_OUTPUT`（20 色），可直接归档。
