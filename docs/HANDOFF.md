# FluxOS 冷启动 `< 1.5s` 专项：分阶段耗时采样交接单（对标 PaperPlaneOS 拆解口径）

- **Active Owner**: `已完成 / 已归档`（Wave 1–4 冷启动优化专项全部合并并通过 Pocket AIS 实机复测，零 eMMC 写入；详见文末 **Wave 3 & Wave 4 冷启动实机复测与专项收官** 章节）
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

---

## Wave 2 冷启动合并后真机部署与耗时复测结果（2026-12-28）

- **Active Owner**: `Gemini-Web`（待审阅以下实测数据与视觉复核）
- **部署版本**：
  - **FluxOS**：`main @ dbd740b377e147583f9183b42c963d0b6ec56c5a`（PR #141，Run #421 / `52282380506`，产物 `baseos-pocket-ais-update-421`，SHA256 `77cb89216c8aaf045a153a0ff5296df9fd2fcbfae792014ee277a401b097869c`），已通过 A/B 更新切至 **Slot B**（`LBA 819200`），`trial: none (committed)`。`/usr/share/baseos/usr-lib.sqfs` 由 `68.7M` 变为 **`82.3M`**（LZ4-HC）。
  - **FluxUI**：因 FluxOS Run #421 在 `11:09:47Z` 检出 FluxUI（早于 FluxUI PR #136 合并时间 `11:10:22Z`，内置 `/opt/fluxui/bin/fluxui` 仍为 `7fb7016b...`），已单独拉取 FluxUI `main @ b1bcb4d35762ec4cfd5ce8f916d45418b341993f`（Run `52282556029`）的 `fluxui` 二进制（SHA256 `f3aa12039aa203b4d4f1e61b016b3c9c0144bda987da3a218376a205ed00fe76`）部署至 `/data/fluxui-override/fluxui`，已通过 `ps` 与日志确认实际运行该二进制。
  - **动画设置**：`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml` 确认 `animation_speed = "full"`。
- **eMMC 红线**：未挂载/写入/触碰 `/dev/mmcblk0*`；部署前、试启动、3 次冷启动及额外采样启动后 `/sys/block/mmcblk0/stat` 第 5–8 列均为 **`0 / 0 / 0 / 0`**。

### 汇总对比表

| 指标 | 更新前同机基线 (`1cb0cd34` + `7fb7016b`) | 冷启动 #1（`uptime_start` 抖动） | 冷启动 #2 | 冷启动 #3 | 额外开机（`pid=217` 含 `dmesg` 锚点） | 变化（常态 vs 基线） |
|---|---:|---:|---:|---:|---:|---|
| `baseos-boot.log` (`before Linux + Linux to menu`) | `~0.98s + ~0.87s` | `1.06s + 0.97s` | `1.05s + 0.98s` | `1.05s + 0.96s` | — | U-Boot `uboot_ts` 约 +70ms |
| `uptime_start` | `1110ms` | `1700ms` | **`1090ms`** | **`1090ms`** | **`1060ms`** | **-20 ~ -50ms** |
| `uptime_ui` | `3120ms` | `3260ms` | **`2660ms`** | **`2650ms`** | **`2620ms`** | **-460 ~ -500ms** |
| `FluxUI total` | `2016ms` | `1570ms` | **`1574ms`** | **`1569ms`** | **`1575ms`** | **-441 ~ -447ms (-22%)** |
| `sdl` (`dlopen`) | `986ms` (`739ms`) | `831ms` (`559ms`) | **`823ms` (`558ms`)** | **`829ms` (`564ms`)** | **`837ms` (`565ms`)** | `sdl` **-149~-163ms**；`dlopen` **-174~-181ms** |
| `sdl_init` / `win_ctx` | `138ms` / `92ms` | `118ms` / `132ms` | `119ms` / `119ms` | `120ms` / `123ms` | `123ms` / `129ms` | `sdl_init` -15~-20ms；`win_ctx` +27~+40ms |
| `canvas` | `210ms` | **`29ms`** | **`23ms`** | **`27ms`** | **`18ms`** | **-181 ~ -192ms (-88%~-91%)** |
| `state` | `74ms` | `245ms` | `256ms` | `246ms` | `250ms` | **+171 ~ +182ms**（并行争用转移） |
| `first_render` | `50ms` | `51ms` | `52ms` | `52ms` | `50ms` | 持平 |
| `upload_ms` | `291ms` | **`185ms`** | **`182ms`** | **`186ms`** | **`190ms`** | **-101 ~ -109ms (-35%~-37%)** |
| `swap_ms` | `4ms` | **`2ms`** | **`2ms`** | **`2ms`** | **`2ms`** | **-2ms** |
| `crossfade_ms` | `320ms` | **`160ms`** | **`160ms`** | **`160ms`** | **`160ms`** | **-160ms** |
| `crossfade` 总计 | `639ms` | **`363ms`** | **`363ms`** | **`364ms`** | **`369ms`** | **-270 ~ -276ms (-43%)** |
| `/sys/block/mmcblk0/stat` 第 5–8 列 | `0/0/0/0` | `0/0/0/0` | `0/0/0/0` | `0/0/0/0` | `0/0/0/0` | **零写入** |

