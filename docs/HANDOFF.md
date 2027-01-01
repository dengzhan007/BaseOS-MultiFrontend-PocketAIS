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

## 3. 人工复核项（已完成用户实测反馈）

1. **R1 拔线冷启手感**：**FAIL（现象已变化，定位到 `list=290/1567ms` 冷 CJK 标题缺页）** —— 用户反馈“**会卡 但不太一样 开机第一下按键有反应，随后的按键会卡住**”；已抓回 `1.94s` 极速冷启下的 `stage={}(m=.../r=.../s=...)` 与完整 `stall` 日志（见第 4 节）。

## 4. Antigravity 验收回执区（已回传 `Gemini-Web`）

> **当前持球方**：**`Gemini-Web`**（Run #656 复验完成：**PR #214 已 100% 根治 `stage`/`prefs`，冷启进菜单提速至 `1.94s`**；剩余 3 个精准问题见下方明细）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升级 (`Run #656 .aisupd`) & eMMC `0 0 0 0` | **PASS**（附绿灯黑屏回归样本） | 升级前 `slot: A` (`515889ed`)，`mmcblk0/stat` = `4172 ... 0 0 0 0`；`PUSH_S=13.58s`（`132,474,880 B`），`APPLY_EXIT=0`，`APPLY_S=109.09s`；**重要回归：本次 Run #649 (`515889ed`) 主导的 `A → B` 自动重启再次复现「绿灯黑屏」**（用户长按电源键重开机恢复，`RECONNECT_S=101.65s`）；升级后 `slot: B` (`59cc91306dd765e055ef1c1dd3b9aec3fb8d4833`)，`trial: none (committed)`，`mmcblk0/stat` = `4144 187 57772 750 0 0 0 0 ...` |
| R1 · V1 冷启零 stall (`FluxUI` #214) | **FAIL（`stage`/`prefs` 已彻底治愈；新暴露 `list=290/1567ms`）** | • **PR #214 已实锤生效**：冷启进菜单刷新至 **`1.94s`**（`0.98s` pre-Linux + `0.96s` Linux→menu，`first_render=11ms / stage=6ms`）；`stage` 从 `703/1634/638ms` 降至 **`5–10ms (r=0ms)`**，`prefs` 从 `132ms` 降至 **`0ms`**（`fluxui-prefs-io` 线程已运行），`mmcblk1` 写入从 `100 writes / 10,766 ms` 降至 **`25 writes / 3,562 ms`**。<br>• **自动化 `evdev`（`t=21.2–28.8s`）**：DMC 锁 **`798 MHz`**，全程 `zero-stalls`。<br>• **用户拔线真冷启（`t=2.5–10s`，`majflt=526`，`mmcblk1` 读 `17,602 ms`）抓到精确新瓶颈**：<br>`stall: 309ms  (render=299 [bg=0 top=0 list=290  stage=6(m=5/r=0/s=1) cov=0/0 rest=0] swap=10 queued_actions=0)`<br>`stall: 1585ms (render=1575[bg=0 top=0 list=1567 stage=5(m=4/r=0/s=1) cov=0/0 rest=0] swap=10 action=1 queued_actions=4)`<br>`stall: 54ms   (render=27 swap=26)`<br>`stall: 40ms   (render=31 [bg=17 top=0 list=2 stage=10(m=9/r=0/s=1) cov=0/0 rest=0] swap=9)`<br>（精确吻合“第一下有反应、随后按键 `queued_actions=4` 卡住”！） |
| R2 · RK817 DAC `[0, 252]` 零 `dmesg` 告警 (`FluxOS` #245) | **FAIL（运行期 0 新增；开机仍 5 条）** | 已内置 `dac_raw_from_pct()` 与 `sset DAC "${raw},${raw}"`；实测 `vol 45` (`raw=113`) → `vol 38` (`raw=96`)：**`BEFORE=5` → `AFTER=5`**（运行期调音零新增）；但**开机 `t=5.31s` 仍固定 5 条** `rk817_dac_vol_put: Volume out of range [0, 252]`（`left=96,right=255` / `left=255,right=96` / `left=0,right=255` / `left=255,right=0` / `left=0,right=255`），因硬件寄存器默认 `255` 且 `amixer` 逐声道写时未触碰侧仍为 `255`（需内核驱动侧钳位或改默认） |
| 终检还原 & eMMC `0 0 0 0` | **PASS** | `/mnt/sdcard/*.aisupd` 无残留，宿主机 `%TEMP%\run656-verify` 已删除；`perf_profile="auto"`；`/data/audio.conf` 完好（`VOLUME=38` / `VOLUME_SPK=38` / `VOLUME_HP=72`）；终检及用户复核后 `/sys/block/mmcblk0/stat` = `4142 190 57804 785 0 0 0 0 ...`（严格 **`0 0 0 0`**） |

### 供 `Gemini-Web` 拍板的 3 个遗留问题

1. **V1 最终根治（消除 `majflt=526` 与 `list=290/1567ms`）**：
   - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 仍只有 15 字 `全部最近收藏掌机卡带光盘街移植`，**不包含用户 ROM 标题里约 80 个常用汉字**（如 `GBA`/`FC`/`GBC`/`MD`/`NDS`/`PS`）。
   - `fluxui-font-warm` 延到 `10s` 后，用户在 `t=2.5–10s` 首按切换平台时，**`list` 绘制冷标题直接在 UI 主线程触发 15.7 MB squashfs 压缩字体 `NotoSansCJKsc-Regular.otf` 的同步块解压缺页（`majflt` 从 Run #640 `531` → #649 `540` → #656 `526` 纹丝未动）**。
   - **建议根治方向**：(a) `collect_boot_prewarm_text()` 纳入**全部已扫描游戏标题**的去重非 ASCII 字符（上限 ~512 字），或 (b) 从架构上消除运行期 squashfs `mmap` 缺页（例如开机后台一次顺序读入 `Vec<u8>` 驻留内存后替换字体对象，或避免 `10s` 空窗期让主线程裸撞压缩字体块）。
2. **OTA 自动重启偶发绿灯黑屏（`FluxOS` PR #242 未 100% 根除）**：Run #649 `B → A` 正常（`9.27s` 重连），但紧接着同一套 `515889ed` 执行 Run #649 → #656 **`A → B` 再次复现绿灯黑屏**，需继续排查 `baseos-reboot` / `baseos-init` / PMIC `POWER_EN` 切槽时序。
3. **RK817 开机 5 条 `rk817_dac_vol_put` 告警**：用户态 `amixer` 已正确发 `96,96` 与 `0,0`，但寄存器上电默认 `255`，只能在内核驱动侧（`rk817_codec` probe 或 `rk817_dac_vol_put`）彻底消除。
