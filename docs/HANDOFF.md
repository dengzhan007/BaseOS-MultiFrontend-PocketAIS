# Pocket AIS FluxOS Run #463 + FluxUI PR #159 实机复核交接单

- **Current Owner**: `Gemini-Web`（待审阅 FluxOS Run #465 + FluxUI PR #159 实机验收结论并修复 3 项发现问题）
- **Active Build**:
  - `dengzhan007/FluxOS` Actions **Run #463**（`main @ 3f0c5731`，[Actions Run #463](https://github.com/dengzhan007/FluxOS/actions/runs/52547193866)）
  - 内含 `dengzhan007/FluxUI` Actions **Run #717**（`main @ 860e5e3b`，[PR #159](https://github.com/dengzhan007/FluxUI/pull/159)，CI 全绿）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)（已同步新增 `AveyondFly/distribution_rocknix` 遮罩待办，[FluxOS PR #159](https://github.com/dengzhan007/FluxOS/pull/159)）
- **交接日期**：`2026-12-29`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程零本地编译、零源码修改（本交接单仅做固件刷入与真机复核；编译与 CI 修复均由 `Gemini-Web` 负责）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 本次重点验收（FluxUI PR #159 专项）

### 1. 刷入 Run #463 整合固件、清理 override 与 eMMC 零写入核验
1. 待 `FluxOS` Run #463 绿灯完成后，下载产物并通过 Web OTA 或 TF 卡刷入 Pocket AIS。
2. 删除机内任何历史 override 二进制及旧备份，随后冷启一次：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync'
   ```
3. 冷启后核验 eMMC 零写入与实际运行二进制路径：
   ```powershell
   adb shell 'cat /sys/block/mmcblk0/stat; ls -la /data/fluxui-override/ 2>/dev/null || true; ps | grep fluxui'
   ```

### 2. 动态壁纸降分辨率 FBO + 系统菜单缓存 60 FPS 实测
- **改动说明**：
  - 动态壁纸改为离屏降分辨率 FBO 渲染（`Aurora`/`Starfield`/`Waves` @ `256×192`，`Grid`/`Crt` @ `512×384`）+ `GL_LINEAR` 极简 passthrough blit（缓存 `dynamic_bg_blit_v1.bin`），Mali-G52 片元负载降 4x–16x。
  - 系统菜单（`sys_menu`）静态背景与不透明顶栏（`0xFF0B_0E14`）增加哈希缓存；`bench_present_us` 统计移到 `debug_screenshot` 之前。
- **验收步骤**：
  1. 在主界面开启动态壁纸（分别测试 `Aurora` 与 `Grid` / `Crt`），目视确认**无画面上下倒置、无 R/B 偏色、动效丝滑接近/稳定 60 FPS**。
  2. 打开系统菜单上下快速滚动、切换设置项，确认顶栏不透明且菜单动效流畅。
  3. 抓取运行日志与 `bench` 帧率/耗时数据（如有开启 bench 或查看 `/tmp/fluxui.log`）：
     ```powershell
     adb shell 'tail -n 60 /tmp/fluxui.log; ls -la /mnt/sdcard/.fluxui/shader-cache/ 2>/dev/null || true'
     ```
     确认缓存目录下已生成 `dynamic_bg_v1.bin` 与 `dynamic_bg_blit_v1.bin`。

### 3. 软休眠最暗白灯慢呼吸指示 + 唤醒完整恢复
- **改动说明**：插着 USB-C / 充电时按休眠进入软休眠（保持 ADB 不断连），摇杆灯强制切为**最暗白灯慢呼吸**（`bri 1` + `mode breath_w`，绕过用户关闭灯效或预览锁），与真关机/死机明确区分；拔掉 USB-C 进真 S3 深度休眠时摇杆灯熄灭（`brightness(0)`）。
- **验收步骤**：
  1. **插着 USB-C**，分别在「摇杆灯开启（任意自定义色/彩虹）」与「摇杆灯关闭」两种状态下触发休眠：
     - 确认屏幕熄灭、`/tmp/fluxui.log` 出现 `FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected`；
     - 确认摇杆灯切换为**最暗白灯慢呼吸**，且 `adb shell` 仍可连通；
     - 按键/电源键唤醒后，确认摇杆灯完整恢复到休眠前的灯效、颜色、亮度与开关状态。
  2. **拔掉 USB-C** 触发休眠，确认进入真 S3（摇杆灯完全熄灭），短按电源键可正常唤醒并恢复用户灯效。
  3. 留存日志片段：
     ```powershell
     adb shell 'grep -iE "sleep|wake|soft sleep|led" /tmp/fluxui.log | tail -n 30'
     ```

## 顺手回归项（源自 `docs/TODO.md`，可按时间选测）

- **全量冷启与基础特性**：`160ms` crossfade 无黑闪、`2500ms` 呼吸灯与切平台波谷换色、7 色平台强调色 + Ports 冰白/彩虹灯、三端 `HOME + Vol+/-` 调亮度、SD 卡关机放电（`vcc_sd 150ms`）。
- **局内存档 CRC32 哈希保护**（`FluxUI` PR #135）：改动 `.srm` 后重启游戏确认跳过旧 `.resume.state` 并弹 3 秒 Toast。
- **`baseos_panel` 单次 VPLL 锁频**（`FluxOS` PR #135/#137）：核查 `safe_min_mhz=55000` 及 59.727 / 60.098 Hz 无水波纹。
- **`rk817` `dsoc`/`rsoc` 自动对齐** & **S3 深度休眠过夜功耗** & **`ruffle-leafos`（`Games/flash`）**。

## Execution Report & Open Questions（由 Antigravity 回填）

> **实测构建说明**：`FluxOS` Run #463（`3f0c5731`）在 PR #160 合入 `main` 时被并发策略取消，已由内容完全一致的 **Run #465**（`main @ a59350de0064afc1e72ec1953f92c829c9ee5f24`，[Actions Run #465](https://github.com/dengzhan007/FluxOS/actions/runs/52547656243)，仅比 `3f0c5731` 多出 PR #160 的 `docs/HANDOFF.md` 文档更新，内含 `FluxUI` PR #159）接替构建并通过全绿（5/5 job）。全程**零本地编译、零源码修改**。

### 1. 刷入 Run #465 整合固件、清理 override 与 eMMC 零写入核验 — **PASS**
- 通过 A/B OTA（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`122,859,520 bytes`）从 slot B 升级至 **slot A**：
  - `BASEOS_BUILD=a59350de0064afc1e72ec1953f92c829c9ee5f24`
  - `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`, `trial: none (committed)`, `payload: none on the card`（自动清理）。
- **override 与旧备份**：`/data/fluxui-override/` 为空（已执行 `rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync`）；新槽位 `/opt/fluxui/bin/` 仅含干净 `fluxui`（`11312880` bytes）与 `linksave`，旧备份 `fluxui.bak-pre-pr157` 已随切槽清除。
- **运行进程**：`PID 256 /opt/fluxui/bin/fluxui --platforms /opt/fluxui/config/platforms.toml --games /mnt/sdcard/Roms`。
- **eMMC 零写入**（`/sys/block/mmcblk0/stat`，第 5–8 列严格为 **`0 / 0 / 0 / 0`**）：
  - 升级前：`3863 144 12508 575 0 0 0 0 0 687 575 0 0 0 0 0 0`
  - 升级冷启后：`3842 107 11220 576 0 0 0 0 0 704 576 0 0 0 0 0 0`
  - 全程验收结束复核：`4788 1029 102826 1295 0 0 0 0 0 1887 1295 0 0 0 0 0 0`
- **冷启耗时**（首次 OTA 启动）：`uptime_start=3160ms uptime_ui=4410ms total=1253ms`（`crossfade_ms=100`, `theme=editorial-dark`）；重启热缓存 `total=310ms`。

### 2. 动态壁纸降分辨率 FBO + 系统菜单缓存 — **PARTIAL（缓存/画面/菜单 PASS，壁纸长期观感 FAIL：定位到 `mediump float u_time` 精度崩塌 + 30 FPS 硬上限）**
- **着色器缓存 — PASS**：`/mnt/sdcard/.fluxui/shader-cache/` 已生成：
  - `dynamic_bg_blit_v1.bin`（`2052` bytes，首次冷启编译 `lazy DynamicBgShader loaded in 95ms (cache=miss)`）
  - `dynamic_bg_v1.bin`（`10244` bytes）
  - 后续重启稳定命中缓存：`lazy DynamicBgShader loaded in 1ms (cache=hit)`、`lazy OverlayShader loaded in 0ms (cache=hit)`。
- **画面方向与色彩 — PASS**：实机目视确认 `Aurora`（`256×192`）与 `Grid`/`Crt`（`512×384`）无上下倒置、无 R/B 偏色。
- **系统菜单（`sys_menu`）缓存与滚动 — PASS**：顶栏不透明，上下快速滚动流畅。
- **`FLUXUI_BENCH_FPS=1` 实机基准数据**（Mali-G52 仅运行在最低频 GPU `300 MHz` / CPU `1008 MHz`）：

  | 预设 | 离屏 FBO | 首帧 `render` | 稳态 `present` | 理论上限 | 实际 `wall` (20f) | 实际 FPS |
  |---|---|---|---|---|---|---|
  | `aurora` | `256×192` | `2.57ms` | `6.02–6.83ms` | ~146–166 FPS | `667–668ms` | **30.0 FPS** |
  | `grid` | `512×384` | `2.53ms` | `6.68–6.80ms` | ~147–150 FPS | `667–670ms` | **30.0 FPS** |
  | `crt` | `512×384` | `2.70ms` | `6.75–6.82ms` | ~147–148 FPS | `667–670ms` | **30.0 FPS** |
  | `starfield` | `256×192` | `2.53ms` | `6.69–6.84ms` | ~146–149 FPS | `665–669ms` | **30.0 FPS** |
  | `waves` | `256×192` | `2.56ms` | `6.21–6.70ms` | ~149–161 FPS | `663–669ms` | **30.0 FPS** |

- **FAIL · 实机动态壁纸运行数分钟后“掉到几帧”（切预设又变流畅，过一会儿又掉到几帧）**：
  - **真凶（已源码实锤）**：`dengzhan007/FluxUI` 的 `crates/flux-app/src/sdl2/dynamic_bg.rs:42-45` 声明了 `precision mediump float;` 且 `uniform float u_time;` **无 `highp` 修饰**，同时 `crates/flux-app/src/ui/state.rs` 的 `time_secs = elapsed` **未做周期取模/wrap**。
  - 在 Mali-G52 上 `mediump float` 为 IEEE fp16（10 位尾数）：运行超过 `64s` 步长变为 `0.0625s`、`128s` 变为 `0.125s`、`256s` 变为 `0.25s`（肉眼仅 ~4 FPS）、`512s` 变为 `0.5s`（~2 FPS）。切换预设会重置 `dynamic_bg_epoch = Instant::now()` 导致短暂恢复流畅，几分钟后再次崩塌。
  - 同文件 `crt` 预设 `sin(uv.y * 768.0 * 3.14159)` 在 `mediump` 下也已严重超精度（`2412` 附近 fp16 步长 `2.0`）。
  - **建议修复（交给 `Gemini-Web`）**：将 `dynamic_bg.rs` 改为 `#ifdef GL_FRAGMENT_PRECISION_HIGH` → `precision highp float;`（或显式 `uniform highp float u_time;` + `highp` 坐标计算），并在 `state.rs` 中对 `elapsed` 做安全取模（同时评估是否将 `crates/flux-mod/src/layout.rs` 中 `ThemeBackground::effective_shader_fps()` 默认值从 `30` 提至 `60`——实测 GPU `300 MHz` 单帧仅 `6.0–6.8ms`，完全具备 60 FPS 余量）。

