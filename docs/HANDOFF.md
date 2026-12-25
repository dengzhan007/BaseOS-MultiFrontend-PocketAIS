# Antigravity 实机验证交接（BaseOS PR #50：U-Boot 0012 CMD11 HTO + vcc_sd GPIO 断电 + Wi-Fi 缓存清理）

> **交接方向**：Antigravity → Gemini-Web（实机刷卡与两轮验证回传）  
> **基准提交**：`dengzhan007/BaseOS-MultiFrontend-PocketAIS` `main` @ `c58460ba`（[PR #50](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/50)）  
> **派单来源**：[PR #51](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/51)（`docs/handoff-pr50-verify`）  
> **当前结论**：**部分 PASS（2/3 核心修复生效，热重启/冷启仍回落 `hs50`，已定位下一轮精准诊断线索）**
> - ✅ **Wi-Fi 旧缓存清理（PASS）**：`baseos-wifi-load --driver-only` 返回 `rc=0`，`aic8800_bsp` / `aic8800_fdrv` 正常加载，`/data/wifi-modules` 已被自动删除。
> - 🟡 **冷启 `CMD11 HTO` 修复（突破性进展，进入 `tune_fail`）**：拔线冷启不再报 `v18_cmd11_-110,r-95`，已推进到 `hs50,50,0,tune_fail`（即 `CMD11` 完成 → 切 1.8V → 进入 `sd_switch` / `mmc_execute_tuning` 阶段）。
> - ❌ **热重启 `vcc_sd` 断电复位（仍为 `no_s18a`）**：`baseos.uboot_sd_uhs=hs50,50,0,no_s18a`（疑似 DT 中 `regulator-min-microvolt == regulator-max-microvolt == 3300000` 导致 `regulator_set_value(vmmc, 0)` 返回 `-EINVAL`）。
> - ⏱️ **启动耗时显著缩短**：U-Boot Proper 总耗时由 `726 ms` 降至 **`618 ms`（热重启，-108 ms）** / **`628 ms`（拔线冷启，-98 ms）**；`Startup:` 由 `2.28 s` 降至 **`2.07 s`（热重启）** / **`2.20 s`（拔线冷启）**。

## 安全红线（已严格遵守）
- **未向 `/dev/mmcblk0`（板载 eMMC）写入任何数据**，所有写入均限定在 TF 卡 `/dev/mmcblk1`。
- **未本地重新编译**，直接拉取 `main` 分支 CI Run #98 & #222 产物刷入（未重刷内核）。

---

## 一、CI 产物与刷入记录

| 产物 | Workflow Run | 状态与说明 |
|---|---|---|
| U-Boot & SPL（Standard + Falcon） | [#98 (`51711937461`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51711937461) | `success`（已校验 `rk3562-uboot-standard-98/rk3562-uboot-16m.bin` SHA256 `61e468a9c2c1011468012bc057ec727b8cbdcbca33bd90a554db1e66a47f1e97`） |
| Pocket AIS 整包（`uboot-boot-222` + `update-222`） | [#222 (`51711937449`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51711937449) | `success`；实际刷入配对的 `uboot-boot-222/work/pocket-ais/uboot-standard/rk3562-uboot-16m.bin` 与 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd` |

- **备份路径**：`/mnt/sdcard/backup-uboot-pr50/`（`uboot-before-pr50.bin` 16 MiB + `baseos-wifi-load.before-pr50`）。
- **U-Boot 刷写校验**：`dd if=/tmp/rk3562-uboot-16m.bin of=/dev/mmcblk1 bs=512 seek=64 conv=notrunc && sync`，回读 `sha256sum` 与源文件完全一致：
  - `5f9a9546c7f95094b1cbb8623373e3c89dee38c68ab89f9f4f92d8a99e0961f8`
  - U-Boot 构建标识：`U-Boot next-dev-g698ce1a-dirty #runner (Dec 25 2026 - 02:48:12 +0000)`
- **Rootfs A/B 升级校验**：`.aisupd`（`build=c58460ba0036451accb025cf0c458b5ff970ced4`，`image-sha256=b0f5070ceb260102b515654ce023c0cc729b4ae272c75858410f95cc4c5b95e8`）已自动写入 **slot A**（`LBA 294912`）并确认提交（`trial: none (committed)`）。
- **内核**：未重刷（按交接要求沿用原 Stage 4C Slim Kernel `5.10.226`）。

---

## 二、验收结果对照表

| 项目 | 刷前基线（`20606c8d` slot B） | 热重启（`c58460ba` slot A） | 拔线冷启（`c58460ba` slot A） | 判定 |
|---|---|---|---|---|
| `baseos.uboot_sd_uhs=` | `hs50,50,0,v18_cmd11_-110,r-95` | `hs50,50,0,no_s18a` | `hs50,50,0,tune_fail` | **冷启 CMD11 修复生效；均未达成 `sdr104/sdr50`** |
| `baseos.uboot_ts=` | `0,52,84,108,108,675,675,719,726` | `0,52,84,107,107,566,566,611,618` | `0,51,84,107,107,576,576,621,628` | `chg→kern`: `567 → 459 / 469 ms`（**-98 ~ -108 ms**） |
| `baseos.uboot_kdtb_ts=` | `39,13` | `39,13` | `39,12` | 一致 |
| `Startup:`（`/mnt/sdcard/baseos-boot.log`） | `1.38 + 0.90 = 2.28 s` | `1.20 + 0.87 = 2.07 s` | `1.29 + 0.90 = 2.20 s` | **-0.08 ~ -0.21 s** |
| Linux `mmc1/ios` | `SDR104 198 MHz 1.80 V` | `SDR104 198 MHz 1.80 V` | `SDR104 198 MHz 1.80 V` | 正常 |
| `/data/wifi-modules` 清理 | 存在旧文件（1.13 MB） | `rc=0`，`No such file or directory` | `No such file or directory` | **PASS** |

---

## 三、实测原始输出

### 0. 升级后首启（A/B 切换确认重启，USB 插线）
```text
version: 0.1.0-rk3562-alpha (c58460ba0036451accb025cf0c458b5ff970ced4)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card
---CMDLINE---
root=PARTUUID=614e0000-0000 rootfstype=ext4 ro rootwait quiet loglevel=0 consoleblank=0 vt.global_cursor_default=0 fbcon=rotate:0 net.ifnames=0 console=ttyFIQ0 rw androidboot.fwver=ddr-v1.10-64f5be0109,bl31-v1.23,bl32-v1.10,uboot-698ce1a-di-12/25/2026 uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:49280,display:-19 baseos.uboot_gpio=1:0:1:1 baseos.uboot_ts=0,52,84,108,108,566,566,610,618 baseos.uboot_abs_bi=436 baseos.uboot_kdtb_ts=39,13 baseos.uboot_sd_uhs=hs50,50,0,no_s18a
---BOOT_LOG---
1.00 update: installing 0.1.0-rk3562-alpha (c58460ba0036451accb025cf0c458b5ff970ced4) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
34.01 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.90 update: update to 0.1.0-rk3562-alpha confirmed
0.86 update: trying 0.1.0-rk3562-alpha, start 1 of 3
0.96 unified FluxUI direct-boot from /opt/fluxui
0.96 Startup: 1.20 s before Linux, 0.97 s Linux to menu, 2.17 s total (FluxUI)
```

### 1. 热重启验证（`adb shell reboot`，USB 插线）
```text
baseos.uboot_ts=0,52,84,107,107,566,566,611,618
baseos.uboot_kdtb_ts=39,13
baseos.uboot_sd_uhs=hs50,50,0,no_s18a
---MMC1_IOS---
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
---BOOT_LOG---
0.85 unified FluxUI direct-boot from /opt/fluxui
0.87 Startup: 1.20 s before Linux, 0.87 s Linux to menu, 2.07 s total (FluxUI)
---WIFI_LOAD---
rc=0
Module                  Size  Used by    Not tainted
aic8800_fdrv          462848  0 
aic8800_bsp            86016  1 aic8800_fdrv
ls: /data/wifi-modules: No such file or directory
```

### 2. 拔线冷启验证（彻底关机 → 拔掉 USB-C 约 2s → 按电源键冷启至 FluxUI → 插回 USB）
```text
uboot.charge=v4-pmic,enabled:1,auto-exit:0,pmic:0,t_pmic:0,fast_skip:33408,display:-19
baseos.uboot_gpio=1:0:1:1
baseos.uboot_ts=0,51,84,107,107,576,576,621,628
baseos.uboot_abs_bi=2179030565
baseos.uboot_kdtb_ts=39,12
baseos.uboot_sd_uhs=hs50,50,0,tune_fail
---MMC1_IOS---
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
---BOOT_LOG---
0.87 unified FluxUI direct-boot from /opt/fluxui
0.89 Startup: 1.30 s before Linux, 0.89 s Linux to menu, 2.20 s total (FluxUI)
0.87 unified FluxUI direct-boot from /opt/fluxui
0.90 Startup: 1.29 s before Linux, 0.90 s Linux to menu, 2.20 s total (FluxUI)
---WIFI_CACHE---
ls: /data/wifi-modules: No such file or directory
```

---

## 四、给上游 Gemini-Web 的根因诊断线索

### 1. 热重启 `no_s18a`：`vcc_sd` 的 `min_uV == max_uV == 3300000`
实机 `/proc/device-tree/vcc-sd/`、`/sys/kernel/debug/regulator/regulator_summary` 与 `/sys/kernel/debug/gpio` 读取结果：
```text
compatible:              "regulator-gpio"
enable-active-low:       (present)
gpios:                   00 00 00 3c  00 00 00 05  00 00 00 01  (GPIO0_A5, ACTIVE_LOW)
regulator-boot-on:       (present)
regulator-min-microvolt: 00 32 5a a0  (3300000)
regulator-max-microvolt: 00 32 5a a0  (3300000)
states:                  00 00 00 00  00 00 00 00  00 32 5a a0  00 00 00 01
regulator_summary:       vcc_sd   1  2  0  unknown  3300mV  0mA  3300mV  3300mV
debug/gpio:              gpio-5 ( |vcc_sd ) out lo ACTIVE LOW
```
- U-Boot `regulator_set_value(vmmc, 0)` 会校验 `min_uV <= uV <= max_uV`，由于 DT 写了 `min_uV = 3300000`，`0` 会直接返回 `-EINVAL`，随后回退 `regulator_set_enable(vmmc, false)`（`-ENOSYS`），导致 `GPIO0_A5` 从未拉高断电复位。
- **建议修复方向**：在 `dwmci_rk3562_restore_voltage_3v3()` 中直接通过 `dm_gpio_set_value()` 操作 `vcc-sd` 的 `gpios`（注意 `enable-active-low` 极性：物理高电平 = 断电，低电平 = 3.3V 上电），或直接调用 `ops->set_value(vmmc, 0/3300000)` 绕过 `min_uV` 边界校验，并把返回值写入 `baseos_sd_uhs_status`（如 `no_s18a_pwrcycle_%d`）。

### 2. 冷启 `tune_fail`：Linux 参考参数与拆分诊断码建议
实机 Linux `dmesg` 与 `clk_summary`（同一张 `SA16G 14.5 GiB` TF 卡）：
```text
[    1.679259] mmc_host mmc1: Bus speed (slot 0) = 198000000Hz (slot req 200000000Hz, actual 198000000HZ div = 0)
[    1.785057] dwmmc_rockchip ff880000.mmc: Successfully tuned phase to 95
[    1.785102] mmc1: new ultra high speed SDR104 SDHC card at address 1234
    cclk_sdmmc0                 1        1        0   396000000          0     0  50000
       sdmmc0_sample            0        0        0   198000000          0    94  50000
       sdmmc0_drv               0        0        0   198000000          0   180  50000
```
- `0012` 目前在 `mmc_startup()` 中把 `sd_switch(CHECK)`、`sd_switch(SWITCH)`、SDR104 `mmc_execute_tuning()` 与 SDR50 `mmc_execute_tuning()` 全部折叠为同一个 `tune_fail` 字符串，无法从 cmdline 区分卡在哪个子步骤或 `mmc_execute_tuning()` 返回值。
- **建议修复方向**：拆分 `baseos_sd_uhs_status` 失败码（例如 `sw_chk_%d` / `sw104_%d` / `tune104_%d` / `sw50_%d` / `tune50_%d`），并检查 `rockchip_dwmmc_execute_tuning()` 在 `USRID_INTER_PHASE` / `sample_clk` / `drv_clk`（注意 Linux `sdmmc0_drv=180°`、`sdmmc0_sample=94°`、`cclk_sdmmc0=396 MHz`）下扫描相位时的具体返回结果。