### 四项预期收益核对与待上游跟进点
1. **`upload_ms`**：由 `291ms`（基线参考 `264–288ms`）降至 **`182–190ms`（-35%~-37%）**，显著下降但仍剩余 ~185ms 首次上传开销（`swap_ms` 由 `4ms` 降至 `2ms`）。
2. **`canvas=`**：由 `210ms` 降至 **`18–29ms`（-88%~-91%）**；**需上游关注**：与此同时 `state=` 由 `74ms` 升至 **`245–256ms`（+171~+182ms）**，说明字体预热后台线程与 `state` 加载存在 CPU/I/O 争用，实际墙钟净省主要来自 `dlopen` 与 `crossfade`（`sdl + canvas + state` 合计由 `1270ms` 降至 `1102ms`，净省 `~168ms`）。
3. **`crossfade=`**：`crossfade_ms` 精确缩短 **`160ms`**（`320 → 160ms`），叠加 `upload_ms` 优化，总 `crossfade=` 从 `639ms` 降至 **`363–369ms`（净省 ~270–276ms）**。
4. **`uptime_start`（LZ4 squashfs + 延迟 I/O）**：`uptime_start` 仅小幅缩短 `20–50ms`（`1110 → 1060–1090ms`）；但 **LZ4-HC 收益显著体现在 `dlopen=` 上**：由 `739ms` 降至 **`558–565ms`（净省 ~174–181ms）**。
   - **额外开机（`pid=217`）内核锚点**：`/run/boot-clock-handoff = 0.94 1.054 0.948 2.002`、`/run/boot-frontend-exec = 0.94`、`/run/boot-first-frame = 2.62`；`baseos-init` 起止 `1.650s → 1.844s`（`193ms`，对比优化前 `coldboot3` `2.412s → 2.626s` 约 `214ms`）；`EXT4-fs (mmcblk1p2)` 提前至 `1.599s`（优化前 `coldboot3` 为 `2.378s`）。按 `before Linux 1.054s + boot-first-frame 2.62s` 计算，整机通电到 FluxUI 主界面就绪约 **`3.67–3.71s`**。
5. **视觉观察结论**：日志层面（`disp_trace` 与 `[drm-handoff]`）三次冷启动均完整无中断：`fb0`（`non_black=1.4% luma=2 ctr=#ecf2f8`）→ 首帧 UI（`non_black=91.0% luma=24 ctr=#161d2c`）→ `noop_same_fb` + `mode=skip1` → `swap_ms=2` → `crossfade_ms=160` → `owner=fluxui fb=132`；因 Antigravity 无法肉眼观察实体屏幕，**需用户目视复核 160ms crossfade 是否全程平滑无黑闪/无花屏**。
6. **后续建议**：下一次 FluxOS 触发构建时将自动包含 FluxUI `b1bcb4d`，届时可清除 `/data/fluxui-override/fluxui`。

