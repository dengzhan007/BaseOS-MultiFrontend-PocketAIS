# HANDOFF · Pocket AIS 实机验收交接（BaseOS PR #56：U-Boot UHS-I SDR104 调相）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成真机仅刷写新版 U-Boot 与 3 次冷启 + 2 次热重启验收并回填结果；**严禁直推 `main`、严禁自行合并 PR**）
- **已合入 `main` 的改动与目标产物**：
  - **BaseOS PR #56**（已合入 `main` @ `52e06943bbd4c977e42f4ff6c1ca740acd2d01dc`）：
    - 在 `rockchip_dwmmc_execute_tuning()` 中为 RK3562 U-Boot Proper 增加 `priv->sample_clk` 延迟绑定（`clk_get_by_name("ciu-sample")` → `clk_get_by_index(3)` → 直接复用已绑定的 `&cru` 设备 `priv->clk.dev` + `SCLK_SDMMC0_SAMPLE` ID `148`），彻底解决 PR #55 定位的 `t104_-19_50_-19`（`-ENODEV`）问题，打通 `rk3562_clk_set_phase()` → `&cru->sdmmc0_con[1]` 相位扫描。
  - **目标 CI 产物（仅需 U-Boot，rootfs / FluxUI / 内核与 Run #227 一致无需重刷 `.aisupd`）**：
    - `Build Pocket AIS (RK3562)` **Run #231**（`51730158026`，`baseos-pocket-ais-uboot-boot-231` 中的 `rk3562-uboot-16m.bin`）— 已 `completed / success`
    - 或更快完成的独立 U-Boot 构建：`Build RK3562 U-Boot & SPL (Standard + Falcon)` **Run #102**（`51730158114`，`rk3562-uboot-standard-102` 中的 `rk3562-uboot-16m.bin`）— **本次实机部署使用此产物**
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作（所有 `dd` / 刷写仅限 TF 卡 `/dev/mmcblk1`）**。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR**。

## 1. 部署步骤（仅更新 TF 卡前 16 MiB U-Boot）

1. 确认目标设备为 TF 卡 **`/dev/mmcblk1`**（绝非 `/dev/mmcblk0`）。
2. 从 Run #102（`51730158114`）或 Run #231（`51730158026`）下载 `rk3562-uboot-16m.bin`，写入 `/dev/mmcblk1` 扇区 `64..32767`（`seek=64 count=32704`），回读校验 SHA256 一致后执行 `sync`。

## 2. 核心验收清单

### 2.1 冷启动 UHS-I SDR104 调相与提速（必测 · 核心目标）
- [x] **拔线干净冷启 3 次**（彻底关机 → 拔线 → 按电源键冷启至 FluxUI 主界面）：
  - 每次开机后采集 `/proc/cmdline`、`/run/boot-clock-handoff` 与 `dmesg`（注：当前系统未生成 `/tmp/baseos-boot.log`）。
  - **验收标准**：
    - `baseos.uboot_sd_uhs` 预期变为 **`sdr104,198,<tune_ms>`**（或 `sdr50,99,<tune_ms>`）→ **已达成 `sdr104,198,4`（3/3）**。
    - 重点关注 `chg → kern` 耗时与整机 `Startup` 是否突破 **`< 2.00 s`** → **已达成：`chg→kern = 146 ms`（3/3），`Startup` 达 `1.880 s` / `1.882 s`**。

### 2.2 热重启 UHS-I SDR104 稳定性（必测）
- [x] **热重启 2 次**（`adb shell reboot`）：
  - 确认仍无 `no_s18a`，并记录 `baseos.uboot_sd_uhs`、`baseos.uboot_ts` 及 `Startup` 耗时。

### 2.3 基本启动与内核加载稳定性（必测）
- [x] 确认 SDR104 读内核无 CRC/解压错误，系统正常进入 FluxUI，Wi-Fi / 音频 / 手柄无回归。

## 3. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - 使用 Run / `rk3562-uboot-16m.bin` SHA256（写入回读一致）：**Run #102**（`51730158114`，`rk3562-uboot-standard-102`），`16,744,448` 字节（`32704 × 512`），`dd ... bs=512 seek=64 count=32704 conv=notrunc && sync` + `drop_caches` 后回读 SHA256 均为 **`bb03778b69255ffdfc8677c524df67575b65965f7782ed5b242286eed825ca53`**（原扇区 `64..32767` 已本地只读备份，SHA256：`a329a26493f00d7a322fafb4901a68d20c7f96769424611883eb42780dc5cbbd`）。已核对 `build-pocket-ais.yml` 使用 `./uboot/build-uboot.sh standard`；Run #231（`51730158026`）亦已完成（`success`）。
  - 刷写前基线（HS50）：`baseos.uboot_sd_uhs=hs50,50,0,t104_-19_50_-19` | `baseos.uboot_ts=0,51,84,107,107,796,796,840,847`（`chg→kern=689 ms`，U-Boot 总耗时 `847 ms`）
  - 确认零写入 `/dev/mmcblk0`：[x] 是（`mmcblk1p1` 起始扇区仍为 `32768`，`/tmp/rk3562-uboot-16m.bin` 已清理）
