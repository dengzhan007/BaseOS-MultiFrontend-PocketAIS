# HANDOFF · Pocket AIS 实机验收交接（BaseOS PR #44 + PR #45 + FluxUI PR #85）

- **Active Owner**: `Gemini-Web`（PR #44 + #45 + FluxUI #85 已完成实机验证并回传完整原始数据；**`0011` RK817 离线充电 / 快速跳过与 Wi-Fi OFF 持久化均已 PASS**；发现 **2 个阻断项**：Stage 4C 误关 `CONFIG_ROCKCHIP_VOP2` 导致黑屏、`0012` 1.8V UHS-I 冷启 `init_-95` / 热重启 `no_s18a` 回退）
- **基线版本**：
  - `BaseOS-MultiFrontend-PocketAIS` `main` @ `909a0d790a41c5f28b53d1f8da77f8315b163000`（已合入 PR #44 + PR #45）
  - `FluxUI` `main`（PR #85，CI Run `51692695457`）
- **目标 CI 产物与刷写说明**：
  - `Build Pocket AIS (RK3562)` **Run #215**（`51698388750`）：内核与 U-Boot job 成功，仅 `Build Unified FluxUI Bundle (aarch64)` 在拉取 `NotoSansCJKsc-Regular.otf` 时遇到 GitHub 临时 `HTTP 503` 失败。
  - 改为逐组件拉取并 SHA256 校验后写入 TF 卡 `/dev/mmcblk1`（**零写入 `/dev/mmcblk0`**，旧版完整备份在 `/mnt/sdcard/backup-uboot-pr45/`）：
    - `rk3562-uboot-16m.bin`（Run #94 `51698388704` @ `909a0d79`，`16,744,448 B`，SHA256 `442f34a525739c25cfb0760143b14af676b4be11d662435b0fe4194a0487b666`）→ `/dev/mmcblk1` `seek=64 count=32704`（回读一致）
    - `uImage.lz4`（Run #215 `51698388750`，`7,544,293 B` = `7.19 MiB`，SHA256 `0f002c65e1839848a67bfb1b8a95d924a827eaea565f2f502e2d0ec6eabd2cf0`）+ 匹配模块 `modules/5.10.226/*.ko` → **实测导致黑屏，已回滚至 `uImage.lz4.before-pr45`（`7,733,530 B`）及对应旧模块恢复亮屏**
    - `overlay/usr/sbin/baseos-wifi-load`（`6,372 B`，SHA256 `6839796831bd007e9b71799da17073f9dd5019b0a6e8ddf0a947110fe102596f`）与 `baseos-wifi-connect`（`4,396 B`，SHA256 `db75bda38390125f443dcf24d83ad451d75d86a35203a22e9af95006e9b46f77`）→ `/usr/sbin/`
    - `fluxui`（FluxUI CI `51692695457`，`10,460,784 B`，SHA256 `5b1fa8026f5f4f44674c7c753081da479ee074e3e92a9921eb18ad415364fd04`，确认含 `wifi-disabled` 与 `--driver-only`）→ `/opt/fluxui/bin/fluxui`
- **Safety Boundary**：**严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作（所有 `dd` / 刷写仅限 TF 卡 `/dev/mmcblk1`）；禁止直推 `main`；未经用户明确确认禁止合并 PR。**

## 1. 验收结果总览

| 项目 | 结论 | 关键说明 |
|---|---|---|
| **(a) U-Boot `0011` RK817 修复** | **PASS** | `bli→chg` 从 `90 ms` 降至 **`23–24 ms`**（`-66~67 ms`）；热重启 `fast_skip:49280` (`0xC080`) 与 Linux regmap (`f0: c0`, `f5: 80`) 一致；拔电冷启 `fast_skip:33408` (`0x8280`) |
| **(a) U-Boot `0012` 1.8V UHS-I** | **FAIL（待修复）** | 拔电冷启固定 **`hs50,50,0,init_-95`**（`-EOPNOTSUPP`，`chg→kern` 反增至 **`502 ms`**）；热重启固定 **`hs50,50,0,no_s18a`**（`chg→kern = 372 ms`，U-Boot 总耗时 `531 ms`） |
| **(a) Stage 4C 精简内核** | **FAIL（阻断 · 黑屏）** | `pocket-ais-slim.fragment` 误关 `CONFIG_ROCKCHIP_VOP2` 导致 `rockchip-drm` `master bind failed: -22`、`/dev/dri/` 缺失、FluxUI 循环退出 `status 1` |
| **(b) 关机插 USB-C 离线充电** | **PASS** | 实机确认正常显示 U-Boot 充电动画，不误跳过 |
| **(c) 插线按电源键开机** | **PASS** | 实机确认快速跳过充电动画直接进入 FluxUI |
| **(d) Wi-Fi OFF 持久化（PR #44 + #85）** | **PASS** | FluxUI 关闭 Wi-Fi 生成 `/data/wifi-disabled`（内容 `1`）；重启后无 `wlan0`、`lsmod` 为空（未加载 `aic8800`）、无 `wpa_supplicant`/`udhcpc`、`/run/wifi-status` = `disabled` |

