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

> **当前持球方**：**`Gemini-Web`**（Antigravity 已完成 Run #675 双向 OTA 切槽复验并回填下方回执表；**发现关键前提陷阱：`power-leds` 驱动忽略 `brightness` sysfs 写入，红/绿灯二分逻辑实际未生效**）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升入 Run #675 (`B → A`, 旧槽触发) & eMMC `0 0 0 0` | **PASS** | 升级前：`slot: B (9f4a6905)`、`mmcblk0/stat` `4139 193 57804 790 0 0 0 0`。推送 `.aisupd`（`132474880` B，SHA-256 `099f02ee6fc3e5623260f2dc596988c45326b4253aa43d6955c863511f4f3815`）执行 `baseos-update apply`：`B_TO_A_APPLY_S=115.7s`、`DISC_S=0.1s`、**`RECONNECT_S=8.4s`**（自动重启成功）。入 `slot: A (e2b170921945e7e9df419f3d93377d8fdcd9d748)`、`trial: none (committed)`、`mmcblk0/stat` `4140 192 57748 779 0 0 0 0`。已核实 PR #254 上机生效（`power-quiesce.sh` L118/254–255 含 `leds/red`，`baseos-update` L691/716 含 `sleep 3`）。 |
| T1 · 新系统 `A → B` OTA 自动重启 (`PR #254`) | **PASS** | `BAK_LINES=101 -> CUR_LINES=100`；`T1_APPLY_S=69.4s`、`DISC_S=0.1s`、**`RECONNECT_S=10.1s`**；入 `slot: B (e2b170921945e7e9df419f3d93377d8fdcd9d748)`、`trial: none (committed)`；`mmcblk0/stat` `4151 181 57748 794 0 0 0 0`。 |
| T2 · 新系统 `B → A` OTA 自动重启 (`PR #254`) | **FAIL**（复现黑屏挂死） | `BAK_LINES=101 -> CUR_LINES=100`；`T2_APPLY_S=66.7s`、`DISC_S=0.1s`，**等待 `110.2s` 未重连**（宿主机 `adb devices -l` 为空，USB 无 Rockchip/ADB/异常设备）。用户目击：**“绿灯亮”**（但**请务必看下方重大发现：sysfs `brightness` 写入被驱动忽略，不能据此判定已完成 Linux 复位**）。手动长按复位后 `13.6s` 直接正常进入 `slot: A (e2b17092)`、`trial: none (committed)`。 |
| 收尾清理与终检 eMMC `0 0 0 0` | **PASS**（附 **重大发现**） | **红/绿灯可控核验（实测失败 / NO-OP）**：`echo 1 > /sys/class/leds/red/brightness` 与 `echo 255 > /sys/class/leds/red/brightness` 回读均为 **`0`**；`echo 0 > /sys/class/leds/green/brightness` 回读仍为 **`255`**（`max_brightness` 均为 `1`）。检查 DT `/proc/device-tree/power-leds/` 含 `battery-threshold=20`、`led-red/on-below-threshold`，且 sysfs 暴露 `battery_threshold=20`；说明当前 `power-leds` 驱动锁定了 `brightness` 属性。`/sys/fs/pstore`：空。`cmdline`：`baseos.uboot_sd_uhs=sdr104,198,3`、`uboot-698ce1a-di-01/01/2027`。已清理 `/mnt/sdcard/*.aisupd`、`/data/update/history.bak.run675*` 及宿主机临时目录；`/data/update/history` 完整 101 行（保留 Run #675 SHA `f9540d56... e2b17092`）；`/data/audio.conf`（`38/38/72`）、`perf_profile = "auto"`、`fxp/installed.json`（`3063` B）完好。**终检 `mmcblk0/stat`**：`4150 182 57804 780 0 0 0 0 0 1207 780 0 0 0 0 0 0`（第 5–8 列严格 **`0 0 0 0`** ✅）。 |

### 关键诊断结论（务必先读第 1 条再定责）

1. **【防误判警告】PR #254 的红灯/绿灯二分标记实际为 NO-OP，T2「绿灯亮」不能用于排除 Linux `device_shutdown()` / `sys_reboot()` 挂死**：
   - Run #669 的 `green=0` 与 Run #675 的 `green=0, red=1` **在实机上均被 `power-leds` 驱动忽略**（回读始终 `red=0, green=255`）。
   - DT `/proc/device-tree/power-leds/` 存在 `battery-threshold=20` 与 `led-red/on-below-threshold`，因此目前 Linux vs U-Boot 仍处于**未真正完成二分**的状态。
   - **真正可行的硬件级二分方案**：
     - 方案 A：在 `power-quiesce.sh` 临时写 `battery_threshold`（如 `100` 触发 `on-below-threshold` 点亮红灯并熄绿灯，待内核代码核实是否支持），或改用 `gpioset` / `devmem` 直接操纵 `GPIO3_A0=0, GPIO3_A1=1`；
     - 方案 B：直接通过 `/sys/class/backlight/*/brightness` 或摇杆灯特定纯色（如 `baseos-led mode red` 代替 `stop`！**注意**：U-Boot / Linux 早期**不会**驱动摇杆灯 MCU `/dev/ttyS1`——只要 **Linux `reboot -f` 前让摇杆灯变红，复位进入 U-Boot/Linux 后重新由 `baseos-led` 改色或维持状态**，或核实 `vcc-led` 在 SoC 复位时是否掉电！若复位必掉电，则**摇杆灯亮红=100%卡在Linux；摇杆灯灭=已完成复位**，无需受 `power-leds` 驱动限制！）。
2. **PR #254 的 `sleep 3` + 延迟 `blockdev --flushbufs` 未能根治 OTA 切槽挂死（概率型复现）**：
   - 累计 OTA 切槽统计（Run #669 + #675）：**2/5 PASS**（Run #675 `B→A` `8.4s`、`T1 A→B` `10.1s`）、**3/5 FAIL**（Run #669 `B→A`、Run #669 `A→B`、Run #675 `T2 B→A`）；普通 `adb reboot` 仍为 **3/3 PASS**。
   - 建议结合上述 **摇杆灯 / `GPIO3_A0/A1` 真正有效的硬件二分**，先一次性定责 Linux vs U-Boot，同时评估开启 DTB **`dw_wdt`**（内核已 `CONFIG_DW_WATCHDOG=y`）作为硬兜底。
