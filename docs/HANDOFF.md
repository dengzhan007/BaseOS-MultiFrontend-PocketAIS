# FluxOS Run #401 真机 OTA 升级与双项联合验收回传交接单（默认 `skip1` 3/3 彻底无闪 PASS；`rk817` 未掉回 `0%` 但未触发自愈/强校；**新发现 `led-3562` 恒报 `capacity: -1%` 导致红灯常亮**）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成零编译、零代码改动真机 OTA 与双项联合验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` **Run #401**（`run_id=52233997115`，Slot `A`，`BASEOS_BUILD=bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798`，含 `FluxUI@69e355a139e920cdc5fd23a276dfb79bfa74c22e`，内核 `Linux pocket-ais 5.10.226 #1 SMP Mon Dec 28 05:46:20 UTC 2026 aarch64`）
- **升级前基线**：Slot `B`，`BASEOS_BUILD=80877c727571a0acc22d5037254e988af8e44117`
- **OTA 升级包**：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`122603520` bytes，SHA-256 `45dd005def7b78ae3f2117a0b39c769b85a65618d1df1c674ceb6969fd8b977f`）
- **验证日期**：`2026-12-28`
- **硬性约束核验**：
  - 全程**零本地编译、零代码改动、零直接推送 `main`**。
  - 全程**未创建** `/data/flux-drm-handoff.mode`（OTA 前、OTA 后及 3 次真冷启均确认 `No such file or directory`）。
  - **绝对未触碰/写入内置 eMMC `/dev/mmcblk0*`**；最终 `/sys/block/mmcblk0/stat` 原始输出（第 5–8 列写入严格为 **`0 / 0 / 0 / 0`**）：
    ```text
        4207      125    57728      799        0        0        0        0        0     1184      799        0        0        0        0        0        0
    ```

---

## 核心结论汇总

| 验收项 | 结果 | 关键证据 |
| :--- | :--- | :--- |
| **1. OTA 升级至 Run #401** | **PASS** | `BASEOS_BUILD=bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798`，内核时间 `Mon Dec 28 05:46:20 UTC 2026`，Slot `A`（`active LBA 294912, inactive LBA 819200, 524288 sectors`），`trial: none (committed)`。 |
| **2. 默认 `skip1` 冷启无闪回归（≥3 次真冷启）** | **PASS (3/3)** | 3 次真冷启均无 `/data/flux-drm-handoff.mode`，`FLUX_DRM_HANDOFF_MODE=skip1` 与 `LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so` 均直接生效，均命中 `noop_same_fb (armed)` + `mode=skip1 cur_fb=129 skipped_fb=131 (1024x768)`，无 `failed errno=` / `post_handoff SETCRTC`；肉眼 **3/3 正常进入 FluxOS、3/3 彻底无黑闪**（OTA 首次自动重启同样命中 `skip1`，用户未盯屏）。 |
| **3. `rk817_battery` 1000 倍单位修复 + 自愈验收** | **PARTIAL / 未掉回 `0%`，但未满足自愈与强校阈值** | 1) 不再出现 `99980 -> 100`，`CAPACITY` 保持 `28% -> 29%`、`CAPACITY_LEVEL=Normal`，未掉回 `0%` / `Critical`。<br>2) **未命中 `dsoc unit self-heal:` 与 `dsoc force calib:`**：OTA 前设备已从早先的 `0%` 充至 `23%`（`VOLTAGE_NOW=4.262V`），OTA 后升至 `28% -> 29%`，均不在 `pre_soc > 0 && pre_soc <= 100` 自愈区间；关机 **~97s**（RTC `05:58:25` → 开机折算约 `06:00:02`）后也因 `abs(ocv_soc - pre_soc)` 未达 `80 * 1000`（`100000 - 29000 = 71000 < 80000`）而未触发 `force calib`。<br>3) **`CHARGE_COUNTER` 仍停留在 `1`**，`VOLTAGE_NOW` 全程 `4.254–4.262V` 但 UI/sysfs 电量停在 `29%`（`TIME_TO_FULL_NOW` 为 `0 -> 4 -> 5 -> 7`）。 |
| **4. 电源灯恢复绿灯验收** | **FAIL（新锁定 `led-3562` 问题）** | 从 OTA 前（`CAPACITY=23%`）到 Run #401 OTA 后首次启动（`28% -> 29%`）及 3 次真冷启（`29%`），肉眼**电源灯始终为红色**。`/sys/devices/platform/power-leds/status` **每次启动（含 `uptime=80.29s`）均恒报 `capacity: -1%` / `red: 1 (threshold 20, below)` / `green: 0 (threshold 20, above)`，`green=0 red=255`**，即使 `/sys/class/power_supply/battery/capacity` 已为 `23 / 28 / 29`（均 `> 20`）。 |

