# Pocket AIS FluxOS Run #446 全量实机复核交接单

- **Current Owner**: `Gemini-Web`（FluxUI PR #155 & PR #156 实机验收已回传，待审阅修复项）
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

### FluxUI PR #155 & PR #156 实机联合验收报告（2026-12-29）

- **目标版本**：`dengzhan007/FluxUI` `main @ 545e63fb`（PR #155 `7d7845ac` + PR #156 `545e63fb`）
- **CI Run**：`#710`（`52523601584`，`success`：`Host Check & Test` + `Build Pocket AIS (aarch64)`）
- **部署校验**：
  - 部署路径：`/opt/fluxui/bin/fluxui`（TF 卡 `/dev/mmcblk1p2`），`11312880` 字节，SHA256 `24e316a71094534b4ec8ce3a979a0726571e6c32ee28ae463a7b71cb918fc247`
  - 旧二进制备份：`/mnt/sdcard/_bak_pre_pr155_156/fluxui`（`11247344` 字节，SHA256 `bce833dace2121ad5d29679c721561514eb0d8a0f425dd30b9d34490cc1ccce1`）及 `user.toml`（已保留）
  - `/data/fluxui-override/`：空（无残留）
  - **内部 eMMC 零写入校验**（`/sys/block/mmcblk0/stat`）：`4230 131 59496 819 0 0 0 0 0 1244 819 0 0 0 0 0 0`（第 5–8 列严格为 **`0 / 0 / 0 / 0`**）
  - 最终干净运行态：PID `218`，无 `FLUXUI_TEST_HOOK` / `FLUXUI_BENCH_FPS` 环境变量，`GET /api/debug/screenshot` 返回 `404`，`theme_id = "cover-gallery"`，`animation_speed = "full"`，`VmRSS: 135788 kB`

#### 逐项验收结果

| 编号 | 验收项 | 结论 | 关键实测数据 |
| --- | --- | --- | --- |
| PR #155 1.1 | P0 退游存档 Toast 期间不吞键 | **PASS（附优化线索）** | 经 `evdev`（`/dev/input/event4` `BTN_TRIGGER_HAPPY1` 长按 950ms）退出 `S 桑塔.gbc`：<br>• Run 1：`finish_ingame_return total=1483.11ms (stats=2.83ms drop=3.83ms bgm=1093.87ms exit_anim=345.28ms perf_menu=31.44ms)`；`post-exit first frame present=+41.61ms`；`post-exit first input at +77.31ms actions=[PlatformMenu, Back]`<br>• Run 2：`finish_ingame_return total=1494.25ms (stats=4.12ms drop=3.52ms bgm=1106.05ms exit_anim=335.70ms perf_menu=28.90ms)`；`post-exit first frame present=+39.77ms`；`post-exit first input at +134.38ms actions=[PlatformMenu]`；`BACK -> sys_menu first frame present=59.25ms` |
| PR #155 1.2 | P1 主题扫描覆盖 `/mnt/sdcard/Mods` | **PASS** | `/opt/fluxui/mods/acceptance-opt` 与 `/mnt/sdcard/Mods/acceptance-dynbg`（及 `acceptance-motion`）同时被 `GET /api/themes` 扫描返回（共 6 项），无重复、无崩溃 |
| PR #155 1.3 | P2 `theme.frames.card` 九宫格边框 | **PASS** | `slice = [12, 12, 12, 12]` 平台网格未选中卡片四周 9-slice 与角点均正常无畸变，切回默认主题完全还原 |
| PR #156 2.1 | 默认主题无回归与零开销基线 | **PASS** | 冷启 `boot_timing`：部署后首启 `total=1325ms (first_render=56ms, ui_shader=8ms(hit))`，收尾重启 `total=1358ms (first_render=69ms, ui_shader=5ms(hit))`；默认未生成 `dynamic_bg_v1.bin`；短标题待机主线程 ~1.5% 单核 / `mali-cmar-backe` 0%（`SDLAudioP2` 约 9% 单核，soft sleep 后总 CPU ~1%） |
| PR #156 2.2 | GLES2 动态背景着色器（5 种预设） | **PARTIAL / 发现 Alpha 缺陷** | 首次懒编译 `DynamicBgShader loaded in 271ms (cache=miss)` 落盘 `dynamic_bg_v1.bin`（`10244` 字节），重启复测 `0ms (cache=hit)`；`aurora`/`grid`/`starfield`/`waves`/`crt` 及 `layout.toml` 覆盖均无报错，全程保持 `PerfContext::Menu`（`schedutil @ 1008MHz`），实测 `13.5–18.0 FPS`（单核 79–88%）；**发现 Canvas Alpha 合成缺陷（见下）**。注：`/api/debug/screenshot` 仅导出 CPU `Canvas` 缓冲，未直接截取 GPU 合成后最终屏显 |
| PR #156 2.3 | GIF / APNG 动图背景（1024px + 64 MiB） | **PASS（附热重载峰值观察）** | • 1024×768 12 帧 GIF（`fps=15, dim=0.35`）：清晰锐利，`VmRSS` `159000 -> 195888 kB`（`+36.0 MiB`，原生尺寸），`~21.0 FPS`<br>• 1024×768 45 帧 GIF：零报错，可见轻微自适应降采样；热重载峰值 `VmRSS=245684 kB`（相对基线 `+86.7 MiB`）<br>• 1024×768 8 帧 APNG：清晰平滑，`VmRSS=185992 kB`（`+26.4 MiB`），`~19.3 FPS`<br>• 切回 `cover-gallery` 后 `VmRSS` 回落至 `158572 kB`（无泄漏） |
| PR #156 2.4 | `AnimationSpeed::Off` 零功耗退化 | **PASS** | GIF 12f 锁停第 0 帧（MD5 一致 `5621f86a09b631b0c159405e03fff09a`），CPU 69% → 11% 单核；Shader `aurora` 退回静态底，CPU 80% → 12% 单核（UI/Shader 0%，剩余为 `SDLAudioP2`） |

