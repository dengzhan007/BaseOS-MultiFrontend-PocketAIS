# FluxOS Run #378 联合真机诊断回传交接单（方案 B：3s 延迟隔离单闪归属 + 方案 C：偶发慢冷启排查）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成零编译、零刷机联合诊断并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #378（Slot B，`BASEOS_BUILD=bdd5a46184df8872992681552371ec0eea178db7`）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **诊断日期**：`2026-12-28`
- **硬性约束核验**：
  - 全程**零编译、零刷机、零直接推送 `main`**，未触碰/写入内置 eMMC `/dev/mmcblk0*`。
  - 方案 B 临时延迟注入通过 `/data/fluxui-override/fluxui`（位于 TF 卡 `/dev/mmcblk1p3`）实现，**未修改 rootfs `/usr/sbin/frontend-session`**；测试后已 `rm -f /data/fluxui-override/fluxui && sync` 并验证还原干净（仅剩历史 `fluxui.run351.bak`，`/proc/$(pidof fluxui)/environ` 确认无 `FLUXUI_BIN_OVERRIDE`）。
  - 全程 **5 次**采样 `/sys/block/mmcblk0/stat`（基线 / 方案 B / 方案 C #1–#3），第 5–8 列（写请求 / 合并 / 扇区 / 耗时）全部严格为 **`0 / 0 / 0 / 0`**。

---

## 核心结论汇总

| 诊断项 | 结论 | 关键证据 |
| :--- | :--- | :--- |
| **方案 B：最后一下极短单闪归属** | **100% 锁定：现象 2（SDL2 KMSDRM 首次切 FB 侧）** | 在 `fluxui` 前注入纯 `sleep 3` 后，用户肉眼确认**前 3+ 秒 bootlogo 全程纹丝不动**，仅在 `DIAG_DELAY_END` 后、紧贴 UI 淡入前那一瞬间出现极短单闪。完全排除内核 `vop2_crtc_atomic_enable`、`dw_mipi_dsi_bridge_atomic_enable`、`baseos-init`、`mmc2`、`ewdbd`。 |
| **方案 C：偶发慢冷启（`uptime_start=1810ms`）** | **本轮 3/3 未复现（全部快冷启 `980–990ms`），但定位到强历史相关性与两项重要线索** | 1) 方案 C 3 次干净冷启 `uptime_start=990 / 990 / 980ms`、`Startup=1.82–1.83s`（`0.85–0.87s Linux to menu`），`uboot_sd_uhs` 覆盖 `sdr104,198,3` / `198,5` / `198,10` 均快启，**排除 U-Boot TF UHS 调谐重试次数**。<br>2) `baseos-boot.log` 显示近 5 轮 OTA 的全部 `1.53–3.70s` 慢启动尖峰**几乎全部出现在 OTA 确认首启或 OTA 后第 1 次冷启**（稳态冷启稳定 `0.83–0.88s`）。<br>3) 方案 B 中 `upload_ms` 从常规 `263–303ms` 升至 **`432ms`**，恰好与 `EXT4-fs (mmcblk0p4): mounted` (`6.311s`) 紧邻 `after_first_render` (`6.324s`) 重叠。 |
| **临时改动还原 & eMMC 红线** | **`PASS`** | `/data/fluxui-override/` 仅剩原有 `fluxui.run351.bak`；`5/5` 次 `mmcblk0/stat` 写入严格为 **`0 / 0 / 0 / 0`**。 |

---

## 1. 方案 B：3 秒延迟隔离“内核 DSI 单闪” vs “SDL2 KMSDRM 首次切 FB 单闪”

### 1.1 注入与还原方式
- **注入点**：`/usr/sbin/frontend-session:183` 原生支持 `/data/fluxui-override/fluxui`（`chmod +x`，199 B，纯 LF，无 rootfs 改动）：
  ```sh
  #!/bin/sh
  read -r _u _ < /proc/uptime
  echo "DIAG_DELAY_START uptime=$_u" > /dev/kmsg
  sleep 3
  read -r _u _ < /proc/uptime
  echo "DIAG_DELAY_END uptime=$_u" > /dev/kmsg
  exec /opt/fluxui/bin/fluxui "$@"
  ```
- **还原核验**：采集完毕后立即执行 `rm -f /data/fluxui-override/fluxui && sync`；`ls -la /data/fluxui-override/` 仅剩既有 `fluxui.run351.bak`；方案 C #1 中检查 `/proc/$(pidof fluxui)/environ` 无任何 `FLUXUI_BIN_OVERRIDE` 残留。

### 1.2 用户视觉观察结果
- **结论：现象 2（SDL2 KMSDRM 首次切 FB 侧）**
  - 开机后前 3 秒多 bootlogo **全程纹丝不动**；直到 `sleep 3` 延迟结束、紧贴 UI 淡入前那一瞬间才闪了一下。
  - 彻底排除开机前 2 秒内内核 `vop2_crtc_atomic_enable`（`1.126s`）、`fb0: rockchipdrmfb`（`1.138s`）、`dw_mipi_dsi_bridge_atomic_enable`（`1.609s`）、`baseos-init`（`1.577–1.785s`）以及延迟期间并发的 `rk817-pmic`（`3.599s`）、`ewdbd`（`3.948s`）、`mmc2` SDIO rescan（`4.207s`）。

### 1.3 方案 B 完整关键时间轴（`CLOCK_MONOTONIC` 对齐）

| `dmesg` (s) | FluxUI `t` (s) | 事件 | 关键状态 / 备注 |
| ---: | ---: | :--- | :--- |
| `0.828087` | — | `Booting Linux on physical CPU 0x0000000000` | `uboot_sd_uhs=sdr104,198,3`；`boot-clock-handoff=0.88 0.962 0.884 1.845` |
| `0.844594` | — | `OF: fdt: Reserved memory: failed to reserve memory for node 'drm-logo@00000000'` | 既有点 |
| `1.126047` | — | `vop2_crtc_atomic_enable` | `1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000` |
| `1.138303` | — | `fb0: rockchipdrmfb frame buffer device` | — |
| `1.577320` | — | `baseos: rk3562 baseos-init start` | — |
| `1.608590` | — | `dw_mipi_dsi_bridge_atomic_enable` | `final DSI-Link bandwidth: 408 x 4 Mbps` |
| `1.784818` | — | `baseos: rk3562 baseos-init done` | — |
| **`1.849999`** | — | **`DIAG_DELAY_START uptime=0.88`** | 临时 `sleep 3` 开始 |
| `3.599344` | — | `baseos: rk817-pmic cleared POWER_EN_SAVE0/1` | 延迟期间，画面静止 |
| `3.948018` | — | `baseos: usb adb (ewdbd) bound to fe500000.usb` | 延迟期间，画面静止 |
| `4.207458` | — | `mmc2: new ultra high speed SDR104 SDIO card at address 6721` | 延迟期间，画面静止 |
| **`4.852301`** | — | **`DIAG_DELAY_END uptime=3.89`** | 实际等待 `3.002s` |
| `4.920304` | `3.957` | `disp_trace stage=run_ui_start` | `fb=129[owner=fbcon,3145728,XR24]`、`bl=200/pwr=0` |
| `4.967027` | `4.005` | `disp_trace stage=after_fb0_capture` | `non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000` |
| `5.723673` | `4.761` | `disp_trace stage=before_sdl_init` | `fb=129`、`bl=200/pwr=0` |
| `5.859842` | `4.897` | `disp_trace stage=after_sdl_init` | `sdl_init_ms=136`、`fb=129` |
| `5.943479` | `4.981` | `disp_trace stage=after_create_window` | `try_gles=3`、`fb=129` |
| `5.957776` | `4.995` | `disp_trace stage=after_gl_context` | `gles=3`、`fb=129` |
| `5.966688` | — | `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation` | — |
| `5.970340` | `5.008` | `disp_trace stage=after_gles_init` | `win=1024x768`、`fb=129` |
| `5.970901` | `5.009` | `disp_trace stage=handoff_skipped` | `default=keep_fbcon_until_crossfade`、`fb=129` |
| `6.311230` | — | `EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode` | 与 `after_first_render` / `upload_ms` 紧邻 |
| `6.323746` | `5.361` | `disp_trace stage=after_first_render` | `fb=129`、**`bl=204/pwr=0`**（从 `200` 变为 `204`） |
| `6.774204` | `5.812` | `disp_trace stage=before_crossfade_first_swap` | `upload_ms=432 alpha=0.0`、`fb=129` |
| **`6.796102`** | **`5.834`** | **`disp_trace stage=after_crossfade_first_swap`** | **`swap_ms=21`、`fb=131[owner=fluxui,3145728,XR24]`** |
| `7.119133` | `6.157` | `disp_trace stage=after_crossfade_or_present` | `crossfade_ms=320`、`fb=133[owner=fluxui,3145728,XR24]` |
| `7.122933` | `6.161` | `disp_trace stage=after_clear_fb0` | `fb=133` |

