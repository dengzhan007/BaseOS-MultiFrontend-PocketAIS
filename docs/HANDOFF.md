# Pocket AIS 全自动升级与总验收交接单（2027-01-01 · Run #634 + FluxUI `5a9bd29c` + Extensions #15）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` + `FluxOS-Extensions` 三仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。凡可通过 `gh` / `adb` / `curl` / `sysfs` / `evdev` / 日志与文件校验完成的项目必须自主闭环跑完；仅需物理拔线手感、3.5mm 耳机听觉或主观目视的 2 处项目不阻断流水线，统一留在文末人工复核区。
> - **目标制品（已全部 CI 全绿，直接下载，无需重编）**：
>   - **`FluxOS` Run #634**：`https://github.com/dengzhan007/FluxOS/actions/runs/53110296303`（5/5 Job 全绿）
>     - `FluxOS` `main @ 6136eab004be36f6909036b60d4d5f6bede0243c`（含 PR #232、#234、#235）
>     - `FluxUI` `main @ 5a9bd29c05cbf64672a3e945cbb24fd5cf2bfda3`（含 PR #202、#203、#204、#205、#206、#207、#208）
>     - 关键制品：`baseos-pocket-ais-update-634`（`.aisupd`）与 `baseos-pocket-ais-uboot-boot-634`（含超频补丁版 `rk3562-ais.dtb`）
>   - **`FluxOS-Extensions` Run #15**：`https://github.com/dengzhan007/FluxOS-Extensions/actions/runs/53107819806`（8/8 aarch64 `.fxp` 核心包全绿，`main @ 59437324`）
>   - 注：若本交接单合入触发了仅文档构建，Run #634 二进制与代码基线完全一致，直接下载 **Run #634** 即可。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（升级前、升级后首启、超频压测后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. **禁止在 `adb` 会话中断开自身 USB 通道**：严禁切换 USB OTG 角色离 `adb`。
4. **严禁破坏用户长期数据**：修改 `user_prefs.json`、`/data/audio.conf`、默认核心或安装测试 `.fxp` 前先备份原状态；压测与功能测试结束后**必须还原**性能模式为 `auto`（或升级前原值），卸载临时测试 `.fxp`（正式 8 个核心包可按用户需要保留或清理并在回执中写明）。
5. **超频安全护栏**：`rk3562-ais.dtb` 覆盖到 TF 卡 `/dev/mmcblk1p1`（`BASEOS_BOOT`）前，先备份原文件为 `rk3562-ais.dtb.bak`；如写入后出现无法开机，随时可在 PC 读卡器把 `.bak` 改回原名恢复。

## 1. 全自动升级流水线（`.aisupd` + `rk3562-ais.dtb`）

```bash
# 1. 下载 Run #634 升级包与 boot 产物（含超频 DTB）及 Extensions Run #15 核心包
mkdir -p /tmp/run634-verify/update /tmp/run634-verify/boot /tmp/run634-verify/fxp
gh run download 53110296303 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-634 -D /tmp/run634-verify/update
gh run download 53110296303 -R dengzhan007/FluxOS -n baseos-pocket-ais-uboot-boot-634 -D /tmp/run634-verify/boot
gh run download 53107819806 -R dengzhan007/FluxOS-Extensions -D /tmp/run634-verify/fxp

# 2. 升级前记录 eMMC 写计数与当前槽位
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 备份并替换 BASEOS_BOOT (/dev/mmcblk1p1) 上的 rk3562-ais.dtb（仅操作 mmcblk1p1，严禁碰 mmcblk0！）
adb push /tmp/run634-verify/boot/rk3562-ais.dtb /tmp/rk3562-ais.dtb.new
adb shell "mkdir -p /tmp/bootp1 && mount /dev/mmcblk1p1 /tmp/bootp1 && \
  [ -f /tmp/bootp1/rk3562-ais.dtb.bak ] || cp /tmp/bootp1/rk3562-ais.dtb /tmp/bootp1/rk3562-ais.dtb.bak && \
  cp /tmp/rk3562-ais.dtb.new /tmp/bootp1/rk3562-ais.dtb && sync && umount /tmp/bootp1 && rmdir /tmp/bootp1"

# 4. 推送 .aisupd 并执行 A/B 升级与重启
AISUPD=$(ls /tmp/run634-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename "$AISUPD")"
adb wait-for-device
sleep 8

# 5. 核验升级后槽位、commit 与 eMMC 零写入
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
```