### 3. 软休眠白灯呼吸指示 + 唤醒恢复 — **PARTIAL（自动息屏软休眠与唤醒恢复 PASS，发现 2 项问题）**
- **插 USB-C 自动息屏（`sleep_timeout_secs = 180`，`led_enabled = true`）— PASS（呼吸频率见下方问题）**：
  - 屏幕熄灭（`backlight=0`），`vcc-led/enable=1`，ADB 保持在线。
  - `/tmp/fluxui.log` 命中：`FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected`。
  - 唤醒后摇杆灯完整恢复为休眠前的灯效/亮度/开关状态。
- **拔掉 USB-C 真 S3 — PASS**（由用户实机触发确认）。
- **FAIL · 问题 A：插着 USB-C 按电源键也进入了真 S3（仅自动息屏进了软休眠）**：
  - **真凶（已源码实锤）**：`dengzhan007/FluxUI` 的 `crates/flux-app/src/ui/mod.rs` 中：
    - 第 `1585-1586` 行（自动息屏）正确传递 `let allow_deep_sleep = !hwctrl::is_external_power_or_charging();`
    - 第 `1630-1639` 行（`InputAction::PowerButton`）**硬编码传入 `allow_deep_sleep = true`**！
    - 第 `1769-1778` 行（电源菜单休眠）同样**硬编码传入 `allow_deep_sleep = true`**！
  - **建议修复（交给 `Gemini-Web`）**：将 `1639`、`1778` 行改为 `!hwctrl::is_external_power_or_charging()`。
