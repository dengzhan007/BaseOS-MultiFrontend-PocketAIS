# Pocket AIS 精简定向复验交接单（2027-01-01 · Run #656 · V1 冷启零卡顿 + RK817 DAC 零告警）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。自动化项全部跑完后，仅留「拔线冷启手感」1 项由用户在文末人工复核确认。
> - **本轮目标制品（5/5 全绿，直接下载，无需重编，无需重刷 DTB，无需重装 `.fxp`）**：
>   - **`FluxOS` Run #656（5/5 全绿）**：`https://github.com/dengzhan007/FluxOS/actions/runs/53132898083`
>     - `FluxOS` `main @ 59cc91306dd765e055ef1c1dd3b9aec3fb8d4833`（含 PR #245 `overlay/usr/sbin/baseos-rk817-audio` RK817 DAC `[0, 252]` 钳位显式双声道写入 + `docs/TODO.md` Run #649 V2–V5 归档）
>     - `FluxUI` `main @ 4511bb9d0d35cf1b7f0bbdc252c9771b6dcfacde`（含 PR #214 V1 四项根治：`fluxui-resume-scan` 后台索引使 `selected_has_resume_state()` 渲染零 `stat()`、`fluxui-prefs-io` 异步合并写 `user.toml`、`BOOT_CHROME_EXTRA` 补全 18 个高频字 + `fluxui-font-warm` 延至 `10s`/`nice +15`/`~1.6 MB/s`、`stage={}(m={}/r={}/s={})` 子计时）
>     - 关键制品：`baseos-pocket-ais-update-656`（`.aisupd`）
>   - 注：Run #649 已全绿通过的 V2（音频听感）、V3（Mesen 60 帧）、V4（EasyRPG `.fxp` 双端）、V5（OTA 新系统自动重启）**本轮无需重复跑**；若本交接单 PR 合入触发仅文档构建，仍直接下载 **Run #656**。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（升级前、升级后首启、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. **禁止在 `adb` 会话中断开自身 USB 通道**，禁止破坏用户 `/data/audio.conf`、`perf_profile="auto"` 及已装 `.fxp`。

## 1. 全自动 OTA 升级流水线（Run #656）

```bash
# 1. 下载 Run #656 升级包
mkdir -p /tmp/run656-verify/update
gh run download 53132898083 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-656 -D /tmp/run656-verify/update

# 2. 升级前记录 eMMC 写计数与当前槽位
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 推送 Run #656 .aisupd 并执行 A/B 升级（由 Run #649 新系统自动重启切槽）
AISUPD=$(ls /tmp/run656-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
adb wait-for-device
sleep 8

# 4. 核验升级后槽位、commit（59cc9130）与 eMMC 零写入
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
```

## 2. 精简自动化实机复验矩阵（2 项核心）

### R1 · V1 冷启 `stage`/`prefs` 零卡顿复验（FluxUI PR #214）
1. **开机线程与零 stall 核验**：
   - 升级入新槽并做 1 次干净冷启（`adb reboot`），等进桌面后 **立刻** 通过 `/dev/uinput` 或 `evdev` 在 `t=2.5s–12s` 窗口内模拟高频操作：连续左右切平台（含带 `.resume.state` 的游戏条目，覆盖 Spec Plate + 续玩角标）、快速上下滚动游戏列表、触发 `flush_nav_prefs_if_due`（停留 >1.5s 后再切换）、短按/长按电源键打开电源菜单。
   - 抓取 `/tmp/fluxui.log` 全文、`/proc/$(pidof fluxui)/stat`（`majflt`）、`ps -T` 线程列表（确认 `fluxui-prefs-io` / `fluxui-resume-scan` 行为正常）及 `/sys/block/mmcblk1/stat`。
   - **预期**：
     - 全程 **零 `FluxUI stall:`**（特别是彻底消除 Run #649 的 `stage=703/1634/638ms` 与 `prefs=132ms`）；
     - 若万一仍出现任何 `FluxUI stall:`，完整回报新的 `stage={}(m={}/r={}/s={})` 三段子计时明细；
     - 冷启 `boot_timing` 与 DMC `798 MHz` 锁频无退化。

### R2 · RK817 DAC `[0, 252]` 钳位与开机 `dmesg` 零告警（FluxOS PR #245）
1. **脚本与 `dmesg` 核验**：
   - 确认 `/usr/sbin/baseos-rk817-audio` 已内置 `dac_raw_from_pct()` 且使用 `amixer -c "$CARD" -q sset DAC "${raw},${raw}"`；
   - 执行 `adb shell "dmesg | grep -c 'rk817_dac_vol_put'"` → **预期严格为 `0`**（Run #649 为 5 条 `Volume out of range [0, 252]`）；
   - 执行 `baseos-rk817-audio status` 及小幅调音后还原原值（`VOLUME_SPK=38` / `VOLUME_HP=72`），再次确认 `dmesg | grep -c 'rk817_dac_vol_put'` 仍为 **`0`**。

### 收尾清理与终检
- 确认 `/mnt/sdcard/*.aisupd` 无残留，删除宿主机 `/tmp/run656-verify`；
- 确认 `perf_profile="auto"`、`/data/audio.conf` 原值完好；
- 终检 `/sys/block/mmcblk0/stat` 第 5–8 列写计数严格为 **`0 0 0 0`**。

## 3. 人工复核项（仅 1 项，不阻断自动化）

1. **R1 拔线冷启手感**：拔掉 USB 线，关机冷启进桌面立刻切平台/翻游戏/按电源菜单，确认肉眼与手感丝滑零卡顿（若仍有体感卡顿，请重新插线抓 `/tmp/fluxui.log` 中的 `stage={}(m=.../r=.../s=...)` 明细）。

## 4. Antigravity 验收回执区（待回传 `Gemini-Web`）

> **当前持球方**：**`Antigravity`**（请将 Run #656 自动化复验结果 + 用户 R1 拔线冷启手感反馈填入下表并通过 PR 回传）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升级 (`Run #656 .aisupd`) & eMMC `0 0 0 0` | 待填 | 升级前后槽位、commit (`59cc9130`)、自动重启耗时、`mmcblk0/stat` 第 5–8 列 |
| R1 · V1 冷启零 stall (`FluxUI` #214) | 待填 | `boot_timing`、`majflt`、高频交互窗口 `/tmp/fluxui.log` `FluxUI stall:` 计数与明细、用户拔线手感 |
| R2 · RK817 DAC `[0, 252]` 零 `dmesg` 告警 (`FluxOS` #245) | 待填 | `dmesg \| grep -c 'rk817_dac_vol_put'`（开机 + 调音后）、`baseos-rk817-audio status` |
| 终检还原 & eMMC `0 0 0 0` | 待填 | 临时文件清理、`perf_profile`、`/data/audio.conf`、终检 `mmcblk0/stat` |