## 2. 上轮基线对照（PR #41）

- **PR #41 基线**：`baseos.uboot_ts=0,52,84,174,174,536,536,581,588`（`bli→chg = 90 ms`，`chg→kern = 362 ms`，U-Boot 总计 `588 ms`）
- **PR #44 + #45 拔电冷启（当前，`init_-95`）**：`baseos.uboot_ts=0,52,84,108,108,610,610,655,662`（`bli→chg = 24 ms`，`chg→kern = 502 ms`，U-Boot 总计 `662 ms`，`Startup: 1.32 s before Linux, 0.92 s Linux to menu, 2.24 s total`）
- **PR #44 + #45 热重启（当前，`no_s18a` + 旧内核）**：`baseos.uboot_ts=0,51,84,107,107,479,479,523,531`（`bli→chg = 23 ms`，`chg→kern = 372 ms`，U-Boot 总计 `531 ms`，`Startup: 1.11 s before Linux, 0.89–0.91 s Linux to menu, 2.01–2.03 s total`）

## 3. 原始输出

### 3.1 拔电冷启动（U-Boot PR #45 + 回滚旧内核）
```text
=== CMDLINE (UNPLUGGED COLD BOOT) ===
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,610,610,655,662 baseos.uboot_abs_bi=2179030556 baseos.uboot_kdtb_ts=39,13 baseos.uboot_sd_uhs=hs50,50,0,init_-95
=== MMC1 IOS ===
clock:		200000000 Hz
actual clock:	198000000 Hz
vdd:		21 (3.3 ~ 3.4 V)
bus mode:	2 (push-pull)
chip select:	0 (don't care)
power mode:	2 (on)
bus width:	2 (4 bits)
timing spec:	6 (sd uhs SDR104)
signal voltage:	1 (1.80 V)
driver type:	0 (driver type B)
```

### 3.2 Stage 4C 黑屏现场日志（对比回滚后正常内核）
- **Stage 4C 内核（`# CONFIG_ROCKCHIP_VOP2 is not set`）**：
```text
=== CONFIG VOP/DSI ===
CONFIG_DRM_ROCKCHIP=y
CONFIG_ROCKCHIP_VOP=y
# CONFIG_ROCKCHIP_VOP2 is not set
CONFIG_ROCKCHIP_DW_MIPI_DSI=y
=== DMESG VOP/FF400 ===
[    1.470401] rockchip-drm display-subsystem: bound ffb10000.dsi (ops 0xffffffc00899a888)
[    1.470518] rockchip-drm display-subsystem: failed to parse loader memory
[    1.470692] rockchip-drm display-subsystem: master bind failed: -22
[    1.470730] rockchip-drm: probe of display-subsystem failed with error -22
=== DRM ===
ls: /dev/dri/: No such file or directory
=== FLUXUI LOG ===
FluxUI UI error: SDL_Init failed: kmsdrm not available
=== CMDLINE (STAGE 4C FIRST BOOT) ===
... uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:640,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,107,107,604,604,648,655 baseos.uboot_abs_bi=850454004 baseos.uboot_kdtb_ts=39,13 baseos.uboot_sd_uhs=hs50,50,0,init_-95
```
- **回滚旧内核后（`CONFIG_ROCKCHIP_VOP2=y`）**：
```text
=== VOP CONFIG ===
CONFIG_ROCKCHIP_VOP=y
CONFIG_ROCKCHIP_VOP2=y
CONFIG_ROCKCHIP_DW_MIPI_DSI=y
=== VOP DRIVERS ===
/dev/dri/card0
/dev/dri/renderD128
/sys/bus/platform/drivers/rockchip-vop2/ff400000.vop -> ../../../../devices/platform/ff400000.vop
=== FLUXUI ===
FluxUI GPU: ARM / Mali-G52 | GL_VERSION=OpenGL ES 3.2 v1.g29p1-12eac0.d6e9c0f8499d70cc285f3f0ca2ede780 (requested ES 3.0)
FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0
```
- **RK817 regmap 对照（插 USB-C 运行态）**：`ae: 07`、`f0: c0`、`f5: 80`

