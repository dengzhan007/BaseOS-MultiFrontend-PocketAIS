# Pocket AIS FluxOS Run #454 全量实机验收交接单

- **Current Owner**: `Gemini-Web`（上游架构审阅 & PR #150 主题发现 Bug 修复派单）
- **Active Build**: `dengzhan007/FluxOS` Actions **Run #454**（`main @ 0870ee46e16c79630ddee8ac31093cffe9c9505d`，含 `FluxOS` PR #147–#153 + `FluxUI` PR #140–#150）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)
- **验收日期**：`2026-12-29`
- **硬件护栏结果**：全程未写入内置 eMMC `/dev/mmcblk0*`，OTA 前后、冷重启后、S3 唤醒后与游戏测试后 `/sys/block/mmcblk0/stat` 及 `mmcblk0p1..p5` 写计数（第 5–8 列）均严格为 **`0 / 0 / 0 / 0`**。

## Run #454 汇总验收总表（1–12 项）

| # | 验收项 | 结论 | 关键证据 / 备注 |
| --- | --- | --- | --- |
| 1 | 刷入 Run #454 `.aisupd` OTA | **PASS** | `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`122,798,080` B，`uimage-size=7634140`）刷入成功，`slot A (LBA 294912) → slot B (LBA 819200)`，`BASEOS_BUILD=0870ee46e16c79630ddee8ac31093cffe9c9505d`，`trial: none (committed)` |
| 2 | 清理 `/data/fluxui-override/` | **PASS** | 已删除残留 `fluxui.run351.bak`（`10,854,128` B），目录为空，确认运行内置 `/opt/fluxui/bin/fluxui`（`10.7M`） |
| 3 | eMMC 零写入护栏 | **PASS** | 全部阶段核验 `mmcblk0` 与 `mmcblk0p1..p5` 写计数均为 `0 0 0 0` |
| 4 | FluxOS PR #153（`PARTLABEL=` 去硬编码 + UMS） | **PASS（附口径差异）** | `baseos-partdev` 解析 `userdata → /dev/mmcblk1p3`、`BASEOS-AIS → /dev/mmcblk1p4`、`boot → /dev/mmcblk1p1`（均 `rc=0`）；拒绝 `/dev/mmcblk0` 与 `/dev/mmcblk0p1`（均 `rc=1`）；`mount`、`/mnt/SDCARD -> /mnt/sdcard`、`dmesg \| grep -i baseos` 无挂载报错；`baseos-config-save frontend_id auto`（`rc=0`）正常落盘（测完已清理临时 `/mnt/sdcard/baseos.conf`）；电源菜单进/退 UMS 正常。**口径差异**：正常挂载时 `/run/baseos-config-target` 内容为 `/mnt/sdcard/baseos.conf`（仅配置源为 `/mnt/system/baseos.conf` 时 `baseos-config:126` 才写 `/dev/mmcblk1p4`） |
| 5 | FluxUI PR #150（全要素主题一期） | **FAIL（主题发现路径 Bug）** | 内置主题与 `cover-gallery` 回归正常，但 TF 卡 `/mnt/sdcard/Mods/acceptance-motion/`（含 `scheme.toml` / `layout.toml` / `mod.toml`）未被 `/api/themes` 发现，仅返回 3 个内置主题。详见下方 **Open Issues #1**。测试主题暂留 `/mnt/sdcard/Mods/acceptance-motion/` 以便修复后直接复测 |
| 6 | 冷启动、160ms 过渡与关机 SD 放电 | **PASS** | OTA 确认启动 `2.29 s`（`1.09 + 1.20`），干净重启 `2.89 s`（`1.09 + 1.80`），连续 3 次关机静置再开机分别为 **`2.06 s`**（`0.99+1.07`）、**`2.03 s`**（`1.07+0.96`）、**`2.01 s`**（`0.99+1.02`），均稳定识别 TF 卡无掉卡；`/tmp/fluxui.log` `crossfade_ms=160 from_boot_anim=false`、`boot_timing total=1344ms`，目视无黑屏/白闪 |
| 7 | 摇杆灯与全局快捷键 | **PASS（附说明）** | `/api/platforms` 确认 7 色默认分配正常，`ports` 为冰白 `#F0F3FF` + `rainbow`；Web API `POST /api/appearance/platform-colors` 设置 `gba=rainbow` 后 `/api/status` 即时变为 `rainbow`（已恢复 `white`）；实机波谷换色、`HOME + 音量+/-` 调亮度与帮助页文案均正常。**说明**：NDS 蓝强调色 + 白灯系 `user.toml` 单改 `[platform_theme_colors] nds = "#007AFF"` 而未改 `[platform_led_colors]` 所致（默认均为冰白/白灯） |
| 8 | 局内存档 CRC32 哈希保护（FluxUI PR #135） | **PASS** | 备份 `S 桑塔` 全部存档后翻转 `/mnt/sdcard/Saves/gbc/S 桑塔.srm` 尾字节 `0xFF → 0x00`（MD5 `3157c29a… → 15d0c120…`）；重进游戏命中拦截日志 `battery save CRC32 changed: /mnt/sdcard/Saves/gbc/S 桑塔.srm (bf008b48 -> 920264c5); starting from battery save`，未覆盖新 `.srm`（MD5 保持 `15d0c120…`），随后已无损还原原存档（MD5 `3157c29a…`） |
| 9 | `baseos_panel` 单次 VPLL 锁频（FluxOS PR #135/#137） | **PASS** | `safe_min_mhz=55000`、`safe_max_mhz=60500`、`div=10`；`baseos-refresh set gba/ntsc` 分别精准锁定 `59727`/`60098 mHz`（`dclk=60873758/61251882`）并恢复 `59851 mHz`；开启 `auto_refresh_rate=true` 实测 `GBC S 桑塔`（`59.7275Hz`）、`GBA N 逆转裁判3`（`59.7275Hz`）、`FC 星际战士`（`60.0998Hz`）画面正常无水波纹/抖动/撕裂，`dmesg` 每次进出正常完成 VOP2/DSI 切换并恢复 stock `59851 mHz`（测完已恢复 `auto_refresh_rate=false`） |
| 10 | `rk817` 电量 `dsoc`/`rsoc` 冷启自动对齐 | **PASS** | `dmesg \| grep -i rk817` 无 ≥25% 偏差重对齐告警；读数平稳（`status=Full/Charging`、`capacity=100`、`voltage_now=4233000–4269000`、`charge_full=3675000`、`temp=188`） |
| 11 | `ruffle-leafos`（Flash 平台 `Games/flash`） | **NOT TESTED** | 固件、`/run/emmc-sys/usr/bin/` 与 TF 卡均未预装 `ruffle_desktop` / `ruffle-leafos`，`/mnt/sdcard/Games/flash` 与 `/mnt/sdcard/Roms/flash` 均不存在 |
| 12 | S3 深度休眠唤醒与待机功耗 | **PASS（短休眠） / 未测（长待机）** | `/sys/power/mem_sleep = s2idle [deep]`；`dmesg` 确认经 `IRQ 69, rk817` 正常唤醒，`wlan0` 重连 `192.168.10.154`、`mmc1` 恢复 `198000000Hz SDR104`、`baseos-ledd` / `baseos-rk817-audio watch` / `fluxui` 全部正常存活。2h+ 长待机掉电率尚未实测 |

