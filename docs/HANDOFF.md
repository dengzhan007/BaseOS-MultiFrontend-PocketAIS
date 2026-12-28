# FluxOS 冷启动 `< 1.5s` 专项：分阶段耗时采样交接单（对标 PaperPlaneOS 拆解口径）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成真机冷启动采样与日志回传，零源码改动、零本地编译、eMMC 零写入、已还原 `extlinux.conf` 并核对 diff 为空）
- **参考对标（PaperPlaneOS 实测拆解）**：
  - 口径：从通电 SoC 硬件计数器（`cntvct_el0`，含 Boot ROM）到前端菜单首帧。
  - PaperPlaneOS 实测：RK3326（A10 Mini V4）**Bootloader `0.8s` + Linux 到首帧 `0.8s` = `1.5–1.6s`**；H700（RG34XX）**Bootloader `0.9s` + Linux 到首帧 `0.6s` = `1.5–1.6s`**。
  - 核心思路：① Bootloader 极简直出；② Linux 内核精简 + 异步/延后慢 `initcall`；③ 静态 `/init` 零多余串行等待；④ DRM/KMS 直出前端，所有非首帧依赖后置到首帧之后。
- **FluxOS 当前基线**：总冷启稳态 `1.94–2.05s`（距离 `< 1.5s` 需再压缩 `450–550ms`），基于 `main` 最新构建（建议直接用机内已有的 Run #411 / `1cb0cd34` 或最新 `b2ed6087` 构建，**无需重编**）。
- **交接日期**：`2026-12-28`

## 硬性约束
- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次冷启后均需核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程零本地编译、零源码改动；若为抓 `initcall_debug` 临时修改了 TF 卡 p1 的 `/extlinux/extlinux.conf`，采样结束后**必须立即还原**并验证还原成功。

## 采样任务清单

### 1. 常规冷启基线采样（连续 2 次真冷启，不改 `extlinux.conf`）
每次关机后等待 `>= 10s` 按开机键冷启，进入菜单后通过 adb 采集：
1. **内核命令行与 U-Boot `0005` 阶段时间戳**：
   ```sh
   cat /proc/cmdline
   ```
   重点提取以下字段并换算各段耗时（单位 ms）：
   - `baseos.uboot_abs_bi`（通电 Boot ROM + SPL → 进入 `board_init`）
   - `baseos.uboot_ts=bi,kdtb,bli,chg,logo,kern,fdt,decomp,boot`（相对 `board_init` 的累计 ms）
   - `baseos.uboot_kdtb_ts=read,live`（`kernel_dtb` 读取与解析耗时）
2. **Linux 内核 + `baseos-init` + `FluxUI` 首帧时间锚点**：
   ```sh
   dmesg | grep -iE 'baseos-init|flux|drm|vop2|dsi|panel|mmc|rk817|joystick|led-3562|Freeing unused'
   cat /run/boot-frontend-exec /run/boot-first-frame 2>/dev/null || true
   ls -l --full-time /run/boot-* /run/sdcard-mounted 2>/dev/null || true
   cat /proc/uptime
   ```
   （若 `/run/boot-first-frame` 或 `/tmp`/`/var/log` 有 FluxUI 启动打点日志，一并抓取。）
3. **eMMC 安全核查**：
   ```sh
   cat /sys/block/mmcblk0/stat
   ```

### 2. Linux 内核 `initcall_debug` 慢路径抓包（1 次临时冷启，采完立即还原）
1. 挂载 TF 卡 p1（`/dev/mmcblk1p1`），备份 `/extlinux/extlinux.conf` 后，仅在 `APPEND` 行临时追加 `initcall_debug ignore_loglevel`（或仅追加 `initcall_debug` 避免串口/日志刷屏拖慢，**优先仅加 `initcall_debug`**）。
2. 冷启一次后采集 Top 30 最慢 `initcall`（按 `after N usecs` 降序）：
   ```sh
   dmesg | grep -E 'initcall .* returned .* after [0-9]+ usecs' | sort -t' ' -k8 -nr | head -n 40
   ```
   同时记录本次 `dmesg` 中 `Freeing unused kernel memory`、`baseos: rk3562 baseos-init start`、`baseos: rk3562 baseos-init done` 的时间戳。
3. **立即还原** `/extlinux/extlinux.conf` 为备份版本、`sync`、卸载 p1，并核对 `diff` 为空。

