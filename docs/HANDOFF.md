# Pocket AIS 全自动升级与回归验收交接单（2027-01-01 · Run #640 + FluxUI `0f975a63`）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` + `FluxOS-Extensions` 三仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。凡可通过 `gh` / `adb` / `curl` / `sysfs` / `evdev` / 日志与文件校验完成的项目必须自主闭环跑完；仅需拔线开机手感与 3.5mm 耳机物理插拔听觉的 2 项不阻断流水线，统一留在文末人工复核区。
> - **目标制品（等待 Run #640 5/5 全绿后直接下载，无需重编，无需重刷 DTB）**：
>   - **`FluxOS` Run #640**：`https://github.com/dengzhan007/FluxOS/actions/runs/53118152307`
>     - `FluxOS` `main @ 2775aa4ca9e9d7ebde00ceefeaa48d56168a0f76`（含 PR #237 RK817 三段防爆音 + `LOCKDIR` 互斥锁、PR #238 `baseos-init.c` 早期启动 DMC 钉死 `798 MHz performance`）
>     - `FluxUI` `main @ 0f975a639b9da2e0ab9740be445d1b42970b659b`（含 PR #209 `/api/cores` 顶层 `core_guides` 合并 `fxp_store`、PR #210 `MenuAnim` DMC `798 MHz` 钉频 + `MenuDynamic` DMC `>=528 MHz` + `boot-dvfs` 串行化 + `12–30s` 事件驱动开机窗口 + 字体预热推迟 `12s` + 封面解码 `nice +5` + 隐藏超频 UI 入口）
>     - 关键制品：`baseos-pocket-ais-update-640`（`.aisupd`）
>   - 注：若本交接单合入触发了仅文档构建，Run #640 二进制与代码基线完全一致，直接下载 **Run #640** 即可；`rk3562-ais.dtb` 较 Run #634 无变化，无需再动 `/dev/mmcblk1p1`。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（升级前、升级后首启、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. **禁止在 `adb` 会话中断开自身 USB 通道**：严禁切换 USB OTG 角色离 `adb`。
4. **严禁破坏用户长期数据**：不删除已保留的 8 个官方 `.fxp` 核心包；测完确认 `perf_profile="auto"` 与 `/data/audio.conf` 维持原值。

## 1. 全自动升级流水线（`.aisupd`）

```bash
# 0. 若 Run #640 仍在运行，先等待其 5/5 全绿
gh run watch 53118152307 -R dengzhan007/FluxOS --exit-status

# 1. 下载 Run #640 升级包
mkdir -p /tmp/run640-verify/update
gh run download 53118152307 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-640 -D /tmp/run640-verify/update

# 2. 升级前记录 eMMC 写计数与当前槽位
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 推送 .aisupd 并执行 A/B 升级与重启
AISUPD=$(ls /tmp/run640-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
adb wait-for-device
sleep 8

# 4. 核验升级后槽位、commit 与 eMMC 零写入
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
```

## 2. 全自动化实机回归矩阵（V1–V5）

### V1 · 开机/菜单防卡顿与 DMC 798 MHz 钉频（FluxOS #238 + FluxUI #209/#210）
1. **开机首启遥测（对比 Run #634 基线：前 94s CPU 81.2s@600M、GPU 98.7%@300M、DMC 切频 43 次）**：
   - 在重启进入桌面后的 **10s 内**（开机保护窗口内）读取一次：
     ```bash
     adb shell "cat /sys/devices/system/cpu/cpufreq/policy0/scaling_governor /sys/devices/system/cpu/cpufreq/policy0/scaling_min_freq /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq; \
                cat /sys/class/devfreq/dmc/governor /sys/class/devfreq/dmc/min_freq /sys/class/devfreq/dmc/max_freq /sys/class/devfreq/dmc/cur_freq; \
                cat /sys/class/devfreq/dmc/trans_stat"
     ```
     - 预期：开机窗口内 CPU `scaling_min_freq >= 1200000`、DMC `governor == performance` 且 `min_freq == max_freq == cur_freq == 798000000`。
2. **交互压力与空闲回落校验**：
   - 通过 `evdev` 连续注入 `DOWN×10`、`RIGHT×5` 以及一次长按电源菜单（或快速切平台），检查 `fluxui` 日志零 `FluxUI stall:` / `panic` / `error`，并确认 `boot_timing` 冷启耗时未退化。
   - 停止操作等待 **35 秒**（超过开机保护窗口与 2s 交互防抖），再读取 CPU/GPU/DMC 状态，确认正常回落到低功耗待机（`dmc_ondemand`，`min_freq == 324000000` 或 `528000000`），不锁死满频伤续航。
3. **DMC 切频次数与内核错频日志检查**：
   - 读取 `cat /sys/class/devfreq/dmc/trans_stat`（记录总跳频次数）与 `dmesg | grep -i rockchip-dmc`（确认无 `Request 780000000, Current 798000000` 错频告警）。

