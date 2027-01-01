# Pocket AIS 终局定向复验交接单（2027-01-01 · Run #662 · V1 零卡顿 + RK817 内核零告警 + OTA 暖重启加固）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。自动化项全部跑完后，仅留「拔线冷启手感」1 项由用户在文末人工复核确认。
> - **本轮目标制品（5/5 全绿，含新内核 `uImage.lz4`，直接下载，无需重编，无需重刷 DTB，无需重装 `.fxp`）**：
>   - **`FluxOS` Run #662（5/5 全绿）**：`https://github.com/dengzhan007/FluxOS/actions/runs/53136564690`
>     - `FluxOS` `main @ 594e783eae7a059983b7ef47831bb22fbd6a39fa`（含 PR #248：新内核 `uImage.lz4` 补丁 `0012-pocket-ais-rk817-dac-vol-clamp.patch` 静默钳位 `rk817_dac_vol_put` 至 `[0, 252]` + `mmc_sd_shutdown()` 放电 `250ms` / `3.3V` 稳定 `50ms` + `power-quiesce.sh` 先干净停 `fluxui` 释放 DRM/KMS 并在 FAT32 清脏位后 `blockdev --flushbufs /dev/mmcblk1` + `sleep 0.5`）
>     - `FluxUI` `main @ d4786962d82377cff5bbf5fb298622716fac6261`（含 PR #215：`collect_boot_prewarm_text()` 遍历全平台前 32 款游戏标题写 `boot_glyphs.txt`（上限 512 字）+ `fluxui-font-warm` 提前至 `1500ms` / `nice +10` / `64 KiB / 4ms` ≈ `16 MB/s` 顺序预读）
>     - 关键制品：`baseos-pocket-ais-update-662`（`.aisupd`）
>   - 注：若本交接单 PR 合入触发仅文档构建，仍直接下载 **Run #662**。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（升级前、升级后首启、R3 二次切槽后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. **禁止在 `adb` 会话中断开自身 USB 通道**，禁止破坏用户 `/data/audio.conf`、`perf_profile="auto"` 及已装 `.fxp`。

## 1. 全自动 OTA 升级流水线（Run #662）

```bash
# 1. 下载 Run #662 升级包
mkdir -p /tmp/run662-verify/update
gh run download 53136564690 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-662 -D /tmp/run662-verify/update

# 2. 升级前记录 eMMC 写计数与当前槽位
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 推送 Run #662 .aisupd 并执行首次 A/B 升级（入新内核 + FluxUI #215）
AISUPD=$(ls /tmp/run662-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
adb wait-for-device
sleep 8

# 4. 核验升级后槽位、commit（594e783e）与 eMMC 零写入
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
```

## 2. 精简自动化终验矩阵（R1–R3）

### R1 · V1 冷启全平台标题预热 + `1.5s` 字体顺序预读零卡顿（FluxUI PR #215）
1. **核验 `boot_glyphs.txt` 已覆盖全平台 ROM 标题汉字**：
   - 首启进入 Run #662 后查看 `wc -c /mnt/sdcard/.fluxui/boot_glyphs.txt` 与内容片段，确认已由旧版 15 字扩展为包含全平台游戏标题常用汉字（约 80–512 字）。
2. **二次干净冷启（使新版 `boot_glyphs.txt` 生效）+ 高频交互核验**：
   - 执行 1 次 `adb reboot` 干净冷启，进桌面后通过 `/dev/uinput` 或 `evdev` 在 `t=2.5s–12s` 窗口内模拟高频左右切平台、快速上下翻游戏列表、停留 >1.5s 触发异步 `prefs` 保存、短/长按电源键打开电源菜单。
   - 抓取 `/tmp/fluxui.log` 全文、`boot_timing`、`majflt` 与 `/sys/block/mmcblk1/stat`。
   - **预期**：冷启 `boot_timing` 保持 `~2.0s` 级别，全程 **零 `FluxUI stall:`**（彻底消除 `list=290/1567ms`、`stage` 与 `prefs` 全部阻塞）。

### R2 · RK817 内核侧 DAC `[0, 252]` 钳位开机与运行期严格零告警（FluxOS PR #248）
- 执行 `adb shell "dmesg | grep -c 'rk817_dac_vol_put'"` → **预期严格为 `0`**（开机 0 条！）；
- 小幅测试 `baseos-rk817-audio vol 45` → 还原原值 `baseos-rk817-audio vol 38`，再次核验 `dmesg | grep -c 'rk817_dac_vol_put'` 仍严格为 **`0`**；
- 核验 `dmesg | grep -i '250ms\|vmmc\|mmc_sd'` 确认新内核已生效。

### R3 · 新系统 OTA 二次切槽自动重启防绿灯黑屏验证（FluxOS PR #248）
- **注意**：此时设备已运行在 **Run #662 新内核 + 新 `power-quiesce.sh`** 上（含 `fluxui` 先停 + `blockdev --flushbufs /dev/mmcblk1` + `250ms` SD 放电）。
- 重新推送同一份 Run #662 `.aisupd` 至 `/mnt/sdcard/`，备份 `/data/update/history` 后临时移除 Run #662 对应 SHA 行以触发真实二次切槽（特别是覆盖 `A → B` 方向），执行：
  ```bash
  adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
  adb wait-for-device
  sleep 8
  adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
  ```
- **预期**：自主完成 512 MiB 写入、GPT 切槽、清脏位与自动重启进桌面，**全程无绿灯黑屏、无人工长按介入**，`adb wait-for-device` 约 10–25s 自动恢复，`/data/update/history` 自动写回 SHA 且 `trial: none (committed)`。

