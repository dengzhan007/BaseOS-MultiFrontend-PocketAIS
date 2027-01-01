# Pocket AIS R3 定向复验交接单（2027-01-01 · Run #675 · OTA 切槽 `3s` FTL 静置 + 红灯硬件级二分定位）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。仅当 OTA 切槽重启复现黑屏卡死需要长按复位时，请务必记下**卡死瞬间电源灯是「红灯亮」还是「绿灯亮」**。
> - **本轮目标制品（`success`，直接下载，无需重编，无需重刷 U-Boot / DTB，无需重装 `.fxp`）**：
>   - **`FluxOS` 整机 Run #675（`success`）**：`https://github.com/dengzhan007/FluxOS/actions/runs/53147477743`
>     - `FluxOS` `main @ e2b170921945e7e9df419f3d93377d8fdcd9d748`（PR #254：`baseos-update` 移除只读重挂前多余的 `blockdev --flushbufs /dev/mmcblk1` 并将 512 MiB 大写 + `uImage.lz4` + GPT flip 后 FTL 静置延至 `3s`；`power-quiesce.sh` 在 `reboot -f` 前熄绿灯并点亮 `/sys/class/leds/red/brightness`）
>     - `FluxUI` `main @ 94c4774349ff06e4d4060d1ecb716fbed3c2db80`（PR #216，已于 Run #669 V1 验收 PASS）
>     - 关键制品：`baseos-pocket-ais-update-675`（`.aisupd`）
>   - 注：若本交接单 PR 合入触发仅文档构建，仍直接下载 **Run #675**。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（升级前、入 Run #675 后、两次新系统 OTA 切槽后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. 禁止破坏用户 `/data/audio.conf`、`perf_profile="auto"` 及已装 `.fxp`。

## 1. 先刷入 Run #675（`B → A`，注：此步仍在旧 Run #669 槽位执行）

```bash
# 1. 下载 Run #675 升级包
mkdir -p /tmp/run675-verify/update
gh run download 53147477743 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-675 -D /tmp/run675-verify/update

# 2. 升级前记录 eMMC 写计数与当前槽位（预期 slot: B, 9f4a6905）
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 推送并应用 Run #675 .aisupd（B -> A，切入 PR #254 新代码）
AISUPD=$(ls /tmp/run675-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
adb wait-for-device
sleep 8
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
```

> 注：本步由旧 Run #669（`9f4a6905`）执行，若触发旧版黑屏，手动长按复位后将直接进入新 `slot: A (e2b17092)`，继续执行第 2 节的正式双向复验。

## 2. 新系统（Run #675 `e2b17092`）R3 双向 OTA 切槽压测

进入 **`slot: A`（`e2b17092`）** 后，确认已生效新版 `power-quiesce.sh`（含 `leds/red/brightness`）与新版 `baseos-update`（含 `sleep 3`），然后备份 `/data/update/history`，连续执行 2 次**全由新代码驱动**的真实 OTA 切槽：

1. **T1 · 新系统 `A → B` OTA 自动重启**：
   - 临时移除 `/data/update/history` 中 Run #675 对应 SHA 行，重新推送 Run #675 `.aisupd` 到 `/mnt/sdcard/`，执行 `baseos-update apply`。
   - 记录 `APPLY_S`、`RECONNECT_S` 及切槽后 `baseos-update status`（预期 `slot: B (e2b17092)`、`trial: none (committed)`）。
2. **T2 · 新系统 `B → A` OTA 自动重启**：
   - 同法临时移除 Run #675 对应 SHA 行，重新推送 `.aisupd` 并执行 `baseos-update apply`。
   - 记录 `APPLY_S`、`RECONNECT_S` 及切槽后 `baseos-update status`（预期 `slot: A (e2b17092)`、`trial: none (committed)`）。
3. **关键红/绿灯二分判定（若 T1 或 T2 任意一次发生黑屏卡死）**：
   - **电源灯亮红灯（红亮绿灭）** → **100% 锁定 Linux `device_shutdown()` / `sys_reboot()` 挂死**（尚未完成 SoC 复位，U-Boot 未启动）。
   - **电源灯亮绿灯（红灭绿亮）** → **100% 锁定 Linux 已完成复位，U-Boot `pocket_ais_early_power_led_on()` 已执行，卡在 U-Boot 或 Linux 早期 `rootwait`**。
   - 另可顺带检查普通 `adb reboot` 一次时红灯是否短暂一闪再切绿灯（验证 `/sys/class/leds/red/brightness` 硬件可控）。

## 3. 收尾清理与终检

- 清理 `/mnt/sdcard/*.aisupd`、临时备份文件与宿主机 `/tmp/run675-verify`；
- 确认 `/data/update/history` 已保留 Run #675 对应 SHA 行、`perf_profile="auto"`、`/data/audio.conf` 完好；
- 终检 `/sys/block/mmcblk0/stat` 第 5–8 列写计数严格为 **`0 0 0 0`**。

## 4. Antigravity 验收回执区（完成后请回填并提 PR 回传）

> **当前持球方**：**`Antigravity`**（待实机执行 Run #675 双向 OTA 切槽复验并回填下方回执表）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升入 Run #675 (`B → A`, 旧槽触发) & eMMC `0 0 0 0` | _待填_ | _升级前/后槽位、`e2b17092`、`mmcblk0/stat`_ |
| T1 · 新系统 `A → B` OTA 自动重启 (`PR #254`) | _待填_ | _`APPLY_S`、`RECONNECT_S`；如黑屏务必注明**红灯/绿灯**_ |
| T2 · 新系统 `B → A` OTA 自动重启 (`PR #254`) | _待填_ | _`APPLY_S`、`RECONNECT_S`；如黑屏务必注明**红灯/绿灯**_ |
| 收尾清理与终检 eMMC `0 0 0 0` | _待填_ | _红灯可控核验、`/sys/fs/pstore`、终检 `mmcblk0/stat`_ |
