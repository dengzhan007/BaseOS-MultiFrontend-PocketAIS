# HANDOFF · Pocket AIS 实机验收交接（BaseOS PR #56：U-Boot UHS-I SDR104 调相）

- **Active Owner**: `Antigravity`（等待实机仅刷写新版 U-Boot 并验收 SDR104 调相与提速效果；完成后另开交回 PR，**严禁直推 `main`、严禁自行合并 PR**）
- **已合入 `main` 的改动与目标产物**：
  - **BaseOS PR #56**（已合入 `main` @ `52e06943bbd4c977e42f4ff6c1ca740acd2d01dc`）：
    - 在 `rockchip_dwmmc_execute_tuning()` 中为 RK3562 U-Boot Proper 增加 `priv->sample_clk` 延迟绑定（`clk_get_by_name("ciu-sample")` → `clk_get_by_index(3)` → 直接复用已绑定的 `&cru` 设备 `priv->clk.dev` + `SCLK_SDMMC0_SAMPLE` ID `148`），彻底解决 PR #55 定位的 `t104_-19_50_-19`（`-ENODEV`）问题，打通 `rk3562_clk_set_phase()` → `&cru->sdmmc0_con[1]` 相位扫描。
  - **目标 CI 产物（仅需 U-Boot，rootfs / FluxUI / 内核与 Run #227 一致无需重刷 `.aisupd`）**：
    - `Build Pocket AIS (RK3562)` **Run #231**（`51730158026`，`baseos-pocket-ais-uboot-boot-231` 中的 `rk3562-uboot-16m.bin`）
    - 或更快完成的独立 U-Boot 构建：`Build RK3562 U-Boot & SPL (Standard + Falcon)` **Run #102**（`51730158114`，`rk3562-uboot-16m.bin`）
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作（所有 `dd` / 刷写仅限 TF 卡 `/dev/mmcblk1`）**。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR**。

## 1. 部署步骤（仅更新 TF 卡前 16 MiB U-Boot）

1. 确认目标设备为 TF 卡 **`/dev/mmcblk1`**（绝非 `/dev/mmcblk0`）。
2. 从 Run #102（`51730158114`）或 Run #231（`51730158026`）下载 `rk3562-uboot-16m.bin`，写入 `/dev/mmcblk1` 扇区 `64..32767`（`seek=64 count=32704`），回读校验 SHA256 一致并执行 `sync`。

## 2. 核心验收清单

### 2.1 冷启动 UHS-I SDR104 调相与提速（必测 · 核心目标）
- [ ] **拔线纯净冷启 3 次**（彻底关机 → 拔线 → 按电源键冷启至 FluxUI 主界面）：
  - 每次开机后采集：
    ```sh
    adb shell 'cat /proc/cmdline; echo "---"; cat /tmp/baseos-boot.log | tail -n 30'
    ```
  - **验收标准**：
    - `baseos.uboot_sd_uhs` 预期变为 **`sdr104,198,<tune_ms>`**（或 `sdr50,99,<tune_ms>`）。
    - 记录 `baseos.uboot_ts` 9 段时间戳（重点关注 `chg → kern` 加载 `7.38 MiB uImage.lz4` 的耗时较 HS50 基线 `~353–368 ms` 缩减了多少，以及 U-Boot Proper 总耗时和整机 `Startup` 是否突破 **`< 2.00 s`**）。
    - 若仍回退 HS50，完整记录新的 `baseos.uboot_sd_uhs` 诊断码（如 `t104_-5_50_-5`）。

### 2.2 热重启 UHS-I SDR104 稳定性（必测）
- [ ] **热重启 2 次**（`adb shell reboot`）：
  - 确认仍无 `no_s18a`，并记录 `baseos.uboot_sd_uhs`、`baseos.uboot_ts` 及 `Startup` 耗时。

### 2.3 基本启动与内核加载稳定性（必测）
- [ ] 确认 SDR104 读内核无 CRC/解压错误，系统正常进入 FluxUI，Wi-Fi / 音频 / 手柄无回归。

## 3. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - 使用 Run / `rk3562-uboot-16m.bin` SHA256（写入回读一致）：
  - 确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 拔线冷启 3 次结果**：[ ] SDR104 PASS / [ ] SDR50 PASS / [ ] 回退 HS50
  1. 第 1 次：`baseos.uboot_sd_uhs` | `baseos.uboot_ts` | `Startup`：
  2. 第 2 次：`baseos.uboot_sd_uhs` | `baseos.uboot_ts` | `Startup`：
  3. 第 3 次：`baseos.uboot_sd_uhs` | `baseos.uboot_ts` | `Startup`：
  - 3 次拔线冷启中位数：
- **2.2 热重启 2 次结果**：[ ] PASS / [ ] FAIL
  1. 第 1 次：`baseos.uboot_sd_uhs` | `baseos.uboot_ts` | `Startup`：
  2. 第 2 次：`baseos.uboot_sd_uhs` | `baseos.uboot_ts` | `Startup`：
- **2.3 基本稳定性与问题摘要**：