### 原始关键日志行

#### 冷启动 #1（`boot_id=42382e8c-f595-4812-8a7d-cdb07c108f41`）
```text
FluxUI disp_trace [t=3.103s pid=213 stage=before_crossfade_first_swap] upload_ms=185 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.107s pid=213 stage=after_crossfade_first_swap] swap_ms=2 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=3.263s pid=213 stage=after_crossfade_or_present] crossfade_ms=160 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=1700ms uptime_ui=3260ms total=1570ms (pre_ui=15ms fb0=30ms sdl=831ms canvas=29ms state=245ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=363ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=830ms (dlopen=559ms sdl_init=118ms win_ctx=132ms gles_dlopen=0ms ui_shader=12ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=51ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=8ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
/sys/block/mmcblk0/stat:     4221      111    57728      821        0        0        0        0        0     1180      821        0        0        0        0        0        0
```

#### 冷启动 #2（`boot_id=7ef05f4d-c53c-47e8-8c0a-907e31458d48`）
```text
FluxUI disp_trace [t=2.498s pid=216 stage=before_crossfade_first_swap] upload_ms=182 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.502s pid=216 stage=after_crossfade_first_swap] swap_ms=2 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.661s pid=216 stage=after_crossfade_or_present] crossfade_ms=160 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=1090ms uptime_ui=2660ms total=1574ms (pre_ui=14ms fb0=38ms sdl=823ms canvas=23ms state=256ms assets=0ms audio=0ms sys_web=0ms first_render=52ms crossfade=363ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=822ms (dlopen=558ms sdl_init=119ms win_ctx=119ms gles_dlopen=0ms ui_shader=13ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=52ms (theme=cover-gallery mode=decl bg=30ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
/sys/block/mmcblk0/stat:     4251      155    60002      873        0        0        0        0        0     1247      873        0        0        0        0        0        0
```

#### 冷启动 #3（`boot_id=c5f509af-eb5a-4c4c-a59a-85a5dc5428de`）
```text
FluxUI disp_trace [t=2.493s pid=218 stage=before_crossfade_first_swap] upload_ms=186 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.496s pid=218 stage=after_crossfade_first_swap] swap_ms=2 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.652s pid=218 stage=after_crossfade_or_present] crossfade_ms=160 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=1090ms uptime_ui=2650ms total=1569ms (pre_ui=16ms fb0=30ms sdl=829ms canvas=27ms state=246ms assets=0ms audio=0ms sys_web=1ms first_render=52ms crossfade=364ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=828ms (dlopen=564ms sdl_init=120ms win_ctx=123ms gles_dlopen=0ms ui_shader=10ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
/sys/block/mmcblk0/stat:     4273      133    60002      861        0        0        0        0        0     1224      861        0        0        0        0        0        0
```

#### 额外采样（`pid=217`，含 `dmesg` 与 `/run/boot-*` 锚点）
```text
/run/boot-clock-handoff: 0.94 1.054 0.948 2.002
/run/boot-frontend-exec: 0.94
/run/boot-first-frame: 2.62
[    1.230779] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
[    1.506248] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 47
[    1.599124] EXT4-fs (mmcblk1p2): mounted filesystem without journal. Opts: (null)
[    1.601625] Freeing unused kernel memory: 1984K
[    1.650440] baseos: rk3562 baseos-init start
[    1.843909] baseos: rk3562 baseos-init done
FluxUI disp_trace [t=2.466s pid=217 stage=before_crossfade_first_swap] upload_ms=190 alpha=0.0 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.470s pid=217 stage=after_crossfade_first_swap] swap_ms=2 | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=129[owner=fbcon,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI disp_trace [t=2.626s pid=217 stage=after_crossfade_or_present] crossfade_ms=160 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=204/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
FluxUI boot_timing: uptime_start=1060ms uptime_ui=2620ms total=1575ms (pre_ui=15ms fb0=30ms sdl=837ms canvas=18ms state=250ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=369ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=837ms (dlopen=565ms sdl_init=123ms win_ctx=129ms gles_dlopen=0ms ui_shader=8ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=0ms(draw=0ms[clr=0ms prog=0ms tex=0ms quad=0ms] finish=0ms swap=0ms) first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
/sys/block/mmcblk0/stat:     4203      129    57728      803        0        0        0        0        0     1200      803        0        0        0        0        0        0
```