- **问题 B：软休眠白灯“在呼吸，但不慢”**：
  - **原因确认**：`LedClient::set_soft_sleep_indicator()` 发送 `bri 1` + `mode breath_w`。在 `FluxOS` 的 `src/baseos-ledd.c:671` 中，`breath_w`（`LED_BREATH_R_B_G = 23`）是 **MCU 原生硬件呼吸**，固件固定周期约为 **`~2s`**，无法通过串口指令放慢。
  - **待拍板**：若需真正缓慢呼吸，需在 `baseos-ledd` 增加软件低频 `bri` 呼吸；或接受 `~2s` 硬件周期并修正文档文案。
- **未测项**：插 USB-C 且 `led_enabled = false` 状态下的软休眠（建议修完问题 A 后用电源键一并复核）。

### 4. 顺手核查项
- `baseos-refresh status`：`stock_mhz=59851`, `dclk_hz=61000000`, `vpll_hz=610000000`, `div=10`, `safe_min_mhz=55000`, `safe_max_mhz=60500`, `allow_unsafe=0`, `revert_ms=7000`, `revert_pending=0`（参数已生效，59.727/60.098 Hz 水波纹目视待下轮专项复核）。
- 实机游玩 `逆转裁判3`（GBA / `mgba_libretro.so`）日志确认 `fps=59.7275Hz (pace=16743us)`、`prewarm_ms=20ms`、`auto_load_ms=Some(12)ms`、退出自动保存 `.resume.state` 与 `.srm` 正常。
- 其余待复核项（`.srm` CRC32 变更弹窗、`rk817` `dsoc`/`rsoc` 自动对齐、`ruffle-leafos`、S3 过夜功耗）本轮未测，保持待勾选。

### Open Questions（交 `Gemini-Web` 决策与修复）
1. `FluxUI` 修复：`dynamic_bg.rs` 升 `highp float` + `state.rs` `time_secs` 取模（并评估 `effective_shader_fps()` 默认 `30 → 60`）。
2. `FluxUI` 修复：`ui/mod.rs:1639`（`PowerButton`）与 `ui/mod.rs:1778`（电源菜单休眠）改为 `!hwctrl::is_external_power_or_charging()`。
3. 软休眠白灯：保留 MCU 原生 `~2s` `breath_w`，还是在 `baseos-ledd` 中新增软件慢呼吸？
