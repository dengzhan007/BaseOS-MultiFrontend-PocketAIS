# HANDOFF · Pocket AIS 实机验收交接（BaseOS PR #53 + FluxUI PR #87）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #227 刷写、实机验收与根因定位，交回上游决策下一轮 `sample_clk` 修复）
- **已合入 `main` 的改动与目标整合产物**：
  - **整合构建目标**：`Build Pocket AIS (RK3562)` **Run #227**（`51723770253`，`BaseOS` `main` @ `9999450251fcf9df94514d51e5f15b346f28f4e0` + `FluxUI` `main` @ `64c141379d3b22533123e1c909feee6663d7072f`），单次构建同时包含新版 U-Boot `0012` 与新版 FluxUI 渐变衔接。
  - **BaseOS PR #53**（已合入 `main` @ `99994502`）：
    - 修复热重启 `no_s18a`：`dwmci_rk3562_restore_voltage_3v3()` 改用 `dev_get_driver_ops(vmmc)->set_value(vmmc, 0 / 3300000)` 直接触发 `regulator-gpio`（`GPIO0_A5`），绕过 `regulator_set_value()` 对 `min_uV == max_uV == 3300000` 的区间拦截，确保断电 50 ms 复位锁在 1.8V 的 TF 卡。
    - 细分冷启 `tune_fail`：`mmc_startup()` 拆分 `baseos.uboot_sd_uhs` 诊断码（`sw_chk_%d` / `nocap_%x` / `t104_%d_50_%d` / `sw104_%d_50_%d` / `sw50_%d_t50_%d`），且 `rockchip_dwmmc_execute_tuning()` 在缺失 `sample_clk` 时返回 `-ENODEV`（`-19`）以区分 `All phases bad!`（`-EIO` / `-5`）。
  - **FluxUI PR #87**（已合入 `main` @ `64c14137`）：
    - 新增 `crates/flux-app/src/ui/boot_fx.rs`，启动时在 `clear_linux_fb0()` 和 `SdlVideo::open()` 前抓取 `/dev/fb0`（32bpp XRGB8888），KMSDRM 接管后立即 `present` 稳住前一帧（零黑闪），随后以 60 FPS ease-out cubic 渐变衔接到 FluxUI 主界面（`Full` 320 ms / `Fast` 200 ms / `Off` 0 ms 跳过；`did_fast_resume` 自动跳过）。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作（所有 `dd` / 刷写仅限 TF 卡 `/dev/mmcblk1`）**。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR**。

## 1. 部署步骤（保数据无损）

1. **备份当前 TF 卡 U-Boot 与 FluxUI（若尚未备份）**：
   - 确认设备仅操作 `/dev/mmcblk1`（`lsblk` 核对容量与分区）。
2. **部署 Run #227 整合产物（`.aisupd` + `rk3562-uboot-16m.bin`）**：
   - 等待 `Build Pocket AIS (RK3562)` **Run #227**（`51723770253`）完成后，下载 `baseos-pocket-ais-update-227`（`.aisupd`）执行 A/B 升级与确认（自动带入新版 FluxUI `64c14137`）。
   - 同时下载 `baseos-pocket-ais-uboot-boot-227` 中的 `rk3562-uboot-16m.bin`，写入 TF 卡 `/dev/mmcblk1` 扇区 `64..32767`（`seek=64`）并回读 SHA256 校验，执行 `sync`。

## 2. 核心验收清单

### 2.1 BaseOS PR #53 · 热重启 `vcc_sd` 断电复位（必测）
- [x] **热重启 2 次**（`adb shell reboot`）：
  - `baseos.uboot_sd_uhs` **已不再出现 `no_s18a`**，全部稳定输出 `hs50,50,0,t104_-19_50_-19`。

### 2.2 BaseOS PR #53 · 冷启动 UHS 调相细分诊断（必测）
- [x] **冷启动 / 后续复测**：用户手动验证确认，最新采集同样稳定输出 `hs50,50,0,t104_-19_50_-19`。

### 2.3 FluxUI PR #87 · 开机进入 UI 渐变衔接（必测）
- [x] **视觉与动画速度档位**：用户肉眼确认无问题；`/tmp/fluxui.log` 无错误或 panic。

## 3. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - BaseOS Run / SHA256：Run #227 (`51723770253`)
    - `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,780,160` B）：`7f74823eb897edbe8bd026c0e51d210da758536b0a7869c212fc94b1b3424a57` → A/B 已无损升级至 **Slot B (`LBA 819200`)**，`BASEOS_BUILD=9999450251fcf9df94514d51e5f15b346f28f4e0`，`trial: none (committed)`。
    - `rk3562-uboot-16m.bin`（`16,744,448` B）：`443d738a0a1b1d0f47755a4816029931d825df95d50254be5b674b1c07b6d383` → 已写入 `/dev/mmcblk1` 扇区 `64..32767`（`seek=64 count=32704`）并回读 SHA256 校验一致。
    - 原 TF 卡 U-Boot 备份 SHA256：`bb7d74e92a8c7bcc659e3a1941ebfbb41a86ee1c04d568ef366db0981ad4012d`。
  - FluxUI Run / SHA256：随 Run #227 整合包（`64c141379d3b22533123e1c909feee6663d7072f`）部署至 `/opt/fluxui/bin/fluxui`（`10,460,784` B）：`417c075881e501e606f0b4f728b225ced7afeac3d767d85dc8ee11dbe348e31c`（已确认内含 `crates/flux-app/src/ui/boot_fx.rs`）。
  - 确认零写入 `/dev/mmcblk0`：[x] 是