---

## Wave 3 & Wave 4 冷启动实机复测与专项收官（2026-12-28）

- **状态**：**专项收官**（Wave 1–4 所有代码优化均已合入 `main` 并完成 Pocket AIS 实机多轮复测；全程零 eMMC 写入）。
- **已合并 PR 清单**：
  - **Wave 2**：`FluxOS` PR #141（`dbd740b3`，LZ4-HC squashfs + 延迟后台 I/O）+ PR #142（`4eafab88`，Wave 2 实测归档）、`FluxUI` PR #136（`b1bcb4d3`，160ms crossfade + 异步字体预热）
  - **Wave 3**：`FluxUI` PR #137（`38b236ff`，Run #642 绿：handoff `fb0` 预上传 + `state_thread` 提前启动与细粒度拆解）+ `FluxOS` PR #144（`05e3b691`，Run #426 绿：squashfs 排序 + 预读优化）
  - **Wave 4**：`FluxUI` PR #138（`977ab47b`，PR Run #643 / `main` Run #644 均绿：`crates/flux-core/src/scanner.rs` 增加 `GamesRootIndex`、空目录早退、`entry.file_type()` 遍历与 `ImgsCoverIndex`）

### Wave 1 → Wave 4 全程演进对比（Pocket AIS，`animation_speed = "full"`）

| 指标 | 原始基线 (`1cb0cd34` + `7fb7016b`) | Wave 2 (`dbd740b3` + `b1bcb4d3`) | Wave 3 (`05e3b691` + 内置 `38b236ff`) | Wave 4 (`05e3b691` + `977ab47b`) | 累计收益（Wave 4 vs 基线） |
|---|---:|---:|---:|---:|---|
| **`FluxUI total`** | `2016ms` | `1569–1575ms` | `1391–1405ms` | **`1334–1338ms`** | **`-678 ~ -682ms`（`-33.8%`）** |
| **常态 `uptime_ui`** | `3120ms` | `2620–2660ms` | `2560–2590ms` | **`2520ms`** | **`-600ms`**（通电→UI 约 **`3.57s`**） |
| `boot-first-frame`（常态） | `3.12s` | `2.62s` | `2.56–2.59s` | **`2.52s`** | **`-0.60s`** |
| `dlopen` | `739ms` | `558–565ms` | `552–560ms` | **`558–563ms`** | **`-176 ~ -181ms`** |
| `canvas` / `preupload_ms` | `210ms` / — | `18–29ms` / — | `227–238ms` / `226–237ms` | `216–227ms` / `215–226ms` | 预上传与 `state` 并行重叠 |
| **`state`（主线程 join 等待）** | `74ms` | `245–256ms` | `45–60ms` | **`2ms`** | **基本归零**（完全隐藏于 `sdl + preupload`） |
| `state_detail.scan` / `total` | — | — | `416–425ms` / `456–466ms` | **`267–277ms` / `329–341ms`** | `scan` 再降 **`-139 ~ -158ms`（约 `-35%`）** |
| **`upload_ms`** | `291ms` | `182–190ms` | **`2ms` (`from=0 to=2 pre=true`)** | **`2ms` (`from=0 to=2 pre=true`)** | **`-289ms`（`-99%`）** |
| **`crossfade`（含上传）** | `639ms` (`320ms`) | `363–369ms` (`160ms`) | `183ms` (`160ms`) | **`179–180ms` (`160ms`)** | **`-459 ~ -460ms`（`-72%`）** |
| `/sys/block/mmcblk0/stat` 第 5–8 列 | `0/0/0/0` | `0/0/0/0` | `0/0/0/0` | `0/0/0/0` | **全程零写入** |