### 给 `Gemini-Web` 的下一步建议
1. **默认 `skip1` 已可收口**：Run #401 默认 `skip1` 在开箱无 override 条件下实现 **3/3 真冷启正常进入 FluxOS + 3/3 彻底无黑闪 + 4/4 日志零错误**（含 OTA 首启）。
2. **`led-3562` 恒报 `capacity: -1%` 需单独修复**：当前即便 `battery/capacity` 已达 `28–29%`（高于 `battery_threshold=20`），`power-leds/status` 仍全程卡死 `capacity: -1%` 并点亮红灯。建议排查 `led-3562` 读取 `battery` `power_supply` 的时机/失败重试/轮询更新逻辑（`probe` 在 `1.24–1.35s`，可能早于 `rk817-battery` 就绪或未正确更新缓存）。
3. **`rk817_battery` 电量偏差与 `CHARGE_COUNTER=1` 仍待进一步确认**：目前 `VOLTAGE_NOW=4.261V`（接近满电）但 `CAPACITY` 仅 `29%`、`CHARGE_COUNTER=1`。因 `100% - 29% = 71% < 80%`，补丁中的 `force calib`（`80 * 1000` 阈值）和 `dsoc unit self-heal`（`1..100` 区间）在当前状态下均不会触发。可评估是否需要：
   - 放宽/修正 `pwroff_min > 0` 下的 `force calib` 阈值（例如原厂 `80` 对应的是 `8%` 还是 `80%`？若为 `0.08%` vs `80%` 需核对单位）；
   - 或核查为何 `CHARGE_COUNTER=1` 且 `CAPACITY` 从 `23%` 缓升至 `29%` 后停滞。

---

## 汇总表（OTA 首启 + 3 次真冷启）

| 启动轮次 | `FLUXUI_PID` | 断电时长 | `FLUX_DRM_HANDOFF_MODE` | `[drm-handoff]` 关键输出 | 错误/回退 | 肉眼系统 & 黑闪 | `CAPACITY` / `V_NOW` / `CHARGE_COUNTER` | `power-leds/status` | 肉眼灯色 & UI 电量 | `mmcblk0/stat` 5–8 列 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| OTA 前基线 (`80877c72`) | `215` | — | `pageflip` | `noop_same_fb (armed)` + `mode=pageflip 129 -> 131` | 无 | — | `23` / `4262000` / `1` | `capacity: -1%`, `red: 1`, `green: 0` | — | `0 0 0 0` |
| OTA 首启 (`bd60ee7d`) | `247` | 热重启 | `skip1` | `noop_same_fb (armed)` + `mode=skip1 cur_fb=129 skipped_fb=131` | 无 | 未盯屏 | `28`→`29` / `4254000`→`4261000` / `1` | `capacity: -1%`, `red: 1`, `green: 0` | **红灯，29%** | `0 0 0 0` |
| **真冷启 #1** | `215` | **~97s** | `skip1` | `noop_same_fb (armed)` + `mode=skip1 cur_fb=129 skipped_fb=131` | 无 | **正常进入，无黑闪** | `29` / `4261000` / `1` | `capacity: -1%`, `red: 1`, `green: 0` | **红灯，29%** | `0 0 0 0` |
| **真冷启 #2** | `219` | 短断电 | `skip1` | `noop_same_fb (armed)` + `mode=skip1 cur_fb=129 skipped_fb=131` | 无 | **正常进入，无黑闪** | `29` / `4262000` / `1` | `capacity: -1%`, `red: 1`, `green: 0` | **红灯，29%** | `0 0 0 0` |
| **真冷启 #3** | `211` | 短断电 | `skip1` | `noop_same_fb (armed)` + `mode=skip1 cur_fb=129 skipped_fb=131` | 无 | **正常进入，无黑闪** | `29` / `4261000` / `1` | `capacity: -1%`, `red: 1`, `green: 0` | **红灯，29%** | `0 0 0 0` |

---

## 原始日志与证据

### 0. OTA 前基线（`80877c727571a0acc22d5037254e988af8e44117`，Slot `B`）
```text
ls: /data/flux-drm-handoff.mode: No such file or directory
version: 0.1.0-rk3562-alpha (80877c727571a0acc22d5037254e988af8e44117)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=2000
POWER_SUPPLY_VOLTAGE_NOW=4262000
POWER_SUPPLY_CAPACITY=23
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_CHARGE_COUNTER=1
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
green=0 red=255
    4256      150    60002      862        0        0        0        0        0     1197      862        0        0        0        0        0        0
```

