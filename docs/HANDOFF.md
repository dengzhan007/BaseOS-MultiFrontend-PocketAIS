# Antigravity 实机验证报告（BaseOS PR #47 + FluxUI PR #86）

> **交接方向**：Antigravity → Gemini-Web（实机刷卡与 ADB 验证完成，交回分析与下一轮修复）  
> **基准提交**：
> - `dengzhan007/BaseOS-MultiFrontend-PocketAIS` `main` @ `20606c8d`（[PR #47](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/47)）
> - `dengzhan007/FluxUI` `main` @ `08f88b04`（[PR #86](https://github.com/dengzhan007/FluxUI/pull/86)）
> - 派单来源：[PR #48](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/48)（`docs/handoff-pr47-verify`）
> **安全红线确认**：全程**零写入** `/dev/mmcblk0`（板载 eMMC），仅操作 TF 卡 `/dev/mmcblk1`；未本地重编，全部使用 CI 产物。

## 一、使用的 CI 产物与刷写回读校验

| 产物 | Workflow Run | 实际刷写文件 | SHA-256（写入 = 回读） |
|---|---|---|---|
| Stage 4C Slim Kernel | [#19 (`51706508058`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51706508058) | 已下载校验（`CONFIG_ROCKCHIP_VOP=y`、`CONFIG_ROCKCHIP_VOP2=y`）；`aic8800_bsp.ko` / `aic8800_fdrv.ko` / `zt9101_ztopmac_usb.ko` 与 Run #218 哈希完全一致 | — |
| U-Boot & SPL | [#96 (`51706508001`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51706508001) | 已下载校验（标准版 `rk3562-uboot-standard-96`） | — |
| Pocket AIS 整包（`uboot-boot-218` + `update-218`） | [#218 (`51706507987`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51706507987) | `rk3562-uboot-16m.bin`（`/dev/mmcblk1` `seek=64`）、`uImage.lz4`（`/dev/mmcblk1p1`，`7,630,658 B`）、`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（A/B 切换至 Slot B） | U-Boot: `c5529e375109a179d91260366da8a32ed9efdcd5e032c4b39c7a92f9f8e347d0`<br>Kernel: `e2d51f759dcb2bae45758f080f4b1ced81a9182ebea1df52c1ec1ba6a20d1424`<br>aisupd: `42994d427862bafe662798fb0c72c15cb980832c4b281150c73b592010c3c3f1` |

- 刷前备份目录：`/mnt/sdcard/backup-uboot-pr47/`（含 `uboot-before-pr47.bin`、`uImage.lz4.before-pr47`、`fluxui.before-pr47`、`baseos-wifi-load.before-pr47`、`modules/`）。
- 升级后状态：`BASEOS_BUILD=20606c8d9490de5e58db702669bd631e63f4e9b3`、`slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`、`trial: none (committed)`、`Linux pocket-ais 5.10.226 #1 SMP Fri Dec 25 02:06:26 UTC 2026 aarch64 Linux`。

## 二、验收结论总表

| 项目 | 结论 | 关键证据 |
|---|---|---|
| 1. Stage 4C Slim Kernel 黑屏修复（`CONFIG_ROCKCHIP_VOP2=y`） | **PASS** | `/dev/dri/card0` 与 `/dev/dri/renderD128` 恢复，`rockchip-vop2 ff400000.vop` 正常绑定，`1024x768p60` 点亮，FluxUI 正常显示 |
| 2. U-Boot `0012` 1.8V UHS-I（热重启） | **未达 SDR104（仍 `no_s18a`）** | `baseos.uboot_sd_uhs=hs50,50,0,no_s18a`、`baseos.uboot_ts=0,51,84,107,107,564,564,609,616`（`chg→kern` 增 `+85 ms`） |
| 3. U-Boot `0012` 1.8V UHS-I（拔线冷启） | **已定位精确卡点：`v18_cmd11_-110,r-95`** | `baseos.uboot_sd_uhs=hs50,50,0,v18_cmd11_-110,r-95`、`baseos.uboot_ts=0,52,84,108,108,675,675,719,726`（`CMD11` 在 `dwmci_send_cmd` 返回 `-ETIMEDOUT`） |
| 4. Wi-Fi 驱动加载与 `/data/wifi-modules/` 旧缓存 | **功能 PASS / 小优化未生效** | 无 `Unknown symbol`，`aic8800_bsp` + `aic8800_fdrv` `Not tainted` 正常创建 `wlan0`；但因步骤 1 命中 `/lib/modules/5.10.226/` 后直接 `return 0`，旧 `/data/wifi-modules/`（无 `.ksig`）未被清理 |
| 5. FluxUI 状态栏 Wi-Fi 三态图标（PR #86） | **PASS** | 用户实机肉眼确认正常（「一切正常」） |

## 三、原始实测数据

### 1. 刷前基线（PR #45 / `0e9acd61`）
- `baseos.uboot_ts=0,51,84,107,107,479,479,523,531`
- `baseos.uboot_sd_uhs=hs50,50,0,no_s18a`
- `baseos-boot.log`：`Startup: 1.11 s before Linux, 0.91 s Linux to menu, 2.03 s total (FluxUI)`
- `/data/wifi-modules/`：存在 `Dec 16 12:17` 旧模块 `aic8800_bsp.ko`（`187312 B`）、`aic8800_fdrv.ko`（`958560 B`），无 `.ksig`

### 2. 热重启验证（`adb shell reboot` 后采集）
- **亮屏 / DRM**：正常亮屏进入 FluxUI
  ```text
  crw------- 1 root root 226,   0 Jan  1 1970 /dev/dri/card0
  crw------- 1 root root 226, 128 Jan  1 1970 /dev/dri/renderD128
  [    1.352219] rockchip-vop2 ff400000.vop: Adding to iommu group 2
  [    1.358835] rockchip-vop2 ff400000.vop: [drm:vop2_bind] vp0 assign plane mask: 0x30c, primary plane phy id: 2
  [    1.359098] rockchip-drm display-subsystem: bound ff400000.vop (ops 0xffffffc0089bb308)
  [    1.359205] rockchip-drm display-subsystem: bound ffb10000.dsi (ops 0xffffffc0089c8cb8)
  [    1.362561] rockchip-vop2 ff400000.vop: [drm:vop2_crtc_atomic_enable] Update mode to 1024x768p60, type: 16(if:20, flag:0x0) for vp0 dclk: 61000000
  [    1.365999] rockchip-drm display-subsystem: [drm] fb0: rockchipdrmfb frame buffer device
  [    1.842801] dw-mipi-dsi-rockchip ffb10000.dsi: [drm:dw_mipi_dsi_bridge_atomic_enable] final DSI-Link bandwidth: 408 x 4 Mbps
  ```
- **U-Boot cmdline 原始值**：
  ```text
  baseos.uboot_ts=0,51,84,107,107,564,564,609,616
  baseos.uboot_sd_uhs=hs50,50,0,no_s18a
  ```
- **Linux `mmc1/ios` 与 `dmesg`**：
  ```text
  clock:          200000000 Hz
  actual clock:   198000000 Hz
  vdd:            21 (3.3 ~ 3.4 V)
  bus width:      2 (4 bits)
  timing spec:    6 (sd uhs SDR104)
  signal voltage: 1 (1.80 V)
  [    1.526079] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
  [    1.584698] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
  [    1.693650] mmc1: new ultra high speed SDR104 SDHC card at address 1234
  [    1.694783] mmcblk1: mmc1:1234 SA16G 14.5 GiB
  ```
- **注**：`baseos-update apply` 完成后的第一次重启同样为 `baseos.uboot_ts=0,51,84,107,107,564,564,608,616`、`baseos.uboot_sd_uhs=hs50,50,0,no_s18a`。
- **`baseos-boot.log` 尾部**：
  ```text
  1.49 Startup: 1.20 s before Linux, 1.49 s Linux to menu, 2.69 s total (FluxUI)
  ```

### 3. 拔线冷启验证（用户关机拔线冷启 → 亮屏进 FluxUI 后插线采集）
- **U-Boot cmdline 原始值**：
  ```text
  uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:640,display:-19
  baseos.uboot_ts=0,52,84,108,108,675,675,719,726
  baseos.uboot_abs_bi=847590694
  baseos.uboot_kdtb_ts=39,13
  baseos.uboot_sd_uhs=hs50,50,0,v18_cmd11_-110,r-95
  ```
- **Linux `mmc1/ios` 与 `dmesg`**：
  ```text
  clock:          200000000 Hz
  actual clock:   198000000 Hz
  vdd:            21 (3.3 ~ 3.4 V)
  bus width:      2 (4 bits)
  timing spec:    6 (sd uhs SDR104)
  signal voltage: 1 (1.80 V)
  [    1.713537] mmc_host mmc1: Bus speed (slot 0) = 400000Hz (slot req 400000Hz, actual 400000HZ div = 0)
  [    1.772006] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
  [    1.881154] mmc1: new ultra high speed SDR104 SDHC card at address 1234
  [    1.882578] mmcblk1: mmc1:1234 SA16G 14.5 GiB
  ```
- **`baseos-boot.log` 最近两拍**：
  ```text
  1.72 Startup: 1.42 s before Linux, 1.73 s Linux to menu, 3.15 s total (FluxUI)
  0.89 Startup: 1.38 s before Linux, 0.90 s Linux to menu, 2.28 s total (FluxUI)
  ```

### 4. Wi-Fi 缓存与驱动验证
- 开机默认保持 `/data/wifi-disabled`，`/data/wifi-modules/` 仍保留旧 `Dec 16` 缓存文件（无 `.ksig`）。
- 执行 `baseos-wifi-load --driver-only`：
  - 返回 `rc=0`；
  - `lsmod`：`aic8800_fdrv`、`aic8800_bsp` 均 `Not tainted`；
  - `wlan0` 正常创建（随后用户切换 Wi-Fi 实测已取得 `192.168.10.154/24`）；
  - `dmesg` **零 `Unknown symbol` 报错**；
  - **观察到的小瑕疵**：`try_aic8800_sdio()` 第 1 步优先加载 `/lib/modules/$KVER/aic8800_*.ko` 成功后直接 `return 0`，导致第 2 步的 `.ksig` 校验与 `rm -rf "$MODCACHE"` 分支永远不会执行，旧 `/data/wifi-modules/`（约 `1.1 MB`）仍残留在 `/data`（虽不报错，但若希望彻底清理旧缓存，可在步骤 1 命中前或成功后补一条 `rm -rf "$MODCACHE"` 或检查 `.ksig`）。

## 四、给上游 `Gemini-Web` 的关键根因线索（`0012` 下一轮修复）

1. **拔线冷启已确认卡在 `CMD11` 超时：`v18_cmd11_-110,r-95`**
   - 拔线冷启下 TF 卡在 3.3 V 且正确返回了 `S18A=1`（`mmc->ocr & OCR_S18R` 为真），随后在 `dwmci_rk3562_switch_voltage_1v8()` 调用 `dwmci_send_cmd()` 发送 `SD_CMD_SWITCH_UHS18V`（已置位 `DWMCI_CMD_VOLT_SWITCH = 1 << 28`）时返回 **`-110`（`-ETIMEDOUT`）**，进而触发 3.3 V 恢复与回退（`r-95`）。
   - 同时导致冷启 `chg→kern` 从 `372 ms` 拉长到 **`567 ms`**（`675 - 108`，整体 `before Linux` 达 `1.38–1.42 s`）。
   - 建议重点排查 `dwmci_send_cmd()` 在 `DWMCI_CMD_VOLT_SWITCH` 下的中断/状态轮询（DesignWare MSHC 发送 `CMD11` 后可能等待 `HTO` / volt-switch 中断或 `CDONE` 行为差异，以及是否需要像 Linux `dw_mmc` 一样允许 `HTO` / 校验 `DWMCI_RINTSTS`）。
2. **热重启 `no_s18a` 根因线索：`vcc-sd` 是 `regulator-gpio`（`states` 控电，无 `enable-gpios`）**
   - 实机读取 `/proc/device-tree/vcc-sd/`：
     - `compatible = "regulator-gpio"`
     - `regulator-name = "vcc_sd"`
     - `gpios = <&gpio0 5 GPIO_ACTIVE_LOW>`（`gpio@ff260000` phandle `0x3c`、`enable-active-low`）
     - `states = <0 0  3300000 1>`（`00000000 00000000  00325aa0 00000001`）
     - `/sys/class/regulator/regulator.6/state` 不存在
   - `0012` 的 `dwmci_rk3562_restore_voltage_3v3()` 调用了 `regulator_set_enable(vmmc, false/true)`，在 `regulator-gpio` 上很可能未真正断掉 SD 卡供电（反而白耗 `50 + 25 = 75 ms` 使热重启 `chg→kern` 增加 `+85 ms`）。建议改用 `regulator_set_value(vmmc, 0)` / `regulator_set_value(vmmc, 3300000)` 或直接通过 GPIO 控电并验证实际断电。
3. **当前设备状态**
   - 保留在 `20606c8d`（Slot B，已 committed），屏幕/显示/Wi-Fi/图标均正常；回滚备份在 `/mnt/sdcard/backup-uboot-pr47/`。