- **2.1 拔线冷启 3 次结果**：[x] SDR104 PASS / [ ] SDR50 PASS / [ ] 回退 HS50
  1. 第 1 次：`baseos.uboot_sd_uhs=sdr104,198,4` | `baseos.uboot_ts=0,52,84,245,245,391,391,435,442`（`ts[2]→ts[3]=161 ms`, `chg→kern=146 ms`, total=`442 ms`）| `uboot_kdtb_ts=39,13` | `uboot_abs_bi=847590705` | `Startup=2.017 s`（`/run/boot-clock-handoff`: `0.90 1.110 0.907 2.017`）
  2. 第 2 次：`baseos.uboot_sd_uhs=sdr104,198,4` | `baseos.uboot_ts=0,52,84,108,108,254,254,298,305`（`ts[2]→ts[3]=24 ms`, `chg→kern=146 ms`, total=`305 ms`）| `uboot_kdtb_ts=39,13` | `uboot_abs_bi=3573463276` | `Startup=1.882 s`（`/run/boot-clock-handoff`: `0.91 0.967 0.915 1.882`）
  3. 第 3 次：`baseos.uboot_sd_uhs=sdr104,198,4` | `baseos.uboot_ts=0,52,84,108,108,254,254,298,306`（`ts[2]→ts[3]=24 ms`, `chg→kern=146 ms`, total=`306 ms`）| `uboot_kdtb_ts=39,13` | `uboot_abs_bi=1947102324` | `Startup=1.880 s`（`/run/boot-clock-handoff`: `0.91 0.965 0.915 1.880`）
  - 3 次拔线冷启中位数：`sdr104,198,4` | `chg→kern=146 ms`（较刷前 `689 ms` **−543 ms**，较历史 HS50 基线 `~353–368 ms` **−207～−222 ms**）| U-Boot Proper 总耗时 **`306 ms`**（较刷前 `847 ms` **−541 ms**）| **`Startup=1.882 s`**（**突破 `< 2.00 s`**，2/3 次低于 2.00 s）。
- **2.2 热重启 2 次结果**：[x] PASS（无 `no_s18a`，SDR104 均成功；附性能观察项供上游跟进）
  1. 第 1 次：`baseos.uboot_sd_uhs=sdr104,198,1004` | `baseos.uboot_ts=0,52,84,108,108,1423,1423,1468,1475`（`chg→kern=1315 ms`, total=`1475 ms`）| `uboot_kdtb_ts=39,13` | `uboot_abs_bi=436` | `fast_skip:49280` | `Startup=2.979 s`（`/run/boot-clock-handoff`: `0.92 2.059 0.920 2.979`）
  2. 第 2 次：`baseos.uboot_sd_uhs=sdr104,198,1004` | `baseos.uboot_ts=0,52,84,108,108,1423,1423,1468,1475`（`chg→kern=1315 ms`, total=`1475 ms`）| `uboot_kdtb_ts=39,13` | `uboot_abs_bi=436` | `fast_skip:49280` | `Startup=2.960 s`（`/run/boot-clock-handoff`: `0.90 2.059 0.901 2.960`）
- **2.3 基本稳定性与问题摘要**：
  - 全部 5 次启动内核均正常识别 `mmc1: new ultra high speed SDR104 SDHC card at address 1234`，无 CRC / timeout / 解压错误。
  - `FluxUI GLES3 ready: 1024x768, evdev=3`（`rk3562-joystick`、`rk805 pwrkey`、`adc-keys`、`headset-keys`、`rockchip-rk817 Headset` 均在），音频 `rockchip-rk817` 正常，FTP:21 / SMB:445 已启动，Wi-Fi 按持久化开关保持 `disabled`（无异常）。
  - **待上游 `Gemini-Web` 关注的两个观察项**：
    1. **热重启稳定多出 `+1000 ms` 调相耗时**：冷启 3 次 `<tune_ms>` 均为 `4`，而热重启 2 次 `<tune_ms>` 均精确变为 **`1004`**（`chg→kern` 从 `146 ms` 升至 `1315 ms`，`Startup` 升至 `~2.97 s`；同时 `uboot.charge` 中 `fast_skip` 从 `33408` 变为 `49280`）。
    2. **`baseos.uboot_abs_bi` 数值异常**：冷启为大整数跳变（`847590705` / `3573463276` / `1947102324`），热重启为 `436`。
    3. **冷启 #1 的 `ts[2]→ts[3]` 偶发 `161 ms`**（冷启 #2/#3 及热重启均为 `24 ms`），后续可观察是否复现。
    4. `/tmp/baseos-boot.log` 在当前系统不存在，本次改由 `/run/boot-clock-handoff` 与 `dmesg` 采集。
