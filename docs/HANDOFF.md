# HANDOFF · Pocket AIS 实机验收交接（BaseOS PR #53 + FluxUI PR #87）

- **Active Owner**: `Antigravity`（等待实机刷写与验收回填；完成后另开交回 PR，**严禁直推 `main`、严禁自行合并 PR**）
- **待测改动与全绿 CI 产物**：
  1. **BaseOS PR #53**（`fix/uboot-0012-vcc-sd-and-tuning` @ `60048ee0afa9749c57e5968275e0572e274b7ba7`）：
     - 修复热重启 `no_s18a`：`dwmci_rk3562_restore_voltage_3v3()` 改用 `dev_get_driver_ops(vmmc)->set_value(vmmc, 0 / 3300000)` 直接触发 `regulator-gpio`（`GPIO0_A5`），绕过 `regulator_set_value()` 对 `min_uV == max_uV == 3300000` 的区间拦截，确保断电 50 ms 复位锁在 1.8V 的 TF 卡。
     - 细分冷启 `tune_fail`：`mmc_startup()` 拆分 `baseos.uboot_sd_uhs` 诊断码（`sw_chk_%d` / `nocap_%x` / `t104_%d_50_%d` / `sw104_%d_50_%d` / `sw50_%d_t50_%d`），且 `rockchip_dwmmc_execute_tuning()` 在缺失 `sample_clk` 时返回 `-ENODEV`（`-19`）以区分 `All phases bad!`（`-EIO` / `-5`）。
     - **CI 产物（全绿）**：
       - `Build RK3562 U-Boot & SPL (Standard + Falcon)` **Run #99**（`51714934904`，`success`）
       - `Build Pocket AIS (RK3562)` **Run #225**（`51714934850`，`success`；含 `rk3562-uboot-16m.bin` 与 `.aisupd`）
  2. **FluxUI PR #87**（`feat/boot-handoff-crossfade` @ `9d2c284493f2123903446db2ff6d630e52a901c5`）：
     - 新增 `crates/flux-app/src/ui/boot_fx.rs`，启动时在 `clear_linux_fb0()` 和 `SdlVideo::open()` 前抓取 `/dev/fb0`（32bpp XRGB8888），KMSDRM 接管后立即 `present` 稳住前一帧（零黑闪），随后以 60 FPS ease-out cubic 渐变衔接到 FluxUI 主界面（`Full` 320 ms / `Fast` 200 ms / `Off` 0 ms 跳过；`did_fast_resume` 自动跳过）。
     - **CI 产物（全绿）**：`FluxUI` **CI Run #531**（`51715147004`，`success`；含 aarch64 `fluxui` 二进制产物）。
  - **合并说明**：若用户在实测前先合入 FluxUI #87 与 BaseOS #53 到 `main`，可直接拉取合并后的最新 `main` 单次 `Build Pocket AIS (RK3562)` 产物（同时打包新版 U-Boot 与新版 FluxUI），无需分别替换 `fluxui` 二进制。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作（所有 `dd` / 刷写仅限 TF 卡 `/dev/mmcblk1`）**。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR**。

## 1. 部署步骤（保数据无损）

1. **备份当前 TF 卡 U-Boot 与 FluxUI（若尚未备份）**：
   - 确认设备仅操作 `/dev/mmcblk1`（`lsblk` 核对容量与分区）。
2. **刷写 BaseOS PR #53 新版 U-Boot**：
   - 下载 `Build Pocket AIS (RK3562)` Run #225（或合并后的 `main` Run）中的 `rk3562-uboot-16m.bin`，写入 TF 卡 `/dev/mmcblk1` 扇区 `64..32767`（`seek=64`）并回读 SHA256 校验，执行 `sync`。
   - 若使用合并后的 `main` `.aisupd`，直接执行 A/B 升级即可同时获得新版 FluxUI；若基于 Run #225 独立验证，请从 `FluxUI` CI Run #531 提取 aarch64 `fluxui` 二进制替换到活动槽位 `/opt/baseos/fluxui/fluxui`（或对应启动路径）并确认可执行权限与 `sync`。

## 2. 核心验收清单

### 2.1 BaseOS PR #53 · 热重启 `vcc_sd` 断电复位（必测）
- [ ] **热重启 2 次**（`adb shell reboot`）：
  - 每次开机后采集：
    ```sh
    adb shell 'cat /proc/cmdline; echo "---"; cat /tmp/baseos-boot.log | tail -n 30'
    ```
  - **验收标准**：
    - `baseos.uboot_sd_uhs` **不再出现 `no_s18a`**（说明 `GPIO0_A5` 已成功断电复位 1.8V 锁存态，卡在 ACMD41 返回 `S18A=1` 并进入 `CMD11` 1.8V 切换流程）。
    - 记录新的 `baseos.uboot_sd_uhs` 完整字符串及 `baseos.uboot_ts` / `Startup` 耗时。

### 2.2 BaseOS PR #53 · 冷启动 UHS 调相细分诊断（必测）
- [ ] **彻底关机后冷启 2 次**（拔线或电源键冷启）：
  - 采集 `/proc/cmdline` 与 `/tmp/baseos-boot.log`。
  - **验收标准**：
    - 若调相直接成功：记录 `sdr104,198,<ms>` 或 `sdr50,99,<ms>` 及新的 U-Boot / 总开机耗时。
    - 若仍回退 HS50：完整记录新的细分错误码（如 `t104_-19_50_-19` / `t104_-5_50_-5` / `sw104_...` / `sw_chk_...` / `nocap_...`），用于下一轮精准修复 UHS 调相。

### 2.3 FluxUI PR #87 · 开机进入 UI 渐变衔接（必测）
- [ ] **黑屏（无 bootlogo / Stage 4C）→ FluxUI**：肉眼观察进入主界面是否有平滑淡入渐变，无突兀闪帧或撕裂。
- [ ] **带 bootlogo 或开机动画场景（如有启用）→ FluxUI**：确认 KMSDRM 接管瞬间无黑屏闪断，前一帧直接平滑过渡到主界面。
- [ ] **动画速度档位联动**：
  - 设置 → 动画速度切至 `Full`（320 ms）、`Fast`（200 ms）、`Off`（直接切入无渐变），确认重启 FluxUI 后表现与档位一致。
- [ ] **无内存/性能回归**：检查 `/tmp/fluxui.log` 无错误或 panic，主界面操作流畅。

## 3. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - BaseOS Run / SHA256：
  - FluxUI Run / SHA256：
  - 确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 热重启 `vcc_sd` 复位**：[ ] PASS（无 `no_s18a`） / [ ] FAIL
  - 第 1 次热重启 `baseos.uboot_sd_uhs` / `baseos.uboot_ts` / `Startup`：
  - 第 2 次热重启 `baseos.uboot_sd_uhs` / `baseos.uboot_ts` / `Startup`：
- **2.2 冷启动 UHS 调相诊断**：[ ] SDR104/SDR50 PASS / [ ] 回退 HS50（附新细分错误码）
  - 第 1 次冷启 `baseos.uboot_sd_uhs` / `baseos.uboot_ts` / `Startup`：
  - 第 2 次冷启 `baseos.uboot_sd_uhs` / `baseos.uboot_ts` / `Startup`：
- **2.3 FluxUI 开机渐变衔接**：[ ] PASS / [ ] FAIL
  - 黑屏/bootlogo/动画衔接观感与 `Full`/`Fast`/`Off` 档位验证：
- **问题与日志摘要**：