- **2.1 热重启 `vcc_sd` 复位**：[x] PASS（无 `no_s18a`） / [ ] FAIL
  - 升级前基线（`c58460ba`）：`hs50,50,0,tune_fail` | `uboot_ts=0,51,84,107,107,576,576,621,628` | `Startup: 1.20–1.30 s before Linux, 0.87–0.90 s Linux to menu, 2.07–2.20 s total (FluxUI)`
  - 升级后首启（`99994502`）：`hs50,50,0,t104_-19_50_-19` | `uboot_ts=0,51,84,107,107,802,802,847,854` | `Startup: 1.44 s before Linux, 0.94 s Linux to menu, 2.38 s total (FluxUI)`
  - 第 1 次热重启（`99994502`）：`hs50,50,0,t104_-19_50_-19` | `uboot_ts=0,52,84,108,108,801,801,845,852` | `Startup: 1.44 s before Linux, 0.89 s Linux to menu, 2.32 s total (FluxUI)`
  - 第 2 次热重启（`99994502`）：`hs50,50,0,t104_-19_50_-19` | `uboot_ts=0,52,84,108,108,794,794,839,846` | `Startup: 1.43 s before Linux, 1.37 s Linux to menu, 2.80 s total (FluxUI)`
- **2.2 冷启动 UHS 调相诊断**：[ ] SDR104/SDR50 PASS / [x] 回退 HS50（已精准定位根因）
  - 后续用户手动复测开机（最新采集，`fast_skip:33408`）：`hs50,50,0,t104_-19_50_-19` | `uboot_ts=0,51,84,107,107,796,796,840,847` | `Startup: 1.43 s before Linux, 0.88 s Linux to menu, 2.31 s total (FluxUI)`
  - 近期连续 5 次开机 `Startup`：`3.11 s` / `2.25 s` / `2.30 s` / `2.34 s` / `2.31 s`（后 3 次稳定在 `1.43 s` before Linux + `0.87–0.91 s` Linux to menu）。
- **2.3 FluxUI 开机渐变衔接**：[x] PASS / [ ] FAIL
  - 当前 `user.toml` 为 `animation_speed = "full"`；用户实机目测确认衔接观感无问题。
  - `/tmp/fluxui.log` 干净无错误或 panic：Mali-G52 `OpenGL ES 3.2` 初始化正常（`1024x768`, `evdev=3`, `sdl_joy=0`），FTP(21) / SMB(445) 正常启动。
- **问题与日志摘要（关键根因供上游下一轮修复）**：
  1. **`no_s18a` 已完全修复**：`dev_get_driver_ops(vmmc)->set_value()` 成功断电复位 TF 卡，所有热重启与冷启均顺利通过 `ACMD41 S18A=1` 和 `CMD11` 1.8V 切换并进入调相阶段。
  2. **UHS 调相阻断根因已确认为 `-ENODEV`（`-19`，缺失 `sample_clk`）**：
     - `baseos.uboot_sd_uhs=hs50,50,0,t104_-19_50_-19` 在 SDR104 与 SDR50 均返回 `-19`。
     - 对照 `uboot/patches/0012-pocket-ais-sdmmc-uhs-sdr104.patch`，`rockchip_dwmmc_execute_tuning()` 中唯一返回 `-ENODEV` 的位置是：
       ```c
       if (!(priv->sample_clk.dev) && priv->usrid != USRID_INTER_PHASE)
           return -ENODEV;
       ```
     - 同时核对实机 Linux 设备树 `/proc/device-tree/mmc@ff880000`（`mmc1`）：**内核 DT 已完整声明 `clock-names = "biu", "ciu", "ciu-drive", "ciu-sample"`**（`clocks = <0x02 0x8f>, <0x02 0x90>, <0x02 0x93>, <0x02 0x94>`），且 Linux 实测 `mmc1` 稳定跑在 **SDR104 @ 198 MHz**（`Bus speed = 198000000Hz`）。
     - **建议下一轮方向**：检查 U-Boot 侧 `rk3562` `mmc@ff880000` DTS 的 `ciu-sample` / `sample_clk` 绑定（或 `usrid` / `clk-rk3562` 相位设置支持），只要让 `priv->sample_clk` 绑定或启用 `USRID_INTER_PHASE` 内部相位路径，即可跑通真正调相。
  3. 备注：`uboot_ts` 较基线 `576→800 ms` 约增加 `+220 ms`（`vcc_sd` 50 ms 断电复位 + UHS 探测与回退耗时）；一旦 SDR104 调相通过预期将显著抵消该开销。