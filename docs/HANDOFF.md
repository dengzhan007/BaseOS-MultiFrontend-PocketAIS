# HANDOFF · Pocket AIS 整包集成与多平台 `balanced` 压测验收（BaseOS Run #280）

- **Active Owner**: `Antigravity`（请完成 `BaseOS` Run #280 完整 `.aisupd` A/B 无损升级部署、冷启动复核及多平台 `balanced` 帧率/发热压测，回填第 4 节后在本仓库建分支提 PR 交回 `Gemini-Web`；**禁止直推 `main`，未经用户明确确认禁止合并 PR**）
- **目标版本与整包产物**：
  - `BaseOS-MultiFrontend-PocketAIS` `main` @ `d1e7ffa9dde68d3ab4c1f07b1db1e7a42dbdc0da`（已集成 `FluxUI` `main` @ `22b507a`：含 PR #101 `< 3.0 s` 冷启与 PR #102 FourPass/Glow/Bezel GPU 优化）
  - **目标 CI 产物**：`BaseOS-MultiFrontend-PocketAIS` CI **Run #280**（`51913472866`，`https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51913472866`）：
    - **A/B 无损升级包（本次实机部署首选）**：`baseos-pocket-ais-update-280`（`114.39 MB`，`.aisupd`）
    - **完整 TF 卡镜像（发版归档对照）**：`baseos-pocket-ais-image-280`（`122.57 MB`，`.img.zip`）
    - **U-Boot & Boot 包**：`baseos-pocket-ais-uboot-boot-280`（`8.84 MB`）
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 TF 卡 `/dev/mmcblk1` 的 A/B `.aisupd` 升级流程或 `/mnt/sdcard` 操作）。
  - 升级前先备份 `/mnt/sdcard/Saves/` 涉及测试的存档及 `user.toml` / `play_stats.toml` / `cloud_sync.toml` 并记录 SHA256。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式（A/B 无损 `.aisupd` 整包升级）

1. 下载 `BaseOS-MultiFrontend-PocketAIS` CI **Run #280**（`51913472866`）的 `baseos-pocket-ais-update-280` 产物（`.aisupd`），记录升级前当前活跃 A/B 槽位（`gptslot` / `cmdline`）及 `/opt/fluxui/bin/fluxui` SHA256。
2. 将 `.aisupd` 放至 TF 卡标准升级路径并触发 BaseOS 无损 A/B 升级（全程确保零写入 `/dev/mmcblk0`），重启后确认已切入新槽位，且新槽位内 `/opt/fluxui/bin/fluxui` 与 Run #280 打包版本一致。

## 2. 核心验收清单

### 2.1 整包 A/B 升级与 `< 3.0 s` 冷启动复核（必测）
- [ ] **A/B 升级与槽位切换**：记录升级前后槽位（A ↔ B）、新旧根分区及 `/opt/fluxui/bin/fluxui` SHA256，确认升级后用户 ROM、存档、Bezel、`ui_shader_v1.bin` 与 `boot_glyphs.txt` 完整保留。
- [ ] **完整冷重启 3 次**：记录每次 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `uptime_start`、`uptime_ui`、`total`、`pre_ui`、`fb0`、`dlopen`、`handoff_present`、`RssAnon`：
  - 重点核查第 2、3 次冷启 `uptime_start` 是否回落至 `~1200 ms` 且 `uptime_ui` 稳定 **`< 3.0 s`**（对比 PR #101 `2940 ms` / `RssAnon = 14,660 kB`）。
- [ ] **整包系统基础回归**：确认 Wi-Fi / Web 管理后台（`:8080`）/ FTP（`:21`）/ SMB（`:445`）/ ALSA 音频 / `evdev=3` 与按键切 eMMC 原厂系统逻辑未退化。

### 2.2 多平台 `balanced` 模式帧率、频率与发热压测（必测）
- [ ] **检查 TF 卡已安装重负载平台**：列出 `/mnt/sdcard/Roms/` 下可用的重负载平台（优先选取 **GBA、PS1、NDS、PSP、N64、FBNEO/街机** 中设备上实际有 ROM 的 3–5 个平台，每个平台测 1 款代表游戏）。
- [ ] **逐平台 `balanced` 实测（每款运行 30–60 秒）**：
  - 记录所用核心、ROM 名称、开启的着色器/Bezel 组合、60f 窗口稳态与最低 FPS（`FluxUI ingame perf`）、CPU / GPU / DMC 实际频率与负载、以及 SoC 温度（`/sys/class/thermal/thermal_zone*/temp`）。
  - 重点确认：
    1. **GBA（《逆转裁判3》，`four_pass + mix + reflective_bezel`）** 在完整 `.aisupd` 镜像下依然稳定 **`59.3–60.0 FPS`**、GPU 保持在 `balanced` 上限内；
    2. 其他重负载平台（如 PS1 / NDS / PSP / FBNEO）在 `balanced` 模式下是否存在掉帧或 GPU 顶频瓶颈，若有则给出具体平台、核心、FPS 与 CPU/GPU 占用，供后续针对性优化。
- [ ] **环境还原（必做）**：测试结束后**完整还原所有被测试平台的存档与配置文件并 `sha256sum -c` 校验一致**，清理 `/tmp` 临时文件与 `adb forward`，重启常态 `cover-gallery` FluxUI。

## 3. 历史实机验收基线
- **FluxUI PR #101（Run #562）**：Cold #2/#3 `uptime_ui = 2940 ms`（`2.94 s`），`total = 1735–1737 ms`，`pre_ui = 14–15 ms`，`fb0 = 50–56 ms`，`RssAnon = 14,660–14,668 kB`。
- **FluxUI PR #102（Run #565）**：GBA《逆转裁判3》（`balanced` + `four_pass + mix + reflective_bezel + gba.png`）稳态 `59.5–59.8 FPS`（最低 `59.3` / 最高 `60.0`），GPU `31–37% @ 500 MHz`，Lazy `FourPass` 编译 `74 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **A/B `.aisupd` 升级与校验**：
  - 产物 / SHA256：
  - 槽位切换（升级前 -> 升级后）与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 整包冷启动 3 次实测与基础回归**：[ ] PASS / [ ] FAIL
  - Cold #1 / #2 / #3 明细（`uptime_start` / `uptime_ui` / `total` / `RssAnon`）：
  - 基础服务（Web `:8080` / FTP / SMB / ALSA / `evdev=3`）：
- **2.2 多平台 `balanced` 帧率、频率与温度汇总表**：[ ] PASS / [ ] FAIL
  - （请按「平台 | ROM | 核心 | 着色器/Bezel | 稳态/最低 FPS | CPU/GPU/DMC 频率与负载 | SoC 温度」填写）
- **环境还原与 SHA256 校验**：[ ] PASS
- **发现的问题 / 后续优化建议**：