### 3. Userspace 首帧关键路径核查（可选，顺手采集）
核查 `baseos-init` 到 `FluxUI` 首帧之间是否存在可后置或并行的阻塞项：
- `baseos-init` 中 `mount_tf_p4()`、`baseos-udevd`、`fbsplash`、`usr-lib.sqfs` 挂载各自的耗时或顺序日志。
- `FluxUI` 进程启动到 `first_frame` 的内部阶段日志（如加载字体、扫 ROM、EGL/DRM 初始化等，若有日志路径一并附原始输出）。

## 回传要求
将上述原始输出按三段汇总表整理：
1. **Boot ROM + SPL + U-Boot 段**（`uboot_abs_bi` + `uboot_ts` 逐段差值）
2. **Linux 内核段**（`0.0s` → `baseos-init start`，附 Top 20 慢 `initcall`）
3. **Userspace → 首帧段**（`baseos-init start` → `baseos-init done` → `FluxUI` 首帧）

更新到本文件并提 PR，由 `Gemini-Web` 基于实测大头制定精准压缩方案（优先零风险内核/U-Boot/Userspace 压榨，严禁未经确认触碰 eMMC）。

---

## 实测回传报告（Antigravity，`2026-12-28`）

### 环境与安全核查摘要
- **固件版本**：`BASEOS_BUILD=1cb0cd34d8746537b05c1a734f37228bc23a8058` / `Linux 5.10.226` / `uboot-698ce1a-di-12/25/2026`
- **构建与代码**：零本地编译、零源码改动；仅修改本文档并新建分支提 PR（未推 `main`、未 merge）。
- **eMMC 零写入核查**（`/sys/block/mmcblk0/stat` 第 5–8 列均为 **`0 / 0 / 0 / 0`**）：
  - `boot0`（预检，未计关机时长）：`4264 142 60002 853 0 0 0 0 0 1204 853 0 0 0 0 0 0`
  - `coldboot1`（关机 `>=10s`）：`4236 96 57728 840 0 0 0 0 0 1214 840 0 0 0 0 0 0`
  - `coldboot2`（关机 `>=10s`）：`4245 161 60002 840 0 0 0 0 0 1210 840 0 0 0 0 0 0`
  - `coldboot3`（`initcall_debug` 实测）：`4228 104 57728 818 0 0 0 0 0 1210 818 0 0 0 0 0 0`
- **`extlinux.conf` 还原核验**：
  - 原始 SHA256：`032a1b907e6ae504667d3e764f6478f087f24ecf3e1e49b4c7ce81659fbecd43`（276 bytes）
  - 临时追加 ` initcall_debug` 后 SHA256：`6d63c237fde01e19db512b29fbbf5ec4bf1a48f5689c7e2061e8482e14e95902`
  - 采完已立即还原、`sync` 并卸载 `/dev/mmcblk1p1`，重新读回 SHA256 仍为 `032a1b907e6ae504667d3e764f6478f087f24ecf3e1e49b4c7ce81659fbecd43`，`git diff --no-index` 退出码 `0`（空 diff）。

> [!IMPORTANT]
> **口径说明与关键发现**
> 1. 此前基线 `1.94–2.05s` 对齐的是 `cntvct` 到 **`frontend-session` 启动**（本次真冷启实测为 **`1.783–1.807s`**），而 **通电 → FluxUI 菜单真正呈现（`after_crossfade_or_present`）** 实测为 **`3.942s`（常态） / `4.818s`（`coldboot1` I/O 争抢）**，其中 FluxUI 自身独占 **`2.01–2.89s`**。
> 2. **第 2 步 `initcall_debug` 被 U-Boot `0010` 绕过**：实机 `uboot-698ce1a-di-12/25/2026` 走 `fatload mmc 1:1 /uImage.lz4 && bootm` 快速路径（见 `uboot/patches/0010-pocket-ais-fast-cold-boot.patch`），完全跳过 `sysboot /extlinux/extlinux.conf`（故 `/proc/cmdline` 也不含 `extlinux.conf` 中的 `rcupdate.rcu_expedited=1 mitigations=off`）。因此本次 `coldboot3` 中 `/sys/module/kernel/parameters/initcall_debug` 仍为 `N`、`dmesg` 匹配 `initcall` 行数为 `0`。
> 3. **`baseos.uboot_abs_bi` 字段异常**：四次启动分别为 `1947102316` / `847590694` / `850454001` / `2419548725`（远超正常 ~520ms），疑似 `uboot-698ce1a-di-12/25/2026` 中 `0005` 补丁读数异常；以下表格使用 `dmesg[0] - uboot_ts[8]` 反推 Boot ROM + SPL + ATF + OP-TEE 耗时（稳定在 `517–523ms`，与 `boot-clock` 的 `pre` 完全自洽）。