---

## Execution Report & Open Questions

### 关键日志证据摘录

- **冷启动（Run #454 连续 3 次关机重开，`baseos-boot.log`）**：
  ```text
  4.71 Startup: 1.09 s before Linux, 1.20 s Linux to menu, 2.29 s total (FluxOS)   # OTA 确认启动
  5.56 Startup: 1.09 s before Linux, 1.80 s Linux to menu, 2.89 s total (FluxOS)   # 干净重启
  4.84 Startup: 0.99 s before Linux, 1.07 s Linux to menu, 2.06 s total (FluxOS)   # 关机重开 #1
  4.72 Startup: 1.07 s before Linux, 0.96 s Linux to menu, 2.03 s total (FluxOS)   # 关机重开 #2
  4.78 Startup: 0.99 s before Linux, 1.02 s Linux to menu, 2.01 s total (FluxOS)   # 关机重开 #3
  ```
- **FluxUI 160ms crossfade（`/tmp/fluxui.log`）**：
  ```text
  FluxUI disp_trace [t=2.589s pid=210 stage=after_crossfade_or_present] crossfade_ms=160 from_boot_anim=false | crtc=[video_port0:en=1,act=1,mode=1024x768] planes=[Esmart0-win0(video_port0):fb=132[owner=fluxui,3145728,XR24]] fb0_blank= bl=166/pwr=0 conn=[DSI-1:en=enabled,dpms=On]
  FluxUI boot_timing: uptime_start=1250ms uptime_ui=2590ms total=1344ms (pre_ui=16ms fb0=40ms sdl=828ms canvas=228ms state=3ms assets=0ms audio=0ms sys_web=1ms first_render=44ms crossfade=180ms first_present=0ms)
  ```