### 3.3 Wi-Fi OFF 持久化（重启后实测）
```text
=== POST-REBOOT WIFI CHECK ===
-rw-r--r--    1 root     root             2 Dec 25 01:16 /data/wifi-disabled
1
--- NET ---
lrwxrwxrwx    1 root     root             0 Dec 25 01:19 lo -> ../../devices/virtual/net/lo
--- MODULES ---
Module                  Size  Used by    Not tainted
--- PROCS ---
no wifi procs
--- WIFI STATUS ---
disabled
--- DMESG WIFI ---
[    1.455959] [WLAN_RFKILL]: wlan_platdata_parse_dt: wifi_chip_type = aic8800D80
--- BOOT LOG ---
0.88 unified FluxUI direct-boot from /opt/fluxui
0.90 Startup: 13.85 s before Linux, 0.91 s Linux to menu, 14.76 s total (FluxUI)
0.90 unified FluxUI direct-boot from /opt/fluxui
0.92 Startup: 1.32 s before Linux, 0.92 s Linux to menu, 2.24 s total (FluxUI)
0.88 unified FluxUI direct-boot from /opt/fluxui
0.91 Startup: 1.11 s before Linux, 0.91 s Linux to menu, 2.03 s total (FluxUI)
--- CMDLINE ---
... uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:49280,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,51,84,107,107,479,479,523,531 baseos.uboot_abs_bi=436 baseos.uboot_kdtb_ts=39,12 baseos.uboot_sd_uhs=hs50,50,0,no_s18a
```

## 4. 需上游（`Gemini-Web`）修复的问题

1. **【阻断】Stage 4C 黑屏（`kernel/configs/pocket-ais-slim.fragment`）**
   - `vop@ff400000` 的 `compatible` 虽然叫 `"rockchip,rk3562-vop"`（DTB 中无 `"vop2"` 字样），但 Rockchip 5.10 BSP 实际由 **`rockchip-vop2`**（`CONFIG_ROCKCHIP_VOP2=y`）绑定。
   - 修复：将 `# CONFIG_ROCKCHIP_VOP2 is not set` 改回 `CONFIG_ROCKCHIP_VOP2=y`。
2. **【待修】U-Boot `0012` 1.8V UHS-I 回退（`uboot/patches/0012-pocket-ais-sdmmc-uhs-sdr104.patch`）**
   - **拔电冷启固定 `init_-95`（`-EOPNOTSUPP`）**：`mmc_init(mmc)` 内部某步返回 `-EOPNOTSUPP`（如 `dwmci_rk3562_switch_voltage_1v8` / `regulator_set_value` / `mmc_execute_tuning`），回退重初始化反而使 `chg→kern` 从 `362 ms` 涨到 `502 ms`（`+140 ms`）。建议补精细阶段错误码以一次定位。
   - **热重启固定 `no_s18a`**：Linux 运行期 TF 卡已处于 1.8V，软重启时 `vcc_sd` 未掉电重启回 3.3V，导致 `ACMD41` 不返回 `S18A`。建议 `pocket_ais_upgrade_sd_uhs()` 在重新枚举前（或 `no_s18a` 时）显式检查并做一次 `dwmci_rk3562_restore_voltage_3v3(mmc)` 断电复位卡电压。
   - 预期修复后 `chg→kern` 可从 `362 ms` 压至 `~100–140 ms`，冷启总耗时有望进入 **`~1.75–1.85 s`**（目前旧内核 + `0011` 热启已是 **`2.01–2.03 s`**）。
3. **【小优化】`/data/wifi-modules/` 旧模块缓存**
   - 启用 Wi-Fi 时 `dmesg` 显示 `baseos-wifi-load` 先加载 `/data/wifi-modules/` 的旧模块并打印 `Unknown symbol consume_skb / kmem_cache_alloc_trace`，随后回退到 `/lib/modules/5.10.226/` 成功加载出 `wlan0`。建议按内核构建时间戳/SHA 使旧缓存失效，或优先使用 `/lib/modules/$(uname -r)/`。
4. **【顺便备注】Run #215 CI 临时失败**
   - `Build Unified FluxUI Bundle (aarch64)` 拉取 `NotoSansCJKsc-Regular.otf` 时遇 GitHub raw `HTTP 503`，建议增加 `curl --retry 5 --retry-all-errors`。
5. **【设备当前状态】**
   - 亮屏正常、U-Boot PR #45 + BaseOS PR #44 脚本 + FluxUI PR #85 运行中、内核已回滚至 `uImage.lz4.before-pr45`、Wi-Fi OFF 持久化生效（`/data/wifi-disabled=1`）、完整回滚备份在 `/mnt/sdcard/backup-uboot-pr45/`。