---

### 一、第一段：Boot ROM + SPL + U-Boot 段（`uboot_ts` 逐段差值）

| 子阶段 | `coldboot1` (ms) | `coldboot2` (ms) | `coldboot3` (ms) | `boot0` 参考 (ms) | 说明 |
|---|---:|---:|---:|---:|---|
| Boot ROM + SPL + ATF + OP-TEE（`dmesg[0] - uboot_ts[8]` 反推） | 523 | 518 | 523 | 517 | `uboot_abs_bi` 异常：`847590694` / `850454001` / `2419548725` / `1947102316` |
| `bi → kdtb`（`kernel_dtb` 读取+解析） | 52 (`39+13`) | 52 (`40+12`) | 51 (`39+12`) | 51 (`39+12`) | `uboot_kdtb_ts=read,live` |
| `kdtb → bli` | 32 | 32 | 33 | 32 | `board_init` 后段 → `board_late_init` |
| `bli → chg` | 24 | 24 | 23 | 24 | `fast_skip:33408,display:-19,pmic:0,t_pmic:0` |
| `chg → logo` | 0 | 0 | 0 | 0 | `0010` 已跳过同步 U-Boot logo |
| `logo → kern`（FAT 读 `/uImage.lz4`） | **154** | **146** | **171** | **147** | **U-Boot 段最大单块** |
| `kern → fdt` | 0 | 0 | 0 | 0 | `0010` 复用 `init_kernel_dtb` |
| `fdt → decomp`（LZ4 解压内核） | 44 | 44 | 44 | 45 | `uImage.lz4` 7.63 MB |
| `decomp → boot` | 7 | 8 | 8 | 7 | 跳入内核 |
| **U-Boot 小计（`bi → boot`）** | **313** | **306** | **330** | **306** | — |
| **第一段合计（通电 → `Booting Linux`）** | **836** | **824** | **853** | **823** | 对比 PaperPlaneOS RK3326 `~800ms` |

---

### 二、第二段：Linux 内核段（`dmesg[0]` → `baseos-init start`）

| 子阶段 | `coldboot1` | `coldboot2` | `coldboot3`（异常抖动） | `boot0` 参考 |
|---|---|---|---|---|
| `Booting Linux` → `arch_sys_counter` | `0.836→1.058s` (222ms) | `0.824→1.045s` (221ms) | `0.853→1.074s` (221ms) | `0.823→1.045s` (222ms) |
| `arch_sys_counter` → `drm fb0` | `1.058→1.132s` (74ms) | `1.045→1.133s` (88ms) | `1.074→1.162s` (88ms) | `1.045→1.133s` (88ms) |
| `drm fb0` → `mmc1 SDR104` ready | `1.132→1.425s` (293ms, phase 95) | `1.133→1.411s` (278ms, phase 44) | `1.162→1.440s` (278ms, phase 47) | `1.133→1.406s` (273ms, phase 95) |
| `mmc1` ready → `EXT4 (mmcblk1p2)` mounted | `1.425→1.521s` (96ms) | `1.411→1.500s` (89ms) | **`1.440→2.378s` (938ms!)** | `1.406→1.503s` (97ms) |
| `EXT4` mounted → `Freeing unused` | `1.521→1.523s` (2ms) | `1.500→1.503s` (3ms) | `2.378→2.382s` (4ms) | `1.503→1.506s` (3ms) |
| `Freeing unused` → `baseos-init start` | `1.523→1.581s` (58ms) | `1.503→1.556s` (53ms) | `2.382→2.412s` (30ms) | `1.506→1.571s` (65ms) |
| **第二段合计（`dmesg[0]` → `baseos-init start`）** | **745ms** | **732ms** | **1559ms** | **748ms** |