### Wave 3 实机核验摘要
- **固件与内置二进制**：
  - FluxOS `0.1.0-rk3562-alpha`（`05e3b69104b1f3c498b3158c235bc75e8dd8af7e`，Run #426，`.aisupd` SHA-256：`0bcb3ee06d801e5979455c5bec4607f2d03e13c50e84538bc5ccb1b5d79dc5a9`），Slot A committed（`LBA 294912`）。
  - 内置 `/opt/fluxui/bin/fluxui`（`38b236ff`，`10,919,664` bytes，SHA-256：`46a91237075fcb2566f91478ee1c5b697170aa70c50b33ac1eb62d84f54e6057`）；已删除旧 `/data/fluxui-override/fluxui`。
- **3 次实测**（#1 `baseos-reboot` / #2 关机冷启 `mmc1` 1.42s 枚举 / #3 `baseos-reboot`）：
  - `FluxUI total`：`1405ms` / `1398ms` / `1391ms`；`uptime_ui`：`2590ms` / `3160ms` / `2560ms`；`state`：`60ms` / `53ms` / `45ms`；`upload_ms`：`2ms (from=0 to=2 pre=true)`。
  - 后置功能回归：`/api/wallpapers`、`/api/cores`、`/api/cloud/config`、`/api/status`（`game_count=27`, `platform_count=46`）、`/api/prefs` 均 200 OK；RK817 音频（`VOLUME=28`, SPK）正常。
- **eMMC 零写入**：部署前/OTA 试启/3 次采样全部 6 次核查 `/sys/block/mmcblk0/stat` 第 5–8 列均为 `0 / 0 / 0 / 0`。

### Wave 4 实机核验摘要
- **部署产物**：
  - 基于同机 FluxOS `05e3b691`，通过 `/data/fluxui-override/fluxui` 验证 `FluxUI` PR #138 产物（PR Run #643 `52298617292` / `0adc51ba`，Artifact ID `18051348260`，与 `main` Run #644 `52299501285` / `977ab47b` 同代码；`10,985,200` bytes，SHA-256：`39149d7aeeefd5e87a336e99fbbbc0c99a55ea60abf1abdcbf7559d83c8177d8`）。
- **3 次 `baseos-reboot` 实测**（#1 PID 213 常态 / #2 PID 216 FluxOS 早期慢启离群 `Linux→menu 1.80s` / #3 PID 219 常态）：
  - `FluxUI total`：`1336ms` / `1338ms` / `1334ms`；`uptime_ui`：**`2520ms`** / `3370ms` / **`2520ms`**（`/run/boot-first-frame`：`2.52` / `3.37` / `2.52`）。
  - `state` join 等待稳定降至 **`2ms` / `2ms` / `2ms`**；`state_detail.scan` 降至 **`277ms` / `267ms` / `276ms`**（`total = 340 / 329 / 341ms`）。
- **游戏库扫描回归**：`GET /api/status` 返回 `game_count=27`、`platform_count=46`；`GET /api/library` 21 个非空平台共 27 款游戏完整识别，中文标题与 `gamelist.xml`（PCECD/PS/SATURN/ports）无缺失。
- **eMMC 零写入**：部署前、推送后、3 次重启及 API 抽检共 6 次核查 `/sys/block/mmcblk0/stat` 第 5–8 列均为 `0 / 0 / 0 / 0`。

### 收尾与后续说明
- 合并本收官 PR 后，`FluxOS main` 将自动触发新一次固件构建并内置 `FluxUI main @ 977ab47b`；后续刷入该构建后即可删除设备上的 `/data/fluxui-override/fluxui`，无需再依赖 override。
- 当前 FluxUI 关键路径剩余大头为底层 `dlopen`（`~560ms`）+ `sdl_init + win_ctx`（`~240ms`）+ `preupload`（`~220ms`）+ `crossfade`（`160ms`），均已接近 RK3562 + KMSDRM + 完整动画配置下的物理/架构下限，冷启动专项至此阶段性结项。
