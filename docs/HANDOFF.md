# HANDOFF · Pocket AIS 整包集成与多平台 `balanced` 压测验收（BaseOS Run #280）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 `BaseOS` Run #280 完整 `.aisupd` A/B 无损升级、冷启动 3 次复核及 5 平台 `balanced` 压测验收，并还原环境与校验 SHA256；请审阅本 PR 决定合并，**未经用户明确确认禁止合并 PR**）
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
- [x] **A/B 升级与槽位切换**：记录升级前后槽位（A ↔ B）、新旧根分区及 `/opt/fluxui/bin/fluxui` SHA256，确认升级后用户 ROM、存档、Bezel、`ui_shader_v1.bin` 与 `boot_glyphs.txt` 完整保留。
- [x] **完整冷重启 3 次**：记录每次 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `uptime_start`、`uptime_ui`、`total`、`pre_ui`、`fb0`、`dlopen`、`handoff_present`、`RssAnon`：
  - 重点核查第 2、3 次冷启 `uptime_start` 是否回落至 `~1200 ms` 且 `uptime_ui` 稳定 **`< 3.0 s`**（对比 PR #101 `2940 ms` / `RssAnon = 14,660 kB`）。
- [x] **整包系统基础回归**：确认 Wi-Fi / Web 管理后台（`:8080`）/ FTP（`:21`）/ SMB（`:445`）/ ALSA 音频 / `evdev=3` 与按键切 eMMC 原厂系统逻辑未退化。

### 2.2 多平台 `balanced` 模式帧率、频率与发热压测（必测）
- [x] **检查 TF 卡已安装重负载平台**：列出 `/mnt/sdcard/Roms/` 下可用的重负载平台（优先选取 **GBA、PS1、NDS、PSP、N64、FBNEO/街机** 中设备上实际有 ROM 的 3–5 个平台，每个平台测 1 款代表游戏）。
- [x] **逐平台 `balanced` 实测（每款运行 30–60 秒）**：
  - 记录所用核心、ROM 名称、开启的着色器/Bezel 组合、60f 窗口稳态与最低 FPS（`FluxUI ingame perf`）、CPU / GPU / DMC 实际频率与负载、以及 SoC 温度（`/sys/class/thermal/thermal_zone*/temp`）。
  - 重点确认：
    1. **GBA（《逆转裁判3》，`four_pass + mix + reflective_bezel`）** 在完整 `.aisupd` 镜像下依然稳定 **`59.3–60.0 FPS`**、GPU 保持在 `balanced` 上限内；
    2. 其他重负载平台（如 PS1 / NDS / PSP / FBNEO）在 `balanced` 模式下是否存在掉帧或 GPU 顶频瓶颈，若有则给出具体平台、核心、FPS 与 CPU/GPU 占用，供后续针对性优化。
- [x] **环境还原（必做）**：测试结束后**完整还原所有被测试平台的存档与配置文件并 `sha256sum -c` 校验一致**，清理 `/tmp` 临时文件与 `adb forward`，重启常态 `cover-gallery` FluxUI。