- **`initcall_debug` 状态**：**未生效**（`0010` 跳过 `extlinux.conf`，`initcall_debug` 未进入 `/proc/cmdline`，`Top 30` 为空）。如需真正抓 `initcall_debug`，需上游在 U-Boot 中临时支持传递/保留 `initcall_debug`，或改 `rk3562-ais.dtb`（且须同时排查为何 DTB 中的 `earlycon=` 也未原样进入 `/proc/cmdline`）后再采一次。
- **偶发异常记录**：`coldboot3` 中 `mmc1` 于 `1.440s` 完成后，直到 `2.378s` 才挂载 `mmcblk1p2`（期间 `dmesg` 无报错，仅见 `mmc2` SDIO 400→300→200→100kHz 轮询与 `led-3562` 绑定电池），导致内核段多了 **+860ms**；建议上游同时留意 `mmc1` `phase 44/47` vs `95` 稳定性或 `ext4`/SDIO 轮询影响。

---

### 三、第三段：Userspace → FluxUI 首帧段（`baseos-init start` → `after_crossfade_or_present`）

| 子阶段 | `coldboot1` | `coldboot2` | `coldboot3` | `boot0` 参考 |
|---|---|---|---|---|
| `baseos-init start` → `mmcblk1p3` mounted | `1.581→1.637s` (56ms) | `1.556→1.615s` (59ms) | `2.412→2.497s` (85ms) | `1.571→1.665s` (94ms) |
| `mmcblk1p3` → `mmcblk1p4` FAT mounted（脏卷警告） | `1.637→1.703s` (66ms) | `1.615→1.684s` (69ms) | `2.497→2.566s` (69ms) | `1.665→1.739s` (74ms) |
| `mmcblk1p4` → `baseos-init done` | `1.703→1.755s` (52ms) | `1.684→1.744s` (60ms) | `2.566→2.626s` (60ms) | `1.739→1.798s` (59ms) |
| **`baseos-init` 小计** | **174ms** | **188ms** | **214ms** | **227ms** |
| `baseos-init done` → `frontend-session`（`boot-clock`） | `1.755→1.807s` (52ms) | `1.744→1.783s` (39ms) | `2.626→2.665s` (39ms) | `1.798→1.836s` (38ms) |
| `frontend-session` → `FluxUI run_ui_start` | `1.807→1.945s` (138ms) | `1.783→1.935s` (152ms) | `2.665→2.796s` (131ms) | `1.836→1.967s` (131ms) |
| FluxUI: `pre_ui` + `fb0` capture | `13 + 36 = 49ms` | `14 + 37 = 51ms` | `13 + 37 = 50ms` | `13 + 38 = 51ms` |
| **FluxUI: `sdl` (`dlopen`!)** | **`989ms` (`dlopen=743`, `sdl_init=131`, `win_ctx=99`)** | **`988ms` (`dlopen=746`, `sdl_init=128`, `win_ctx=97`)** | **`995ms` (`dlopen=745`, `sdl_init=133`, `win_ctx=101`)** | **`988ms` (`dlopen=744`, `sdl_init=131`, `win_ctx=95`)** |
| FluxUI: `canvas` + `state` + `sys_web` | `210 + 85 + 1 = 296ms` | `211 + 82 + 1 = 294ms` | `214 + 72 + 1 = 287ms` | `214 + 85 + 1 = 300ms` |
| FluxUI: `first_render`（`cover-gallery`） | `52ms` | `50ms` | `51ms` | `51ms` |
| **FluxUI: `crossfade`（`upload_ms` + `fade`）** | **`1497ms` (`upload=1152` + `fade=320`)** | **`637ms` (`upload=288` + `fade=320`)** | **`608ms` (`upload=264` + `fade=320`)** | **`617ms` (`upload=269` + `fade=320`)** |
| **FluxUI 小计（`boot_timing total`）** | **2888ms** | **2023ms** | **1996ms** | **2010ms** |
| **通电 → `frontend-session` 总计（`boot-clock`）** | **1.807s** | **1.783s** | **2.665s** | **1.836s** |
| **通电 → FluxUI 首帧呈现（`dmesg` 绝对时间戳）** | **4.818s** | **3.942s** | **4.777s** | **3.963s** |

### 瓶颈大头排序（供 `Gemini-Web` 制定压缩方案）
1. **FluxUI `dlopen=743–746ms`**（每次启动恒定占去 **~0.75s**）：疑似动态加载 SDL2/Mali 库与 squashfs 冷读开销。
2. **FluxUI `crossfade=608–1497ms`**（恒定 **~0.61s**，争抢时飙升到 **1.50s**）：
   - `upload_ms=264–288ms`，但在 `coldboot1` 与后台 `zram0` / `mmcblk0p4` 挂载 / `mmcblk1p3` remount / `aicbsp_init` 撞车时飙至 **`1152ms`**；
   - `crossfade_ms=320ms` 为纯动画等待时间（`from_boot_anim=false`）。