- **CRC32 存档保护（`/tmp/fluxui.log`）**：
  ```text
  FluxUI libretro: auto-load resume.state blocked by save guard (battery save CRC32 changed: /mnt/sdcard/Saves/gbc/S 桑塔.srm (bf008b48 -> 920264c5)); starting from battery save
  ```
- **最终 eMMC 零写入计数（`/sys/block/mmcblk0/stat`）**：
  ```text
  mmcblk0:     4301      217    66302      949        0        0        0        0        0     1414      949        0        0        0        0        0        0
  mmcblk0p1:     18        0     1469       61        0        0        0        0        0       77       61        0        0        0        0        0        0
  mmcblk0p2:     18        0     1469       11        0        0        0        0        0       27       11        0        0        0        0        0        0
  mmcblk0p3:   4199       83    59112      839        0        0        0        0        0     1264      839        0        0        0        0        0        0
  mmcblk0p4:     46      134     3196       27        0        0        0        0        0       54       27        0        0        0        0        0        0
  mmcblk0p5:     10        0      976        6        0        0        0        0        0       14        6        0        0        0        0        0        0
  ```

### Open Issues（请 `Gemini-Web` 拍板修复）

1. **[Bug · 阻塞 PR #150 外置主题加载] TF 卡 `/mnt/sdcard/Mods/<theme>/` 未被 `discover_themes()` 扫描**
   - `/opt/fluxui/launch.sh` 未导出 `FLUXUI_MODS_DIR=/mnt/sdcard/Mods`（实机 `/proc/252/environ` 已确认）。
   - `default_mods_roots()` 返回 `[/opt/fluxui/mods, /mnt/sdcard/Mods]`，但 `FluxUI/crates/flux-app/src/ui/state.rs:1027,3161` 与 `FluxUI/crates/flux-web/src/lib.rs:2320` 仅将 **`mods_roots[0]`**（只读的 `/opt/fluxui/mods`）传给 `discover_themes()`，完全忽略 `mods_roots[1]`（`/mnt/sdcard/Mods`）。
   - `discover_themes()` 要求目录内存在 `mod.toml` 且指定 `scheme_file`，但 `FluxUI/docs/THEME_LAYOUT.md` 只写了放 `scheme.toml` + `layout.toml`；且文档中 `page_transition` 合法值为 `slide | fade | zoom | none`（非示例 `slide_left`）。
   - 建议修复：让 `discover_themes()` 遍历全部 `mods_roots`（并可选支持直接读取 `/mnt/sdcard/Themes/` 或裸 `scheme.toml`），同时补全 `launch.sh` 的 `FLUXUI_MODS_DIR` 导出与 `THEME_LAYOUT.md` 文档。
2. **[Minor] Web `/api/status` 返回 `"lan_ip":"127.0.0.1"` / `"lan_url":"127.0.0.1:8080"`**
   - 实机 `wlan0` IP 为 `192.168.10.154`，建议后续排查 `lan_ip` 探测逻辑（可能受离线回退或绑定时序影响）。
3. **[Info] `/run/baseos-config-target` 行为说明**
   - `baseos-config:126` 仅在配置源为 `/mnt/system/baseos.conf` 时写 `baseos-partdev BASEOS-AIS` 设备路径；正常挂到 `/mnt/sdcard` 时写 `/mnt/sdcard/baseos.conf`。请确认是否符合预期。