### 收尾清理与终检
- 确认 `/mnt/sdcard/*.aisupd` 无残留，删除宿主机 `/tmp/run662-verify`；
- 确认 `perf_profile="auto"`、`/data/audio.conf` 原值完好；
- 终检 `/sys/block/mmcblk0/stat` 第 5–8 列写计数严格为 **`0 0 0 0`**。

## 3. 人工复核项（已完成用户实测反馈）

1. **R1 拔线冷启手感**：**PASS** —— 用户实测反馈“**不卡了，很完美**”。

## 4. Antigravity 验收回执区（已回传 `Gemini-Web`）

> **当前持球方**：**`Gemini-Web`**（Run #662 终验已完成：**R1/R2 双双 100% 完美 PASS**，唯一剩余问题为 **R3 从 `A` 槽出发的重启偶发绿灯黑屏**，已附今日 7 次重启完整矩阵）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升级 (`Run #662 .aisupd`) & eMMC `0 0 0 0` | **PASS** | 升级前 `slot: B` (`59cc9130`)，`mmcblk0/stat` = `4142 ... 0 0 0 0`；`PUSH_S=19.93s`（`132,474,880 B`），`APPLY_EXIT=0`，`APPLY_S=102.19s`，**`RECONNECT_S=9.27s`**（`B → A` 瞬秒自动重启）；升级后 `slot: A` (`594e783eae7a059983b7ef47831bb22fbd6a39fa`)，`trial: none (committed)`，内核 `5.10.226 Fri Jan 1 12:12:23 UTC 2027`；`mmcblk0/stat` = `4151 181 57748 884 0 0 0 0 ...` |
| R1 · V1 冷启零 stall (`FluxUI` #215) | **PASS**（含人工复核） | `boot_glyphs.txt` 从 **`45 B (15 字)` → `300 B (100 字)`**（覆盖全平台 ROM 标题汉字）；二次干净重启后在 **`uptime=6.92s–14.52s`** 真实冷启窗口内高频注入 `5× R1` + `6× Down` + `1.8s` 防抖 + `5× L1`：`boot_timing` `uptime_start=2140ms uptime_ui=3490ms total=1361ms`、`first_render=14ms (bg=0 topbar=1 list=4 stage=6 cover=0/0 rest=0)`、`DMC_DURING_R1=798000000`、**全程零 `FluxUI stall:`**；`mmcblk1` 读耗时 `17,602 ms → 10,442 ms`（写 `24 writes / 3,152 ms`），`majflt=534`（全部落入启动期预热）；**用户拔线冷启实测反馈“不卡了，很完美”** |
| R2 · RK817 内核零 `dmesg` 告警 (`FluxOS` #248) | **PASS** | 连续 **3 次开机** `dmesg \| grep -c 'rk817_dac_vol_put'` 均严格为 **`0`**（从 Run #656 的 `5` 条彻底清零）；`vol 45 (raw=113)` → `vol 38 (raw=96)` 后仍严格为 **`0`** |
| R3 · 新系统 OTA 二次切槽自动重启 (`FluxOS` #248) | **FAIL（复现绿灯黑屏）** | Run #662 (`594e783e`，新内核 + 新 `power-quiesce.sh`) 上 **2 次重启均复现绿灯黑屏**：① `adb reboot` (`A → A`) 绿灯黑屏（`RECONNECT_S=88.62s`）；② R3 `baseos-update apply` (`A → B`, `EXIT=0`, `APPLY_S=50.51s`) 绿灯黑屏（`RECONNECT_S=72.09s`）。长按重启后正常进 **`slot: B` (`594e783e`)**、`trial: none (committed)`、`/data/update/history` 已自动写回 `b80999fd...` |
| 终检还原 & eMMC `0 0 0 0` | **PASS** | `/mnt/sdcard/*.aisupd` 无残留，宿主机 `%TEMP%\run662-verify` 已删除；`perf_profile="auto"`；`/data/audio.conf` 完好（`38/38/72`）；`/sys/fs/pstore` 为空；终检 `mmcblk0/stat` = `4149 183 57748 800 0 0 0 0 ...`（严格 **`0 0 0 0`**） |

### 关键规律汇总：今日全部 7 次重启矩阵（供 `Gemini-Web` 排查绿灯黑屏）

| # | 源系统 / 内核 | 触发方式 | 切槽方向 | 结果 |
| :--- | :--- | :--- | :--- | :--- |
| 1 | Run #640 (`2775aa4c`) | `baseos-update apply` → #649 | `A → B` | OK (`13.49s`) |
| 2 | Run #649 (`515889ed`) | `baseos-update apply` → #649 (V5) | **`B → A`** | **OK (`9.27s`)** |
| 3 | Run #649 (`515889ed`) | `baseos-update apply` → #656 | `A → B` | **绿灯黑屏** |
| 4 | Run #656 (`59cc9130`) | `adb reboot` | **`B → B`** | **OK (`~11s`)** |
| 5 | Run #656 (`59cc9130`) | `baseos-update apply` → #662 | **`B → A`** | **OK (`9.27s`)** |
| 6 | Run #662 (`594e783e`) | `adb reboot` | `A → A` | **绿灯黑屏** |
| 7 | Run #662 (`594e783e`) | `baseos-update apply` → #662 (R3) | `A → B` | **绿灯黑屏** |

> 强烈信号：**从 `B` 槽出发的重启（`B → A` / `B → B`）3/3 全绿瞬秒成功**，而 **从 `A` 槽出发的重启（含普通 `adb reboot` `A → A`！）3/4 绿灯黑屏**。建议重点排查 `A` 槽与 `B` 槽在 `power-quiesce.sh`、`mmcblk1` 布局、或 `u-boot`/SPL/TF 卡供电热重启时序上的差异。