3. **Boot ROM + SPL + ATF + OP-TEE `~518–523ms`** + **U-Boot `~306–313ms`**（其中 `fatload /uImage.lz4` 占 `146–171ms`）。
4. **Linux 内核 `~732–745ms`**（含偶发 `mmcblk1p2` +860ms 抖动；且 `0010` 跳过 `extlinux.conf` 导致 `rcupdate.rcu_expedited=1 mitigations=off` 实际未生效）。
5. **FluxUI `canvas` (`~211ms`) + `sdl_init` (`~131ms`) + `win_ctx` (`~98ms`) + `frontend-session→run_ui_start` (`~138ms`) + `baseos-init` (`~180ms`)**。

---

### 原始采样日志

#### `coldboot1`（常规真冷启 #1，关机 `>=10s`）
```text
/proc/cmdline:
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,262,262,306,313 baseos.uboot_abs_bi=847590694 baseos.uboot_kdtb_ts=39,13 baseos.uboot_sd_uhs=sdr104,198,11

/run/boot-clock-handoff: 0.83 0.971 0.836 1.807
/run/boot-frontend-exec: 0.83
/run/boot-first-frame: 3.84
/sys/block/mmcblk0/stat:     4236       96    57728      840        0        0        0        0        0     1214      840        0        0        0        0        0        0

FluxUI boot_timing: uptime_start=960ms uptime_ui=3840ms total=2888ms (pre_ui=13ms fb0=36ms sdl=989ms canvas=210ms state=85ms assets=0ms audio=0ms sys_web=1ms first_render=52ms crossfade=1497ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=988ms (dlopen=743ms sdl_init=131ms win_ctx=99ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

dmesg 关键锚点:
[    0.835982] Booting Linux on physical CPU 0x0000000000 [0x410fd034]
[    1.057555] clocksource: Switched to clocksource arch_sys_counter
[    1.125497] dw-mipi-dsi-rockchip ffb10000.dsi: rockchip DW-MIPI-DSI probe() called
[    1.129056] rockchip-vop2 ff400000.vop: [drm:vop2_bind] vp0 assign plane mask: 0x30c, primary plane phy id: 2
[    1.132390] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.132977] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)
[    1.234861] rk808-rtc rk808-rtc: setting system clock to 2026-12-28T08:22:35 UTC (1798446155)
[    1.248246] led-3562 power-leds: led-3562 loaded (2 LEDs)
[    1.263642] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.265986] rk817-codec rk817-codec: rk817_probe: chip_name:0x81, chip_ver:0x75
[    1.280127] mmc0: SDHCI controller on ff870000.mmc [ff870000.mmc] using ADMA
[    1.319330] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.324823] mmc0: new HS200 MMC card at address 0001
[    1.424963] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 95
[    1.424995] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.496866] clk: Disabling unused clocks
[    1.502339] rk3562-joystick play_joystick: RK3562 joystick registered (10 GPIOs, poll 16 ms, debounce 5 ms, rumble yes, analog-triggers yes)
[    1.520967] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    1.523134] Freeing unused kernel memory: 1984K
[    1.580777] baseos: rk3562 baseos-init start
[    1.637335] EXT4-fs (mmcblk1p3): mounted filesystem with ordered data mode. Opts: (null)
[    1.683879] FAT-fs (mmcblk1p4): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    1.702881] FAT-fs (mmcblk1p4): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.
[    1.754545] baseos: rk3562 baseos-init done
[    1.767616] led-3562 power-leds: bound power supply: battery
[    1.944617] FluxUI disp_trace [t=0.972s pid=218 stage=run_ui_start] ...
[    1.981199] FluxUI disp_trace [t=1.009s pid=218 stage=after_fb0_capture] ...
[    2.725902] FluxUI disp_trace [t=1.754s pid=218 stage=before_sdl_init] ...
[    2.857683] FluxUI disp_trace [t=1.886s pid=218 stage=after_sdl_init] sdl_init_ms=131 ...
[    2.942336] FluxUI disp_trace [t=1.971s pid=218 stage=after_create_window] try_gles=3 ...
[    2.956995] FluxUI disp_trace [t=1.985s pid=218 stage=after_gl_context] gles=3 ...
[    2.967720] FluxUI disp_trace [t=1.996s pid=218 stage=after_gles_init] win=1024x768 ...
[    3.320229] FluxUI disp_trace [t=2.349s pid=218 stage=after_first_render] ...
[    3.558714] zram0: detected capacity change from 0 to 536870912
[    3.562363] baseos: rk817-pmic cleared POWER_EN_SAVE0/1
[    3.873903] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)
[    4.440817] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    4.482628] aicbsp_init
[    4.491851] FluxUI disp_trace [t=3.520s pid=218 stage=before_crossfade_first_swap] upload_ms=1152 alpha=0.0 ...
[    4.495435] FluxUI disp_trace [t=3.524s pid=218 stage=after_crossfade_first_swap] swap_ms=2 ...
[    4.774587] baseos: usb adb (ewdbd) bound to fe500000.usb
[    4.818245] FluxUI disp_trace [t=3.846s pid=218 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false ...
[    4.822083] FluxUI disp_trace [t=3.851s pid=218 stage=after_clear_fb0] ...
[    5.713186] dwmmc_rockchip ff890000.mmc: Successfully tuned phase to 270
```