## 3. 历史实机验收基线
- **FluxUI PR #101（Run #562）**：Cold #2/#3 `uptime_ui = 2940 ms`（`2.94 s`），`total = 1735–1737 ms`，`pre_ui = 14–15 ms`，`fb0 = 50–56 ms`，`RssAnon = 14,660–14,668 kB`。
- **FluxUI PR #102（Run #565）**：GBA《逆转裁判3》（`balanced` + `four_pass + mix + reflective_bezel + gba.png`）稳态 `59.5–59.8 FPS`（最低 `59.3` / 最高 `60.0`），GPU `31–37% @ 500 MHz`，Lazy `FourPass` 编译 `74 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **A/B `.aisupd` 升级与校验**：
  - 产物 / SHA256：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（CI Run #280 / `51913472866`，`114,810,880 B`），`sha256 = 1de54b48b25b489e1a31903199becdc3b2a5a17fdd3a8197558b9f70a7e3c600`；manifest `image-sha256 = 8ef6b6ca423f0e618f0123161131b55162df92f78bee5cc36a33562c7a2a529a`，`build = d1e7ffa9dde68d3ab4c1f07b1db1e7a42dbdc0da`
  - `/opt/fluxui/bin/fluxui` SHA256：升级前 `c21e4fca22e694841e6a402a3ed8c5e1cf2dd506094ef0d174023771b0ff5eb9` → 升级后新槽位 `c21e4fca22e694841e6a402a3ed8c5e1cf2dd506094ef0d174023771b0ff5eb9`（一致；`/data/fluxui-override` 不存在，100% 运行整包 `/opt/fluxui/bin/fluxui`）
  - 升级后用户数据保留：`live_baseline.sha256` **335/335 全部 OK**（含 `user.toml`、`play_stats.toml`、`cloud_sync.toml`、`ui_shader_v1.bin`、`boot_glyphs.txt`、`/mnt/sdcard/Saves/{gba,ps1,nds,psp,n64,fbneo}` 与 ROM `.srm`）
  - 槽位切换（升级前 -> 升级后）与确认零写入 `/dev/mmcblk0`：[x] 是 — 槽位 `B`（LBA `819200`，`99994502...`）→ 槽位 `A`（LBA `294912`，`d1e7ffa9...`），升级耗时约 `36.7 s`（`1.13 → 37.86`），自动 `confirm` 并清理 `.aisupd`；`baseos-update` 全程仅写 `/dev/mmcblk1`（注：`/proc/diskstats` 观察到 `mmcblk0p4` 有 `8 writes / 72 sectors` 来自开机 `baseos-emmc-bridge` 探测 ext4 时未加 `noload`，详见下方建议）
- **2.1 整包冷启动 3 次实测与基础回归**：[x] PASS / [ ] FAIL
  - Post-Upgrade 首启（含 `confirm`）：`uptime_start=1290ms` / `uptime_ui=3020ms` / `total=1732ms` / `pre_ui=13ms` / `fb0=56ms` / `dlopen=792ms` / `handoff_present=392ms` / `RssAnon=14,660 kB`（`baseos-boot.log`: `0.99 s Linux, 2.05 s total`）
  - **Cold #1**：`uptime_start=2040ms` / `uptime_ui=4260ms` / `total=2229ms` / `pre_ui=15ms` / `fb0=50ms` / `dlopen=1283ms` / `handoff_present=403ms` / `RssAnon=14,652 kB`（`baseos-boot.log`: `1.73 s Linux, 2.79 s total`；`ui_shader=5ms(hit)`，此轮紧随中断的 ADB 重启命令后出现 `uptime_start` 偏高及 `dlopen` 抖动）
  - **Cold #2**：`uptime_start=1190ms` / **`uptime_ui=2920ms`** / `total=1731ms` / `pre_ui=15ms` / `fb0=45ms` / `dlopen=800ms` / `handoff_present=393ms` / `RssAnon=14,652 kB`（`baseos-boot.log`: **`0.89 s Linux, 1.94 s total`**）
  - **Cold #3**：`uptime_start=1180ms` / **`uptime_ui=2920ms`** / `total=1746ms` / `pre_ui=13ms` / `fb0=42ms` / `dlopen=812ms` / `handoff_present=390ms` / `RssAnon=14,744 kB`（`baseos-boot.log`: **`0.87 s Linux, 1.93 s total`**）
  - 对比基线（PR #101 `2940 ms` / `14,660 kB`）：Cold #2/#3 稳定 **`2920 ms`（`2.92 s < 3.0 s`）**，再快 `20 ms`，`RssAnon` 持平（`14,652–14,744 kB`）。
  - 基础服务（Web `:8080` / FTP / SMB / ALSA / `evdev=3`）：
    - Web `:8080`：`HTTP 200`（`len=216031`）
    - FTP `:21`：`220 FluxUI FTP Server ready`
    - SMB `:445`：`smbd` 运行中，TCP `:445` 连接成功（同时监听 `:139`）
    - ALSA：card 0 `rockchip-rk817` 正常；`evdev=3`（`sdl_joy=0`）与 `rk3562-joystick`（`js0 event4`）、`adc-keys`（`event3`）正常；`/usr/sbin/baseos-emmc-bridge` 与 `/run/emmc-sys` 只读桥接正常
    - Wi-Fi：升级前设备 `/data/wifi-disabled=1`（用户态关闭状态，升级后原样保留，未测射频连接）