- **原始 `boot_timing` / `boot_timing_detail`**：
  ```text
  FluxUI boot_timing: uptime_start=3950ms uptime_ui=6150ms total=2213ms (pre_ui=13ms fb0=47ms sdl=1006ms canvas=220ms state=78ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=795ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1005ms (dlopen=755ms sdl_init=136ms win_ctx=97ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **附注观察**：每一轮（基线、方案 B、方案 C #1–#3）在 `handoff_skipped` → `after_first_render` 期间背光值均固定从 `bl=200/pwr=0` 跳至 `bl=204/pwr=0`（虽幅度极小，仅供上游一并知悉）。

### 1.4 方案 B 原始关键 `dmesg` 片段
```text
[    0.828087] Booting Linux on physical CPU 0x0000000000 [0x410fd034]
[    0.844594] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-logo@00000000': base 0x0000000000000000, size 0 MiB
[    1.126047] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
[    1.138303] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.577320] baseos: rk3562 baseos-init start
[    1.608590] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
[    1.784818] baseos: rk3562 baseos-init done
[    1.849999] DIAG_DELAY_START uptime=0.88
[    4.852301] DIAG_DELAY_END uptime=3.89
[    4.920304] FluxUI disp_trace [t=3.957s pid=211 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    5.966688] mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation
[    6.311230] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)
[    6.323746] FluxUI disp_trace [t=5.361s pid=211 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.774204] FluxUI disp_trace [t=5.812s pid=211 stage=before_crossfade_first_swap] upload_ms=432 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.796102] FluxUI disp_trace [t=5.834s pid=211 stage=after_crossfade_first_swap] swap_ms=21 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    7.119133] FluxUI disp_trace [t=6.157s pid=211 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

---

## 2. 方案 C：默认干净状态连续 3 次冷启动（偶发慢冷启排查）

### 2.1 实测对照表（含 Run #378 基线与历史慢冷启参考）

| 轮次 | `uboot_sd_uhs` | `boot-clock-handoff` (pre / post / total) | `uptime_start` | `uptime_ui` | `total` | `sdl` | `crossfade` | `upload_ms` | `swap_ms` | `mmcblk0` 写计数 |
| :--- | :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| Run #378 冷启 #1（历史慢例参考） | `sdr104,198,4` | `0.97 + 1.69 = 2.66s` (`baseos-boot.log`) | **`1810ms`** | **`4350ms`** | **`2549ms`** | — | **`1145ms`** | **`771`** | `30` | `0 / 0 / 0 / 0` |
| 本轮基线（方案 B 前，Slot B） | `sdr104,198,10` | `0.85` (`0.973 + 0.851 = 1.824s`) | `960ms` | `2970ms` | `2020ms` | `984ms` | `625ms` | `263` | `20` | `0 / 0 / 0 / 0` |
| **方案 B（+3s delay 参考）** | `sdr104,198,3` | `0.88` (`0.962 + 0.884 = 1.845s`) | `3950ms` | `6150ms` | `2213ms` | `1006ms` | `795ms` | **`432`** | `21` | `0 / 0 / 0 / 0` |
| **方案 C 冷启 #1** | `sdr104,198,3` | `0.86` (`0.966 + 0.867 = 1.833s`) | `990ms` | `3040ms` | `2057ms` | `997ms` | `645ms` | `283` | `18` | `0 / 0 / 0 / 0` |
| **方案 C 冷启 #2** | `sdr104,198,5` | `0.86` (`0.963 + 0.864 = 1.827s`) | `990ms` | `3010ms` | `2033ms` | `991ms` | `630ms` | `264` | `22` | `0 / 0 / 0 / 0` |
| **方案 C 冷启 #3** | `sdr104,198,5` | `0.85` (`0.963 + 0.857 = 1.820s`) | `980ms` | `3060ms` | `2084ms` | `996ms` | `673ms` | `303` | `27` | `0 / 0 / 0 / 0` |

### 2.2 方案 C 各轮 `t=0` → `before_sdl_init` 关键 `dmesg` 时间线摘要
- **冷启 #1**：
  - `0.832430` `Booting Linux` → `1.130073` `vop2_crtc_atomic_enable` → `1.142422` `fb0` → `1.315509` `mmc0 HS200` → `1.315959` `mmc1 198MHz` → `1.424626` `mmc1 SDR104` → `1.539900` `EXT4-fs (mmcblk1p2)` → `1.589414` `baseos-init start` → `1.609839` `dw_mipi_dsi_bridge_atomic_enable` → `1.655272` `EXT4-fs (mmcblk1p3)` → `1.702165` `FAT-fs (mmcblk1p4)`（`1.731561` 含 `Volume was not properly unmounted` 提示）→ `1.786074` `baseos-init done` (`197ms`) → `1.973383` `run_ui_start (t=1.005s)` → `2.759181` `before_sdl_init (t=1.792s)`
- **冷启 #2**：
  - `0.829262` `Booting Linux` → `1.127562` `fb0` / `1.127677` `vop2_crtc_atomic_enable` → `1.308883` `mmc1 198MHz` → `1.315188` `mmc0 HS200` → `1.417952` `mmc1 tuned phase to 95` → `1.417999` `mmc1 SDR104` → `1.97s` 附近 `run_ui_start (t=0.997s)` → `2.748551` `before_sdl_init (t=1.785s)`
- **冷启 #3**：
  - `0.829247` `Booting Linux` → `1.127693` `vop2_crtc_atomic_enable` → `1.141049` `fb0` → `1.305162` `mmc1 198MHz` → `1.315053` `mmc0 HS200` → `1.410734` `mmc1 tuned phase to 95` → `1.410779` `mmc1 SDR104` → `1.507595` `EXT4-fs (mmcblk1p2)` → `1.559028` `baseos-init start` → `1.606850` `dw_mipi_dsi_bridge_atomic_enable` → `1.645811` `EXT4-fs (mmcblk1p3)` → `1.693688` `FAT-fs (mmcblk1p4)`（`1.717966` 含 `Volume was not properly unmounted`）→ `1.767442` `baseos-init done` (`208ms`) → `1.961288` `run_ui_start (t=0.996s)`

### 2.3 历史 `baseos-boot.log` 慢冷启规律发现
本轮 3 次干净冷启均未复现 `uptime_start >= 1300ms`，但回查设备 `/mnt/sdcard/baseos-boot.log` 近 5 轮 OTA 记录发现极强规律：
```text
0.87 update: update to 0.1.0-rk3562-alpha confirmed
4.95 Startup: 1.08 s before Linux, 0.94 s Linux to menu, 2.02 s total (FluxOS)
0.82 update: trying 0.1.0-rk3562-alpha, start 1 of 3
5.69 Startup: 0.97 s before Linux, 1.67 s Linux to menu, 2.65 s total (FluxOS)   <-- OTA 后第 1 次冷启
5.14 Startup: 0.97 s before Linux, 0.87 s Linux to menu, 1.84 s total (FluxOS)
5.11 Startup: 0.96 s before Linux, 0.84 s Linux to menu, 1.81 s total (FluxOS)
...
0.87 update: update to 0.1.0-rk3562-alpha confirmed
5.55 Startup: 1.07 s before Linux, 1.53 s Linux to menu, 2.60 s total (FluxOS)   <-- OTA 确认首启
0.83 update: trying 0.1.0-rk3562-alpha, start 1 of 3
5.13 Startup: 0.97 s before Linux, 0.86 s Linux to menu, 1.83 s total (FluxOS)
...
3.63 update: update to 0.1.0-rk3562-alpha confirmed
7.70 Startup: 1.06 s before Linux, 3.70 s Linux to menu, 4.76 s total (FluxOS)   <-- OTA 确认首启
1.01 update: trying 0.1.0-rk3562-alpha, start 1 of 3
5.12 Startup: 0.96 s before Linux, 0.86 s Linux to menu, 1.82 s total (FluxOS)
...
0.85 update: update to 0.1.0-rk3562-alpha confirmed
5.18 Startup: 1.07 s before Linux, 0.92 s Linux to menu, 1.99 s total (FluxOS)
0.81 update: trying 0.1.0-rk3562-alpha, start 1 of 3
6.46 Startup: 0.97 s before Linux, 1.69 s Linux to menu, 2.66 s total (FluxOS)   <-- Run #378 OTA 后第 1 次冷启
5.12 Startup: 0.97 s before Linux, 0.85 s Linux to menu, 1.82 s total (FluxOS)
8.18 Startup: 0.96 s before Linux, 0.88 s Linux to menu, 1.85 s total (FluxOS)   <-- 方案 B (+3s)
5.13 Startup: 0.97 s before Linux, 0.87 s Linux to menu, 1.83 s total (FluxOS)   <-- 方案 C #1
5.13 Startup: 0.96 s before Linux, 0.86 s Linux to menu, 1.83 s total (FluxOS)   <-- 方案 C #2
5.12 Startup: 0.96 s before Linux, 0.86 s Linux to menu, 1.82 s total (FluxOS)   <-- 方案 C #3
```
**推断（待下次 OTA / 首启 `dmesg` 实证）**：
1. 稳态冷启几乎 100% 锁定在 `0.83–0.88s Linux to menu`（`uptime_start=960–990ms`），与 `uboot_sd_uhs` 重试计数（`3` / `5` / `10`）无相关性。
2. 偶发 `1.53–3.70s` 尖峰高度集中在 **OTA 切换后的确认首启或首次冷启**，且伴随 `upload_ms` 飙高（如 Run #378 Cold #1 的 `771ms`，以及方案 B 中 `mmcblk0p4` 挂载重叠导致的 `432ms`），疑似首次启动时 TF/eMMC 后台 I/O 争用、未缓存页读取或 `baseos-update confirm` / `ext4` 首次挂载恢复导致（注：因 Run #378 Cold #1 当时 `dmesg` 未落盘，本轮 3 次稳态冷启未复现，**不做未经实证的定论**）。

---

## 3. eMMC 零写入红线采样记录（5/5 `PASS`）

| 采样节点 | `/sys/block/mmcblk0/stat` 原文 | 写操作（第 5–8 列） |
| :--- | :--- | :--- |
| 诊断前基线（Run #378 Slot B） | `4255 151 60002 850 0 0 0 0 0 1194 850 0 0 0 0 0 0` | `0 / 0 / 0 / 0` |
| 方案 B（3s 延迟冷启） | `4239 93 57784 891 0 0 0 0 0 1280 891 0 0 0 0 0 0` | `0 / 0 / 0 / 0` |
| 方案 C 冷启 #1（已还原干净） | `4252 154 60002 860 0 0 0 0 0 1220 860 0 0 0 0 0 0` | `0 / 0 / 0 / 0` |
| 方案 C 冷启 #2 | `4274 132 60002 858 0 0 0 0 0 1230 858 0 0 0 0 0 0` | `0 / 0 / 0 / 0` |
| 方案 C 冷启 #3 | `4251 155 60002 846 0 0 0 0 0 1227 846 0 0 0 0 0 0` | `0 / 0 / 0 / 0` |

---

## 4. 给 Gemini-Web 的下一步建议

1. **彻底攻克最后一下极短单闪（已锁定现象 2）**：
   - 方案 B 已 100% 证实闪屏位于 `DIAG_DELAY_END` 之后、`fb=129[owner=fbcon]` → `fb=131[owner=fluxui]` 首次切 FB 期间（SDL2 KMSDRM / Mali EGL 首次 `eglSwapBuffers` / DRM atomic/legacy `SetCrtc`）。
   - 建议上游重点排查：
     - SDL2 KMSDRM 在首次 `swap` 时是否触发了 `drmModeSetCrtc` / 隐式 `PLANE` 切换 / `CRTC` 瞬时重置或未初始化的扫描缓冲；
     - 可考虑 **绕过 SDL2 KMSDRM 首次接管 `fbcon` 时的隐式切 FB**（例如使用自定义 DRM atomic/page_flip 显式保留 `fb=129` 并用 `DRM_MODE_PAGE_FLIP_EVENT` / `CRTC` 热切换，或在 `eglSwapBuffers` 首帧前确认目标 front/back buffer 均已被 bootlogo 内容填满后再做原子提交）；
     - 顺带核查 `handoff_skipped` → `after_first_render` 期间 `bl=200 → 204` 的背光写入来源是否与任何闪屏感知无关。
2. **捕捉下次 OTA 后第 1 次冷启慢启动（方案 C 延伸）**：
   - 建议下次在 `frontend-session` / `baseos-diag --boot` 中对首启（尤其是 `update` 后的 `start 1 of 3` 及紧接着的第 1 次冷启）保存 `early dmesg`（含 `t=0` → `before_crossfade_first_swap`），即可一锤定音判断 `+850ms` 到底发生在 `mmc1`、`ext4`、`baseos-init` 还是 `fluxui` 冷页缓存读盘。

---

# FluxOS Run #378 实机验收回传交接单（Slot A→B OTA + FluxUI PR #131 默认跳过 handoff + `alpha=0.0` 纯 bootlogo 首帧锚定验证）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #378（[Workflow Run #378](https://github.com/dengzhan007/FluxOS/actions/runs/52200542270)，`success`）
- **FluxOS SHA**：`bdd5a46184df8872992681552371ec0eea178db7`（已合入 Run #375 交接单 [FluxOS PR #119](https://github.com/dengzhan007/FluxOS/pull/119)）
- **FluxUI SHA**：`0ebfc7e2`（已合入 FluxUI PR #131：默认跳过 `handoff_present`、`fb=129[owner=fbcon]` 保持至 `crossfade` 首帧并新增 `alpha=0.0` 纯 bootlogo 首帧锚定）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-28`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）；无任何环境变量或生效 override（`/data/fluxui-override/` 仅保留历史 `fluxui.run351.bak`）。

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `p1/uImage.lz4`）。
- 全程**未在本地编译 FluxOS / FluxUI**，直接下载 Run #378 `.aisupd` artifact。
- 全程 **7 次**采样 `/sys/block/mmcblk0/stat`，第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0 / 0 / 0 / 0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. Slot A → Slot B OTA 升级至 Run #378 | **`PASS`** | OTA 热重启（`01:32:14.807Z` → `01:33:22.328Z`，总耗时 **`67.5s`**）**一次性直进 Slot B，0 次掉回内置 eMMC**；`BASEOS_BUILD=bdd5a46184df8872992681552371ec0eea178db7`、`slot: B`、`trial: none (committed)`、`p1/uImage.lz4` 自动更新并完成 `.prev` 备份。 |
| 2. 默认模式冷启动实测（2×，无 env / 无 override） | **`PASS`**（行为符合预期，轻闪仍未消失） | 2/2 次直进 **Slot B**；日志 3/3 次（含 OTA 首启）均确认 `stage=handoff_skipped`（`default=keep_fbcon_until_crossfade`），`fb=129[owner=fbcon]` 持续保持到 `before_crossfade_first_swap`（含 **`alpha=0.0`**），仅在 `after_crossfade_first_swap` 切到 `fb=131[owner=fluxui]`；`handoff_present=0ms` 且已无 `readback_ms`。**肉眼观感 2/2 与 Run #375 A/B 基本一致**（冷启 #1：“和之前没什么区别”；冷启 #2：“和之前一致”），说明 `alpha=0.0` 纯 bootlogo 首帧锚定**未消除**剩余的最后一下轻闪。 |
| 3. 异常延迟复现观测 | **`NOTE`** | 冷启 #1 出现 **`uptime_start=1810ms`**（常规 `960–980ms`）与 **`upload_ms=771`**（常规 `263–270ms`），使 `Startup` 达 `2.66s`、`total=2549ms`、`crossfade=1145ms`（与 Run #375 默认冷启 #1 的 `867ms` 空档特征相似）。冷启 #2 恢复常规 **`Startup=1.82s` / `total=2020ms` / `upload_ms=263`**（另注冷启 #2 `uboot_sd_uhs=sdr104,198,10`，仍直进 TF Slot B）。 |
| 4. eMMC 零写入红线 & `dmesg` 回归 | **`PASS`** | 7 次 `mmcblk0/stat` 采样写操作均严格为 **`0 / 0 / 0 / 0`**；OTA 首启及 2 次冷启 `dmesg` 零 `WARN_ON` / `Oops` / `panic` / `BUG:` / `Call trace` / `underrun` / `planes=[NONE]`。 |

---

## 1. Slot A → Slot B OTA 升级至 Run #378 — **`PASS`**

### 1.1 更新包与 `manifest` 校验
- 下载产物：`baseos-pocket-ais-update-378`（zip `121237830` bytes）→ `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122603520` bytes
  - 文件 SHA-256（本地与设备端一致）：`7fccededf3236d5798ac1e12a5f3db283e10dccf6d9bb5cc086e07fd2d372c7c`
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114957231` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=bdd5a46184df8872992681552371ec0eea178db7
  slot-sectors=524288
  image-size=268435456
  image-sha256=555a6b2c2f9744a6526d71307c1b3b0c5a7752030daea60017bbd39584fe1bff
  uimage-size=7633828
  uimage-sha256=a37ac9f1b2557a2c5781edb7689c92eb0b4f6f7337a2cb3d4f2cdacbdc7bd6af
  ```

### 1.2 升级过程与热重启结果
- **OTA 前基线（Slot A）**：
  - `BASEOS_BUILD=28ad61d26423de3ceed079aa924124e4d629ffa1`
  - `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`、`trial: none (committed)`、`payload: none on the card`
  - `/data/fluxui-override/` 仅保留 `fluxui.run351.bak`（无生效 override）
- **触发方式**：`adb push` 至 `/mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`15.0 MB/s`），`sync` 并核验 SHA-256 一致，`baseos-update status` 识别 `WILL APPLY on the next boot` 后执行 `baseos-reboot`。
- **升级耗时**：`2026-12-28T01:32:14.807Z` → `01:33:22.328Z`，总计 **`67.5s`**（直进 Slot B，0 次 eMMC 回退）。
- **OTA 后状态（Slot B）**：
  - `BASEOS_BUILD=bdd5a46184df8872992681552371ec0eea178db7`
  - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`
  - `trial: none (committed)`
  - `payload: none on the card`
- **`/data/update/history` 末尾记录**：
  `555a6b2c2f9744a6526d71307c1b3b0c5a7752030daea60017bbd39584fe1bff 0.1.0-rk3562-alpha bdd5a46184df8872992681552371ec0eea178db7`
- **`/mnt/sdcard/baseos-boot.log` 摘录**：
  ```text
  2.30 update: installing 0.1.0-rk3562-alpha (bdd5a46184df8872992681552371ec0eea178db7) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
  48.43 update: staged and verified uImage.lz4 (7633828 bytes)
  48.66 update: committed new uImage.lz4 on /dev/mmcblk1p1
  50.71 update: 0.1.0-rk3562-alpha written and checked; restarting into it
  0.85 update: update to 0.1.0-rk3562-alpha confirmed
  5.18 Startup: 1.07 s before Linux, 0.92 s Linux to menu, 1.99 s total (FluxOS)
  0.81 update: trying 0.1.0-rk3562-alpha, start 1 of 3
  ```
- **OTA 首启（Slot B 热重启）`/proc/cmdline`**：
  ```text
  root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:49280,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,107,107,432,432,476,484 baseos.uboot_abs_bi=436 baseos.uboot_kdtb_ts=39,13 baseos.uboot_sd_uhs=sdr104,198,4
  ```

### 1.3 TF `p1/uImage.lz4` 与备份只读核验（A → B）

| 对象 | 大小 (bytes) | SHA-256 | 校验结论 |
| :--- | ---: | :--- | :--- |
| `.aisupd` `manifest` (`uimage-size` / `uimage-sha256`) | `7633828` | `a37ac9f1b2557a2c5781edb7689c92eb0b4f6f7337a2cb3d4f2cdacbdc7bd6af` | 基线声明 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `4a4f0f9ee48e332378310071ba1fe4959b0c8211cfcdd4954005a8e3b7e0bc22` | 原 Run #375 Slot A |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `b11aae90a7ea1db5bd0a6df342f337cadb17298d1c85e4c2774282c29cc46cda` | 原 Run #372 Slot B |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `a37ac9f1b2557a2c5781edb7689c92eb0b4f6f7337a2cb3d4f2cdacbdc7bd6af` | **自动更新并与 `manifest` 完全一致** |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `4a4f0f9ee48e332378310071ba1fe4959b0c8211cfcdd4954005a8e3b7e0bc22` | **与 OTA 前 Slot A `uImage.lz4` 完全一致** |
| `/dev/mmcblk1p1/uImage.lz4.bak`（OTA 前/后） | `16499498` | `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a` | **完好保留** |

---

## 2. 默认模式实测汇总（对比 Run #375 A/B）

| 轮次 | 槽位 | `uboot_sd_uhs` | `Startup` (`baseos-boot.log`) | FluxUI `total` (`uptime_start→ui`) | `handoff_skipped` | `before_crossfade_first_swap` | `after_crossfade_first_swap` | `handoff_present` / `readback_ms` | `fb` 切换点 | 肉眼观感 |
| :--- | :--- | :--- | :--- | ---: | :--- | :--- | :--- | :--- | :--- | :--- |
| Run #375 A/B #1–#2（参考） | A | `sdr104,198,3~4` | `1.82s` (`0.96~0.97+0.85~0.86`) | `2003–2030ms` | `env=FLUXUI_SKIP_HANDOFF_PRESENT=1` | 无 `alpha=0.0` | 无 `swap_ms` | `0ms` / 跳过 | `after_crossfade_first_swap` | 像屏幕轻闪一下 |
| **Run #378 OTA 首启（热重启参考）** | B | `sdr104,198,4` | `1.99s` (`1.07+0.92`) | `2035ms` (`980→3010`) | `default=keep_fbcon_until_crossfade` | `upload_ms=270 alpha=0.0` | `swap_ms=31` | **`0ms` / 已移除** | `after_crossfade_first_swap` (`fb=129→131`) | 未单独观察 |
| **Run #378 冷启动 #1** | B | `sdr104,198,4` | **`2.66s`** (`0.97+1.69`) | **`2549ms`** (`1810→4350`) | `default=keep_fbcon_until_crossfade` | **`upload_ms=771 alpha=0.0`** | `swap_ms=30` | **`0ms` / 已移除** | `after_crossfade_first_swap` (`fb=129→131`) | **和之前没什么区别** |
| **Run #378 冷启动 #2** | B | `sdr104,198,10` | **`1.82s`** (`0.97+0.85`) | **`2020ms`** (`960→2970`) | `default=keep_fbcon_until_crossfade` | `upload_ms=263 alpha=0.0` | `swap_ms=20` | **`0ms` / 已移除** | `after_crossfade_first_swap` (`fb=129→131`) | **和之前一致** |

---

## 3. 完整原始日志（Verbatim）

### 3.1 OTA 首启（Slot B 热重启参考）
```text
FluxUI disp_trace [t=0.992s pid=243 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.028s pid=243 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.773s pid=243 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.904s pid=243 stage=after_sdl_init] sdl_init_ms=131 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.988s pid=243 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.003s pid=243 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.017s pid=243 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.018s pid=243 stage=handoff_skipped] default=keep_fbcon_until_crossfade | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.367s pid=243 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.658s pid=243 stage=before_crossfade_first_swap] upload_ms=270 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.690s pid=243 stage=after_crossfade_first_swap] swap_ms=31 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.013s pid=243 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=980ms uptime_ui=3010ms total=2035ms (pre_ui=13ms fb0=35ms sdl=992ms canvas=212ms state=82ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=646ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=990ms (dlopen=743ms sdl_init=131ms win_ctx=98ms gles_dlopen=0ms ui_shader=7ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI disp_trace [t=3.017s pid=243 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

### 3.2 冷启动 #1（肉眼：“和之前没什么区别”）
- `/proc/cmdline`：`root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,260,260,305,312 baseos.uboot_abs_bi=1947102324 baseos.uboot_kdtb_ts=40,12 baseos.uboot_sd_uhs=sdr104,198,4`
- `Startup`：`6.46 Startup: 0.97 s before Linux, 1.69 s Linux to menu, 2.66 s total (FluxOS)`
```text
FluxUI disp_trace [t=1.821s pid=211 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.860s pid=211 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.608s pid=211 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.742s pid=211 stage=after_sdl_init] sdl_init_ms=133 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.821s pid=211 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.836s pid=211 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.846s pid=211 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.847s pid=211 stage=handoff_skipped] default=keep_fbcon_until_crossfade | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.208s pid=211 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.999s pid=211 stage=before_crossfade_first_swap] upload_ms=771 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.030s pid=211 stage=after_crossfade_first_swap] swap_ms=30 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.353s pid=211 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=1810ms uptime_ui=4350ms total=2549ms (pre_ui=15ms fb0=39ms sdl=989ms canvas=218ms state=88ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=1145ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=987ms (dlopen=746ms sdl_init=133ms win_ctx=93ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI disp_trace [t=4.357s pid=211 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

### 3.3 冷启动 #2（肉眼：“和之前一致”）
- `/proc/cmdline`：`root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,266,266,310,318 baseos.uboot_abs_bi=3275684462 baseos.uboot_kdtb_ts=39,13 baseos.uboot_sd_uhs=sdr104,198,10`
- `Startup`：`5.12 Startup: 0.97 s before Linux, 0.85 s Linux to menu, 1.82 s total (FluxOS)`
```text
FluxUI disp_trace [t=0.974s pid=217 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.012s pid=217 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.757s pid=217 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.887s pid=217 stage=after_sdl_init] sdl_init_ms=129 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.969s pid=217 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.983s pid=217 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.994s pid=217 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.994s pid=217 stage=handoff_skipped] default=keep_fbcon_until_crossfade | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.353s pid=217 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.635s pid=217 stage=before_crossfade_first_swap] upload_ms=263 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.656s pid=217 stage=after_crossfade_first_swap] swap_ms=20 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.979s pid=217 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=960ms uptime_ui=2970ms total=2020ms (pre_ui=14ms fb0=38ms sdl=984ms canvas=218ms state=87ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=625ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=983ms (dlopen=743ms sdl_init=129ms win_ctx=96ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=6ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI disp_trace [t=2.983s pid=217 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

---

## 4. `dmesg` 关键事件时间戳与回归检查

| 轮次 | `drm-logo` 失败 | `vop2_crtc_atomic_enable` | `dw_mipi_dsi_bridge_atomic_enable` | `Clearing BASE_MEM_UNCACHED_GPU` | `WARN_ON`/`Oops`/`panic`/`BUG:`/`Call trace`/`underrun`/`planes=[NONE]` |
| :--- | :---: | :---: | :---: | :---: | :---: |
| OTA 首启（热重启） | `0.949s` | `1.231s` | `1.711s` | `3.081s` | **0** |
| 冷启动 #1 | `0.853s` | `1.135s` | `1.618s` | `3.814s` | **0** |
| 冷启动 #2 | `0.855s` | `1.138s` | `1.616s` | `2.963s` | **0** |

---

## 5. `/sys/block/mmcblk0/stat` 全程采样（硬性红线）

| 采样节点 | `cat /sys/block/mmcblk0/stat` 原文 | 写请求 / 合并 / 扇区 / 耗时 |
| :--- | :--- | :---: |
| 1. OTA 前基线（Slot A） | `4189      143    57728      784        0        0        0        0        0     1190      784        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 2. OTA 前 `p1` 只读核验后 | `4189      143    57728      784        0        0        0        0        0     1190      784        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 3. 推送 `.aisupd` 并 `sync` 后 | `4189      143    57728      784        0        0        0        0        0     1190      784        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 4. OTA 后首进 Slot B | `4267      139    60002      865        0        0        0        0        0     1224      865        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 5. OTA 后 `p1` 只读核验后 | `4267      139    60002      865        0        0        0        0        0     1224      865        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 6. 冷启动 #1（Slot B） | `4237       95    57728      864        0        0        0        0        0     1227      864        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 7. 冷启动 #2（Slot B） | `4255      151    60002      850        0        0        0        0        0     1194      850        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |

---

## 6. 观察与上游建议（供 `Gemini-Web` 拍板）

1. **PR #131 默认跳过 `handoff_present` + `alpha=0.0` 锚定已确认生效**：3/3 次启动（OTA 首启 + 冷启 #1/#2）全部输出 `stage=handoff_skipped`（`default=keep_fbcon_until_crossfade`）、`before_crossfade_first_swap` `alpha=0.0`、`after_crossfade_first_swap` `swap_ms=20–31`、`handoff_present=0ms`，无 `readback_ms`，`fb=129[owner=fbcon]` 稳稳维持到 `crossfade` 首帧。
2. **肉眼最后一下轻闪未因 `alpha=0.0` 锚定而消失**：2/2 次冷启肉眼观感均与 Run #375 A/B 一致（“和之前没什么区别” / “和之前一致”）。建议重点排查：
   - **首次 `fb=129[fbcon] → fb=131[fluxui]` KMSDRM flip 本身**（如 `fb0` 与 `fb=131` 之间是否存在 `DRM_MODE_PAGE_FLIP_EVENT` / VOP2 win0 重新配置、或 Run #375 曾观察到的中心像素 `#ecf2f8 → #fafeff` 色偏/Gamma/CSC 差异）；
   - **早期 U-Boot → Kernel 交接窗口**：`drm-logo@00000000` 保留内存失败（`size 0 MiB`）导致内核在 `1.135–1.138s` 重新执行 `vop2_crtc_atomic_enable`、`1.616–1.618s` 重新执行 `dw_mipi_dsi_bridge_atomic_enable`（肉眼看到的“轻闪”也可能来自此阶段而非 FluxUI 阶段，可考虑用手机慢动作录像对时间轴定界）。
3. **偶发慢启与 `upload_ms` 尖峰**：冷启 #1 出现 `uptime_start=1810ms`（常规 `960–980ms`）与 `upload_ms=771`（常规 `263–270ms`），需单独排查是否是内核/早期服务或 Mali 首次纹理上传偶发阻塞。

---

# FluxOS Run #375 实机验收回传交接单（Slot B→A OTA + FluxUI PR #130 `handoff_fb` 像素回读 / `tex_ms` 拆分 / `FLUXUI_SKIP_HANDOFF_PRESENT` A/B 验证）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #375（[Workflow Run #375](https://github.com/dengzhan007/FluxOS/actions/runs/52182888030)，`success`）
- **FluxOS SHA**：`28ad61d26423de3ceed079aa924124e4d629ffa1`（已合入 Run #372 交接单 [FluxOS PR #118](https://github.com/dengzhan007/FluxOS/pull/118)）
- **FluxUI SHA**：`75c7baf5df402caeea41e941da8d9bf8df81a0c0`（已合入 FluxUI PR #130：`diag(boot): sample handoff backbuffer, add skip-handoff A/B flag, and split tex_ms`）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-28`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）
- **环境恢复确认**：步骤 3 临时注入的 `/data/fluxui-override/fluxui` 包装脚本（`80` B，仅设置 `export FLUXUI_SKIP_HANDOFF_PRESENT=1` 后 `exec /opt/fluxui/bin/fluxui "$@"`）已在测试结束后立即删除并 `sync`，`/data/fluxui-override/` 仅保留原有 `fluxui.run351.bak`。

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `p1/uImage.lz4`）。
- 全程 **10 次**采样 `/sys/block/mmcblk0/stat`，第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0 / 0 / 0 / 0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. Slot B → Slot A OTA 升级至 Run #375 | **`PASS`** | OTA 重启（`00:26:53Z` → `00:27:50Z`，总耗时 **`57.1s`**）**一次性直进 Slot A，0 次掉回内置 eMMC**；`BASEOS_BUILD=28ad61d26423de3ceed079aa924124e4d629ffa1`、`trial: none (committed)`、`p1/uImage.lz4` 自动更新并完成 `.prev` 备份。 |
| 2. 默认模式冷启动（连续 2 次，无 env 开关） | **`PASS`**（定位完成） | 2/2 次直进 **Slot A**；`tex_ms` 几乎 **100% 耗在 `glTexImage2D`**（冷启 `bind=7–8us` vs `upload=315657–328154us`；OTA 首启 `bind=7us` vs `upload=1010024us`）。`fb=131` 推上屏前像素**非全黑**（`readback_ms=52 handoff_fb=non_black=1.4% luma=2 ctr=#fafeff tl=#000000 bl=#000000`）。肉眼 2/2 **仍有黑闪**，且冷启 #1 `after_first_render → before_crossfade_first_swap` 出现 `867ms` 空档（`crossfade=1182ms`），直接对应肉眼 **“有黑闪，时间变长了”**。 |
| 3. A/B 模式冷启动（`FLUXUI_SKIP_HANDOFF_PRESENT=1`，连续 2 次） | **`PASS`**（显著改善） | 2/2 次确认 `fb=129[owner=fbcon]` **一直保持到 `before_crossfade_first_swap`**，仅在 `after_crossfade_first_swap` 才切到 `fb=131[owner=fluxui]`。肉眼 2/2 **稳定复现显著改善**：**“有黑闪，但时长极短，是测试以来最短的一次，几乎不可见全黑帧，更像是屏幕闪烁一下”**；且整机 `total=2003–2030ms`（不慢于默认模式）。 |
| 4. eMMC 零写入红线 & 回归检查 | **`PASS`** | 10 次 `mmcblk0/stat` 采样写操作均严格为 **`0`**；4 次冷启 `dmesg` 零 `WARN_ON` / `Oops` / `panic` / `BUG:` / `Call trace` / `underrun` / `planes=[NONE]`。 |

---

## 1. Slot B → Slot A OTA 升级至 Run #375 — **`PASS`**

### 1.1 更新包与 `manifest` 校验
- 下载产物：`baseos-pocket-ais-update-375` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122603520` bytes
  - 文件 SHA-256（本地与设备端一致）：`810f719d5555a8bf1197eac1195be00db06b4ade7f5b38c1f0c17ca30076b7f8`
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114957652` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=28ad61d26423de3ceed079aa924124e4d629ffa1
  slot-sectors=524288
  image-size=268435456
  image-sha256=b36717fd4ed9ba0037b0006969e6223253392a0691a9355b0479217c4d96b56c
  uimage-size=7633828
  uimage-sha256=4a4f0f9ee48e332378310071ba1fe4959b0c8211cfcdd4954005a8e3b7e0bc22
  ```

### 1.2 升级过程与热重启结果
- **OTA 前基线（Slot B）**：
  - `BASEOS_BUILD=85443f6702e2e9c0b323e815e260b415aeedf663`
  - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`、`trial: none (committed)`
- **触发方式**：将 `.aisupd` 推至 `/mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd` 并 `sync`，`baseos-update status` 识别 `WILL APPLY on the next boot` 后执行 `baseos-reboot`。
- **升级耗时**：`2026-12-28T00:26:53Z` → `00:27:50Z`，总计 **`57.1s`**。
- **OTA 后状态（Slot A）**：
  - `BASEOS_BUILD=28ad61d26423de3ceed079aa924124e4d629ffa1`
  - `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`
  - `trial: none (committed)`
  - `payload: none on the card`
- **`/mnt/sdcard/baseos-boot.log` 记录**：
  ```text
  1842:0.98 update: installing 0.1.0-rk3562-alpha (28ad61d26423de3ceed079aa924124e4d629ffa1) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
  1843:38.95 update: staged and verified uImage.lz4 (7633828 bytes)
  1844:39.87 update: committed new uImage.lz4 on /dev/mmcblk1p1
  1845:41.08 update: 0.1.0-rk3562-alpha written and checked; restarting into it
  1846:0.89 update: update to 0.1.0-rk3562-alpha confirmed
  1847:5.73 Startup: 1.07 s before Linux, 0.96 s Linux to menu, 2.03 s total (FluxOS)
  1848:0.85 update: trying 0.1.0-rk3562-alpha, start 1 of 3
  ```
- **OTA 首启（Slot A 热重启）`/proc/cmdline`**：
  ```text
  root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:49280,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,51,84,107,107,434,434,478,486 baseos.uboot_abs_bi=436 baseos.uboot_kdtb_ts=39,12 baseos.uboot_sd_uhs=sdr104,198,4
  ```

### 1.3 TF `p1/uImage.lz4` 与备份只读核验（B → A）

| 对象 | 大小 (bytes) | SHA-256 | 校验结论 |
| :--- | ---: | :--- | :--- |
| `.aisupd` `manifest` (`uimage-size` / `uimage-sha256`) | `7633828` | `4a4f0f9ee48e332378310071ba1fe4959b0c8211cfcdd4954005a8e3b7e0bc22` | 基线声明 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `b11aae90a7ea1db5bd0a6df342f337cadb17298d1c85e4c2774282c29cc46cda` | 原 Run #372 Slot B |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `9abda4d8aeb4c87e0866457f8e494d6243205fd99d7158f952487fccb75c64eb` | 原 Slot A |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `4a4f0f9ee48e332378310071ba1fe4959b0c8211cfcdd4954005a8e3b7e0bc22` | **自动更新并与 `manifest` 完全一致** |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `b11aae90a7ea1db5bd0a6df342f337cadb17298d1c85e4c2774282c29cc46cda` | **与 OTA 前 Slot B `uImage.lz4` 完全一致** |
| `/dev/mmcblk1p1/uImage.lz4.bak`（OTA 前/后） | `16499498` | `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a` | **完好保留** |

---

## 2. 默认模式 vs A/B 模式 (`FLUXUI_SKIP_HANDOFF_PRESENT=1`) 总对比

| 轮次 | 模式 | 槽位 | `Startup` (`baseos-boot.log`) | FluxUI `total` (`uptime_start→ui`) | `sdl` / `handoff_present` | `tex_ms` (`bind` / `upload`) | `readback_ms` & `handoff_fb` | `after_first_render → before_crossfade_first_swap` | `crossfade` 阶段总耗时 | `fb=129[fbcon] → fb=131[fluxui]` 切换点 | 肉眼黑闪观感 |
| :--- | :--- | :--- | :--- | ---: | ---: | :--- | :--- | ---: | ---: | :--- | :--- |
| OTA 首启（热重启参考） | 默认 | A | `2.03s` (`1.07+0.96`) | `2674ms` (`1010→3680`) | `2081` / `1038ms` | `1010ms` (`7us` / `1010024us`) | `52ms` `non_black=1.4% luma=2 ctr=#fafeff` | `26ms` (`3.342→3.368s`) | `343ms` | `after_handoff_swap` (`t=3.140s`) | 未单独观察 |
| **默认冷启 #1** | 默认 | A | `1.82s` (`0.97+0.84`) | `2837ms` (`970→3800`) | `1403` / `348ms` | **`328ms` (`7us` / `328154us`)** | `52ms` `non_black=1.4% luma=2 ctr=#fafeff` | **`867ms`** (`2.622→3.489s`) | **`1182ms`** | `after_handoff_swap` (`t=2.423s`) | **有黑闪，时间变长了** |
| **默认冷启 #2** | 默认 | A | `1.84s` (`0.97+0.87`) | `2035ms` (`1000→3030`) | `1413` / `352ms` | **`315ms` (`8us` / `315657us`)** | `52ms` `non_black=1.4% luma=2 ctr=#fafeff` | `39ms` (`2.672→2.711s`) | `360ms` | `after_handoff_swap` (`t=2.459s`) | **有黑闪，时长很短，和之前测试一致** |
| **A/B 冷启 #1** | `SKIP_HANDOFF=1` | A | `1.82s` (`0.96+0.86`) | **`2030ms`** (`990→3010`) | `996` / `0ms` | 跳过（顺延至 crossfade 首帧） | 跳过 | `308ms` (`2.390→2.698s`) | `623ms` | **`after_crossfade_first_swap`** (`t=2.723s`) | **有黑闪，但时长极短，测试以来最短，几乎不可见全黑帧，更像是屏幕闪烁一下** |
| **A/B 冷启 #2** | `SKIP_HANDOFF=1` | A | `1.82s` (`0.97+0.85`) | **`2003ms`** (`960→2950`) | `998` / `0ms` | 跳过（顺延至 crossfade 首帧） | 跳过 | `281ms` (`2.352→2.633s`) | `603ms` | **`after_crossfade_first_swap`** (`t=2.667s`) | **复现了，像屏幕闪烁一下** |

---

## 3. 关键原始日志（Verbatim）

### 3.1 默认模式 — `before_handoff_swap` 原文（含 `tex_ms` 拆分与 `handoff_fb` 回读）

- **OTA 首启（热重启）**：
  ```text
  FluxUI disp_trace [t=3.114s pid=250 stage=before_handoff_swap] draw_ms=1012 tex_ms=1010 (bind=7us upload=1010024us) finish_ms=1 readback_ms=52 handoff_fb=non_black=1.4% luma=2 ctr=#fafeff tl=#000000 bl=#000000 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
  ```
- **默认冷启 #1**：
  ```text
  FluxUI disp_trace [t=2.404s pid=215 stage=before_handoff_swap] draw_ms=330 tex_ms=328 (bind=7us upload=328154us) finish_ms=1 readback_ms=52 handoff_fb=non_black=1.4% luma=2 ctr=#fafeff tl=#000000 bl=#000000 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
  ```
- **默认冷启 #2**：
  ```text
  FluxUI disp_trace [t=2.425s pid=212 stage=before_handoff_swap] draw_ms=318 tex_ms=315 (bind=8us upload=315657us) finish_ms=1 readback_ms=52 handoff_fb=non_black=1.4% luma=2 ctr=#fafeff tl=#000000 bl=#000000 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
  ```

### 3.2 默认模式完整 `boot_timing` / `boot_timing_detail` & `disp_trace` 时间线

#### 默认冷启 #1（`uboot_sd_uhs=sdr104,198,4`）
```text
FluxUI disp_trace [t=0.982s pid=215 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.022s pid=215 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.772s pid=215 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.906s pid=215 stage=after_sdl_init] sdl_init_ms=133 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.991s pid=215 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.006s pid=215 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.018s pid=215 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.404s pid=215 stage=before_handoff_swap] draw_ms=330 tex_ms=328 (bind=7us upload=328154us) finish_ms=1 readback_ms=52 handoff_fb=non_black=1.4% luma=2 ctr=#fafeff tl=#000000 bl=#000000 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.423s pid=215 stage=after_handoff_swap] swap_ms=17 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.622s pid=215 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.489s pid=215 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.490s pid=215 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.804s pid=215 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.809s pid=215 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=970ms uptime_ui=3800ms total=2837ms (pre_ui=14ms fb0=39ms sdl=1403ms canvas=143ms state=2ms assets=0ms audio=0ms sys_web=0ms first_render=50ms crossfade=1182ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1402ms (dlopen=749ms sdl_init=133ms win_ctx=100ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=348ms(draw=330ms[clr=1ms prog=0ms tex=328ms quad=0ms] finish=1ms swap=17ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### 默认冷启 #2（`uboot_sd_uhs=sdr104,198,4`）
```text
FluxUI disp_trace [t=1.011s pid=212 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.048s pid=212 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.804s pid=212 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.943s pid=212 stage=after_sdl_init] sdl_init_ms=139 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.026s pid=212 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.042s pid=212 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.053s pid=212 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.425s pid=212 stage=before_handoff_swap] draw_ms=318 tex_ms=315 (bind=8us upload=315657us) finish_ms=1 readback_ms=52 handoff_fb=non_black=1.4% luma=2 ctr=#fafeff tl=#000000 bl=#000000 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.459s pid=212 stage=after_handoff_swap] swap_ms=33 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.672s pid=212 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.711s pid=212 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.713s pid=212 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.032s pid=212 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.036s pid=212 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=1000ms uptime_ui=3030ms total=2035ms (pre_ui=13ms fb0=37ms sdl=1413ms canvas=144ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=61ms crossfade=360ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1412ms (dlopen=754ms sdl_init=139ms win_ctx=98ms gles_dlopen=0ms ui_shader=3ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=352ms(draw=318ms[clr=1ms prog=0ms tex=315ms quad=0ms] finish=1ms swap=33ms) first_render=60ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=9ms stage=0ms cover=0ms/0 rest=13ms decl=(img=0ms icon=12ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 3.3 A/B 模式 (`FLUXUI_SKIP_HANDOFF_PRESENT=1`) `handoff_skipped` → `after_crossfade_first_swap` 与 `boot_timing` 原文

#### A/B 冷启 #1（`uboot_sd_uhs=sdr104,198,4`）
```text
FluxUI disp_trace [t=2.031s pid=215 stage=handoff_skipped] env=FLUXUI_SKIP_HANDOFF_PRESENT=1 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.390s pid=215 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.698s pid=215 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.723s pid=215 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.013s pid=215 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=990ms uptime_ui=3010ms total=2030ms (pre_ui=14ms fb0=39ms sdl=996ms canvas=213ms state=90ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=623ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=995ms (dlopen=752ms sdl_init=129ms win_ctx=97ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### A/B 冷启 #2（`uboot_sd_uhs=sdr104,198,3`）
```text
FluxUI disp_trace [t=1.999s pid=215 stage=handoff_skipped] env=FLUXUI_SKIP_HANDOFF_PRESENT=1 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.352s pid=215 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.633s pid=215 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.667s pid=215 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.956s pid=215 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=960ms uptime_ui=2950ms total=2003ms (pre_ui=13ms fb0=36ms sdl=998ms canvas=210ms state=85ms assets=0ms audio=0ms sys_web=1ms first_render=52ms crossfade=603ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=996ms (dlopen=747ms sdl_init=130ms win_ctx=98ms gles_dlopen=0ms ui_shader=7ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=52ms (theme=cover-gallery mode=decl bg=30ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

---

## 4. `dmesg` 关键事件时间戳与回归检查（4 次冷启）

| 轮次 | `drm-logo` 失败 | `vop2_crtc_atomic_enable` | `dw_mipi_dsi_bridge_atomic_enable` | `Clearing BASE_MEM_UNCACHED_GPU` | `WARN_ON`/`Oops`/`panic`/`underrun`/`planes=[NONE]` |
| :--- | :---: | :---: | :---: | :---: | :---: |
| 默认冷启 #1 | `0.855s` | `1.135s` | `1.615s` | `2.987s` | **0** |
| 默认冷启 #2 | `0.850s` | `1.131s` | `1.614s` | `3.017s` | **0** |
| A/B 冷启 #1 | `0.846s` | `1.126s` | `1.606s` | `2.990s` | **0** |
| A/B 冷启 #2 | `0.855s` | `1.143s` | `1.626s` | `2.967s` | **0** |

---

## 5. `/sys/block/mmcblk0/stat` 全程采样（硬性红线）

| 采样节点 | `cat /sys/block/mmcblk0/stat` 原文 | 写请求 / 合并 / 扇区 / 耗时 |
| :--- | :--- | :---: |
| 1. OTA 前基线（Slot B） | `4268      138    60002      857        0        0        0        0        0     1227      857        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 2. 推送 `.aisupd` 并 `sync` 后 | `4268      138    60002      857        0        0        0        0        0     1227      857        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 3. OTA 后首进 Slot A | `4235       66    56940      819        0        0        0        0        0     1177      819        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 4. OTA 后 `p1` 只读校验完毕 | `4235       66    56940      819        0        0        0        0        0     1177      819        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 5. 默认冷启 #1 | `4206      126    57728      787        0        0        0        0        0     1170      787        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 6. 默认冷启 #2 | `4252      154    60002      847        0        0        0        0        0     1224      847        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 7. 注入临时包装脚本后 | `4252      154    60002      847        0        0        0        0        0     1224      847        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 8. A/B 冷启 #1 | `4264      142    60002      853        0        0        0        0        0     1224      853        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 9. A/B 冷启 #2 | `4189      143    57728      784        0        0        0        0        0     1190      784        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |
| 10. 移除临时包装脚本后（最终） | `4189      143    57728      784        0        0        0        0        0     1190      784        0        0        0        0        0        0` | **`0 / 0 / 0 / 0`** |

---

## 6. 根因分析结论与上游建议（供 `Gemini-Web` 拍板）

1. **`tex_ms` 315–328ms 瓶颈完全定位**：冷启 `bind=7–8us`，`upload=315657–328154us`（OTA 热重启 `1010024us`），**99.997%+ 耗时位于首次 `glTexImage2D`**。
2. **`fb=131` 推上屏前像素正常**：`handoff_fb=non_black=1.4% luma=2 ctr=#fafeff tl=#000000 bl=#000000`（与 `fb0` 捕获 `non_black=1.4% luma=2 ctr=#ecf2f8` 一致，**非全黑**；中心像素 `#ecf2f8` → `#fafeff` 有轻微色偏，可顺带核查）。
3. **A/B 铁证确认跳过 `handoff_present` 大幅改善黑闪**：
   - 默认模式下，`after_handoff_swap` 过早把 `fb=129[fbcon]` 切给 `fb=131[fluxui]`，任何发生在其后、`crossfade` 前的抖动（如默认冷启 #1 的 `867ms` 空档）都会被放大成肉眼明显变长的黑闪。
   - A/B 模式 (`FLUXUI_SKIP_HANDOFF_PRESENT=1`) 让 `fb=129[fbcon]` 一直稳住到 `before_crossfade_first_swap`，2/2 次均把黑闪压缩到**“几乎不可见全黑帧，仅像屏幕闪烁一下”**的历史最短水平，同时整机 `total` 保持 `2003–2030ms`。
4. **后续优化建议**：
   - 将“跳过 `handoff_present`”设为默认（移除临时 `glReadPixels` 52ms 回读开销）。
   - 调查剩余“单次轻微闪烁”及首次 `glTexImage2D` ~280–328ms 耗时（例如首帧使用 `glTexSubImage2D`/PBO/GBM 直扫，或确认 `fb=129 → fb=131` 首次 KMSDRM page flip / `crossfade` 第 1 帧 alpha=0 行为）。
   - 顺带排查默认冷启 #1 `after_first_render → before_crossfade_first_swap` 偶发 `867ms` 空档原因（是否在 `crossfade` 启动前的同步等待或资源/GL 操作触发）。

---

# FluxOS Run #372 实机验收回传交接单（Slot A→B OTA + FluxUI PR #129 DRM 显示时间线黑闪定位）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #372（[Workflow Run #372](https://github.com/dengzhan007/FluxOS/actions/runs/52132165011)，`success`）
- **FluxOS SHA**：`85443f6702e2e9c0b323e815e260b415aeedf663`（已合入 Run #370 交接单 [FluxOS PR #117](https://github.com/dengzhan007/FluxOS/pull/117)）
- **FluxUI SHA**：`585d2ed8646ef33725f55722488312eaca928a21`（已合入 FluxUI PR #129：DRM 显示管线单调时钟时间线日志 `disp_trace`）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-27`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）
- **`debugfs` 状态**：**已挂载**（`debugfs /sys/kernel/debug debugfs rw,nosuid,nodev,noexec,relatime 0 0`），`/sys/kernel/debug/dri/0` 与 `128` 均存在且可读，**未出现 `dri=unmounted`**（另注：`/sys/class/graphics/fb0/blank` 文件本身为 0 字节，故每条 `disp_trace` 中均显示 `fb0_blank=`）。

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `p1/uImage.lz4`）。
- 全程 **8 次**采样 `/sys/block/mmcblk0/stat`（OTA 前基线、OTA 前 `p1` 只读复核、推送 `.aisupd` 后、OTA 后首进 Slot B、OTA 后 `p1` 只读复核、冷启动 #1/#2/#3），第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0 / 0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. Slot A → Slot B OTA 升级至 Run #372 | **`PASS`** | OTA 热重启（`23:51:18` → `23:52:18`，约 **60s**）**一次性直进 Slot B，0 次掉回内置 eMMC**；`BASEOS_BUILD=85443f6702e2e9c0b323e815e260b415aeedf663`、`trial: none (committed)`、`p1/uImage.lz4` 自动更新并完成 `.prev` 备份。 |
| 2. 3 次完全断电冷启动与 `disp_trace` 时间线采样 | **`PASS`**（定位完成） | 3/3 次冷启动全部直进 **Slot B**（无 eMMC 回落）；3/3 次肉眼观察 `bootlogo → UI` **仍有黑闪**。所有 4 次启动×13 个打点（**52/52 快照**）均**未出现 `planes=[NONE]`**，`crtc=en=1,act=1,mode=1024x768`、`DSI-1:en=enabled,dpms=On`、`bl=200→204/pwr=0` 始终正常；`fb0` 捕获**非全黑**（`non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000`）；`fb`/`owner` 仅在 `after_handoff_swap` 从 `fb=129[owner=fbcon]` 切为 `fb=131[owner=fluxui]`。 |
| 3. eMMC 零写入红线 | **`PASS`** | 全程 8 次 `/sys/block/mmcblk0/stat` 采样写操作数与写扇区数始终严格为 **`0 / 0`**。 |
| 4. `dmesg` 回归与关键修正 | **`PASS`** | 无 DRM/DSI 报错、无 `WARN_ON`、无死锁 / oops / panic。**重要新发现**：`mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation` 实际发生在 **`after_gl_context` 与 `after_gles_init` 之间**（冷启动 `2.949–2.966s`），**并非** `before_handoff_swap` 的 `tex_ms=309–323ms` 上传阶段。 |

---

## 1. Slot A → Slot B OTA 升级至 Run #372 — **`PASS`**

### 1.1 更新包与 `manifest` 校验
- 下载产物：`baseos-pocket-ais-update-372` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122603520` bytes
  - 文件 SHA-256（本地与设备端一致）：`a69ad77d5d089c69d8a8fcd79f529ed47bdfd5d29853e1b19e5f0dc93657e236`
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114958948` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=85443f6702e2e9c0b323e815e260b415aeedf663
  slot-sectors=524288
  image-size=268435456
  image-sha256=a851caa3725c0e99d76dca5cae824336c9ab81f865d3c8a186e32afc05037ffc
  uimage-size=7633828
  uimage-sha256=b11aae90a7ea1db5bd0a6df342f337cadb17298d1c85e4c2774282c29cc46cda
  ```

### 1.2 OTA 前基线（Slot A）
- `BASEOS_VERSION=0.1.0-rk3562-alpha`
- `BASEOS_BUILD=5d62b818f86bfadb852ec490a631236ffab3bc6d`
- `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`、`trial: none (committed)`、`payload: none on the card`
- `/proc/cmdline`：
  ```text
  root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,51,83,107,107,260,260,305,312 baseos.uboot_abs_bi=1947107908 baseos.uboot_kdtb_ts=39,12 baseos.uboot_sd_uhs=sdr104,198,3
  ```
- `/sys/block/mmcblk0/stat`：
  ```text
      4262      144    60002      854        0        0        0        0        0     1220      854        0        0        0        0        0        0
  ```
- 推送后 `baseos-update status` 正确识别：`WILL APPLY on the next boot`（`pocket-ais 0.1.0-rk3562-alpha (85443f6702e2e9c0b323e815e260b415aeedf663)`）。

### 1.3 热重启与切换结果（Slot A → Slot B）
- `23:51:18` 执行 `sync && reboot` 触发 OTA。
- **`23:52:18`（约 60s）直接以 `pocket-ais-baseos` 上线进入 Slot B，无内置 eMMC 回落（0 次重试）**。
- 升级后 `baseos-update status`：
  - `version: 0.1.0-rk3562-alpha (85443f6702e2e9c0b323e815e260b415aeedf663)`
  - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`
  - `trial: none (committed)`
  - `payload: none on the card`
- `/data/update/history` 末尾记录：
  `a851caa3725c0e99d76dca5cae824336c9ab81f865d3c8a186e32afc05037ffc 0.1.0-rk3562-alpha 85443f6702e2e9c0b323e815e260b415aeedf663`
- `/mnt/sdcard/baseos-boot.log` 升级日志摘录：
  ```text
  1831:0.99 update: installing 0.1.0-rk3562-alpha (85443f6702e2e9c0b323e815e260b415aeedf663) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
  1832:37.06 update: staged and verified uImage.lz4 (7633828 bytes)
  1833:37.26 update: committed new uImage.lz4 on /dev/mmcblk1p1
  1834:41.67 update: 0.1.0-rk3562-alpha written and checked; restarting into it
  1835:3.63 update: update to 0.1.0-rk3562-alpha confirmed
  1837:1.01 update: trying 0.1.0-rk3562-alpha, start 1 of 3
  ```
- **OTA 首启（Slot B 热重启）`/proc/cmdline`**（重点关注 `uboot.charge` 与 `baseos.uboot_sd_uhs`）：
  ```text
  root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:49280,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,51,84,107,107,426,426,470,477 baseos.uboot_abs_bi=436 baseos.uboot_kdtb_ts=39,12 baseos.uboot_sd_uhs=sdr104,198,4
  ```
  - 对比冷启动 `uboot.charge` 为 `fast_skip:33408`、`baseos.uboot_sd_uhs=sdr104,198,3~4`；本次热重启为 `fast_skip:49280`、`baseos.uboot_sd_uhs=sdr104,198,4`（成功从 TF 启动，未再复现 Run #370 的 `sdr104,198,6` 掉回 eMMC）。

### 1.4 TF `p1/uImage.lz4` 与备份只读核验（A → B）

| 对象 | 大小 (bytes) | SHA-256 | 校验结论 |
| :--- | ---: | :--- | :--- |
| `.aisupd` `manifest` (`uimage-size` / `uimage-sha256`) | `7633828` | `b11aae90a7ea1db5bd0a6df342f337cadb17298d1c85e4c2774282c29cc46cda` | 基线声明 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `9abda4d8aeb4c87e0866457f8e494d6243205fd99d7158f952487fccb75c64eb` | 与 Run #370 报告一致 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `e882789f6cce701dfcc9e4f8f7a90970557001970e65d18123a55b02c4c549d1` | 与 Run #370 报告一致 |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `b11aae90a7ea1db5bd0a6df342f337cadb17298d1c85e4c2774282c29cc46cda` | **自动更新并与 `manifest` 完全一致** |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `9abda4d8aeb4c87e0866457f8e494d6243205fd99d7158f952487fccb75c64eb` | **与 OTA 前 Slot A `uImage.lz4` 完全一致** |
| `/dev/mmcblk1p1/uImage.lz4.bak`（OTA 前/后） | `16499498` | `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a` | **完好保留，未被误删或篡改** |

---

## 2. 关键时间轴对比与黑闪定位分析（FluxUI PR #129）

### 2.1 四次启动核心指标对比（OTA 首启 + 3 次完全断电冷启动）

| 轮次 | 槽位 / 掉 eMMC | 黑闪（肉眼） | `Startup` (`handoff`) | FluxUI `total` | `tex` / `draw` / `swap` | `fb=<id>` / `owner` 切换时刻 | `planes=[NONE]` | `after_fb0_capture` 像素统计 | `after_first_render` 像素统计 | `bl` 变化 |
| :--- | :--- | :--- | :--- | ---: | ---: | :--- | :--- | :--- | :--- | :--- |
| OTA 首启（热重启参考） | Slot B / 无 | 未单独肉眼观察 | `4.756s` (`3.69 1.061 3.695 4.756`) | `1946ms` | `309 / 312 / 21ms` | `after_handoff_swap` (`t=5.139s`): `fb=129[fbcon] → fb=131[fluxui]` | **未出现** | `non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000` | `non_black=91.0% luma=24 ctr=#161d2c tl=#06090e` | `200→204` (`pwr=0`) |
| **冷启动 #1** | Slot B / 无 | **有黑闪** | **`1.818s`** (`0.85 0.962 0.855 1.818`) | `1936ms` | `309 / 311 / 23ms` | `after_handoff_swap` (`t=2.339s`): `fb=129[fbcon] → fb=131[fluxui]` | **未出现** | `non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000` | `non_black=91.0% luma=24 ctr=#161d2c tl=#06090e` | `200→204` (`pwr=0`) |
| **冷启动 #2** | Slot B / 无 | **有黑闪** | **`1.820s`** (`0.86 0.956 0.864 1.820`) | `1946ms` | `323 / 325 / 30ms` | `after_handoff_swap` (`t=2.373s`): `fb=129[fbcon] → fb=131[fluxui]` | **未出现** | `non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000` | `non_black=91.0% luma=24 ctr=#161d2c tl=#06090e` | `200→204` (`pwr=0`) |
| **冷启动 #3** | Slot B / 无 | **有黑闪** | **`1.798s`** (`0.84 0.956 0.842 1.798`) | `1940ms` | `317 / 320 / 19ms` | `after_handoff_swap` (`t=2.339s`): `fb=129[fbcon] → fb=131[fluxui]` | **未出现** | `non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000` | `non_black=91.0% luma=24 ctr=#161d2c tl=#06090e` | `200→204` (`pwr=0`) |

### 2.2 逐阶段硬件扫描输出变化时间轴（冷启动 #1–#3 完全一致）

| 阶段 (`stage`) | 冷启动 `dmesg` 时间戳 | 冷启动 `t`（FluxUI 单调时钟） | `planes` (`fb=<id>` / `owner`) | `crtc` / `conn` / `bl` | 关键事件 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 内核早期 | `0.838–0.845s` | — | — | — | `failed to reserve memory for node 'drm-logo@00000000': size 0 MiB` |
| VOP2 / fb0 probe | `1.120–1.131s` | — | — | — | `failed to parse loader memory` → `vop2_crtc_atomic_enable` (`1024x768p60`) → `fb0: rockchipdrmfb` |
| DSI enable | `1.599–1.606s` | — | — | — | `dw_mipi_dsi_bridge_atomic_enable` (`408 x 4 Mbps`) |
| `run_ui_start` | `1.929–1.955s` | `0.972–0.998s` | `fb=129[owner=fbcon]` | `en=1,act=1` / `enabled,dpms=On` / `200/pwr=0` | `fbcon` 持续扫描输出 |
| `after_fb0_capture` | `1.964–1.988s` | `1.008–1.032s` | `fb=129[owner=fbcon]` | 同上 | **`fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000)`**（非全黑） |
| `before_sdl_init` | `2.714–2.735s` | `1.758–1.779s` | `fb=129[owner=fbcon]` | 同上 | — |
| `after_sdl_init` | `2.844–2.860s` | `1.888–1.904s` | `fb=129[owner=fbcon]` | 同上 | `SDL_Init` 未切换 `fb` / 未清空 plane |
| `after_create_window` | `2.926–2.942s` | `1.970–1.986s` | `fb=129[owner=fbcon]` | 同上 | `SDL_CreateWindow` 未切换 `fb` / 未清空 plane |
| `after_gl_context` | `2.941–2.956s` | `1.984–2.000s` | `fb=129[owner=fbcon]` | 同上 | `SDL_GL_CreateContext` 未切换 `fb` / 未清空 plane |
| *(内核 Mali 日志)* | `2.949–2.966s` | — | — | — | **`mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation`** |
| `after_gles_init` | `2.953–2.970s` | `1.997–2.013s` | `fb=129[owner=fbcon]` | 同上 | GLES init 完成，仍为 `fb=129[fbcon]` |
| `before_handoff_swap` | `3.276–3.298s` | `2.315–2.342s` | `fb=129[owner=fbcon]` | 同上 | `draw_ms=311–325, tex_ms=309–323`（此处**无** MMA 日志） |
| **`after_handoff_swap`** | **`3.295–3.329s`** | **`2.339–2.373s`** | **`fb=131[owner=fluxui]`** | 同上 | **首次切换 `fb=129[fbcon] → fb=131[fluxui]`**（`swap_ms=19–30ms`） |
| `after_first_render` | `3.504–3.536s` | `2.548–2.580s` | `fb=131[owner=fluxui]` | `bl=204/pwr=0` | **`ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e`**；背光 `200→204` |
| `before_crossfade_first_swap` | `3.529–3.561s` | `2.573–2.605s` | `fb=131[owner=fluxui]` | `bl=204/pwr=0` | — |
| **`after_crossfade_first_swap`** | `3.530–3.562s` | `2.574–2.606s` | **`fb=132[owner=fluxui]`** | `bl=204/pwr=0` | 三缓冲切至 `fb=132` |
| **`after_crossfade_or_present`** | `3.852–3.885s` | `2.895–2.929s` | **`fb=133[owner=fluxui]`** | `bl=204/pwr=0` | `crossfade_ms=320 from_boot_anim=false`；切至 `fb=133` |
| `after_clear_fb0` | `3.857–3.889s` | `2.899–2.933s` | `fb=133[owner=fluxui]` | `bl=204/pwr=0` | `fb0` 清屏完成（此时显示端已在 `fb=133`） |

### 2.3 定性结论（已排除项 vs 待排查项）

**本次实测已明确排除**：
1. **不是 `fb0` 捕获全黑**：4/4 次启动 `after_fb0_capture` 均稳定为 `fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000)`，说明 `logo.bmp` 的浅色中心像素已被正确读入（`logo.bmp` 文件 `343254` B，背景为 `#000000`，小图标占 1.4%）。
2. **不是 `SDL_Init` / `SDL_CreateWindow` / `SDL_GL_CreateContext` 触发的 modeset 清屏**：整个 `SDL` / `GL` 初始化期间 `fb=129[owner=fbcon]`、`crtc=en=1,act=1`、`DSI-1:dpms=On`、`bl=200/pwr=0` 均未变化。
3. **不是静态打点下的 `planes=[NONE]`、CRTC 掉电、DSI DPMS 熄灭或背光关断**：52/52 个快照均正常。
4. **修正 Run #370 关联误判**：`Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation` **每次均精确落在 `after_gl_context` 与 `after_gles_init` 之间**，早于 `before_handoff_swap` 约 `310ms`；它**不是** `tex_ms=309–323ms` 阻塞时刻触发的。

**结合时间轴，黑闪仅剩以下 2 个未覆盖区间**：
1. **U-Boot → Kernel 交接窗口（`0.838s–1.929s`）**：内核 `dmesg` 显示 `drm-logo@00000000` 保留内存失败（`size 0 MiB`）且 `rockchip-drm: failed to parse loader memory`，`vop2_crtc_atomic_enable` 在 `1.120s`、`dw_mipi_dsi_bridge_atomic_enable` 在 `1.599s` 重新使能显示管线（若肉眼看到的黑闪在 `bootlogo` 刚出现之前/重刷时）。
2. **`before_handoff_swap` ↔ `after_handoff_swap` 的 `swap` 内容或 `handoff_present` 首帧像素（`2.315–2.549s`）**：`fb=129[fbcon] → fb=131[fluxui]` 切换本身发生在 `handoff_swap`（`19–30ms`）内；若肉眼黑闪位于 `bootlogo → UI` 交接瞬间，需重点核查 **handoff swap 上传的 `fb=131` 实际像素/alpha/XR24 通道/纹理方向**（`draw_argb` 渲染结果目前未做像素采样统计，只采样了 `after_fb0_capture` 和 `after_first_render`），以及 `after_handoff_swap` 与 `after_first_render` 之间的 **~210ms** 窗口（`2.339s → 2.549s`）显示内容是否正确。

---

## 3. 3 次完全断电冷启动原始实测数据（原样贴出）

### 冷启动 #1

- **人工观察**：启动正常（直进 Slot B，无 eMMC 回落），`bootlogo → UI` **有黑闪**
- **目标槽位 / 版本**：`slot: B`（`BASEOS_BUILD=85443f6702e2e9c0b323e815e260b415aeedf663`，无 eMMC 回落）
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`
- **启动计时文件**：
```text
handoff: 0.85 0.962 0.855 1.818
first_frame: 2.89
frontend_exec: 0.85
```

**a) `dmesg | grep -E "disp_trace|drm|vop|mali|mmc|FAT-fs"` 原样输出**：
```text
[    0.844827] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-logo@00000000': base 0x0000000000000000, size 0 MiB
[    0.844855] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-cubic-lut@00000000': base 0x0000000000000000, size 0 MiB
[    1.115303] rockchip-vop2 ff400000.vop: Adding to iommu group 2
[    1.121500] mali ff320000.gpu: Kernel DDK version g25p0-00eac0
[    1.121888] rockchip-vop2 ff400000.vop: [drm:vop2_bind] vp0 assign plane mask: 0x30c, primary plane phy id: 2
[    1.122160] rockchip-drm display-subsystem: bound ff400000.vop (ops 0xffffffc0089bb308)
[    1.122194] mali ff320000.gpu: bin=0
[    1.122250] rockchip-drm display-subsystem: bound ffb10000.dsi (ops 0xffffffc0089c8ce0)
[    1.122262] mali ff320000.gpu: leakage=10
[    1.122295] mali ff320000.gpu: pvtm = 885, get from otp
[    1.122307] mali ff320000.gpu: pvtm-volt-sel=3
[    1.122322] mali ff320000.gpu: soc version=0, speed=3
[    1.122603] rockchip-drm display-subsystem: failed to parse loader memory
[    1.122909] mali ff320000.gpu: avs=0
[    1.122923] mali ff320000.gpu: dev_pm_opp_of_add_table returned 0
[    1.122963] W : [File] : drivers/gpu/arm/bifrost/platform/rk/mali_kbase_config_rk.c; [Line] : 143; [Func] : kbase_platform_rk_init(); power-off-delay-ms not available.
[    1.123287] mali ff320000.gpu: Register LUT 00070200 initialized for GPU arch 0x00070400
[    1.123334] mali ff320000.gpu: GPU identified as 0x2 arch 7.4.0 r1p0 status 0
[    1.123525] mali ff320000.gpu: No priority control manager is configured
[    1.123533] mali ff320000.gpu: Large page allocation set to false after hardware feature check
[    1.123767] mali ff320000.gpu: No memory group manager is configured
[    1.124970] mali ff320000.gpu: l=10000 h=2147483647 hyst=5000 l_limit=0 h_limit=0 h_table=0
[    1.125587] mali ff320000.gpu: Probed as mali0
[    1.125667] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
[    1.126859] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.127328] [drm] Initialized rockchip 3.0.0 20140818 for display-subsystem on minor 0
[    1.127486] rockchip-drm display-subsystem: [drm] run display error_event monitor
[    1.233544] dwmmc_rockchip ff890000.mmc: No normal pinctrl state
[    1.233547] dwmmc_rockchip ff880000.mmc: No normal pinctrl state
[    1.233551] dwmmc_rockchip ff880000.mmc: No idle pinctrl state
[    1.233554] dwmmc_rockchip ff890000.mmc: No idle pinctrl state
[    1.233648] dwmmc_rockchip ff890000.mmc: IDMAC supports 32-bit address mode.
[    1.233650] dwmmc_rockchip ff880000.mmc: IDMAC supports 32-bit address mode.
[    1.233669] dwmmc_rockchip ff880000.mmc: Using internal DMA controller.
[    1.233671] dwmmc_rockchip ff890000.mmc: Using internal DMA controller.
[    1.233679] dwmmc_rockchip ff880000.mmc: Version ID is 270a
[    1.233692] dwmmc_rockchip ff890000.mmc: Version ID is 270a
[    1.233726] dwmmc_rockchip ff890000.mmc: DW MMC controller at irq 47,32 bit host data width,256 deep fifo
[    1.233734] dwmmc_rockchip ff880000.mmc: DW MMC controller at irq 46,32 bit host data width,256 deep fifo
[    1.234156] dwmmc_rockchip ff890000.mmc: allocated mmc-pwrseq
[    1.234167] mmc_host mmc2: card is polling.
[    1.235055] mmc_host mmc2: card is polling.
[    1.249220] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.265151] mmc0: SDHCI controller on ff870000.mmc [ff870000.mmc] using ADMA
[    1.307760] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.309811] mmc0: Host Software Queue enabled
[    1.309828] mmc0: new HS200 MMC card at address 0001
[    1.310474] mmcblk0: mmc0:0001 004G90 3.69 GiB 
[    1.310643] mmcblk0boot0: mmc0:0001 004G90 partition 1 2.00 MiB
[    1.310808] mmcblk0boot1: mmc0:0001 004G90 partition 2 2.00 MiB
[    1.311015] mmcblk0rpmb: mmc0:0001 004G90 partition 3 512 KiB, chardev (240:0)
[    1.314085]  mmcblk0: p1 p2 p3 p4 p5
[    1.417083] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 97
[    1.417129] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.418706] mmcblk1: mmc1:1234 SA16G 14.5 GiB 
[    1.423402]  mmcblk1: p1 p2 p3 p4
[    1.449290] mmc_host mmc2: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.464450] rockchip-dmc dmc: failed to get vop bandwidth to dmc rate
[    1.464457] rockchip-dmc dmc: failed to get vop pn to msch rl
[    1.499835] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    1.606015] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
[    1.643434] EXT4-fs (mmcblk1p3): mounted filesystem with ordered data mode. Opts: (null)
[    1.690065] FAT-fs (mmcblk1p4): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    1.692735] mmc_host mmc2: Bus speed (slot 0) = 300000Hz (slot req 300000Hz, actual 300000HZ div = 0)
[    1.717352] FAT-fs (mmcblk1p4): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.
[    1.935931] mmc_host mmc2: Bus speed (slot 0) = 200000Hz (slot req 200000Hz, actual 200000HZ div = 0)
[    1.939121] FluxUI disp_trace [t=0.975s pid=218 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    1.973679] FluxUI disp_trace [t=1.011s pid=218 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.182580] mmc_host mmc2: Bus speed (slot 0) = 100000Hz (slot req 100000Hz, actual 100000HZ div = 0)
[    2.722850] FluxUI disp_trace [t=1.760s pid=218 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.851280] FluxUI disp_trace [t=1.888s pid=218 stage=after_sdl_init] sdl_init_ms=128 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.937782] FluxUI disp_trace [t=1.975s pid=218 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.953045] FluxUI disp_trace [t=1.990s pid=218 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.960353] mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation
[    2.964054] FluxUI disp_trace [t=2.001s pid=218 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.278627] FluxUI disp_trace [t=2.315s pid=218 stage=before_handoff_swap] draw_ms=311 tex_ms=309 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.302351] FluxUI disp_trace [t=2.339s pid=218 stage=after_handoff_swap] swap_ms=23 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.480764] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.494017] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.505216] FAT-fs (mmcblk0p3): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.511835] FluxUI disp_trace [t=2.549s pid=218 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.537314] FluxUI disp_trace [t=2.574s pid=218 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.538359] FluxUI disp_trace [t=2.575s pid=218 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.595925] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    3.608702] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.621442] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.646408] EXT4-fs (mmcblk0p4): mounted filesystem without journal. Opts: noload
[    3.658646] EXT4-fs (mmcblk0p5): mounted filesystem without journal. Opts: noload
[    3.858401] FluxUI disp_trace [t=2.895s pid=218 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.862270] FluxUI disp_trace [t=2.899s pid=218 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.945959] mmc2:mmc host rescan start!
[    4.084174] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)
[    4.180003] dwmmc_rockchip ff890000.mmc: Successfully tuned phase to 270
[    4.182340] mmc2: new ultra high speed SDR104 SDIO card at address 6721
```

**b) FluxUI 启动日志全部 `FluxUI disp_trace` / `FluxUI boot_timing` / `FluxUI boot_timing_detail` 原样输出**：
```text
FluxUI disp_trace [t=0.975s pid=218 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.011s pid=218 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.760s pid=218 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.888s pid=218 stage=after_sdl_init] sdl_init_ms=128 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.975s pid=218 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.990s pid=218 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.001s pid=218 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.315s pid=218 stage=before_handoff_swap] draw_ms=311 tex_ms=309 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.339s pid=218 stage=after_handoff_swap] swap_ms=23 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.549s pid=218 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.574s pid=218 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.575s pid=218 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.895s pid=218 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=960ms uptime_ui=2890ms total=1936ms (pre_ui=15ms fb0=35ms sdl=1329ms canvas=153ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=346ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1328ms (dlopen=747ms sdl_init=128ms win_ctx=101ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=337ms(draw=311ms[clr=1ms prog=0ms tex=309ms quad=0ms] finish=1ms swap=23ms) first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI disp_trace [t=2.899s pid=218 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

**c) `/proc/cmdline` 与 `/sys/block/mmcblk0/stat` 原样输出**：
```text
# /proc/cmdline
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,51,84,107,107,253,253,298,305 baseos.uboot_abs_bi=1947057583 baseos.uboot_kdtb_ts=39,12 baseos.uboot_sd_uhs=sdr104,198,3

# /sys/block/mmcblk0/stat
4256      150    60002      865        0        0        0        0        0     1220      865        0        0        0        0        0        0
```

### 冷启动 #2

- **人工观察**：启动正常（直进 Slot B，无 eMMC 回落），`bootlogo → UI` **有黑闪**
- **目标槽位 / 版本**：`slot: B`（`BASEOS_BUILD=85443f6702e2e9c0b323e815e260b415aeedf663`，无 eMMC 回落）
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`
- **启动计时文件**：
```text
handoff: 0.86 0.956 0.864 1.820
first_frame: 2.92
frontend_exec: 0.86
```

**a) `dmesg | grep -E "disp_trace|drm|vop|mali|mmc|FAT-fs"` 原样输出**：
```text
[    0.838312] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-logo@00000000': base 0x0000000000000000, size 0 MiB
[    0.838340] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-cubic-lut@00000000': base 0x0000000000000000, size 0 MiB
[    1.110295] rockchip-vop2 ff400000.vop: Adding to iommu group 2
[    1.116414] mali ff320000.gpu: Kernel DDK version g25p0-00eac0
[    1.116899] rockchip-vop2 ff400000.vop: [drm:vop2_bind] vp0 assign plane mask: 0x30c, primary plane phy id: 2
[    1.117112] mali ff320000.gpu: bin=0
[    1.117160] mali ff320000.gpu: leakage=10
[    1.117189] rockchip-drm display-subsystem: bound ff400000.vop (ops 0xffffffc0089bb308)
[    1.117207] mali ff320000.gpu: pvtm = 885, get from otp
[    1.117219] mali ff320000.gpu: pvtm-volt-sel=3
[    1.117232] mali ff320000.gpu: soc version=0, speed=3
[    1.117275] rockchip-drm display-subsystem: bound ffb10000.dsi (ops 0xffffffc0089c8ce0)
[    1.117618] rockchip-drm display-subsystem: failed to parse loader memory
[    1.117774] mali ff320000.gpu: avs=0
[    1.117787] mali ff320000.gpu: dev_pm_opp_of_add_table returned 0
[    1.117825] W : [File] : drivers/gpu/arm/bifrost/platform/rk/mali_kbase_config_rk.c; [Line] : 143; [Func] : kbase_platform_rk_init(); power-off-delay-ms not available.
[    1.118129] mali ff320000.gpu: Register LUT 00070200 initialized for GPU arch 0x00070400
[    1.118173] mali ff320000.gpu: GPU identified as 0x2 arch 7.4.0 r1p0 status 0
[    1.118367] mali ff320000.gpu: No priority control manager is configured
[    1.118375] mali ff320000.gpu: Large page allocation set to false after hardware feature check
[    1.118612] mali ff320000.gpu: No memory group manager is configured
[    1.119870] mali ff320000.gpu: l=10000 h=2147483647 hyst=5000 l_limit=0 h_limit=0 h_table=0
[    1.120747] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.120864] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
[    1.121261] [drm] Initialized rockchip 3.0.0 20140818 for display-subsystem on minor 0
[    1.121415] rockchip-drm display-subsystem: [drm] run display error_event monitor
[    1.121945] mali ff320000.gpu: Probed as mali0
[    1.229972] dwmmc_rockchip ff890000.mmc: No normal pinctrl state
[    1.229976] dwmmc_rockchip ff880000.mmc: No normal pinctrl state
[    1.229980] dwmmc_rockchip ff880000.mmc: No idle pinctrl state
[    1.229985] dwmmc_rockchip ff890000.mmc: No idle pinctrl state
[    1.230080] dwmmc_rockchip ff880000.mmc: IDMAC supports 32-bit address mode.
[    1.230085] dwmmc_rockchip ff890000.mmc: IDMAC supports 32-bit address mode.
[    1.230105] dwmmc_rockchip ff880000.mmc: Using internal DMA controller.
[    1.230107] dwmmc_rockchip ff890000.mmc: Using internal DMA controller.
[    1.230117] dwmmc_rockchip ff880000.mmc: Version ID is 270a
[    1.230120] dwmmc_rockchip ff890000.mmc: Version ID is 270a
[    1.230173] dwmmc_rockchip ff880000.mmc: DW MMC controller at irq 46,32 bit host data width,256 deep fifo
[    1.230188] dwmmc_rockchip ff890000.mmc: DW MMC controller at irq 47,32 bit host data width,256 deep fifo
[    1.230721] dwmmc_rockchip ff890000.mmc: allocated mmc-pwrseq
[    1.230734] mmc_host mmc2: card is polling.
[    1.231277] mmc_host mmc2: card is polling.
[    1.245347] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.261807] mmc0: SDHCI controller on ff870000.mmc [ff870000.mmc] using ADMA
[    1.301364] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.307424] mmc0: Host Software Queue enabled
[    1.307440] mmc0: new HS200 MMC card at address 0001
[    1.308022] mmcblk0: mmc0:0001 004G90 3.69 GiB 
[    1.308193] mmcblk0boot0: mmc0:0001 004G90 partition 1 2.00 MiB
[    1.308357] mmcblk0boot1: mmc0:0001 004G90 partition 2 2.00 MiB
[    1.308553] mmcblk0rpmb: mmc0:0001 004G90 partition 3 512 KiB, chardev (240:0)
[    1.311814]  mmcblk0: p1 p2 p3 p4 p5
[    1.410158] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 95
[    1.410183] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.411018] mmcblk1: mmc1:1234 SA16G 14.5 GiB 
[    1.413731]  mmcblk1: p1 p2 p3 p4
[    1.446053] mmc_host mmc2: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.462135] rockchip-dmc dmc: failed to get vop bandwidth to dmc rate
[    1.462146] rockchip-dmc dmc: failed to get vop pn to msch rl
[    1.498553] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    1.599395] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
[    1.646387] EXT4-fs (mmcblk1p3): mounted filesystem with ordered data mode. Opts: (null)
[    1.689598] mmc_host mmc2: Bus speed (slot 0) = 300000Hz (slot req 300000Hz, actual 300000HZ div = 0)
[    1.692714] FAT-fs (mmcblk1p4): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    1.718412] FAT-fs (mmcblk1p4): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.
[    1.932653] mmc_host mmc2: Bus speed (slot 0) = 200000Hz (slot req 200000Hz, actual 200000HZ div = 0)
[    1.955126] FluxUI disp_trace [t=0.998s pid=214 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    1.988163] FluxUI disp_trace [t=1.032s pid=214 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.179372] mmc_host mmc2: Bus speed (slot 0) = 100000Hz (slot req 100000Hz, actual 100000HZ div = 0)
[    2.735565] FluxUI disp_trace [t=1.779s pid=214 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.860629] FluxUI disp_trace [t=1.904s pid=214 stage=after_sdl_init] sdl_init_ms=125 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.942483] FluxUI disp_trace [t=1.986s pid=214 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.956819] FluxUI disp_trace [t=2.000s pid=214 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.966145] mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation
[    2.970017] FluxUI disp_trace [t=2.013s pid=214 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.298319] FluxUI disp_trace [t=2.342s pid=214 stage=before_handoff_swap] draw_ms=325 tex_ms=323 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.329081] FluxUI disp_trace [t=2.373s pid=214 stage=after_handoff_swap] swap_ms=30 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.505591] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.519768] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.531232] FAT-fs (mmcblk0p3): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.536869] FluxUI disp_trace [t=2.580s pid=214 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.561932] FluxUI disp_trace [t=2.605s pid=214 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.562912] FluxUI disp_trace [t=2.606s pid=214 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.602759] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    3.619500] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.639886] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.669639] EXT4-fs (mmcblk0p4): mounted filesystem without journal. Opts: noload
[    3.681240] EXT4-fs (mmcblk0p5): mounted filesystem without journal. Opts: noload
[    3.885185] FluxUI disp_trace [t=2.929s pid=214 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.889153] FluxUI disp_trace [t=2.933s pid=214 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.955950] mmc2:mmc host rescan start!
[    4.093304] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)
[    4.293130] dwmmc_rockchip ff890000.mmc: Successfully tuned phase to 270
[    4.296444] mmc2: new ultra high speed SDR104 SDIO card at address 6721
```

**b) FluxUI 启动日志全部 `FluxUI disp_trace` / `FluxUI boot_timing` / `FluxUI boot_timing_detail` 原样输出**：
```text
FluxUI disp_trace [t=0.998s pid=214 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.032s pid=214 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.779s pid=214 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.904s pid=214 stage=after_sdl_init] sdl_init_ms=125 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.986s pid=214 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.000s pid=214 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.013s pid=214 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.342s pid=214 stage=before_handoff_swap] draw_ms=325 tex_ms=323 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.373s pid=214 stage=after_handoff_swap] swap_ms=30 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.580s pid=214 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.605s pid=214 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.606s pid=214 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.929s pid=214 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=990ms uptime_ui=2920ms total=1946ms (pre_ui=15ms fb0=33ms sdl=1342ms canvas=152ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=348ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1341ms (dlopen=746ms sdl_init=125ms win_ctx=96ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=358ms(draw=325ms[clr=1ms prog=0ms tex=323ms quad=0ms] finish=1ms swap=30ms) first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI disp_trace [t=2.933s pid=214 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

**c) `/proc/cmdline` 与 `/sys/block/mmcblk0/stat` 原样输出**：
```text
# /proc/cmdline
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,254,254,298,306 baseos.uboot_abs_bi=1947102315 baseos.uboot_kdtb_ts=40,12 baseos.uboot_sd_uhs=sdr104,198,4

# /sys/block/mmcblk0/stat
4258      148    60002      847        0        0        0        0        0     1220      847        0        0        0        0        0        0
```

### 冷启动 #3

- **人工观察**：启动正常（直进 Slot B，无 eMMC 回落），`bootlogo → UI` **有黑闪**
- **目标槽位 / 版本**：`slot: B`（`BASEOS_BUILD=85443f6702e2e9c0b323e815e260b415aeedf663`，无 eMMC 回落）
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`
- **启动计时文件**：
```text
handoff: 0.84 0.956 0.842 1.798
first_frame: 2.89
frontend_exec: 0.84
```

**a) `dmesg | grep -E "disp_trace|drm|vop|mali|mmc|FAT-fs"` 原样输出**：
```text
[    0.838132] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-logo@00000000': base 0x0000000000000000, size 0 MiB
[    0.838160] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-cubic-lut@00000000': base 0x0000000000000000, size 0 MiB
[    1.109719] rockchip-vop2 ff400000.vop: Adding to iommu group 2
[    1.115852] mali ff320000.gpu: Kernel DDK version g25p0-00eac0
[    1.116339] rockchip-vop2 ff400000.vop: [drm:vop2_bind] vp0 assign plane mask: 0x30c, primary plane phy id: 2
[    1.116552] mali ff320000.gpu: bin=0
[    1.116599] mali ff320000.gpu: leakage=10
[    1.116605] rockchip-drm display-subsystem: bound ff400000.vop (ops 0xffffffc0089bb308)
[    1.116638] mali ff320000.gpu: pvtm = 885, get from otp
[    1.116659] mali ff320000.gpu: pvtm-volt-sel=3
[    1.116676] mali ff320000.gpu: soc version=0, speed=3
[    1.116687] rockchip-drm display-subsystem: bound ffb10000.dsi (ops 0xffffffc0089c8ce0)
[    1.117025] rockchip-drm display-subsystem: failed to parse loader memory
[    1.117219] mali ff320000.gpu: avs=0
[    1.117234] mali ff320000.gpu: dev_pm_opp_of_add_table returned 0
[    1.117272] W : [File] : drivers/gpu/arm/bifrost/platform/rk/mali_kbase_config_rk.c; [Line] : 143; [Func] : kbase_platform_rk_init(); power-off-delay-ms not available.
[    1.117575] mali ff320000.gpu: Register LUT 00070200 initialized for GPU arch 0x00070400
[    1.117623] mali ff320000.gpu: GPU identified as 0x2 arch 7.4.0 r1p0 status 0
[    1.117804] mali ff320000.gpu: No priority control manager is configured
[    1.117812] mali ff320000.gpu: Large page allocation set to false after hardware feature check
[    1.118040] mali ff320000.gpu: No memory group manager is configured
[    1.119241] mali ff320000.gpu: l=10000 h=2147483647 hyst=5000 l_limit=0 h_limit=0 h_table=0
[    1.119909] mali ff320000.gpu: Probed as mali0
[    1.120282] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
[    1.131121] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.131593] [drm] Initialized rockchip 3.0.0 20140818 for display-subsystem on minor 0
[    1.131747] rockchip-drm display-subsystem: [drm] run display error_event monitor
[    1.228261] dwmmc_rockchip ff890000.mmc: No normal pinctrl state
[    1.228263] dwmmc_rockchip ff880000.mmc: No normal pinctrl state
[    1.228266] dwmmc_rockchip ff880000.mmc: No idle pinctrl state
[    1.228270] dwmmc_rockchip ff890000.mmc: No idle pinctrl state
[    1.228373] dwmmc_rockchip ff890000.mmc: IDMAC supports 32-bit address mode.
[    1.228376] dwmmc_rockchip ff880000.mmc: IDMAC supports 32-bit address mode.
[    1.228395] dwmmc_rockchip ff880000.mmc: Using internal DMA controller.
[    1.228397] dwmmc_rockchip ff890000.mmc: Using internal DMA controller.
[    1.228404] dwmmc_rockchip ff890000.mmc: Version ID is 270a
[    1.228407] dwmmc_rockchip ff880000.mmc: Version ID is 270a
[    1.228452] dwmmc_rockchip ff880000.mmc: DW MMC controller at irq 46,32 bit host data width,256 deep fifo
[    1.228464] dwmmc_rockchip ff890000.mmc: DW MMC controller at irq 47,32 bit host data width,256 deep fifo
[    1.228901] dwmmc_rockchip ff890000.mmc: allocated mmc-pwrseq
[    1.228913] mmc_host mmc2: card is polling.
[    1.229433] mmc_host mmc2: card is polling.
[    1.242809] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.259296] mmc0: SDHCI controller on ff870000.mmc [ff870000.mmc] using ADMA
[    1.301201] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.304816] mmc0: Host Software Queue enabled
[    1.304831] mmc0: new HS200 MMC card at address 0001
[    1.305436] mmcblk0: mmc0:0001 004G90 3.69 GiB 
[    1.305590] mmcblk0boot0: mmc0:0001 004G90 partition 1 2.00 MiB
[    1.305737] mmcblk0boot1: mmc0:0001 004G90 partition 2 2.00 MiB
[    1.305963] mmcblk0rpmb: mmc0:0001 004G90 partition 3 512 KiB, chardev (240:0)
[    1.308658]  mmcblk0: p1 p2 p3 p4 p5
[    1.410662] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 95
[    1.410707] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.412300] mmcblk1: mmc1:1234 SA16G 14.5 GiB 
[    1.415121]  mmcblk1: p1 p2 p3 p4
[    1.446106] mmc_host mmc2: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.460817] rockchip-dmc dmc: failed to get vop bandwidth to dmc rate
[    1.460823] rockchip-dmc dmc: failed to get vop pn to msch rl
[    1.497094] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    1.599485] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
[    1.625058] EXT4-fs (mmcblk1p3): mounted filesystem with ordered data mode. Opts: (null)
[    1.669089] FAT-fs (mmcblk1p4): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    1.692865] mmc_host mmc2: Bus speed (slot 0) = 300000Hz (slot req 300000Hz, actual 300000HZ div = 0)
[    1.698323] FAT-fs (mmcblk1p4): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.
[    1.929524] FluxUI disp_trace [t=0.972s pid=215 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    1.932840] mmc_host mmc2: Bus speed (slot 0) = 200000Hz (slot req 200000Hz, actual 200000HZ div = 0)
[    1.964707] FluxUI disp_trace [t=1.008s pid=215 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.179406] mmc_host mmc2: Bus speed (slot 0) = 100000Hz (slot req 100000Hz, actual 100000HZ div = 0)
[    2.714588] FluxUI disp_trace [t=1.758s pid=215 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.844319] FluxUI disp_trace [t=1.888s pid=215 stage=after_sdl_init] sdl_init_ms=129 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.926853] FluxUI disp_trace [t=1.970s pid=215 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.941034] FluxUI disp_trace [t=1.984s pid=215 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    2.949620] mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation
[    2.953248] FluxUI disp_trace [t=1.997s pid=215 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.276158] FluxUI disp_trace [t=2.319s pid=215 stage=before_handoff_swap] draw_ms=320 tex_ms=317 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.295892] FluxUI disp_trace [t=2.339s pid=215 stage=after_handoff_swap] swap_ms=19 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.473639] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.487092] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.497794] FAT-fs (mmcblk0p3): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.504564] FluxUI disp_trace [t=2.548s pid=215 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.529883] FluxUI disp_trace [t=2.573s pid=215 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.530814] FluxUI disp_trace [t=2.574s pid=215 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.566655] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    3.580125] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.601576] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    3.626427] EXT4-fs (mmcblk0p4): mounted filesystem without journal. Opts: noload
[    3.638463] EXT4-fs (mmcblk0p5): mounted filesystem without journal. Opts: noload
[    3.852565] FluxUI disp_trace [t=2.896s pid=215 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.857375] FluxUI disp_trace [t=2.901s pid=215 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    3.909333] mmc2:mmc host rescan start!
[    4.074954] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)
[    4.167322] dwmmc_rockchip ff890000.mmc: Successfully tuned phase to 270
[    4.169746] mmc2: new ultra high speed SDR104 SDIO card at address 6721
```

**b) FluxUI 启动日志全部 `FluxUI disp_trace` / `FluxUI boot_timing` / `FluxUI boot_timing_detail` 原样输出**：
```text
FluxUI disp_trace [t=0.972s pid=215 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.008s pid=215 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.758s pid=215 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.888s pid=215 stage=after_sdl_init] sdl_init_ms=129 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.970s pid=215 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.984s pid=215 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=1.997s pid=215 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.319s pid=215 stage=before_handoff_swap] draw_ms=320 tex_ms=317 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.339s pid=215 stage=after_handoff_swap] swap_ms=19 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.548s pid=215 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.573s pid=215 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.574s pid=215 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.896s pid=215 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=960ms uptime_ui=2890ms total=1940ms (pre_ui=16ms fb0=35ms sdl=1332ms canvas=153ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=347ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1331ms (dlopen=748ms sdl_init=129ms win_ctx=96ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=341ms(draw=320ms[clr=1ms prog=0ms tex=317ms quad=0ms] finish=1ms swap=19ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI disp_trace [t=2.901s pid=215 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

**c) `/proc/cmdline` 与 `/sys/block/mmcblk0/stat` 原样输出**：
```text
# /proc/cmdline
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,254,254,298,306 baseos.uboot_abs_bi=3275678865 baseos.uboot_kdtb_ts=40,12 baseos.uboot_sd_uhs=sdr104,198,4

# /sys/block/mmcblk0/stat
4260      146    60002      864        0        0        0        0        0     1224      864        0        0        0        0        0        0
```

---

## 4. `debugfs` / `DRI` 状态核验与 OTA 首启原始日志（参考）

### 4.1 `/proc/mounts` 与 `/sys/kernel/debug/dri`（冷启动 #3 采样）
- `debugfs` 已挂载：`debugfs /sys/kernel/debug debugfs rw,nosuid,nodev,noexec,relatime 0 0`
- `/sys/kernel/debug/dri` 目录包含 `0` 与 `128`（非 `dri=unmounted`）。
- `/sys/kernel/debug/dri/0/state`（稳定期）：`plane[57]: Esmart0-win0` 绑定 `crtc=video_port0`、`fb=131`（`allocated by = fluxui`，`1024x768 XR24`，`size=3145728`），`Esmart1/2/3-win0` 为 `crtc=(null), fb=0`；`crtc[71]: video_port0` 为 `enable=1, active=1, mode: "1024x768": 60 61000 ...`；`connector[128]: DSI-1` 绑定 `video_port0`。
- `/sys/kernel/debug/dri/0/framebuffer`（稳定期）：共 4 个 `1024x768 XR24 (3145728)` framebuffer：`131/132/133`（`allocated by = fluxui`）与 `129`（`allocated by = [fbcon]`）。
- `/sys/class/backlight/backlight`：`brightness=204`, `max_brightness=255`, `bl_power=0`。
- `/sys/class/graphics/fb0`：`virtual_size=1024,768`, `bits_per_pixel=32`, `modes=U:1024x768p-0`, `blank` 文件 0 字节（故 `fb0_blank=` 为空）。

### 4.2 OTA 首启（Slot B 热重启）`disp_trace` / `boot_timing` 与 `dmesg` 原样输出

```text
FluxUI disp_trace [t=3.766s pid=243 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.803s pid=243 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.556s pid=243 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.690s pid=243 stage=after_sdl_init] sdl_init_ms=133 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.777s pid=243 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.791s pid=243 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=4.803s pid=243 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.118s pid=243 stage=before_handoff_swap] draw_ms=312 tex_ms=309 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.139s pid=243 stage=after_handoff_swap] swap_ms=21 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.354s pid=243 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.380s pid=243 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.381s pid=243 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=5.698s pid=243 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=3760ms uptime_ui=5690ms total=1946ms (pre_ui=13ms fb0=36ms sdl=1337ms canvas=158ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=343ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1336ms (dlopen=752ms sdl_init=133ms win_ctx=101ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=335ms(draw=312ms[clr=1ms prog=0ms tex=309ms quad=0ms] finish=1ms swap=21ms) first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI disp_trace [t=5.702s pid=243 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
```

```text
[    0.942831] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-logo@00000000': base 0x0000000000000000, size 0 MiB
[    0.942858] OF: fdt: Reserved memory: failed to reserve memory for node 'drm-cubic-lut@00000000': base 0x0000000000000000, size 0 MiB
[    1.222548] rockchip-vop2 ff400000.vop: Adding to iommu group 2
[    1.228877] mali ff320000.gpu: Kernel DDK version g25p0-00eac0
[    1.229302] rockchip-vop2 ff400000.vop: [drm:vop2_bind] vp0 assign plane mask: 0x30c, primary plane phy id: 2
[    1.229572] rockchip-drm display-subsystem: bound ff400000.vop (ops 0xffffffc0089bb308)
[    1.229591] mali ff320000.gpu: bin=0
[    1.229652] mali ff320000.gpu: leakage=10
[    1.229657] rockchip-drm display-subsystem: bound ffb10000.dsi (ops 0xffffffc0089c8ce0)
[    1.229685] mali ff320000.gpu: pvtm = 885, get from otp
[    1.229696] mali ff320000.gpu: pvtm-volt-sel=3
[    1.229713] mali ff320000.gpu: soc version=0, speed=3
[    1.229987] rockchip-drm display-subsystem: failed to parse loader memory
[    1.230247] mali ff320000.gpu: avs=0
[    1.230259] mali ff320000.gpu: dev_pm_opp_of_add_table returned 0
[    1.230296] W : [File] : drivers/gpu/arm/bifrost/platform/rk/mali_kbase_config_rk.c; [Line] : 143; [Func] : kbase_platform_rk_init(); power-off-delay-ms not available.
[    1.230606] mali ff320000.gpu: Register LUT 00070200 initialized for GPU arch 0x00070400
[    1.230651] mali ff320000.gpu: GPU identified as 0x2 arch 7.4.0 r1p0 status 0
[    1.230870] mali ff320000.gpu: No priority control manager is configured
[    1.230878] mali ff320000.gpu: Large page allocation set to false after hardware feature check
[    1.231147] mali ff320000.gpu: No memory group manager is configured
[    1.232307] mali ff320000.gpu: l=10000 h=2147483647 hyst=5000 l_limit=0 h_limit=0 h_table=0
[    1.232914] mali ff320000.gpu: Probed as mali0
[    1.232987] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
[    1.234348] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.234827] [drm] Initialized rockchip 3.0.0 20140818 for display-subsystem on minor 0
[    1.234998] rockchip-drm display-subsystem: [drm] run display error_event monitor
[    1.341104] dwmmc_rockchip ff890000.mmc: No normal pinctrl state
[    1.341112] dwmmc_rockchip ff880000.mmc: No normal pinctrl state
[    1.341114] dwmmc_rockchip ff890000.mmc: No idle pinctrl state
[    1.341120] dwmmc_rockchip ff880000.mmc: No idle pinctrl state
[    1.341234] dwmmc_rockchip ff890000.mmc: IDMAC supports 32-bit address mode.
[    1.341237] dwmmc_rockchip ff880000.mmc: IDMAC supports 32-bit address mode.
[    1.341259] dwmmc_rockchip ff890000.mmc: Using internal DMA controller.
[    1.341262] dwmmc_rockchip ff880000.mmc: Using internal DMA controller.
[    1.341271] dwmmc_rockchip ff880000.mmc: Version ID is 270a
[    1.341274] dwmmc_rockchip ff890000.mmc: Version ID is 270a
[    1.341328] dwmmc_rockchip ff880000.mmc: DW MMC controller at irq 46,32 bit host data width,256 deep fifo
[    1.341342] dwmmc_rockchip ff890000.mmc: DW MMC controller at irq 47,32 bit host data width,256 deep fifo
[    1.341891] dwmmc_rockchip ff890000.mmc: allocated mmc-pwrseq
[    1.341904] mmc_host mmc2: card is polling.
[    1.342953] mmc_host mmc2: card is polling.
[    1.357681] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.373663] mmc0: SDHCI controller on ff870000.mmc [ff870000.mmc] using ADMA
[    1.415856] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.418844] mmc0: Host Software Queue enabled
[    1.418862] mmc0: new HS200 MMC card at address 0001
[    1.419529] mmcblk0: mmc0:0001 004G90 3.69 GiB 
[    1.419697] mmcblk0boot0: mmc0:0001 004G90 partition 1 2.00 MiB
[    1.419859] mmcblk0boot1: mmc0:0001 004G90 partition 2 2.00 MiB
[    1.420004] mmcblk0rpmb: mmc0:0001 004G90 partition 3 512 KiB, chardev (240:0)
[    1.423044]  mmcblk0: p1 p2 p3 p4 p5
[    1.521631] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 97
[    1.521679] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.523220] mmcblk1: mmc1:1234 SA16G 14.5 GiB 
[    1.527101]  mmcblk1: p1 p2 p3 p4
[    1.557693] mmc_host mmc2: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.572829] rockchip-dmc dmc: failed to get vop bandwidth to dmc rate
[    1.572837] rockchip-dmc dmc: failed to get vop pn to msch rl
[    1.608895] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    1.714467] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
[    1.744318] EXT4-fs (mmcblk1p3): mounted filesystem with ordered data mode. Opts: (null)
[    1.789598] FAT-fs (mmcblk1p4): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    1.797741] mmc_host mmc2: Bus speed (slot 0) = 300000Hz (slot req 300000Hz, actual 300000HZ div = 0)
[    1.816331] FAT-fs (mmcblk1p4): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.
[    1.838139] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    2.041121] mmc_host mmc2: Bus speed (slot 0) = 200000Hz (slot req 200000Hz, actual 200000HZ div = 0)
[    2.291137] mmc_host mmc2: Bus speed (slot 0) = 100000Hz (slot req 100000Hz, actual 100000HZ div = 0)
[    4.657397] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    4.829096] FluxUI disp_trace [t=3.766s pid=243 stage=run_ui_start] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    4.864452] FluxUI disp_trace [t=3.803s pid=243 stage=after_fb0_capture] fb0=Some(non_black=1.4% luma=2 ctr=#ecf2f8 tl=#000000) | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    5.617975] FluxUI disp_trace [t=4.556s pid=243 stage=before_sdl_init] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    5.751213] FluxUI disp_trace [t=4.690s pid=243 stage=after_sdl_init] sdl_init_ms=133 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    5.838251] FluxUI disp_trace [t=4.777s pid=243 stage=after_create_window] try_gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    5.853039] FluxUI disp_trace [t=4.791s pid=243 stage=after_gl_context] gles=3 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    5.861374] mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation
[    5.865083] FluxUI disp_trace [t=4.803s pid=243 stage=after_gles_init] win=1024x768 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.180007] FluxUI disp_trace [t=5.118s pid=243 stage=before_handoff_swap] draw_ms=312 tex_ms=309 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.200969] FluxUI disp_trace [t=5.139s pid=243 stage=after_handoff_swap] swap_ms=21 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=200/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.381429] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    6.393860] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    6.405316] FAT-fs (mmcblk0p3): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    6.415930] FluxUI disp_trace [t=5.354s pid=243 stage=after_first_render] ui=non_black=91.0% luma=24 ctr=#161d2c tl=#06090e | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.441566] FluxUI disp_trace [t=5.380s pid=243 stage=before_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=131[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.442655] FluxUI disp_trace [t=5.381s pid=243 stage=after_crossfade_first_swap] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.505186] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    6.518194] FAT-fs (mmcblk0p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    6.531907] FAT-fs (mmcblk0p2): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    6.556696] EXT4-fs (mmcblk0p4): mounted filesystem without journal. Opts: noload
[    6.568866] EXT4-fs (mmcblk0p5): mounted filesystem without journal. Opts: noload
[    6.759934] FluxUI disp_trace [t=5.698s pid=243 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.763807] FluxUI disp_trace [t=5.702s pid=243 stage=after_clear_fb0] crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=133[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
[    6.850938] mmc2:mmc host rescan start!
[    6.996666] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)
[    7.798990] dwmmc_rockchip ff890000.mmc: Successfully tuned phase to 270
[    7.799858] mmc2: new ultra high speed SDR104 SDIO card at address 390b
[   19.799544] FAT-fs (mmcblk1p1): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
```

---

## 5. eMMC 零写入红线采样记录 — **`PASS`**

| 采样节点 | `/sys/block/mmcblk0/stat` 原文 | 写操作 / 写扇区 |
| :--- | :--- | :--- |
| OTA 前基线（Slot A） | `4262 144 60002 854 0 0 0 0 0 1220 854 0 0 0 0 0 0` | `0 / 0` |
| OTA 前 TF `p1` 只读复核（Slot A） | `4262 144 60002 854 0 0 0 0 0 1220 854 0 0 0 0 0 0` | `0 / 0` |
| 推送 `.aisupd` 后（Slot A） | `4262 144 60002 854 0 0 0 0 0 1220 854 0 0 0 0 0 0` | `0 / 0` |
| OTA 后首进 Slot B | `4240 166 60002 863 0 0 0 0 0 1244 863 0 0 0 0 0 0` | `0 / 0` |
| OTA 后 TF `p1` 只读复核（Slot B） | `4240 166 60002 863 0 0 0 0 0 1244 863 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #1（Slot B） | `4256 150 60002 865 0 0 0 0 0 1220 865 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #2（Slot B） | `4258 148 60002 847 0 0 0 0 0 1220 847 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #3（Slot B） | `4260 146 60002 864 0 0 0 0 0 1224 864 0 0 0 0 0 0` | `0 / 0` |

---

## 6. 给 Gemini-Web 的下一步建议

1. **直接在 `after_handoff_swap` 处验证 `fb=131` 实际扫描像素（以及 `handoff_swap` 的原子性）**：
   - 现在已经完全排除 `fb0` 捕获全黑、`SDL` 初始化 modeset、`planes=[NONE]` 和背光/DPMS 熄灭。建议下一步给 `handoff_present` 的 GPU 输出做一次 `glReadPixels`（或临时跳过 `handoff_present` 的纹理上传，直接保留 `fb=129[fbcon]` 到 `crossfade` 第 1 帧再切），一眼判定黑闪是不是 `fb=131` 本身渲染黑/闪变还是 `drm` page-flip 瞬间。
2. **排查 `tex_ms=309–323ms`（不再与 `Clearing BASE_MEM_UNCACHED_GPU` 绑定）**：
   - 本次单调时钟已证实 `Clearing BASE_MEM_UNCACHED_GPU` 发生在 `after_gl_context → after_gles_init` 期间，而 `tex_ms=309–323ms` 发生在 `after_gles_init → before_handoff_swap` 期间，两者并非同一事件。建议单独对 `tex_ms` 内部拆解 `glGenTextures` / `glTexImage2D` / `glFinish` / `PBO`。
3. **排查 U-Boot `drm-logo` 保留内存警告**：
   - 核查 `drm-logo@00000000` / `failed to parse loader memory`（`1.120s`）与 `dw_mipi_dsi_bridge_atomic_enable`（`1.599s`）是否对应部分肉眼可见的早期黑闪。

---

<details>
<summary>历史归档：FluxOS Run #370 实机验收回传交接单（2026-12-27）</summary>

# FluxOS Run #370 实机验收回传交接单（Slot B→A OTA + PR #128 首帧 `glTexImage2D` 直传与 `prog/tex` 耗时拆分定性）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #370（[Workflow Run #370](https://github.com/dengzhan007/FluxOS/actions/runs/52128164138)，`success`）
- **FluxOS SHA**：`5d62b818f86bfadb852ec490a631236ffab3bc6d`（已合入 Run #368 交接单 [FluxOS PR #116](https://github.com/dengzhan007/FluxOS/pull/116)）
- **FluxUI SHA**：`98585637d1f244218d9d71fc4cd376c690f6d5ce`（已合入 FluxUI PR #128：首帧 `glTexImage2D` 直传 + `prog/tex` 耗时拆分）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-27`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `p1/uImage.lz4`）。
- 全程 **7 次**采样 `/sys/block/mmcblk0/stat`（OTA 前基线、推送 `.aisupd` 后、OTA 后首进 Slot A、OTA 后 TF `p1` 只读复核、冷启动 #1/#2/#3），第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. Slot B → Slot A OTA 升级至 Run #370 | **`PARTIAL PASS`** | OTA 包校验、`p1/uImage.lz4` 自动更新与 `.prev` 备份、`BASEOS_BUILD=5d62b818f86bfadb852ec490a631236ffab3bc6d`、`trial: none (committed)`、`boot_check` / `confirm` 均正常；**但 OTA 热重启未直接进入 Slot A——热重启后掉回内置 eMMC，手动重启前 2 次仍进 eMMC，第 3 次手动重启才从 TF 卡启动并开始升级**。 |
| 2. 3 次冷启动 `draw_argb[clr/prog/tex/quad]` 耗时与黑闪验收（FluxUI PR #128） | **`PASS`**（根因已锁定；优化未生效） | 3/3 次完全断电冷启动全部直接进入 **Slot A**；PR #128 `glTexImage2D` 直传**未能消除** ~310ms 阻塞：**`clr=1ms`、`prog=0ms`、`tex=309–321ms`、`quad=0ms`**、`finish=1ms`、`swap=20–30ms`；冷启动 `Startup` 为 **`1.788–1.834s`**（与 Run #368 `1.810–1.816s` 持平）。**黑闪**：3/3 次冷启动 `bootlogo → UI` **仍有黑闪，对比 Run #368 无变化**。 |
| 3. eMMC 零写入红线 | **`PASS`** | 全程 7 次 `/sys/block/mmcblk0/stat` 采样写操作数与写扇区数始终严格为 **`0 / 0`**。 |
| 4. 回归快检（`dmesg`） | **`PASS`** | `dmesg` 无 DRM/DSI 报错、无 `WARN_ON`、无死锁 / hung task / oops / panic。（仍在首次纹理上传时刻出现 `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation`。） |

---

## 1. Slot B → Slot A OTA 升级至 Run #370 — **`PARTIAL PASS`**

### 1.1 更新包与 `manifest` 校验
- 下载产物：`baseos-pocket-ais-update-370` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122583040` bytes
  - 文件 SHA-256（本地与设备端一致）：`9bf9194f63ef72662d83916a24d1d794bf0c3190e6d9538e1eab0516e571fabb`
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114941521` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=5d62b818f86bfadb852ec490a631236ffab3bc6d
  slot-sectors=524288
  image-size=268435456
  image-sha256=bf6e608bc98bde79aa65d9d7bbdb5257509ea8188691eab100e0aa27e9672080
  uimage-size=7633828
  uimage-sha256=9abda4d8aeb4c87e0866457f8e494d6243205fd99d7158f952487fccb75c64eb
  ```

### 1.2 OTA 前基线（Slot B）
- `BASEOS_BUILD=3d1457e1c13748b30a42de6317949be71a8df230`
- `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`、`trial: none (committed)`、`payload: none on the card`
- 推送后 `baseos-update status` 正确识别：`WILL APPLY on the next boot`。

### 1.3 热重启与切换过程异常记录
- `23:20:13` 在 Slot B 执行 `sync && reboot` 触发 OTA。
- **实机异常现象**：热重启后**掉回内置 eMMC**；用户手动重启后**前 2 次仍进内置 eMMC**；直到**第 3 次手动重启**才从 TF 卡启动并开始应用升级，最终于 `23:23:29` 上线进入 **Slot A**。
- 升级后 `baseos-update status`：
  - `version: 0.1.0-rk3562-alpha (5d62b818f86bfadb852ec490a631236ffab3bc6d)`
  - `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`
  - `trial: none (committed)`
  - `payload: none on the card`
- `/data/update/history` 末尾记录：
  `bf6e608bc98bde79aa65d9d7bbdb5257509ea8188691eab100e0aa27e9672080 0.1.0-rk3562-alpha 5d62b818f86bfadb852ec490a631236ffab3bc6d`

### 1.4 TF `p1/uImage.lz4` 与备份只读核验（B → A）

| 对象 | 大小 (bytes) | SHA-256 | 校验结论 |
| :--- | ---: | :--- | :--- |
| `.aisupd` `manifest` (`uimage-size` / `uimage-sha256`) | `7633828` | `9abda4d8aeb4c87e0866457f8e494d6243205fd99d7158f952487fccb75c64eb` | 基线声明 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `e882789f6cce701dfcc9e4f8f7a90970557001970e65d18123a55b02c4c549d1` | 与 Run #368 报告一致 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `45319effbb2df02bbccbe1ab6a54c10990e1bd27403e7c1fc7f3f3bbfff441fe` | 与 Run #368 报告一致 |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `9abda4d8aeb4c87e0866457f8e494d6243205fd99d7158f952487fccb75c64eb` | **自动更新并与 `manifest` 完全一致** |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `e882789f6cce701dfcc9e4f8f7a90970557001970e65d18123a55b02c4c549d1` | **与 OTA 前 Slot B `uImage.lz4` 完全一致** |
| `/dev/mmcblk1p1/uImage.lz4.bak`（OTA 前/后） | `16499498` | `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a` | **完好保留，未被误删或篡改** |

---

## 2. 3 次完全断电冷启动 `draw_argb[clr/prog/tex/quad]` 耗时与黑闪验收（FluxUI PR #128）

- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）。

### 对比表（含 Run #368 基线）

| 轮次 | 槽位 / 掉 eMMC | `bootlogo → UI` 黑闪 | `Startup` (`/run/boot-clock-handoff`) | FluxUI `total` | `handoff_present` | `draw` | `clr` | `prog` / `up` | `tex` | `quad` | `finish` | `swap` |
| :--- | :--- | :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| *Run #368 冷启动基线（3 次）* | Slot B / 0 次掉盘 | 有黑闪 | `1.810–1.816s` | `1919–1941ms` | `330–348ms` | `310–313ms` | `1ms` | `up=307–311ms` | *(合并在 `up`)* | `0ms` | `1–2ms` | `17–32ms` |
| OTA 首启 Slot A（参考） | 升级时掉 eMMC（3 次手动重启后进 Slot A） | 未单独肉眼记录 | **`2.599s`** (`1.53 1.069 1.530 2.599`) | `1927ms` | `355ms` | `323ms` | `1ms` | `0ms` | **`321ms`** | `0ms` | `1ms` | `29ms` |
| **冷启动 #1** | Slot A / 无 | **有黑闪（无变化）** | **`1.834s`** (`0.86 0.972 0.863 1.834`) | `1921ms` | `345ms` | `313ms` | `1ms` | `0ms` | **`310ms`** | `0ms` | `1ms` | `30ms` |
| **冷启动 #2** | Slot A / 无 | **有黑闪（无变化）** | **`1.806s`** (`0.83 0.967 0.839 1.806`) | `1921ms` | `341ms` | `319ms` | `1ms` | `0ms` | **`316ms`** | `0ms` | `1ms` | `20ms` |
| **冷启动 #3** | Slot A / 无 | **有黑闪（无变化）** | **`1.788s`** (`0.82 0.963 0.825 1.788`) | `1938ms` | `340ms` | `312ms` | `1ms` | `0ms` | **`309ms`** | `0ms` | `1ms` | `26ms` |

- `/run/boot-first-frame` / `/run/boot-frontend-exec`：
  - OTA 首启 Slot A：`3.51` / `1.53`
  - 冷启动 #1：`2.89` / `0.86`
  - 冷启动 #2：`2.87` / `0.83`
  - 冷启动 #3：`2.90` / `0.82`

### 原始 `boot_timing` 与 `boot_timing_detail` 文本

- **OTA 首启 Slot A（参考）**：
  ```text
  FluxUI boot_timing: uptime_start=1590ms uptime_ui=3510ms total=1927ms (pre_ui=12ms fb0=26ms sdl=1347ms canvas=143ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=343ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1347ms (dlopen=750ms sdl_init=131ms win_ctx=99ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=355ms(draw=323ms[clr=1ms prog=0ms tex=321ms quad=0ms] finish=1ms swap=29ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=6ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #1**：
  ```text
  FluxUI boot_timing: uptime_start=980ms uptime_ui=2890ms total=1921ms (pre_ui=13ms fb0=35ms sdl=1331ms canvas=143ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=343ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1331ms (dlopen=753ms sdl_init=127ms win_ctx=94ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=345ms(draw=313ms[clr=1ms prog=0ms tex=310ms quad=0ms] finish=1ms swap=30ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #2**：
  ```text
  FluxUI boot_timing: uptime_start=960ms uptime_ui=2870ms total=1921ms (pre_ui=13ms fb0=34ms sdl=1332ms canvas=142ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=342ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1332ms (dlopen=754ms sdl_init=126ms win_ctx=97ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=341ms(draw=319ms[clr=1ms prog=0ms tex=316ms quad=0ms] finish=1ms swap=20ms) first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #3**：
  ```text
  FluxUI boot_timing: uptime_start=970ms uptime_ui=2900ms total=1938ms (pre_ui=15ms fb0=34ms sdl=1346ms canvas=143ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=343ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1346ms (dlopen=753ms sdl_init=142ms win_ctx=96ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=340ms(draw=312ms[clr=1ms prog=0ms tex=309ms quad=0ms] finish=1ms swap=26ms) first_render=50ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```

### 定性结论与黑闪变化对比
- **对照验收判定规则**：4/4 次采样高度一致——**`prog = 0ms`、`clr = 1ms`、`quad = 0ms`、`tex = 309–321ms`（`~300ms`）**。
- **定性结论**：**主因是 Mali 驱动在进程首次纹理上传时的一次性内存池 / DMA 初始化**（既不是 `glUseProgram` 对 `glProgramBinary` 的延迟反序列化，也未能被首帧直传 `glTexImage2D` 消除）。
- **关联内核日志**：`dmesg` 在首次纹理上传时刻精确命中 `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation`（OTA 首启 `3.687699s` 对应 `uptime_ui=3510ms`；冷启动 #2 `2.961364s` 对应 `uptime_ui=2870ms`；冷启动 #3 `2.979186s` 对应 `uptime_ui=2900ms`）。
- **黑闪对比**：3/3 次冷启动 `bootlogo → UI` **仍有黑闪，对比 Run #368 无变化**；`Startup` 耗时 `1.788–1.834s`（Run #368 为 `1.810–1.816s`），未降至 `~1.5s`。

---

## 3. eMMC 零写入红线采样记录 — **`PASS`**

| 采样节点 | `/sys/block/mmcblk0/stat` 原文 | 写操作 / 写扇区 |
| :--- | :--- | :--- |
| OTA 前基线（Slot B） | `4285 522 60403 879 0 0 0 0 0 1247 879 0 0 0 0 0 0` | `0 / 0` |
| 推送 `.aisupd` 后（Slot B） | `4285 522 60403 879 0 0 0 0 0 1247 879 0 0 0 0 0 0` | `0 / 0` |
| OTA 后首进 Slot A | `4244 162 60002 836 0 0 0 0 0 1214 836 0 0 0 0 0 0` | `0 / 0` |
| OTA 后 TF `p1` 只读复核（Slot A） | `4244 162 60002 836 0 0 0 0 0 1214 836 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #1（Slot A） | `4203 129 57728 804 0 0 0 0 0 1170 804 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #2（Slot A） | `4262 144 60002 853 0 0 0 0 0 1194 853 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #3（Slot A） | `4262 144 60002 854 0 0 0 0 0 1220 854 0 0 0 0 0 0` | `0 / 0` |

---

## 4. `dmesg` 回归快检 — **`PASS`**

- OTA 首启与冷启动 #1/#2/#3 均**无 DRM/DSI 报错、无 `WARN_ON`、无死锁 / hung task / oops / panic**。
- 关键观察项：
  - `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation`（OTA 首启 `3.687699s`、冷启动 #2 `2.961364s`、冷启动 #3 `2.979186s`；冷启动 #1 过滤命令截断了 40 行以后输出未打印该行）。
  - OTA 首启还看到既有信息（`drm-logo` / `drm-cubic-lut` / `failed to parse loader memory`、`regulatory.db failed with error -2`）以及 `FAT-fs (mmcblk1p4): Volume was not properly unmounted`（与前面异常重启掉盘相关，非阻塞）。

---

## 5. 给 Gemini-Web 的下一步建议

1. **绕开 Mali 首次纹理上传 310ms 阻塞**：
   - `tex=309–321ms`、`prog=0ms` 已排除了 shader binary 与 `glTexSubImage2D` 路径本身，根因指向 Mali 驱动首次纹理上传时的一次性内存池 / DMA 初始化（与 `Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation` 高度重合）。
   - 可评估：
     - **A. 启动期提前做 1×1 dummy 纹理预热**（或把首次纹理分配前移到 `bootlogo` 期间并异步完成，看是否能将 310ms 藏进 `sdl_open` / 并行阶段）；
     - **B. 检查 EGL/Mali `dma-buf` / `EGLImage` 零拷贝路径**，或将 `handoff` crossfade 阶段暂缓/跳过 Mali 上传（直接 fbdev/DRM plane blend 交接，顺带解决 `bootlogo → UI` 黑闪）。
2. **排查热重启掉回内置 eMMC 的复现概率**：
   - 本次 Run #370 **OTA 热重启掉回内置 eMMC，且前 2 次手动重启仍进 eMMC，第 3 次才进 TF 卡**（而冷启动 3/3 次全部正常进 Slot A），建议重点核对 `mmc1` 上电/U-Boot 热重启检测时序（本次 `cmdline` 中可见 `uboot.charge=...fast_skip:49280... baseos.uboot_sd_uhs=sdr104,198,6`，冷启动则为 `fast_skip:33408... sdr104,198,3~4`）。

</details>

details>
<summary>历史归档：FluxOS Run #368 实机验收回传交接单（2026-12-27）</summary>

# FluxOS Run #368 实机验收回传交接单（Slot A→B OTA 反向闭环 + PR #127 `draw_argb[clr/up/quad]` 耗时定性）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #368（[Workflow Run #368](https://github.com/dengzhan007/FluxOS/actions/runs/52124186501)，`success`）
- **FluxOS SHA**：`3d1457e1c13748b30a42de6317949be71a8df230`（已合入 Run #365 交接单 [FluxOS PR #115](https://github.com/dengzhan007/FluxOS/pull/115)）
- **FluxUI SHA**：`d169f831cbea8c8688a7f24204c9ded0ee6b537b`（已合入 FluxUI PR #127 `draw_argb_timed` 三段耗时拆分）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-27`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `p1/uImage.lz4`）。
- 本次 `A → B` OTA 全程由 Slot A 内置 `/usr/sbin/baseos-update`（含 PR #113 逻辑）自动完成。
- 全程 **8 次**采样 `/sys/block/mmcblk0/stat`（OTA 前基线、OTA 前 `p1` 只读复核、推送 `.aisupd` 后、OTA 后首进 Slot B、OTA 后 `p1` 只读复核、冷启动 #1/#2/#3），第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. Slot A → Slot B OTA 升级至 Run #368（含 `p1/uImage.lz4` 反向闭环） | **`PASS`** | OTA 热重启约 **47s** 直接上线进入 **Slot B**（**0 次掉回内置 eMMC**）；`BASEOS_BUILD=3d1457e1c13748b30a42de6317949be71a8df230`、`trial: none (committed)`、`boot_check` / `confirm` 正常；`p1/uImage.lz4` 自动更新为 `e882789f...`（与 `manifest` 一致），`uImage.lz4.prev` 准确备份为原 Slot A 的 `45319eff...`，`uImage.lz4.bak` 完好未动。 |
| 2. 3 次冷启动 `draw_argb[clr/up/quad]` 耗时采样（FluxUI PR #127） | **`PASS`**（根因已锁定） | OTA 首启 + 3 次完全断电冷启动全部稳定采集：**`clr=1ms`**、**`up=307–320ms`（占 `draw` 的 99.0%–99.4%）**、**`quad=0ms`**、`finish=1–2ms`、`swap=17–32ms`。定性：**`up` 占绝对大头**，主因是首次 `glTexSubImage2D` 上传 3 MB `1024×768` RGBA 纹理时的内存分配与 CPU swizzle。同时记录：3/3 次冷启动 `bootlogo → UI` **仍有黑闪**。 |
| 3. eMMC 零写入红线 | **`PASS`** | 全程 8 次 `/sys/block/mmcblk0/stat` 采样写操作数与写扇区数始终严格为 **`0 / 0`**。 |
| 4. 热重启 / 冷启动稳定性 | **`PASS`** | OTA 热重启与 3/3 次完全断电冷启动全部直接进入 Slot B，**0 次掉回内置 eMMC**；3 次冷启动总耗时稳定在 **`1.81–1.82 s`**。 |
| 5. 回归快检（`dmesg`） | **`PASS`** | `dmesg` 无 DRM/DSI 报错、无 `WARN_ON`、无死锁/hung task。（注：在 `2.96s–3.06s` 处观察到既有/值得关注的 `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation`。） |

---

## 1. Slot A → Slot B OTA 升级至 Run #368 — **`PASS`**

### 1.1 更新包与 `manifest` 校验
- 下载产物：`baseos-pocket-ais-update-368` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122593280` bytes
  - 文件 SHA-256：`71221964b9fa8440e414ae6176aee89ffad80ce33f59ff9d77d2fae4d01979c5`
  - 推送到 `/mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd` 后设备端 `sha256sum` 校验完全一致。
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114948199` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=3d1457e1c13748b30a42de6317949be71a8df230
  slot-sectors=524288
  image-size=268435456
  image-sha256=684e1a9f3780a7d363458b7a3e82449aa43c9d2c4ee171e61309b76a02f85724
  uimage-size=7633828
  uimage-sha256=e882789f6cce701dfcc9e4f8f7a90970557001970e65d18123a55b02c4c549d1
  ```

### 1.2 OTA 前基线（Slot A）
- `BASEOS_BUILD=1bf6c0abbfe6ce1770fc815e55531c544326dd24`
- `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`、`trial: none (committed)`、`payload: none on the card`
- `/usr/sbin/baseos-update` 含 PR #113 函数及调用：`250:stage_uimage_update()`（`627`）、`286:commit_uimage_update()`（`646`）、`322:restore_uimage_backup()`（`697`）。
- 推送后 `baseos-update status` 正确识别：`WILL APPLY on the next boot`。

### 1.3 `p1/uImage.lz4` 与备份对比表（A→B 反向 OTA 复核）

| 对象 | 大小 (bytes) | SHA-256 | 校验结论 |
| :--- | ---: | :--- | :--- |
| `.aisupd` `manifest` (`uimage-size` / `uimage-sha256`) | `7633828` | `e882789f6cce701dfcc9e4f8f7a90970557001970e65d18123a55b02c4c549d1` | 基线声明 |
| `.aisupd` 解压 `uImage.lz4` | `7633828` | `e882789f6cce701dfcc9e4f8f7a90970557001970e65d18123a55b02c4c549d1` | 与 `manifest` 一致 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `45319effbb2df02bbccbe1ab6a54c10990e1bd27403e7c1fc7f3f3bbfff441fe` | 与 Run #365 报告一致 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c` | 与 Run #365 报告一致 |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `e882789f6cce701dfcc9e4f8f7a90970557001970e65d18123a55b02c4c549d1` | **自动更新并与 `manifest` 完全一致** |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `45319effbb2df02bbccbe1ab6a54c10990e1bd27403e7c1fc7f3f3bbfff441fe` | **与 OTA 前 Slot A `uImage.lz4` 完全一致** |
| `/dev/mmcblk1p1/uImage.lz4.bak`（OTA 前/后） | `16499498` | `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a` | **完好保留，未被误删或篡改** |

### 1.4 OTA 执行结果与日志（`/mnt/sdcard/baseos-boot.log`）
- 热重启过程：执行 `sync; reboot` 后约 **47s** 重新上线，直接进入 **Slot B**（**无掉回内置 eMMC**）。
- 升级后 `baseos-update status`：
  - `version: 0.1.0-rk3562-alpha (3d1457e1c13748b30a42de6317949be71a8df230)`
  - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`
  - `trial: none (committed)`
  - `payload: none on the card`
- `/data/update/history` 末尾记录：
  `684e1a9f3780a7d363458b7a3e82449aa43c9d2c4ee171e61309b76a02f85724 0.1.0-rk3562-alpha 3d1457e1c13748b30a42de6317949be71a8df230`
- `/mnt/sdcard/baseos-boot.log` 原文摘录：
  ```text
  0.98 update: installing 0.1.0-rk3562-alpha (3d1457e1c13748b30a42de6317949be71a8df230) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
  37.29 update: staged and verified uImage.lz4 (7633828 bytes)
  37.46 update: committed new uImage.lz4 on /dev/mmcblk1p1
  39.53 update: 0.1.0-rk3562-alpha written and checked; restarting into it
  0.83 update: update to 0.1.0-rk3562-alpha confirmed
  5.79 Startup: 1.06 s before Linux, 0.91 s Linux to menu, 1.97 s total (FluxOS)
  0.79 update: trying 0.1.0-rk3562-alpha, start 1 of 3
  ```
- `uname -a`：`Linux pocket-ais 5.10.226 #1 SMP Sun Dec 27 12:27:40 UTC 2026 aarch64 Linux`。

---

## 2. 3 次完全断电冷启动 `draw_argb[clr/up/quad]` 耗时采样（FluxUI PR #127）

- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）。

| 轮次 | 进 Slot B / 掉 eMMC | `bootlogo → UI` 黑闪 | `baseos-boot.log` (`Startup`) | FluxUI `total` | `handoff_present` | `draw` | `clr` | `up` | `quad` | `finish` | `swap` | `up / draw` |
| :--- | :--- | :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| OTA 首启 Slot B（参考） | 正常 / 无 | 未单独肉眼记录 | `5.79 Startup: 1.06 + 0.91 = 1.97 s` | `1939ms` | `354ms` | `322ms` | `1ms` | **`320ms`** | `0ms` | `1ms` | `29ms` | **99.4%** |
| **冷启动 #1** | 正常 / 无 | **有黑闪** | `5.10 Startup: 0.98 + 0.84 = 1.82 s` | `1934ms` | `343ms` | `312ms` | `1ms` | **`309ms`** | `0ms` | `1ms` | `29ms` | **99.0%** |
| **冷启动 #2** | 正常 / 无 | **有黑闪** | `5.12 Startup: 0.96 + 0.86 = 1.82 s` | `1941ms` | `348ms` | `313ms` | `1ms` | **`311ms`** | `0ms` | `1ms` | `32ms` | **99.4%** |
| **冷启动 #3** | 正常 / 无 | **有黑闪** | `5.12 Startup: 0.96 + 0.85 = 1.81 s` | `1919ms` | `330ms` | `310ms` | `1ms` | **`307ms`** | `0ms` | `2ms` | `17ms` | **99.0%** |

- `/run/boot-clock-handoff` 记录：
  - OTA 首启 Slot B：`0.90 1.061 0.909 1.970`
  - 冷启动 #1：`0.84 0.976 0.840 1.816`
  - 冷启动 #2：`0.85 0.961 0.855 1.815`
  - 冷启动 #3：`0.85 0.956 0.854 1.810`

### 原始 `boot_timing` 与 `boot_timing_detail` 文本

- **OTA 首启 Slot B（参考）**：
  ```text
  FluxUI boot_timing: uptime_start=970ms uptime_ui=2900ms total=1939ms (pre_ui=12ms fb0=34ms sdl=1347ms canvas=125ms state=2ms assets=0ms audio=0ms sys_web=0ms first_render=71ms crossfade=344ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1347ms (dlopen=745ms sdl_init=135ms win_ctx=98ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=354ms(draw=322ms[clr=1ms up=320ms quad=0ms] finish=1ms swap=29ms) first_render=70ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=27ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #1**：
  ```text
  FluxUI boot_timing: uptime_start=960ms uptime_ui=2880ms total=1934ms (pre_ui=15ms fb0=36ms sdl=1333ms canvas=153ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=343ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1333ms (dlopen=747ms sdl_init=133ms win_ctx=95ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=343ms(draw=312ms[clr=1ms up=309ms quad=0ms] finish=1ms swap=29ms) first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=6ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #2**：
  ```text
  FluxUI boot_timing: uptime_start=980ms uptime_ui=2920ms total=1941ms (pre_ui=14ms fb0=36ms sdl=1339ms canvas=152ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=342ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1339ms (dlopen=752ms sdl_init=134ms win_ctx=92ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=348ms(draw=313ms[clr=1ms up=311ms quad=0ms] finish=1ms swap=32ms) first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #3**：
  ```text
  FluxUI boot_timing: uptime_start=980ms uptime_ui=2890ms total=1919ms (pre_ui=14ms fb0=36ms sdl=1317ms canvas=152ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=342ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1317ms (dlopen=748ms sdl_init=133ms win_ctx=94ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=330ms(draw=310ms[clr=1ms up=307ms quad=0ms] finish=2ms swap=17ms) first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```

### 定性结论（对照判定规则）
- **4/4 次采样高度一致**：
  - **`clr = 1ms`**（排除 GBM backbuffer dequeue / 上下文首次初始化）
  - **`up = 307–320ms`**（占 `draw` 的 **99.0%–99.4%**，占 `handoff_present` 的 **89%–93%**）
  - **`quad = 0ms`**（排除 Mali shader variant JIT 编译或管线 stall）
  - `finish = 1–2ms`、`swap = 17–32ms`
- **定性结论**：**`up` 占绝对大头**——320ms 级阻塞主因是**首次 `glTexSubImage2D` 上传 3 MB `1024×768` RGBA 纹理时的内存分配与 CPU swizzle**。
- **附加观察**：`dmesg` 在 `3.063383s`（OTA 首启）和 `2.963624s`（冷启动 #3）出现 `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation`，时间点恰落在 FluxUI 首次上传纹理 / `handoff_present` 附近，供上游排查参考。

---

## 3. eMMC 零写入红线采样记录 — **`PASS`**

| 采样节点 | `/sys/block/mmcblk0/stat` 原文 | 写操作 / 写扇区 |
| :--- | :--- | :--- |
| OTA 前基线（Slot A） | `4315 151 63858 886 0 0 0 0 0 1287 886 0 0 0 0 0 0` | `0 / 0` |
| OTA 前 `p1` 只读复核（Slot A） | `4315 151 63858 886 0 0 0 0 0 1287 886 0 0 0 0 0 0` | `0 / 0` |
| 推送 `.aisupd` 后（Slot A） | `4315 151 63858 886 0 0 0 0 0 1287 886 0 0 0 0 0 0` | `0 / 0` |
| OTA 后首进 Slot B | `4270 136 60002 858 0 0 0 0 0 1220 858 0 0 0 0 0 0` | `0 / 0` |
| OTA 后 `p1` 只读复核（Slot B） | `4270 136 60002 858 0 0 0 0 0 1220 858 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #1（Slot B） | `4207 125 57728 864 0 0 0 0 0 1247 864 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #2（Slot B） | `4260 146 60002 854 0 0 0 0 0 1230 854 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #3（Slot B） | `4269 137 60002 858 0 0 0 0 0 1224 858 0 0 0 0 0 0` | `0 / 0` |

---

## 4. `dmesg` 回归快检 — **`PASS`**

- OTA 首启与冷启动 #1/#2/#3 均**无 DRM/DSI 报错、无 `WARN_ON`、无死锁 / hung task / oops / panic**。
- 仅既有启动信息（`drm-logo` / `drm-cubic-lut` / `failed to parse loader memory`、`rkvdec2_init` / `rkvenc_init`、`regulatory.db failed with error -2`）以及 `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation`。

---

## 5. 给 Gemini-Web 的下一步建议

1. **直接优化首次 `glTexSubImage2D` 3 MB 纹理上传（`up=307–320ms`）**：
   - 检查 `ui_tex` 创建时的格式/分配（`glTexImage2D` 是否触发 Mali `afbc`/tiling 格式重分配、CPU software swizzle，或是否可在 `win_ctx` 后提前预热/用 `GL_RGBA8` 匹配、甚至改用 `EGLImage` / `dma-buf` 零拷贝、或缩小 `handoff` 纹理分辨率/拆分脏区）。
   - 同时核对 `mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation` 是否与纹理 backing memory 属性有关。
   - 若成功压掉 `up` 的 ~310ms，冷启动有望从 **`1.81s` 直接进入 `~1.5s`**，并验证 `bootlogo → UI` 黑闪是否同步缓解。
2. **PR #113 双向闭环已完成**：`B → A`（Run #365）与 `A → B`（Run #368）均已实机验证 `p1/uImage.lz4` 自动更新与 `.prev` 备份完全正常。

</details>

---

<details>
<summary>历史归档：FluxOS Run #365 实机验收回传交接单（2026-12-27）</summary>

# FluxOS Run #365 实机验收回传交接单（PR #113 B→A `uImage.lz4` 自动更新闭环 + PR #126 `handoff_present` 三段耗时拆分）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #365（[Workflow Run #365](https://github.com/dengzhan007/FluxOS/actions/runs/52121531677)，`success`）
- **FluxOS SHA**：`1bf6c0abbfe6ce1770fc815e55531c544326dd24`（已合入 [FluxOS PR #113](https://github.com/dengzhan007/FluxOS/pull/113) 与 Run #362 交接单 #114）
- **FluxUI SHA**：`4cad83b65e5f098d63725ecd599beda045c851fe`（已合入 [FluxUI PR #126](https://github.com/dengzhan007/FluxUI/pull/126) `handoff_present` 三段耗时拆分）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-27`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `p1/uImage.lz4`）。
- 本次 `B → A` OTA 全程由 Slot B 内置新版 `/usr/sbin/baseos-update`（PR #113）自动完成。
- 全程 **7 次**采样 `/sys/block/mmcblk0/stat`（OTA 前基线、推送 `.aisupd` 后、OTA 后首进 Slot A、OTA 后状态复查、冷启动 #1/#2/#3），第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. PR #113 `B → A` OTA 自动更新 `p1/uImage.lz4` | **`PASS`** | `.aisupd` `manifest` 与解压 `uImage.lz4` 完全一致；由 Slot B 新版 `baseos-update` 自动完成 `staged and verified` → `committed new uImage.lz4 on /dev/mmcblk1p1`；切入 Slot A 且 `boot_check` / `confirm` 正常；`p1/uImage.lz4` 自动更新为 `45319eff...`，`uImage.lz4.prev` 准确备份为 OTA 前的 `d72e09e4...`，`uImage.lz4.bak` 完好未动。 |
| 2. PR #126 `handoff_present(draw/finish/swap)` 三段耗时采样 | **`PASS`**（诊断闭环） | 成功采集 OTA 首启参考 + 3 次完全断电冷启动三段耗时：**`draw=312–328ms`（占 ~90%–93%）**、**`finish=1ms`**、**`swap=19–33ms`**。定性：**主因是 Mali-G52 首帧 shader/纹理提交或 GPU stall（位于 `gles.draw_argb(...)` 内），而非 `swap_window` 触发的 modeset 消隐**。同时记录：3/3 次冷启动 `bootlogo → UI` **仍有黑闪**。 |
| 3. eMMC 零写入红线 | **`PASS`** | 全程 7 次 `/sys/block/mmcblk0/stat` 采样写操作数与写扇区数始终严格为 **`0 / 0`**。 |
| 4. 热重启 / 冷启动稳定性 | **`PASS`** | OTA 热重启（约 46s 恢复上线）直接进入 Slot A，**0 次掉回内置 eMMC**；3/3 次完全断电冷启动全部直接进入 Slot A，**0 次掉回内置 eMMC**。（注：冷启动 #1 出现一次 `uptime_start=1790ms` 轻微偏慢，FluxUI 内部 `total=1882ms` 正常；#2/#3 恢复 `960–1000ms` / `1.81–1.84s`。） |
| 5. 回归快检（`dmesg` + FC/GBA） | **`PASS`** | `dmesg` 无 DRM/DSI 报错、`WARN_ON` 或死锁；FC（`fceumm_libretro.so`）与 GBA（`mgba_libretro.so`）进退、居中显示与 `vop2_crtc_atomic_disable/enable` 原子重锁均正常，用户确认“游戏正常”。 |

---

## 1. B → A OTA 自动更新 `p1/uImage.lz4`（FluxOS PR #113）— **`PASS`**

### 1.1 更新包与 `manifest` 校验
- 下载产物：`baseos-pocket-ais-update-365` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122583040` bytes
  - 文件 SHA-256：`3c3a864d26a3d1b1dfe1c617b17167e83bc3a67d6af257dfc6985e102a859bf6`
  - 推送到 `/mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd` 后设备端 `sha256sum` 校验完全一致。
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114939089` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=1bf6c0abbfe6ce1770fc815e55531c544326dd24
  slot-sectors=524288
  image-size=268435456
  image-sha256=45ac1a2f615432c2d48cf872d0d0c09d9811d3e043a5266f69433a788fec3c10
  uimage-size=7633828
  uimage-sha256=45319effbb2df02bbccbe1ab6a54c10990e1bd27403e7c1fc7f3f3bbfff441fe
  ```

### 1.2 OTA 前基线检查（Slot B）
- `BASEOS_BUILD=194f11762b67af37f6a097c6d51acff0c27e412c`
- `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`、`trial: none (committed)`、`payload: none on the card`
- `/usr/sbin/baseos-update` 已核实包含 PR #113 函数及调用：
  - `250:stage_uimage_update()`（调用行 `627`）
  - `286:commit_uimage_update()`（调用行 `646`）
  - `322:restore_uimage_backup()`（调用行 `697`）
- 推送后 `baseos-update status` 正确识别：`WILL APPLY on the next boot`。

### 1.3 `.aisupd` `manifest`、`p1/uImage.lz4`（OTA 前/后）、`uImage.lz4.prev`、`uImage.lz4.bak` 对比表

| 对象 | 大小 (bytes) | SHA-256 | 校验结论 |
| :--- | ---: | :--- | :--- |
| `.aisupd` `manifest` (`uimage-size` / `uimage-sha256`) | `7633828` | `45319effbb2df02bbccbe1ab6a54c10990e1bd27403e7c1fc7f3f3bbfff441fe` | 基线声明 |
| `.aisupd` 解压 `uImage.lz4` | `7633828` | `45319effbb2df02bbccbe1ab6a54c10990e1bd27403e7c1fc7f3f3bbfff441fe` | 与 `manifest` 一致 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c` | 与 Run #362 报告一致 |
| OTA 前 `/dev/mmcblk1p1/uImage.lz4.prev` | 不存在 | — | 与 Run #362 报告一致 |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4` | `7633828` | `45319effbb2df02bbccbe1ab6a54c10990e1bd27403e7c1fc7f3f3bbfff441fe` | **自动更新并与 `manifest` 完全一致** |
| OTA 后 `/dev/mmcblk1p1/uImage.lz4.prev` | `7633828` | `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c` | **与 OTA 前 `uImage.lz4` 完全一致** |
| `/dev/mmcblk1p1/uImage.lz4.bak`（OTA 前/后） | `16499498` | `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a` | **完好保留，未被误删或篡改** |

### 1.4 OTA 执行结果与日志（`/mnt/sdcard/baseos-boot.log`）
- 热重启过程：执行 `sync; reboot` 后约 **46s** 重新上线，直接进入 **Slot A**（无掉回内置 eMMC）。
- 升级后 `baseos-update status`：
  - `version: 0.1.0-rk3562-alpha (1bf6c0abbfe6ce1770fc815e55531c544326dd24)`
  - `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`
  - `trial: none (committed)`
  - `payload: none on the card`
- `/data/update/history` 末尾记录：
  `45ac1a2f615432c2d48cf872d0d0c09d9811d3e043a5266f69433a788fec3c10 0.1.0-rk3562-alpha 1bf6c0abbfe6ce1770fc815e55531c544326dd24`
- `/mnt/sdcard/baseos-boot.log` 原文摘录：
  ```text
  2.33 update: installing 0.1.0-rk3562-alpha (1bf6c0abbfe6ce1770fc815e55531c544326dd24) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
  40.08 update: staged and verified uImage.lz4 (7633828 bytes)
  40.17 update: committed new uImage.lz4 on /dev/mmcblk1p1
  41.40 update: 0.1.0-rk3562-alpha written and checked; restarting into it
  0.87 update: update to 0.1.0-rk3562-alpha confirmed
  4.95 Startup: 1.08 s before Linux, 0.94 s Linux to menu, 2.02 s total (FluxOS)
  0.82 update: trying 0.1.0-rk3562-alpha, start 1 of 3
  ```
- 注：本次 `uname -a` 仍为 `Linux pocket-ais 5.10.226 #1 SMP Sun Dec 27 12:27:40 UTC 2026 aarch64 Linux`（内核源码未变，时间戳沿用缓存/复现构建，文件 SHA-256 已确认为 Run #365 `45319eff...`）。

---

## 2. 3 次完全断电冷启动 `handoff_present(draw/finish/swap)` 耗时采样（FluxUI PR #126）

- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）。
- **对比 Run #362 基线**：`Startup` `1.79–1.82 s`、`handoff_present=337–347ms`。

| 轮次 | 进 Slot A / 掉 eMMC | `bootlogo → UI` 黑闪 | `baseos-boot.log` (`Startup`) | FluxUI `total` | `handoff_present` | `draw` | `finish` | `swap` |
| :--- | :--- | :--- | :--- | ---: | ---: | ---: | ---: | ---: |
| OTA 首启 Slot A（参考） | 正常 / 无 | 有黑闪 | `4.95 Startup: 1.08 + 0.94 = 2.02 s` | `1891ms` | `342ms` | `321ms` | `1ms` | `19ms` |
| **冷启动 #1** | 正常 / 无 | **有黑闪** | `5.69 Startup: 0.97 + 1.67 = 2.65 s` | `1882ms` | `343ms` | **`312ms`** | `1ms` | `28ms` |
| **冷启动 #2** | 正常 / 无 | **有黑闪** | `5.14 Startup: 0.97 + 0.87 = 1.84 s` | `1909ms` | `364ms` | **`328ms`** | `1ms` | `33ms` |
| **冷启动 #3** | 正常 / 无 | **有黑闪** | `5.11 Startup: 0.96 + 0.84 = 1.81 s` | `1909ms` | `336ms` | **`312ms`** | `1ms` | `21ms` |

### 原始 `boot_timing` 与 `boot_timing_detail` 文本

- **OTA 首启 Slot A（参考）**：
  ```text
  FluxUI boot_timing: uptime_start=1000ms uptime_ui=2880ms total=1891ms (pre_ui=13ms fb0=33ms sdl=1330ms canvas=121ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=45ms crossfade=342ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1330ms (dlopen=745ms sdl_init=132ms win_ctx=99ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=342ms(draw=321ms finish=1ms swap=19ms) first_render=45ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=2ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #1**：
  ```text
  FluxUI boot_timing: uptime_start=1790ms uptime_ui=3670ms total=1882ms (pre_ui=13ms fb0=26ms sdl=1326ms canvas=121ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=44ms crossfade=344ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1326ms (dlopen=747ms sdl_init=127ms win_ctx=95ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=343ms(draw=312ms finish=1ms swap=28ms) first_render=44ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=2ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #2**：
  ```text
  FluxUI boot_timing: uptime_start=1000ms uptime_ui=2900ms total=1909ms (pre_ui=13ms fb0=34ms sdl=1347ms canvas=121ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=45ms crossfade=343ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1347ms (dlopen=746ms sdl_init=132ms win_ctx=92ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=364ms(draw=328ms finish=1ms swap=33ms) first_render=45ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=2ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```
- **冷启动 #3**：
  ```text
  FluxUI boot_timing: uptime_start=960ms uptime_ui=2860ms total=1909ms (pre_ui=13ms fb0=33ms sdl=1347ms canvas=122ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=44ms crossfade=344ms first_present=0ms)
  FluxUI boot_timing_detail: sdl_open=1347ms (dlopen=752ms sdl_init=144ms win_ctx=99ms gles_dlopen=0ms ui_shader=7ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=336ms(draw=312ms finish=1ms swap=21ms) first_render=44ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=2ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
  ```

### 定性结论（对照判定规则）
- 三次冷启动与 OTA 首启高度一致：**`draw=312–328ms`（占 `handoff_present` 总耗时 90%–93%）**、**`finish=1ms`**、**`swap=19–33ms`**（约 1–2 个 60Hz vsync）。
- 按验收定性规则：**主因是 Mali-G52 首帧 shader/纹理提交或 GPU/驱动 stall**（具体位于 `crates/flux-app/src/sdl2/mod.rs` 中的 `gles.draw_argb(handoff, DisplayColorUniforms::default())` 调用内），而非 `SDL_GL_SwapWindow` 触发的 `drmModeSetCrtc` / VOP2 atomic modeset。
- 附加观察：冷启动 #1 的 `/run/boot-clock-handoff` 为 `1.67 0.973 1.673 2.646`（`uptime_start=1790ms`），较 #2 (`0.87s`) / #3 (`0.84s`) 慢约 `0.8s`，但 FluxUI 内部 `total=1882ms` 完全正常；冷启动 #2/#3 恢复为 `1.84s` / `1.81s`。

---

## 3. eMMC 零写入红线采样记录 — **`PASS`**

| 采样节点 | `/sys/block/mmcblk0/stat` 原文 | 写操作 / 写扇区 |
| :--- | :--- | :--- |
| OTA 前基线（Slot B） | `4210 122 57728 801 0 0 0 0 0 1184 801 0 0 0 0 0 0` | `0 / 0` |
| 推送 `.aisupd` 后（Slot B） | `4210 122 57728 801 0 0 0 0 0 1184 801 0 0 0 0 0 0` | `0 / 0` |
| OTA 后首进 Slot A | `4261 145 60002 871 0 0 0 0 0 1240 871 0 0 0 0 0 0` | `0 / 0` |
| OTA 后复查 marker（Slot A） | `4261 145 60002 871 0 0 0 0 0 1240 871 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #1（Slot A） | `4234 98 57728 827 0 0 0 0 0 1200 827 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #2（Slot A） | `4273 133 60002 862 0 0 0 0 0 1234 862 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #3（含 FC/GBA 快检，Slot A） | `4315 151 63858 886 0 0 0 0 0 1287 886 0 0 0 0 0 0` | `0 / 0` |

---

## 4. 回归快检与稳定性 — **`PASS`**

- **`dmesg` 内核健康度**：无 DRM/DSI 报错、无 `WARN_ON`、无死锁/hung task（仅既有 `drm-logo` / `drm-cubic-lut` / `failed to parse loader memory` 启动提示与 `regulatory.db failed with error -2`）。
- **FC 回归快检（PASS）**：`fceumm_libretro.so`，`星际战士.nes`（`256x240`，`fps=60.0998Hz`），`load=53ms`，`auto-loaded/auto-saved resume.state` 正常。
- **GBA 回归快检（PASS）**：`mgba_libretro.so`，`N 逆转裁判3[简] CGP小组.gba`（`240x160`，`fps=59.7275Hz`），`load=268ms`，`SRAM` / `resume.state` 读写正常。
- **动态刷新率原子重锁**：冷启动 #3 的 `dmesg` 记录 4 次干净的 `vop2_crtc_atomic_disable` / `vop2_crtc_atomic_enable`（`1024x768p60`，`dclk: 61000000`，`408 x 4 Mbps`），无报错；用户肉眼确认“游戏正常”。

---

## 5. 给 Gemini-Web 的下一步建议

1. **拆分并优化 `gles.draw_argb(...)` 首帧 `312–328ms` 卡顿**：本次 PR #126 已经一击定位瓶颈在 `draw` 而非 `finish` (`1ms`) / `swap` (`19–33ms`)。建议进一步细分 `draw_argb` 内部（`glTexImage2D`/`glTexSubImage2D` 纹理上传、`glUseProgram`/`glDrawArrays` 首次 Mali-G52 JIT 编译或 `gl_active_texture` 绑定），确认是否可以在预热阶段完成首帧提交，既能再砍掉 ~0.3s 冷启动耗时，也能避免在 `handoff` 窗口暴露 300ms+ 空窗引发的黑闪。
2. **确认黑闪是否发生在 `draw_argb` 之前（`win_ctx`）还是期间**：若优化 `draw_argb` 后仍有黑闪，再配合高速录像时间戳区分 `SDL_CreateWindow/EGLSurface` 创建与首帧 `swap`。
3. **PR #113 已完全闭环**：`B → A` 自动更新 `p1/uImage.lz4` + `uImage.lz4.prev` 备份均已实机通过，可正式归档。

---

<details>
<summary>历史归档：FluxOS Run #362 实机验收回传交接单（2026-12-27）</summary>

# FluxOS Run #362 实机验收回传交接单（OTA 更新 `p1/uImage.lz4` + `glFinish` 消黑帧）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #362（[Workflow Run #362](https://github.com/dengzhan007/FluxOS/actions/runs/52115245161)，`success`）
- **FluxOS SHA**：`194f11762b67af37f6a097c6d51acff0c27e412c`（已合入 [FluxOS PR #113](https://github.com/dengzhan007/FluxOS/pull/113)）
- **FluxUI SHA**：`ad12de755d70417a9bf009b48c5f0c7f85e8d788`（已合入 [FluxUI PR #125](https://github.com/dengzhan007/FluxUI/pull/125)）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-27`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `uImage.lz4`）。
- 全程 6 次采样 `/sys/block/mmcblk0/stat` 第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. `.aisupd` 自动更新 `p1` `/uImage.lz4`（FluxOS PR #113） | **`PARTIAL PASS`** | 包内 `manifest` 与 `uImage.lz4` 校验完全通过；OTA 已成功从 Slot A (`897d9dd8`) 切到 Slot B (`194f1176`) 且 `boot_check` + `confirm` 正常；Slot B 内已带新版 PR #113 `baseos-update`。但因本次 `A → B` 首跳由**旧槽位 A 的旧版 `baseos-update`**（pre-PR #113）执行，预期内未触发 `p1/uImage.lz4` 替换与 `.prev` 备份（需下一版 Run #363+ 从 Slot B 执行 `B → A` 首次实测）。 |
| 2. 3 次冷启动 `bootlogo → UI` 黑闪（FluxUI PR #125 `glFinish`） | **`FAIL`** | Slot B 的 `/opt/fluxui/bin/fluxui` 已确认包含 `glFinish`；冷启动耗时保持极快（`1.79–1.82 s`、`handoff_present=337–347ms`），但 **3/3 次完全断电冷启动均仍出现黑闪**。 |
| 3. eMMC 零写入红线 | **`PASS`** | 全程 `/sys/block/mmcblk0/stat` 写计数始终为 **`0`**。 |
| 4. 回归快检与冷/热启动稳定性 | **`PARTIAL PASS`** | `dmesg` 无 DRM/DSI 报错、`WARN_ON` 或死锁；GBA / FC 进退与动态刷新率原子重锁均正常。3/3 次完全断电冷启动全部正常进 Slot B（0 次掉 eMMC）；但 **OTA 热重启阶段出现 1 次掉回内置 eMMC**。 |

---

## 1. `.aisupd` 自动更新 `p1` `/uImage.lz4`（PR #113）— **`PARTIAL PASS`**

### 1.1 更新包与 `manifest` 校验（PASS）
- 下载产物：`baseos-pocket-ais-update-362` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122583040` bytes
  - 文件 SHA-256：`35847cf862e61ce845965f0ccc4330ae247483034281476bc250a1c8437885e2`
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114938895` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=194f11762b67af37f6a097c6d51acff0c27e412c
  slot-sectors=524288
  image-size=268435456
  image-sha256=0ab701c9ec8c1acdb533495fc158c550f754d2e8df45faa091798218b384dbff
  uimage-size=7633828
  uimage-sha256=2dba02c1921e9947c61638d6f9ed56c7e40f09c8a34f21fd3c1495bc844b06ef
  ```
- 解压 `uImage.lz4` 实测：`7633828` bytes，SHA-256 `2dba02c1921e9947c61638d6f9ed56c7e40f09c8a34f21fd3c1495bc844b06ef`（与 `manifest` 完全匹配）。

### 1.2 升级前基线（Slot A，Run #357）
- `BASEOS_BUILD=897d9dd8c2fd1f3973658363c27899d06a8f91f6`
- `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`、`trial: none (committed)`
- `/usr/sbin/baseos-update`：旧版（无 `uImage.lz4` / `BOOT_PART` / `stage_uimage_update` 逻辑）
- `/dev/mmcblk1p1/uImage.lz4`：`7633828` bytes，SHA-256 `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c`
- `/dev/mmcblk1p1/uImage.lz4.bak`（历史文件）：`16499498` bytes，SHA-256 `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a`
- `uname -a`：`Linux pocket-ais 5.10.226 #1 SMP Sun Dec 27 12:27:40 UTC 2026 aarch64 Linux`

### 1.3 升级后实测（Slot B，Run #362）
1. **槽位切换与 `boot_check`**：
   - `BASEOS_BUILD=194f11762b67af37f6a097c6d51acff0c27e412c`
   - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`
   - `trial: none (committed)`（`boot_check` 与 `confirm` 正常通过）
   - `payload: none on the card`（`.aisupd` 已自动清理）
   - `/data/update/history` 末尾已记录：`0ab701c9ec8c1acdb533495fc158c550f754d2e8df45faa091798218b384dbff 0.1.0-rk3562-alpha 194f11762b67af37f6a097c6d51acff0c27e412c`
2. **`/dev/mmcblk1p1/uImage.lz4` 状态**：
   - 仍为 `7633828` bytes，SHA-256 `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c`（**未随本次 A→B 首跳更新**，符合旧槽位 A 运行 pre-PR #113 `baseos-update` 的自举限制）。
   - Slot B 内的 `/usr/sbin/baseos-update` 已核实包含 PR #113 全部新逻辑（`BOOT_PART=/dev/mmcblk1p1`、`/dev/mmcblk0*` 拒写、`stage_uimage_update`、`commit_uimage_update`、`restore_uimage_backup`）。
3. **`/dev/mmcblk1p1/uImage.lz4.prev` 状态**：
   - **不存在**（未发生替换，历史 `uImage.lz4.bak` 未被修改）。
4. **eMMC 写计数**：`0`。

### 1.4 关键日志摘录（`/mnt/sdcard/baseos-boot.log`）
```text
2.28 update: installing 0.1.0-rk3562-alpha (194f11762b67af37f6a097c6d51acff0c27e412c) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
40.25 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.89 update: update to 0.1.0-rk3562-alpha confirmed
4.97 Startup: 1.06 s before Linux, 0.96 s Linux to menu, 2.02 s total (FluxOS)
0.85 update: trying 0.1.0-rk3562-alpha, start 1 of 3
```

---

## 2. 3 次冷启动 `bootlogo → UI` 黑闪（PR #125 `glFinish`）— **`FAIL`**

- **二进制核验**：`/opt/fluxui/bin/fluxui`（`10854128` bytes，SHA-256 `9a9dc65513bc91f99a51615814a05f0dd74a7e4c8570192053e66ec0d667bd48`，与历史备份 `/data/fluxui-override/fluxui.run351.bak` `d0a8ea7a...` 不同），`strings` 确认内含 `glFinish`（1 处）。
- **对比基线（Run #357）**：`Startup` total `1.81–1.84 s` / `handoff_present=343ms`。

| 轮次 | 黑闪结果 | 掉回 eMMC | `baseos-boot.log` (`Startup`) | `boot_timing` | `handoff_present` | `mmcblk0` 写计数 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| OTA 后首进 Slot B（参考） | — | 见第 4 节 | `4.97 Startup: 1.06 + 0.96 = 2.02 s`（confirm 首启） | `uptime_start=1030ms uptime_ui=2930ms total=1915ms (sdl=1334ms crossfade=342ms first_render=50ms)` | `343ms` | `0` |
| 冷启动 #1 | **有黑闪** | 无 | `5.12 Startup: 0.97 + 0.86 = 1.82 s` | `uptime_start=990ms uptime_ui=2900ms total=1917ms (sdl=1325ms crossfade=343ms first_render=51ms)` | `337ms` | `0` |
| 冷启动 #2 | **有黑闪** | 无 | `5.09 Startup: 0.96 + 0.83 = 1.79 s` | `uptime_start=940ms uptime_ui=2850ms total=1912ms (sdl=1332ms crossfade=343ms first_render=45ms)` | `339ms` | `0` |
| 冷启动 #3 | **有黑闪** | 无 | `5.12 Startup: 0.96 + 0.85 = 1.82 s` | `uptime_start=970ms uptime_ui=2870ms total=1914ms (sdl=1339ms crossfade=345ms first_render=46ms)` | `347ms` | `0` |

### 原始 `boot_timing_detail` 摘录
- **冷启动 #1**：
  `sdl_open=1325ms (dlopen=744ms sdl_init=130ms win_ctx=101ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=337ms first_render=50ms`
- **冷启动 #2**：
  `sdl_open=1332ms (dlopen=745ms sdl_init=136ms win_ctx=98ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=339ms first_render=44ms`
- **冷启动 #3**：
  `sdl_open=1339ms (dlopen=750ms sdl_init=135ms win_ctx=94ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=347ms first_render=46ms`

### 结论与上游排查方向建议
- `glFinish` 未引入耗时回退（`1.79–1.82 s`，较 Run #357 的 `1.81–1.84 s` 持平略快），但 **3/3 次冷启动黑闪依旧存在**。
- 建议上游排查重心从 Mali 光栅化同步转向 **SDL2 KMSDRM 创建窗口/EGL surface 初始化时触发的 DRM `drmModeSetCrtc` / atomic modeset 或首帧前扫描缓冲清黑**（例如在 `open_with_post_dlopen_hook_and_handoff` 中对 `sdl_init` / `win_ctx` / 首次 `swap_window` 做高速录像时间戳对齐，或跳过先交 fb0 直接用 KMSDRM/GBM 托管 `bootlogo`）。

---

## 3. eMMC 零写入红线 — **`PASS`**

| 采样节点 | `/sys/block/mmcblk0/stat` 原文 | 写操作/写扇区 |
| :--- | :--- | :--- |
| 升级前基线（Slot A） | `4323 163 66250 912 0 0 0 0 0 1387 912 0 0 0 0 0 0` | `0 / 0` |
| 推送 `.aisupd` 后 | `4327 544 66635 926 0 0 0 0 0 1414 926 0 0 0 0 0 0` | `0 / 0` |
| OTA 后首进 Slot B | `4258 148 60002 922 0 0 0 0 0 1270 922 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #1（含游戏快检） | `4300 166 63858 890 0 0 0 0 0 1314 890 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #2 | `4269 137 60002 853 0 0 0 0 0 1194 853 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #3 | `4210 122 57728 801 0 0 0 0 0 1184 801 0 0 0 0 0 0` | `0 / 0` |

---

## 4. 回归快检与冷/热启动稳定性 — **`PARTIAL PASS`**

- **`dmesg` 内核健康度**：全部启动及游戏切换均无 DRM/DSI 报错、无 `WARN_ON`、无死锁/hung task（仅既有 `drm-logo` / `drm-cubic-lut` / `failed to parse loader memory` 启动提示与 `regulatory.db failed with error -2`）。
- **模拟器回归快检（PASS）**：
  - **GBA**（`mgba_libretro.so`，`fps=59.7275Hz`，`N 逆转裁判3[简] CGP小组.gba`）：进/退正常，画面居中与动态刷新率正常；
  - **FC**（`fceumm_libretro.so`，`fps=60.0998Hz`，`星际战士.nes`）：进/退正常，画面居中与动态刷新率正常；
  - `dmesg` 记录 4 次干净的 `vop2_crtc_atomic_disable` / `vop2_crtc_atomic_enable` 原子重锁（`1024x768p60`，`dclk: 61000000`，`408 x 4 Mbps`）。
  - 注：本次未运行 `panel-watch.log`（设备无 `/tmp/panel-watch.log`）。
- **冷/热启动掉回 eMMC 统计**：
  - **OTA 热重启（`adb shell reboot` → `baseos-update apply` → `reboot`）**：出现 **1 次**掉回内置 eMMC 原厂系统（`21:39:59` 用户反馈进入原厂 eMMC 系统；随后设备进入 FluxOS Slot B 并完成 OTA `confirm`）。
  - **完全断电冷启动**：**3/3 次全部正常进入 FluxOS Slot B，0 次掉回 eMMC**。

---

## 5. 给 Gemini-Web 的下一步建议

1. **完成 PR #113 真正闭环验证**：待下一版（Run #363+）`.aisupd` 构建完成后，从当前 Slot B（已内置 PR #113 新版 `baseos-update`）发起 `B → A` OTA，实测自动更新 `p1/uImage.lz4` 及 `uImage.lz4.prev` 备份/回滚行为。
2. **开机 1 帧黑闪后续方案**：PR #125 `glFinish` 实测无效，建议重点定位 KMSDRM/SDL2 `win_ctx` 与 DRM atomic modeset 首帧之间的黑帧来源（可考虑用高速录像逐帧对时或调整 bootlogo 移交链路）。
3. **关注 OTA 热重启掉回 eMMC 偶发问题**：本次热重启触发 1 次掉回 eMMC，后续可结合 U-Boot TF 卡检测/重初始化时序继续观察。

</details>

</details>
