# Pocket AIS FluxOS Run #446 全量实机复核交接单

- **Current Owner**: `Gemini-Web`（FluxUI PR #157 实机复测与验收已回传，待审阅 `marquee_active` 旁路优化及弹窗/1008MHz 帧率）
- **Active Build**: `dengzhan007/FluxOS` Actions **Run #446**（`main @ 111f0cb4`，含 `FluxOS` PR #147–#151 + `FluxUI` PR #140–#149）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)（全部 6 项真机待复核任务）
- **历史基线参考**：Wave 1–4 冷启动优化已收官归档（`FluxUI total 1334–1338ms`，`uptime_ui ~2520ms`，eMMC 写计数 `0/0/0/0`，见 git 历史提交 `111f0cb4` 之前的 `docs/HANDOFF.md`）。
- **交接日期**：`2026-12-28`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程零本地编译、零源码修改（本交接单仅做固件刷入与真机复核）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 实机复核任务清单（共 6 项）

### 1. 刷入 Run #446 整合固件、清理 override 与新特性验收
1. 下载 `FluxOS` Run #446 产物并通过 Web OTA 或 TF 卡刷入 Pocket AIS。
2. 删除机内历史 override 二进制及旧备份，随后冷启一次：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync'
   ```
3. 冷启后核验 eMMC 零写入与版本运行状态：
   ```powershell
   adb shell 'cat /sys/block/mmcblk0/stat; ls -la /data/fluxui-override/ 2>/dev/null || true; cat /run/boot-first-frame 2>/dev/null || true'
   ```
4. 实机目视与按键复核：
   - **冷启过渡**：`160ms` crossfade 淡入无黑闪。
   - **摇杆灯与呼吸节奏**：默认开机呼吸周期 `2500ms`；切平台在熄灭波谷处换色（不在亮灯中途突兀跳色）；唤醒 / 音频超时后保持当前灯效模式。
   - **7 色强调色与 Ports 冰白 + 彩虹灯**：检查平台列表相邻平台无同色；Ports 平台为冰白强调色 + 默认彩虹摇杆灯；在端内设置与 Web 管理台测试任意平台自定义摇杆灯（含彩虹）。
   - **全局 `HOME + 音量键` 调亮度**：分别在**主界面**、**直启核心**（如 GBA）、**外置模拟器**（如 PPSSPP / SS）中按 `HOME + Vol+/-`，确认亮度条弹出且亮度生效、不误触 `HOME` 菜单；打开帮助页核对热键说明已更新。
   - **SD 卡关机掉电放电（`FluxOS` PR #150）**：执行 2 次关机再开机，确认无卡死、无掉卡、无 FAT 报错。

### 2. 局内存档 CRC32 哈希保护（`FluxUI` PR #135）
1. 启动任一直启游戏（如 GBA）并正常退出，生成 `.resume.state` 与 `.guard.json`。
2. 通过 `adb` 或 Web/SMB 改动该游戏对应的 `.srm`（至少改 1 字节，或先备份再写入测试字节，测完还原）：
   ```powershell
   adb shell 'ls -la /mnt/sdcard/Saves/*/*.guard.json 2>/dev/null | head -n 10'
   ```
3. 重新进入该游戏，确认跳过旧 `.resume.state`（从局内存档正常启动）并弹出 3 秒 Toast：**「检测到局内存档已更新，已跳过旧自动存档」**。

### 3. `baseos_panel` 实时刷新率单次 VPLL 锁频复核（`FluxOS` PR #135 / #137）
1. 核对面板刷新率 sysfs 参数（确认 `safe_min_mhz=55000`）：
   ```powershell
   adb shell 'cat /sys/kernel/baseos_panel/info /sys/kernel/baseos_panel/safe_min_mhz /sys/kernel/baseos_panel/refresh_mhz 2>/dev/null'
   ```
2. 实机测试切至 **59.727 Hz（GBA）** 与 **60.098 Hz（FC/SFC NTSC）**，目视确认无画面偏移、无水波纹/失步，退出游戏后恢复出厂 `59.85 Hz`。

### 4. `rk817` 电量 `dsoc`/`rsoc` 冷启自动对齐（`FluxOS` PR #135 `0010` 补丁）
1. 冷启后抓取 `rk817` 电量日志与当前节点值：
   ```powershell
   adb shell 'dmesg | grep -iE "rk817|dsoc|rsoc|battery"; cat /sys/class/power_supply/battery/capacity /sys/class/power_supply/battery/voltage_now 2>/dev/null'
   ```
2. 确认若存在 `dsoc` 与健康 `rsoc` 偏差 ≥ 25%，已触发一次性自动对齐；若当前本来已一致，记录当前 `capacity` / `voltage_now` 实测值。

### 5. S3 深度休眠待机功耗实测
1. 拔掉 USB-C，记录休眠前电量百分比与时间，进入 S3 深度休眠静置 **2 小时以上（或过夜）**。
2. 唤醒后记录剩余电量、计算每小时掉电率，并验证唤醒后 **Wi-Fi（`aic8800_fdrv`）**、**音频（RK817）**、**UART1 摇杆灯** 与 **手柄按键** 均完整恢复：
   ```powershell
   adb shell 'dmesg | grep -iE "suspend|resume|aic8800|rk817|uart|joystick" | tail -n 40'
   ```

### 6. `ruffle-leafos`（Flash 平台 `Games/flash`）实机复核
1. 放入至少 1 个测试 `.swf` 到 `/mnt/sdcard/Games/flash/`，在 FluxUI 中启动 `flash` 平台游戏。
2. 验证运行流畅度及 `HOME` / `BACK` 按键退出回 FluxUI 是否正常。

## Execution Report & Open Questions（由 Antigravity 回填）

> 验证完成后请在此处按 1–6 项回填 **PASS / FAIL**、关键日志片段与 eMMC 写计数（`0/0/0/0`），将顶部 `Current Owner` 改回 `Gemini-Web`，并在 `dengzhan007/FluxOS` 提 PR 到 `main`（同时同步勾选 `docs/TODO.md` 中已通过项）。
### FluxUI PR #157 实机复测与验收报告（2026-12-29）

- **目标版本**：`dengzhan007/FluxUI` `main @ cff8668b`（PR #157）
- **CI Run**：`#712`（`52529122028`，`success`：`Host Check & Test` + `Build Pocket AIS (aarch64)`）
- **部署与安全红线校验**：
  - 部署路径：仅 TF 卡 `/opt/fluxui/bin/fluxui`（`PARTUUID=614e0000-0000`），`11312880` 字节，SHA256 `a1884a415f8d0abef1f68c35934f9466267329c55d8215e10c324bc2a6579374`
  - 旧版备份：`/opt/fluxui/bin/fluxui.bak-pre-pr157`（SHA256 `24e316a71094534b4ec8ce3a979a0726571e6c32ee28ae463a7b71cb918fc247`）
  - `/data/fluxui-override/`：部署前、后、验收后均为空目录
  - **内部 eMMC 零写入校验**（`/sys/block/mmcblk0/stat` 第 5–8 列）：
    - 部署前：`4230 131 59496 819 0 0 0 0 0 1244 819 0 0 0 0 0 0`（写计数 **`0 / 0 / 0 / 0`**）
    - 部署后：`4230 131 59496 819 0 0 0 0 0 1244 819 0 0 0 0 0 0`（写计数 **`0 / 0 / 0 / 0`**）
    - 验收后：`5504 2345 162950 1624 0 0 0 0 0 2474 1624 0 0 0 0 0 0`（写计数 **`0 / 0 / 0 / 0`**）
  - 验收后干净运行态：`fluxui` PID `671`（`frontend-session` PID `668`），`theme_id = "cover-gallery"`，`animation_speed = "full"`，`last_category = "handheld"`，`last_platform_id = "gba"`，`bgm_enabled = true`，`bgm_volume = 0`，`VmRSS: 72184 kB`，环境中无 `FLUXUI_BENCH_FPS` / `FLUXUI_TEST_HOOK` 残留；临时测试主题 `/mnt/sdcard/Mods/zz-test-{shader,anim-bg}` 与 `/tmp/*` 脚本已全部清理。