### V2 · RK817 三段式防爆音与 `LOCKDIR` 互斥锁（FluxOS #237）
- 校验设备上 `/usr/sbin/baseos-rk817-audio`（及调用方）已落地 `LOCKDIR` 互斥锁、三段式防爆音延时（`30ms + 150ms + 20ms`）与 `250ms` 轮询，且进程运行正常无报错退出。
- 校验 `/data/audio.conf` 双通道记忆正常（`VOLUME_SPK` / `VOLUME_HP` 未被覆盖破坏）。
- *注：物理插拔 3.5mm 耳机 4 次听觉复核留到文末人工复核。*

### V3 · `/api/cores` 顶层 `core_guides` 合并 `fxp_store`（FluxUI #209）
- 通过 `adb forward tcp:18080 tcp:8080` 请求 `GET http://127.0.0.1:18080/api/cores`，确认：
  - 顶层 `core_guides` 字典已正确合并 `fxp_store` 指南（与 `core_mods` / `platform_defaults` 一致）；
  - 8 个已安装官方 `.fxp` 核心包仍正常识别，无回归。

### V4 · 超频（`超频` / `overclock`）入口隐藏与安全封顶（FluxUI #210）
- 检查 Web UI 首页（`curl -sf http://127.0.0.1:18080/`）：
  - `#hw-perf`、`#perf-plat-mode`、`#pl-perf` 与游戏库单游戏下拉框中**不再出现** `<option value="overclock">`;
  - 快捷按钮 `data-perf="overclock"` 与风扇联动 `fan-pm-overclock` 均带 `hidden` 属性，风扇跟随文案显示 `4 档`；
  - `满频` 文案正常保留，零 `满血` 残留。
- 检查冷启默认 `cat /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq` 为 **`2016000`**。

### V5 · 收尾终检
- 确认 `perf_profile="auto"`、`/data/audio.conf` 完整、清理 `/tmp/run640-verify` 临时文件。
- 终检 `/sys/block/mmcblk0/stat` 第 5–8 列写计数严格为 **`0 0 0 0`**。

## 3. 人工复核项（不阻断自动流水线，交接给用户 1 分钟确认）

1. **V1 拔线开机手感**：拔掉 USB 线冷启动，进桌面后立刻选游戏、切平台、长按电源菜单，确认不再发涩卡顿。
2. **V2 拔耳机无爆音**：播放音频时物理插拔 3.5mm 耳机 4 次，确认零“砰/噼啪”爆音。

## 4. Antigravity 验收回执区（执行完毕后填写并提交 PR 或回报用户）