## 2. 全自动化实机验收矩阵（V1–V6）

### V1 · 冷启响应与主界面切频异步化（FluxUI #203 + #205）
- 检查 `fluxui` 日志（`/tmp/fluxui.log` 或 `dmesg`/journal），确认无 `panic`/`error`、无开机过渡后阻塞，且有后台异步切频线程（无主线程同步阻塞写 sysfs）。
- 通过 `evdev` 模拟连续 `DOWN`×10 与 `RIGHT`×5 切平台，确认无 `FluxUI stall:` 长卡顿告警。
- *注：拔掉 USB 线后的物理按键手感留到文末人工复核。*

### V2 · 音频双通道独立记忆与 `amixer -s` 批处理切通路（FluxOS #232 + #234、FluxUI #202）
- 核验 `/usr/sbin/baseos-audio-watch`（或对应音频守护脚本）已包含 `amixer -s` 批处理切通路及 `VOLUME_HP` 未定义保护，且轮询间隔为 `2s`。
- 备份 `/data/audio.conf`，核验其中 `VOLUME_SPK` 与 `VOLUME_HP` 可独立读写；调用一次批处理切换逻辑无报错退出（不修改当前有效播放状态），测完还原。
- *注：物理插拔 3.5mm 耳机听觉确认无爆音留到文末人工复核。*

### V3 · 扩展中心与 8 个 aarch64 `.fxp` 核心包（FluxUI #204 + #206、FluxOS-Extensions #1 + #2）
- 抽测通过 Web API 上传至少 3 个核心 `.fxp`（建议覆盖 Batch 1 `gpsp` / `melondsds` 与 Batch 2 `fbneo` / `mupen64plus_next` / `ppsspp` / `yabasanshiro`）：
  ```bash
  curl -sf -X POST -F "file=@<path-to-core>.fxp" http://<device-ip>:8080/api/fxp/install
  ```
  （若用 `adb forward tcp:18080 tcp:8080`，统一访问 `http://127.0.0.1:18080` 即可，不依赖 Wi-Fi IP！）
- 校验：
  1. 返回 `ok: true`，aarch64 ELF 校验通过；
  2. `GET /api/fxp/installed` 列出已安装记录，TF 卡 `Cores/*.so` 实际落盘；
  3. 无需重启，`GET /api/cores` 立即可见新发现的 `tf_fxp` 核心（`core_mods` 与 `platform_defaults` 均包含）。
  4. 校验独立模拟器（`ppsspp` / `yabasanshiro`）与 TF `.fxp` libretro 核心共存且未互相错配。

### V4 · Web 端「平台默认核心与核心指南」+ `.fxp` manifest `guide` 优先级（FluxUI #206 + #207）
- 校验 `GET /api/cores` 返回的 `platform_defaults` 与 `core_guides` 字段完整，各平台 `source` 徽章（`user_override` / `tf_direct_takeover` / `tf_shadow` / `standalone` / `builtin`）逻辑准确。
- 测试 `POST /api/cores/platform-default` 切换某平台默认核心并再次 `GET /api/cores` 验证持久化，测完切回 `"default"` 还原。
- 构造一个极简测试 `.fxp`（`pack.json` 中包含自定义 `"guide": { "tagline": "FXP 指南测试", "summary": "...", "pros": ["..."], "recommended_perf": "满频" }`，附带最小有效 aarch64 `.so` 或复用已下载 `.so`），上传安装后验证：
  - `GET /api/cores` 中对应核心的 `guide.source == "fxp"` 且 `guide.tagline == "FXP 指南测试"`，留空字段自动回退内置指南；
  - 测完通过 `/api/fxp/uninstall` 卸载测试包，确认恢复 `guide.source == "builtin"`。