- **2.2 多平台 `balanced` 帧率、频率与温度汇总表**：[x] PASS / [ ] FAIL
  （`balanced` 上限：CPU `600–1416 MHz` `schedutil`，GPU `300–600 MHz` `simple_ondemand`，DMC `dmc_ondemand` 最高 `798 MHz`；每款运行 `40–45 s`，全部通过 `auto-loaded resume.state` 直入实机场景并关闭 `auto_save_state`；环境温度基准下 `battery = 18.8 °C`）

| 平台 | ROM | 核心 | 着色器 / Bezel | 稳态 / 最低 FPS（`60f` 窗口） | 核心 / blit / submit 耗时 | CPU / GPU / DMC 频率与负载 | SoC 温度 / 风扇 PWM |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **GBA** | `N 逆转裁判3[简] CGP小组.gba` | `mgba_libretro.so` | `four_pass + mix + reflective_bezel + gba.png`（Lazy `FourPass` `76ms`） | **`59.63`**（min `59.3` / max `60.0`，首窗 `45.0`） | `10.91 / 0.29 / 0.17 ms` | CPU `1200–1416 MHz`（系统 `25.9%` max `28.1%`）；GPU **`500 MHz` `30–37%`**（avg `33.5%`）；DMC `528–798 MHz`（`17–51%`） | `45.6–47.8 °C` / `PWM 0` |
| **PS1** | `Bloody Roar II.cue` | `pcsx_rearmed_libretro.so` | `lcd3x + mix + reflective_bezel` | **`60.01`**（min `59.7` / max `60.4`，首窗 `45.3`） | `3.82 / 0.29 / 0.30 ms` | CPU `1200–1416 MHz`（系统 `17.8%` max `18.6%`）；GPU `600 MHz` `34–39%`（avg `36.8%`）；DMC `798 MHz`（`22–50%`） | `46.7–47.8 °C` / `PWM 0` |
| **FBNEO** | `sfiii3.zip` | `fbneo_libretro.so`（`/mnt/sdcard/Cores/`） | `scanline + mix + reflective_bezel` | **`59.59`**（原生 `59.59Hz`，min `59.5` / max `59.8`，首窗 `44.1`） | `9.91 / 0.23 / 0.29 ms` | CPU `816–1416 MHz`（系统 `22.2%` max `23.4%`）；GPU `500 MHz` `30–37%`（avg `33.1%`）；DMC `798 MHz`（`20–33%`） | `47.8–49.0 °C` / `PWM 41` |
| **N64** | `007 - GoldenEye (USA)(Nintendo)(96Mb).n64` | `parallel_n64_libretro.so`（`HW_RENDER`, `/mnt/sdcard/Cores/`） | `lcd3x + mix + reflective_bezel` | **`59.56`**（min `53.0` / max `60.2`，首窗 `24.5`，偶发 2 窗 `53.0/54.4`） | `11.14 / 0.28 / 0.05 ms` | CPU `1200–1416 MHz`（系统 `25.2%` max `27.6%`）；GPU `600 MHz` `32–42%`（avg `37.5%`）；DMC `324–798 MHz`（`12–69%`） | `48.4–50.6 °C` / `PWM 41` |
| **PSP** | `1521 - 战神-奥林匹斯之链 [繁] [官方中文版] [SONY].iso` | `ppsspp_libretro.so`（`HW_RENDER`, `/mnt/sdcard/Cores/`） | `lcd3x + mix + reflective_bezel` | **`22.78`**（min `21.7` / max `23.5`，首窗 `5.5`，**明显顶频掉帧**） | `35.87 / 0.66 / 7.29 ms` | CPU **顶满 `1416 MHz`**（系统 `56.6%` max `61.1%`）；GPU **顶满 `600 MHz`** `49–63%`（稳态 avg `54.6%`）；DMC `798 MHz`（`59–74%`） | `49.5–55.6 °C` / `PWM 41–54` |

  - TF 卡 `/mnt/sdcard/Roms/` 已安装重负载平台：`GBA`、`PS`、`NDS`、`PSP`、`N64`、`FBNEO`、`MAME`、`DC`、`SATURN`（本次选取 5 个进程内 libretro 重负载平台，全部获得精确 `FluxUI ingame perf (60f)` 数据）。