#### 5 项复测结果汇总

| 优先级 | 验收项 | 结论 | 实测关键数据 |
| --- | --- | --- | --- |
| P0 | 默认 `cover-gallery` 帧率与 `render`（`1008MHz` `FLUXUI_BENCH_FPS=1`，无 `TEST_HOOK`） | **PARTIAL（未全面稳锁 60 FPS）** | 列表滚动 `render=11.09–11.28ms`（离散按键唤醒相位 `present=9.49–9.67ms`、`~47.8–48.4 FPS`）；`R1/L1` 切平台稳态 `render=9.91–15.82ms`、`present=5.78–6.84ms`（`45.8–63.6 FPS`，稳态 `57.4–63.6 FPS`）；同脚本 A/B 对比旧版 `BACK -> sys_menu` 首帧 `render=34.27–45.77ms` vs 旧 `36.92–49.92ms`（快约 10–15%），`sys_menu` 20f `render=24.51–30.17ms`（`27.1–31.5 FPS`）与旧版 `23.75–29.47ms` 接近；冷启动 `first_render=46ms@2016MHz`（旧 `69ms`，`list` `19ms→7ms`）。 |
| P0 | GLES2 Shader 模式 Alpha 采样与元数据底部渐变 | **PASS** | 经典模式 `aurora`（`dim=0.35`，底色 `A=89`）未预乘 Canvas RGBA：掌机 tab `(372,42)` `R=12 G=27 B=0 A=95`（`x=360..410` 单调 `100→89`）；选中行右侧 `(350,210)` `A=100` / `(450,210)` `A=91`（`x=300..500` 单调 `105→89`）；`badTab=0`、`badRow=0`（无 `A=255` 近黑块）；元数据底部渐变 `y=595..705`（排除 `y=590` 边框 `A=204`）共 `58` 个唯一 Alpha 级、`maxStep=2`（`A=105→163` 平滑无阶梯纹）。 |
| P1 | `1008MHz` 下 5 种 Shader 预设 `present_dynamic_bg_cached`（对比旧版 `13.5–18.0 FPS`） | **PASS（cached 路径）+ 发现旁路问题** | `marquee_active == false` 时全部命中 `render=0.00ms`（`fps=30`）：`aurora` `present=13.29–13.61ms`（预算 `73.5–75.2 FPS`，`wall=664–670ms`/锁 `30.0 FPS`）、`grid` `12.43–12.51ms`（预算 `80.0–80.5 FPS`，`wall=668–669ms`）、`starfield` `13.08–13.69ms`（预算 `73.0–76.4 FPS`，`wall=666–672ms`）、`waves` 首窗 `14.79ms`（预算 `67.6 FPS`，`wall=667ms`）、`crt` `13.51–13.68ms`（预算 `73.1–74.0 FPS`，`wall=725–731ms`）；加测 `aurora fps=60` 达 `wall=334–349ms/20f`（VSync 满锁 `57.3–59.9 FPS`）。**限制说明**：本次未通过 `glReadPixels` 或真机肉眼检查最终 GLES2 scanout 画面，建议用户目视确认无残影/花屏。 |
| P1 | `bgm_enabled=true` & `bgm_volume=0` 下 GBC 退游 `bgm` 耗时与 Toast | **PASS** | 机内存在 `/mnt/sdcard/Bgm/default.mp3`。GBC（`S 桑塔.gbc`）两次退游 `finish_ingame_return`：`total=363.56ms`（`stats=2.88ms drop=4.69ms bgm=0.01ms exit_anim=336.48ms perf_menu=14.90ms`）与 `total=396.40ms`（`bgm=0.01ms`），GB 对照 `bgm=0.01ms`，远低于 `<5ms`。Toast 区域（`x=300..724, y=600..695`）像素差 `diffPx=3558` 从 `t=+436ms` 持续至 `+1847ms`，`+2124ms` 清零（主界面完整显示约 `~1800ms`）；退游后立即按键 `post-exit first input at +71.17ms actions=[Down]`，`led_color` 即时从 `magenta`→`white`，不吞键。 |
| P1 | 1024×768 动图背景热重载与 `animation_speed` 切换 `VmRSS`（对比旧版 `245684 kB`） | **PASS** | 临时 1024×768×12f（`36 MiB` 解码缓冲）GIF，20ms 高频采样 500 点：基线 `cover-gallery` `VmRSS=71928 kB` / `VmHWM=76300 kB`；加载动图 `111344 kB`；`animation_speed` `full→fast→off→full` 依次 `112484 / 112988 / 113756 kB`；切回 `cover-gallery` 回落 `73992 kB`；二次热切动图峰值 **`VmHWM=113776 kB`**（较旧版 `245684 kB` 降 **`131908 kB` / `-53.7%`**），再切回默认回落 `73992 kB`，无双倍帧缓冲尖峰。 |

#### 待上游（Gemini-Web）拍板的开放问题

1. **`marquee_active == true` 绕开 `present_dynamic_bg_cached`**：在 `handheld` 默认列表（选中项标题较长溢出）下，`crates/flux-app/src/ui/mod.rs`（`marquee_active` 判断）每帧保持 `animating = true`，导致 5 种 Shader 预设全部退回全量 CPU `render_frame`（`render=24.5–26.2ms`、`present=16.3–23.1ms`、实际 `20.6–24.4 FPS`）。建议评估将跑马灯文字与 Shader 背景分层缓存或降低跑马灯触发下的背景重绘开销。
2. **`1008MHz` 下 `cover-gallery` 弹窗帧率**：`sys_menu` 连续动画期间 `render=24.51–30.17ms`（`~27–31.5 FPS`），如希望弹窗也达到 60 FPS，需评估 `MenuAnim` 升频策略或减少弹窗全屏遮罩/列表重绘成本。
3. **最终 GLES2 scanout 残影/花屏目视复核**：本次自动化抓图仅采样 CPU `Canvas` RGBA，请真机切一次带 Shader 的主题确认无屏幕残影/花屏。