### V5 · 性能档位「满频」更名 + RK3562 2.2 GHz 超频实测（FluxOS #235 + FluxUI #208）
1. **冷启安全基线校验**（刚重启完、未手动切超频）：
   ```bash
   adb shell "cat /sys/devices/system/cpu/cpufreq/policy0/scaling_available_frequencies"
   adb shell "cat /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq"
   adb shell "cat /sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq"
   ```
   - 预期：`scaling_available_frequencies` 末尾包含 **`2160000 2208000`**；冷启默认 `scaling_max_freq` 为 **`2016000`**（安全封顶生效）。
2. **Web UI 与 API 5 档校验**：
   - `curl -sf http://127.0.0.1:18080/ | grep -oE '满频|超频|满血' | sort | uniq -c` → 应存在 `满频` 与 `超频`，**零 `满血` 残留**。
3. **「满频」（`max`）锁频校验**：
   - `POST /api/system/hardware` 设置 `perf_profile: "max"`（并在进入游戏上下文或直接检查 `apply_perf_profile` 生效值），确认 `scaling_max_freq == 2016000`（不误触 2.2 GHz）。
4. **「超频」（`overclock`）2.208 GHz 关键验证**：
   - 设置 `perf_profile: "overclock"`（并触发游戏上下文，或直接写入 `2208000` 到 `policy0/scaling_max_freq` + `scaling_min_freq` + `performance` governor 双重验证）：
     ```bash
     adb shell "cat /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq; \
                cat /sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq; \
                cat /sys/kernel/debug/clk/clk_summary 2>/dev/null | grep -iE 'armclk|apll' | head -n 5; \
                cat /sys/class/thermal/thermal_zone0/temp"
     ```
   - **核心判定**：记录 `scaling_cur_freq` 与 `clk_summary` 实际读数——确认当前 BL31 SCMI 是否直接放行 **`2208000`**，还是被钳位在 `2016000`。
   - 若成功跑上 `2208000`：做 60 秒 4 核满载（如 `for i in 1 2 3 4; do yes >/dev/null & done; sleep 60; killall yes`），每 10 秒采集一次 `scaling_cur_freq`、`thermal_zone0/temp` 和风扇 PWM 占空比（确认 `follow_perf` 联动疾风），并检查 `dmesg` 无软重启/电压告警/kernel oops。
   - 测完**务必还原** `perf_profile` 为 `auto` 并验证 `scaling_max_freq` 降回安全值。

### V6 · 收尾终检
- 确认 `/sys/block/mmcblk0/stat` 第 5–8 列写计数仍为 **`0 0 0 0`**。
- 清理 `/tmp/run634-verify` 与设备侧临时测试文件。

## 3. 人工复核项（不阻断自动流水线，交接给用户 1 分钟目视/听觉确认）
1. **V1 拔线手感**：拔掉 USB 线，连续上下选游戏、左右切平台确认无卡顿。
2. **V2 拔耳机无爆音**：播放声音时物理拔出 3.5mm 耳机，确认无“砰/噼啪”爆音。
3. **V6 关于页观感**：掌机端打开「关于」弹窗确认分类卡片排版与滚动正常。