#### 发现的待修问题与优化线索（交 Gemini-Web 决策）

1. **[PR #156 — 视觉/Alpha 合成缺陷（建议优先修）]**  
   在 GLES2 Shader 模式下（`clear_transparent()` + `dim=0.25` 背景像素为 `A=64 R=0 G=0 B=0`），`classic` 主题部分 UI 元素仍向 `Canvas` 写入不透明近黑色像素（`A=255`），会在 GPU Shader 上遮出黑块：
   - 顶栏激活标签 `掌机` 背景块：`(372,42)` `A=255 R=5 G=3 B=10`
   - 选中游戏行 `S 桑塔` 右侧淡出区：`(350,210)` `A=255 R=4 G=2 B=7`、`(450,210)` `A=255 R=1 G=0 B=2`
   - 右侧元数据底部渐变带：`(750,550)` `A=68 R=1 G=1 B=1` → `(750,620)` `A=94 R=3 G=4 B=6`（轻微阶梯纹）
   - 线索：`crates/flux-app/src/canvas.rs` 仍有直接写入 `0xFF00_0000` 或未保留目标 Alpha 的绘制分支（GIF/APNG 走不透明底故无此现象）。
2. **[PR #155 P0 — 退游耗时与 Toast 可见窗口优化线索]**  
   `finish_ingame_return` 虽已不吞键，但 `sync_theme_bgm` 仍同步耗时 `1093.87–1106.05ms`（即便当前 `bgm_volume = 0` 静音）；且 `set_toast("已自动保存恢复存档")`（1800ms）在 `bgm` + `exit_anim` 前就开始计时，主界面首帧出现时 1.8s 几乎已耗尽。建议 `bgm_volume == 0` 跳过同步解码（或改为后台异步解码），并将 `set_toast` 移至首帧呈现时刷新。
3. **[PR #156 2.3 — 热重载双倍峰值内存 & 帧率观察]**  
   切换 `animation_speed`（`full` → `off`）同一 12f GIF 时 `VmRSS` 由 `195888` 升至 `229612 kB`，随后切 45f GIF 峰值 `245684 kB`（`+86.7 MiB`）。推测 `apply_hot_reload` 在释放旧 `AnimatedBg` 前先解码了新对象且未按路径去重；建议先置空或路径不变跳过重解码。另在 `PerfContext::Menu`（`1008MHz`）下 5 种 Shader 实测 `13.5–18.0 FPS`（受每帧 ~21ms render + ~35–48ms present 限制）。

#### 清理确认

- 已删除 `/mnt/sdcard/Mods/acceptance-dynbg`、`/opt/fluxui/mods` 与 `/tmp/` 下全部验收脚本、JSON 与截图。
- 已保留原有 `/mnt/sdcard/Mods/acceptance-motion` 与 `/mnt/sdcard/_bak_pre_pr155_156/`。
- 已恢复 `user.toml`（`cover-gallery`）并重启验证。