#### `coldboot2`（常规真冷启 #2，关机 `>=10s`）
```text
/proc/cmdline:
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,254,254,298,306 baseos.uboot_abs_bi=850454001 baseos.uboot_kdtb_ts=40,12 baseos.uboot_sd_uhs=sdr104,198,4

/run/boot-clock-handoff: 0.82 0.958 0.825 1.783
/run/boot-frontend-exec: 0.82
/run/boot-first-frame: 2.98
/sys/block/mmcblk0/stat:     4245      161    60002      840        0        0        0        0        0     1210      840        0        0        0        0        0        0

FluxUI boot_timing: uptime_start=960ms uptime_ui=2980ms total=2023ms (pre_ui=14ms fb0=37ms sdl=988ms canvas=211ms state=82ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=637ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=986ms (dlopen=746ms sdl_init=128ms win_ctx=97ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

dmesg 关键锚点:
[    0.823761] Booting Linux on physical CPU 0x0000000000 [0x410fd034]
[    1.044753] clocksource: Switched to clocksource arch_sys_counter
[    1.112418] dw-mipi-dsi-rockchip ffb10000.dsi: rockchip DW-MIPI-DSI probe() called
[    1.118386] rockchip-vop2 ff400000.vop: [drm:vop2_bind] vp0 assign plane mask: 0x30c, primary plane phy id: 2
[    1.122816] baseos_panel: bound 1274x800 (1019200 px), stock=59851 mHz (dclk=61000000 Hz, vpll=610000000 Hz, div=10)
[    1.133400] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.217441] rk808-rtc rk808-rtc: setting system clock to 2026-12-28T08:35:59 UTC (1798446959)
[    1.231009] led-3562 power-leds: led-3562 loaded (2 LEDs)
[    1.244911] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
[    1.249116] rk817-codec rk817-codec: rk817_probe: chip_name:0x81, chip_ver:0x75
[    1.260714] mmc0: SDHCI controller on ff870000.mmc [ff870000.mmc] using ADMA
[    1.303387] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.305722] mmc0: new HS200 MMC card at address 0001
[    1.411043] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 44
[    1.411089] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.474734] clk: Disabling unused clocks
[    1.480977] rk3562-joystick play_joystick: RK3562 joystick registered (10 GPIOs, poll 16 ms, debounce 5 ms, rumble yes, analog-triggers yes)
[    1.500174] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    1.502589] Freeing unused kernel memory: 1984K
[    1.555633] baseos: rk3562 baseos-init start
[    1.615009] EXT4-fs (mmcblk1p3): mounted filesystem with ordered data mode. Opts: (null)
[    1.660330] FAT-fs (mmcblk1p4): utf8 is not a recommended IO charset for FAT filesystems, filesystem will be case sensitive!
[    1.684376] FAT-fs (mmcblk1p4): Volume was not properly unmounted. Some data may be corrupt. Please run fsck.
[    1.744147] baseos: rk3562 baseos-init done
[    1.754943] led-3562 power-leds: bound power supply: battery
[    1.935197] FluxUI disp_trace [t=0.975s pid=217 stage=run_ui_start] ...
[    1.971730] FluxUI disp_trace [t=1.013s pid=217 stage=after_fb0_capture] ...
[    2.719304] FluxUI disp_trace [t=1.760s pid=217 stage=before_sdl_init] ...
[    2.847417] FluxUI disp_trace [t=1.889s pid=217 stage=after_sdl_init] sdl_init_ms=128 ...
[    2.930587] FluxUI disp_trace [t=1.972s pid=217 stage=after_create_window] try_gles=3 ...
[    2.944827] FluxUI disp_trace [t=1.986s pid=217 stage=after_gl_context] gles=3 ...
[    2.956828] FluxUI disp_trace [t=1.998s pid=217 stage=after_gles_init] win=1024x768 ...
[    3.304865] FluxUI disp_trace [t=2.346s pid=217 stage=after_first_render] ...
[    3.548051] zram0: detected capacity change from 0 to 536870912
[    3.556319] baseos: rk817-pmic cleared POWER_EN_SAVE0/1
[    3.579140] EXT4-fs (mmcblk1p3): re-mounted. Opts: (null)
[    3.612994] FluxUI disp_trace [t=2.654s pid=217 stage=before_crossfade_first_swap] upload_ms=288 alpha=0.0 ...
[    3.618983] FluxUI disp_trace [t=2.660s pid=217 stage=after_crossfade_first_swap] swap_ms=4 ...
[    3.623984] aicbsp_init
[    3.917785] baseos: usb adb (ewdbd) bound to fe500000.usb
[    3.942206] FluxUI disp_trace [t=2.983s pid=217 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false ...
[    3.945963] FluxUI disp_trace [t=2.987s pid=217 stage=after_clear_fb0] ...
[    4.208486] dwmmc_rockchip ff890000.mmc: Successfully tuned phase to 270
```