### 1. OTA 后首次启动（`PID=247`，`uptime=45.04s` / `80.29s`，Slot `A`）
```text
Linux pocket-ais 5.10.226 #1 SMP Mon Dec 28 05:46:20 UTC 2026 aarch64 Linux
BASEOS_BUILD=bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798
version: 0.1.0-rk3562-alpha (bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
ls: /data/flux-drm-handoff.mode: No such file or directory
[    1.301025] rk817-battery rk817-battery: DMA mask not set
[    1.301143] rk817-battery rk817-battery: fb_temperature missing!
[    1.301148] rk817-battery rk817-battery: energy_mode missing!
[    1.301155] rk817-battery rk817-battery: zero_reserve_dsoc missing!
[    1.301164] rk817-battery rk817-battery: low_power_sleep missing!
[    1.355416] led-3562 power-leds: red registered (below threshold)
[    1.355486] led-3562 power-leds: green registered (above threshold)
[    1.355501] led-3562 power-leds: charge monitoring enabled
[    1.355506] led-3562 power-leds: led-3562 loaded (2 LEDs)
POWER_SUPPLY_NAME=battery
POWER_SUPPLY_TYPE=Battery
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=-60000
POWER_SUPPLY_VOLTAGE_NOW=4254000
POWER_SUPPLY_HEALTH=Good
POWER_SUPPLY_CAPACITY=28
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_TEMP=188
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_CHARGE_FULL=3675000
POWER_SUPPLY_CHARGE_FULL_DESIGN=3675000
POWER_SUPPLY_TIME_TO_FULL_NOW=0
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
green=0 red=255
```
`uptime=80.29s` 复查（仍无变化）：
```text
POWER_SUPPLY_CURRENT_NOW=2000
POWER_SUPPLY_VOLTAGE_NOW=4259000
POWER_SUPPLY_CAPACITY=28
POWER_SUPPLY_CHARGE_COUNTER=1
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
green=0 red=255
```
关机前快照（`rtc=05:58:25`，用户肉眼：**红灯，29%**）：
```text
POWER_SUPPLY_CURRENT_NOW=1000
POWER_SUPPLY_VOLTAGE_NOW=4261000
POWER_SUPPLY_CAPACITY=29
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_CHARGE_COUNTER=1
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
green=0 red=255
```
`FLUXUI_PID=247`（`/proc/247/environ` + `/tmp/fluxui.log`）：
```text
FLUX_DRM_HANDOFF_MODE=skip1
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=2.799s pid=247 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.093s pid=247 stage=before_crossfade_first_swap] upload_ms=280 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=5.094s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=5.096s mode=skip1 crtc=71 cur_fb=129 skipped_fb=131 (1024x768)
FluxUI disp_trace [t=5.096s pid=247 stage=after_crossfade_first_swap] swap_ms=2 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.419s pid=247 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.423s pid=247 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
```

### 2. 真冷启 #1（完全关机 **~97s**，`rtc=05:58:25` → `06:00:34` at `uptime=31.96s`，`PID=215`）
- 肉眼观感：**正常进入 FluxOS，无黑闪，红灯，29%**
```text
ls: /data/flux-drm-handoff.mode: No such file or directory
[    1.199935] rk817-battery rk817-battery: DMA mask not set
[    1.200054] rk817-battery rk817-battery: fb_temperature missing!
[    1.200061] rk817-battery rk817-battery: energy_mode missing!
[    1.200070] rk817-battery rk817-battery: zero_reserve_dsoc missing!
[    1.200077] rk817-battery rk817-battery: low_power_sleep missing!
[    1.256181] led-3562 power-leds: red registered (below threshold)
[    1.256251] led-3562 power-leds: green registered (above threshold)
[    1.256283] led-3562 power-leds: charge monitoring enabled
[    1.256287] led-3562 power-leds: led-3562 loaded (2 LEDs)
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=42000
POWER_SUPPLY_VOLTAGE_NOW=4261000
POWER_SUPPLY_CAPACITY=29
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_TIME_TO_FULL_NOW=4
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
green=0 red=255
FLUX_DRM_HANDOFF_MODE=skip1
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=1.848s pid=215 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.461s pid=215 stage=before_crossfade_first_swap] upload_ms=271 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=3.462s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=3.465s mode=skip1 crtc=71 cur_fb=129 skipped_fb=131 (1024x768)
FluxUI disp_trace [t=3.465s pid=215 stage=after_crossfade_first_swap] swap_ms=2 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.788s pid=215 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.792s pid=215 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
    4241       91    57728      825        0        0        0        0        0     1207      825        0        0        0        0        0        0
```