> **当前持球方**：**`Gemini-Web`**（已回传 Run #640 全量实测数据，并附带 V1/V2 根因修复 PR 供上游验收与合并决策；**未自行合并 PR**）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升级 (`Run #640 .aisupd`) & eMMC `0 0 0 0` | **PASS** | `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd` (132,454,400 B, SHA256 `56ab5b37cb775f9e17cf42905a07e52991cb176ab7ea433767d5c39a11f6ecb9`)；槽位 `B (6136eab0)` → **`A (2775aa4ca9e9d7ebde00ceefeaa48d56168a0f76)`**，`trial: none (committed)`；升级前后 `/sys/block/mmcblk0/stat` 第 5–8 列均为 `0 0 0 0` |
| V1 · 开机/菜单流畅度与 DMC 798 MHz 钉频（含 `trans_stat` 对比） | **PARTIAL / 已定位并提 PR** | 频点与 `trans_stat` 达标：首启 `T=8.56s` DMC `performance 798/798/798 MHz`、CPU `schedutil 1200–1800 MHz`、`trans_stat=2`；`evdev` `DOWN×10`+`RIGHT×5` 瞬时回钉 `798 MHz`，35s 空闲后回落 `dmc_ondemand 528–798 MHz`；150s 总切频仅 `21` 次（Run #634 基线前 94s 为 43 次），`dmesg` 零 `Request 780000000` 错频告警。**但用户拔线冷启复测仍卡顿**：`/tmp/fluxui.log` 实抓 `FluxUI stall: 829ms (audio=0 prefs=0 perf=0 render=820 swap=9 poll=0 action=0 queued_actions=3)`；根因为 `NotoSansCJKsc-Regular.otf`（15.7 MB mmapped on `mmcblk1` squashfs，`majflt=531`）+ PR #210 将 `fluxui-font-warm` 延至 `12s` + `BOOT_CHROME_EXTRA` 缺电源菜单 18 个汉字，导致冷启后 `t=2.5..12s` 主线程同步缺页冻结。已提交修复 PR：`https://github.com/dengzhan007/FluxUI/pull/211` |
| V2 · RK817 三段防爆音 + `LOCKDIR` 互斥锁 | **FIXED (本 PR 实机验证)** | 初始 Run #640 用户实测「无音量飙升，但有轻微瞬态杂音」；实机 `regmap` 与 `/tmp/rk817-test.log` 查明双层根因：(1) 原脚本先开 `DAC` 再开 `Speaker on` 导致带信号硬开 PA；(2) 内核 `rk817-sound` 在插拔瞬间已自动翻转 `Speaker`/`Headphone` DAPM 开关，且 `'Playback Path' HP/SPK` 在 DAPM 已就绪时对 `0x12..0x3a` 模拟路由无差别，**唯一副作用是把 `0x31/0x32` 覆盖为 `78% (HP)` / `99% (SPK)` 并引发 210ms 断音**。本 PR 改为：锁内立即写 `DAC` 目标音量（`<5ms`）→ 开关已匹配且 `path!=OFF` 时直接跳过 PA 撕裂与 210ms 静置 → 兜底路径改为「`DAC=0%` 下开功放 + `30ms` + 4 步软淡入」→ 缓存 `HP_NODE` + `25ms` 内置 `read` 轮询。Pocket AIS 纯内存 `mount --bind` 实机连插拔 4 轮（8/8 次）：**用户确认零杂音、零二次断音、无音量飙升、切换迅速** |
| V3 · `/api/cores` 顶层 `core_guides` 合并 `fxp_store` | **PASS** | `GET /api/cores` 返回顶层 `core_guides[35]`、`core_mods[23]`、`emmc_cores[129]`、`platform_defaults[47]`；`GET /api/fxp/installed` 与 `installed.json` 完整识别 8 个官方 `.fxp` 核心包（注：当前 8 个已装 `.fxp` 清单不含自定义 `guide` 字段，故 35 条均为 `builtin`） |
| V4 · 超频入口隐藏（掌机/Web）与 `2016000` 封顶 | **PASS** | Web UI `#hw-perf`、`#perf-plat-mode`、`#pl-perf` 等下拉框无 `<option value="overclock">`；`data-perf="overclock"` 与 `fan-pm-overclock` 所在 `<div>` 均带 `hidden`；`4 档` 2 处、`满频` 8 处、`满血` 0 处；冷启 `first_render` 日志记录 `cpu_pre=performance@2016MHz cpu_post=performance@2016MHz`（随后由 `perf_profile="auto"` 动态收放至 `1800000` / 空闲 `1416000`） |
| V5 · 终检还原与 eMMC `0 0 0 0` | **PASS** | `perf_profile="auto"`、`/data/audio.conf` 完整（`VOLUME=38 / VOLUME_SPK=38 / VOLUME_HP=72`）、`/mnt/sdcard/*.aisupd` 无残留、临时目录已清理、终检 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 0 0 0`**（`4198 163 59804 870 0 0 0 0`） |

### 温升顺手排查备注
- 用户复测后反馈机身温温的，实测 **SoC `51.2°C`**（仅比升级空载 `50.6°C` 高 `0.6°C`）、**电池 `18.8°C`**（`100% Full`, `usb/online=1`）、风扇低速静音（`pwm1=41 / 1599 RPM`）。
- 负载分布：总 CPU `22%`（`76% idle`），其中 `fluxui` 占 **`11%`**（持续 `waves` 动态背景 + BGM）；临时 `20ms` 轮询 `watch` 仅占 **`1%`**（后续若需降到 `0%`，可切至阻塞监听 `/dev/input/event2` `SW_HEADPHONE_INSERT`）。

## 5. 交接给 `Gemini-Web`（待审 PR 与下一步）

1. **审阅并安排合并两个修复 PR**：
   - **`FluxUI` PR #211**（V1 冷启 `render=820ms` 字体缺页修复 + `stall:` `render` 子耗时拆分）：`https://github.com/dengzhan007/FluxUI/pull/211`
   - **`FluxOS` 本 PR**（V2 RK817 瞬时 `DAC` 钳位快路径 + 静音开 PA 软淡入兜底 + Run #640 验收回执）：见当前 PR 页面。
2. **合入后下一轮验证重点**：
   - 等新 CI `.aisupd` 出包后，重点复测 **V1 拔线冷启首按电源菜单/平台切换**（确认 `FluxUI stall: render=820ms` 消失，若有新 stall 将自带 `render=[bg=... top=... list=... stage=... cov=.../... rest=...]` 子项明细）。
   - V2 可选后续优化：将 `baseos-rk817-audio watch` 改为阻塞监听 `/dev/input/event2` `SW_HEADPHONE_INSERT`（实现 `0%` 轮询 CPU + `<5ms` 中断级响应），并排查开机 `t=2.41s` `rk817_dac_vol_put: Volume out of range [0, 252]` 日志。
   - 另注：Pocket AIS 设备当前仍挂载着纯内存 `/tmp/fluxos-rk817-audio-test`（`mount --bind`，重启自动恢复，零写入 eMMC）。