#### `coldboot3`（`extlinux.conf` 临时追加 `initcall_debug` 实测，已还原）
```text
/proc/cmdline:
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,51,84,107,107,278,278,322,330 baseos.uboot_abs_bi=2419548725 baseos.uboot_kdtb_ts=39,12 baseos.uboot_sd_uhs=sdr104,198,4

/sys/module/kernel/parameters/initcall_debug: N
dmesg initcall count: 0
/run/boot-clock-handoff: 1.67 0.987 1.678 2.665
/run/boot-frontend-exec: 1.67
/run/boot-first-frame: 3.78
/sys/block/mmcblk0/stat:     4228      104    57728      818        0        0        0        0        0     1210      818        0        0        0        0        0        0

FluxUI boot_timing: uptime_start=1800ms uptime_ui=3780ms total=1996ms (pre_ui=13ms fb0=37ms sdl=995ms canvas=214ms state=72ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=608ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=994ms (dlopen=745ms sdl_init=133ms win_ctx=101ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

dmesg 关键锚点:
[    0.853097] Booting Linux on physical CPU 0x0000000000 [0x410fd034]
[    1.074006] clocksource: Switched to clocksource arch_sys_counter
[    1.162358] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.439689] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 47
[    1.439734] mmc1: new ultra high speed SDR104 SDHC card at address 1234
[    1.507707] clk: Disabling unused clocks
[    2.378266] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    2.381638] Freeing unused kernel memory: 1984K
[    2.412462] baseos: rk3562 baseos-init start
[    2.626303] baseos: rk3562 baseos-init done
[    2.796041] FluxUI disp_trace [t=1.808s pid=212 stage=run_ui_start] ...
[    4.450857] FluxUI disp_trace [t=3.463s pid=212 stage=before_crossfade_first_swap] upload_ms=264 alpha=0.0 ...
[    4.777195] FluxUI disp_trace [t=3.789s pid=212 stage=after_crossfade_or_present] crossfade_ms=320 from_boot_anim=false ...
```

#### `extlinux.conf` 备份与还原核验
```text
orig (276B):     032a1b907e6ae504667d3e764f6478f087f24ecf3e1e49b4c7ce81659fbecd43
modified (+1):   6d63c237fde01e19db512b29fbbf5ec4bf1a48f5689c7e2061e8482e14e95902  (仅 APPEND 行尾追加 " initcall_debug")
restored (276B): 032a1b907e6ae504667d3e764f6478f087f24ecf3e1e49b4c7ce81659fbecd43
git diff --no-index orig restored -> exit 0 (空 diff)
```