## 4. Antigravity 验收回执区（执行完毕后填写并提交 PR 或回报用户）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升级 (`aisupd` + `rk3562-ais.dtb`) & eMMC `0 0 0 0` | **PASS** | 升级前 `e56b913b` slot `A` (`committed`) → 升级后 **`6136eab004be36f6909036b60d4d5f6bede0243c`** slot **`B`** (`committed`)；`rk3562-ais.dtb.bak` 已备份（`efbccf8c...`），新 DTB `7e284da4...`；全程 `mmcblk0/stat` 写计数 **`0 0 0 0`**。 |
| V1 · 冷启与切频异步流畅度 | **PASS（开机期优化跟进中）** | `boot_timing: uptime_start=2530ms uptime_ui=4940ms total=2413ms`（复启 `1327ms`），`fluxui-perf` 线程存活，`evdev` 注入 `DOWN×10`/`RIGHT×5` 零 `stall/panic/error`。人工反馈拔线稳态不卡，但**开机阶段选游戏/切平台及长按电源菜单卡顿**；查明 `time_in_state` 前 94s 有 81.2s 在 `600 MHz`、GPU 98.7% 在 `300 MHz` 且 DMC 切频 43 次，已提交 `FluxUI` 开机 15s 保护窗修复。 |
| V2 · 双通道音频与 `amixer -s` 校验 | **PASS（防爆音延时 + 锁串行修复）** | 自动化确认 `amixer -s`、`VOLUME_HP` 未定义保护与双通道独立持久化正常（还原 `VOLUME=38 / SPK=38 / HP=72`）。人工复核原版拔耳机仍有 1 次爆音；热测 `/tmp/test-antipop.sh`（`30ms + 150ms + 20ms` 稳定延时）后 4 次插拔仅第 2 次偶发爆音（根因：`FluxUI` 仍调旧版无延时脚本产生竞态）。本 PR 已在 `baseos-rk817-audio` 内加入 `LOCKDIR` 互斥锁 + 三段式防爆音延时 + `250ms` 轮询。 |
| V3 · 扩展中心与 `.fxp` 核心包 | **PASS** | Run #15 全部 8/8 `.fxp` 安装就绪（`ok: true`），`Cores/*.so` 落盘，`/api/cores` 即时可见；`ppsspp`/`yabasanshiro` 为 `tf_direct_takeover` 与独立模拟器共存，`mupen64plus_next`/`fbneo`/`easyrpg` 为 `tf_shadow`。 |
| V4 · 默认核心切换与 `.fxp` `guide` 优先 | **PASS（已修顶层合并）** | `POST /api/cores/platform-default` 切换 `gba` → `tf-gba-gpsp`（`user_override`）并还原成功；`core_mods`/`platform_defaults` 中 `guide.source == "fxp"` 优先且留空回退内置。发现 2 处小差异：① 顶层 `core_guides` 原未合并 `fxp_store`（已在 `FluxUI` 修复）；② 实际卸载路由为 `DELETE /api/fxp/{id}`。 |
| V5 · 「满频」2.0G & 「超频」2.2G（BL31 SCMI 实测） | **2.0G PASS / 2.2G BLOCKED** | Web UI `满频: 8 / 超频: 8 / 满血: 0`。`max` 准确锁定 `2016000`。新 DTB 暴露 `scaling_available_frequencies: 408000..2016000 2160000 2208000`，但 **`bl31-v1.23` SCMI 对 `2160000` 和 `2208000` 均返回 `-22` (`-EINVAL`)，钳位在 `2016000`**（`scmi_clk_cpu=2016000000`，`vdd_cpu=1100000uV`，稳压范围 `500–1350 mV`）。在可达最高频 `2016000` 下 60s 4 核满载：`47.29°C → 68.05°C`，风扇 PWM `0 → 194`（`0 → 7670 RPM`），`dmesg` 零 oops/panic/电压/过温告警。 |
| V6 · 终检还原与 eMMC `0 0 0 0` | **PASS** | 人工确认关于页观感正常；已还原 `perf_profile="auto"`（`schedutil 408–1416 MHz`）、`/data/audio.conf` 原值，保留 8 个官方 `.fxp`，清理临时文件。终检 `mmcblk0/stat` 写计数 **`0 0 0 0`**。 |