- **环境还原与 SHA256 校验**：[x] PASS
  - `saves_and_cfg.sha256`：**333/333 全部 OK**（`user.toml`、`play_stats.toml`、`cloud_sync.toml`、全部 `Saves/{gba,ps1,nds,psp,n64,fbneo}` 与 ROM `.srm` 逐文件一致）
  - `ui_shader_v1.bin`：**OK**；仅 `.fluxui/boot_glyphs.txt` 因压测切换 `last_platform_id` 自动刷新（升级后首检时 335/335 全匹配）
  - 已清理 `/tmp` 临时脚本、`_bak_run280_verify` 与全部 `adb forward`，并重启常态 `cover-gallery` FluxUI（`PID=8874`，`evdev=3`，`FTP: 21`，`SMB: 445`，`perf_profile = "auto"`）
- **发现的问题 / 后续优化建议**：
  1. **PSP《战神：奥林匹斯之链》`balanced` 模式瓶颈明显（`22.78 FPS`）**：CPU 顶满 `1416 MHz`（系统 `~57%`）、GPU 顶满 `600 MHz`（`49–63%`）、DMC 长期 `798 MHz`（`59–74%`），且 **`submit=7.29 ms`** 远高于同为 `HW_RENDER` 的 `parallel_n64_libretro.so`（`submit=0.05 ms`）。建议：① 继续维持 `psp = "performance"`（原 `user.toml` 已如此设置）；② 上游排查 `ppsspp_libretro.so` 在 Mali-G52 上 `HW_RENDER` + `lcd3x + reflective_bezel` 的 `submit` 阻塞点（疑似额外 `glFinish`/同步或多重离屏 pass 开销）。
  2. **建议 `baseos-emmc-bridge` 探测 ext4 分区时加 `noload`**：`baseos-emmc-bridge` 第 26 行 `mount -o ro "$part" "$EMMC_BOOT_MNT"` 在探测 `/dev/mmcblk0p4`（ext4）时未带 `noload`，导致内核执行了 ext4 journal 回放（`/proc/diskstats` 显示 `mmcblk0p4 writes=8 sectors_written=72`）。建议探测 ext4 时显式传 `-o ro,noload`（或在 `mount` 前用 `blkid` 判断文件系统），做到严格零写扇区。
  3. **N64 核心选择备注**：`007 - GoldenEye` 在 `user.toml` 配置为 `"default"`，实机自动选用了 `/mnt/sdcard/Cores/parallel_n64_libretro.so`（而非 `platforms.toml` 默认的 `mupen64plus_next_libretro.so`），稳态 `59.56 FPS`（偶发 2 窗跌至 `53.0/54.4 FPS`），表现良好。
  4. **Cold #1 首启抖动**：在 `Cold #2/#3` 稳定 `2920 ms`（`1.93–1.94 s` total）之前，`Cold #1` 记录到 `uptime_start=2040ms` / `dlopen=1283ms` / `uptime_ui=4260ms`，系紧随被中断重启任务后的单次异常；后续如有常规冷启动回归可继续留意 `dlopen` 偶发波动。