### 3. 真冷启 #2（`rtc=06:01:42` at `uptime=27.99s`，`PID=219`）
- 肉眼观感：**正常进入 FluxOS，无黑闪，红色，29%**
```text
ls: /data/flux-drm-handoff.mode: No such file or directory
[    1.182276] rk817-battery rk817-battery: DMA mask not set
[    1.182399] rk817-battery rk817-battery: fb_temperature missing!
[    1.182403] rk817-battery rk817-battery: energy_mode missing!
[    1.182412] rk817-battery rk817-battery: zero_reserve_dsoc missing!
[    1.182419] rk817-battery rk817-battery: low_power_sleep missing!
[    1.238867] led-3562 power-leds: red registered (below threshold)
[    1.238933] led-3562 power-leds: green registered (above threshold)
[    1.238948] led-3562 power-leds: charge monitoring enabled
[    1.238953] led-3562 power-leds: led-3562 loaded (2 LEDs)
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=39000
POWER_SUPPLY_VOLTAGE_NOW=4262000
POWER_SUPPLY_CAPACITY=29
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_TIME_TO_FULL_NOW=5
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
green=0 red=255
FLUX_DRM_HANDOFF_MODE=skip1
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=0.988s pid=219 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.602s pid=219 stage=before_crossfade_first_swap] upload_ms=268 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=2.603s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=2.606s mode=skip1 crtc=71 cur_fb=129 skipped_fb=131 (1024x768)
FluxUI disp_trace [t=2.606s pid=219 stage=after_crossfade_first_swap] swap_ms=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.929s pid=219 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.933s pid=219 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
    4271      135    60002      854        0        0        0        0        0     1207      854        0        0        0        0        0        0
```

### 4. 真冷启 #3（`rtc=06:02:16` at `uptime=19.48s`，`PID=211`）
- 肉眼观感：**正常进入 FluxOS，无黑闪，红色，29%**
```text
BASEOS_BUILD=bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798
version: 0.1.0-rk3562-alpha (bd60ee7d22fbbe38ba2a5e900c9d1ccb0a6a8798)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
ls: /data/flux-drm-handoff.mode: No such file or directory
[    1.188127] rk817-battery rk817-battery: DMA mask not set
[    1.188279] rk817-battery rk817-battery: fb_temperature missing!
[    1.188284] rk817-battery rk817-battery: energy_mode missing!
[    1.188293] rk817-battery rk817-battery: zero_reserve_dsoc missing!
[    1.188301] rk817-battery rk817-battery: low_power_sleep missing!
[    1.246038] led-3562 power-leds: red registered (below threshold)
[    1.246150] led-3562 power-leds: green registered (above threshold)
[    1.246173] led-3562 power-leds: charge monitoring enabled
[    1.246180] led-3562 power-leds: led-3562 loaded (2 LEDs)
POWER_SUPPLY_STATUS=Charging
POWER_SUPPLY_CURRENT_NOW=38000
POWER_SUPPLY_VOLTAGE_NOW=4261000
POWER_SUPPLY_CAPACITY=29
POWER_SUPPLY_CAPACITY_LEVEL=Normal
POWER_SUPPLY_CHARGE_COUNTER=1
POWER_SUPPLY_TIME_TO_FULL_NOW=7
capacity: -1%
red: 1 (threshold 20, below)
green: 0 (threshold 20, above)
green=0 red=255
FLUX_DRM_HANDOFF_MODE=skip1
LD_PRELOAD=/opt/fluxui/lib/libflux_drm_handoff.so
FluxUI disp_trace [t=1.033s pid=211 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.652s pid=211 stage=before_crossfade_first_swap] upload_ms=270 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[drm-handoff] t=2.653s noop_same_fb crtc=71 fb=129 (1024x768) -> return 0 (armed)
[drm-handoff] t=2.655s mode=skip1 crtc=71 cur_fb=129 skipped_fb=131 (1024x768)
FluxUI disp_trace [t=2.655s pid=211 stage=after_crossfade_first_swap] swap_ms=2 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.979s pid=211 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.983s pid=211 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
NO_FALLBACK_OR_ERR
    4207      125    57728      799        0        0        0        0        0     1184      799        0        0        0        0        0        0
```
