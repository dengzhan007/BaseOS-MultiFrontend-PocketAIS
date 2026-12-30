# Pocket AIS FluxOS + FluxUI PR #165 & PR #173 实机验收交接单

- **Current Owner**: `Gemini-Web`（已完成 Run #497 实机联合验收，回填 5 项结果、180 点频点采样、`FLUXUI_BENCH_FPS=1` 实时帧率日志 359 组样本、eMMC 零写入与两项根因线索，交回上游跟进）
- **Active Build**:
  - `dengzhan007/FluxOS` `main` 最新绿灯 `Build Pocket AIS` 产物（合入 PR #173 `.seeded-community-v5` 自动清理旧 `rocknix.png`）
  - 内含 `dengzhan007/FluxUI` [PR #165](https://github.com/dengzhan007/FluxUI/pull/165)（遮罩精简 v5 + 缩放模式严格隔离与 GBA 原生比例修复 + `waves` 翻页 `MenuAnim→Max` 提速 + 进出游戏滤镜/校色过渡同步 + 统一「背景壁纸」单入口与通用「背景暗化遮罩」）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)
- **交接日期**：`2026-12-30`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程**零本地编译、零源码修改**（本交接单仅做固件刷入、真机验收与报告回填；任何代码修复均交回 `Gemini-Web` 在云端完成并过 CI）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 本次联合验收项

### 1. 刷入最新整合固件、清理 override、eMMC 零写入与 `.seeded-community-v5` 裁剪核验
1. 确认 `FluxOS` `main` 最新 `Build Pocket AIS` 绿灯后，下载产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，通过 A/B OTA 刷入 Pocket AIS 并重启切槽。
2. OTA 首次进入桌面后直接检查（**不要手动拷贝/删除**）：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui && sync; cat /etc/baseos-release 2>/dev/null || true; cat /sys/block/mmcblk0/stat; ls -la /mnt/sdcard/Bezels/.seeded*; find /mnt/sdcard/Bezels/integer /mnt/sdcard/Bezels/fit -name "*.png" | wc -l; ls /mnt/sdcard/Bezels/integer/gb/rocknix.png /mnt/sdcard/Bezels/fit/gb/rocknix.png /mnt/sdcard/Bezels/integer/gba/rocknix.png /mnt/sdcard/Bezels/fit/gba/rocknix.png /mnt/sdcard/Bezels/integer/psp/rocknix.png /mnt/sdcard/Bezels/fit/psp/rocknix.png 2>&1 || true'
   ```
3. 确认：
   - `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**；
   - `/mnt/sdcard/Bezels/.seeded-community-v5` 存在；
   - 6 个旧 `rocknix.png`（`{integer,fit}/{gb,gba,psp}/rocknix.png`）均已自动删除（`No such file or directory`），`integer/` + `fit/` 下 PNG 总数为 **152** 张；
   - 二次冷启 `boot_timing` 与 Run #491 基线（`1245ms`）持平无回退。

### 2. 遮罩缩放模式隔离与 GBA 原生比例验收（FluxUI PR #165）
- **修复内容**：
  - 主菜单 `cycle_platform_bezel` 改为按当前平台 `AspectMode` 扫描 `integer/<plat>/` 或 `fit/<plat>/`，不再把 `integer` 遮罩混入 `fit`；
  - `fit/gba/mugwomp_gba.png` 与 `fit/gba/mugwomp_gba_sp.png` 取消 `(1024, 683)` 纵向压扁，保留原生 `1024×768` 比例，由 `ViewportAlign::Auto` 自动吸附透明窗口；
  - 游戏内 `HOME + A` 面板 `format_panel_bezel_label` 当另一模式残留文件名在当前模式不存在时，回退显示 `自动`。
- **验收步骤**：
  1. 在 **主菜单平台设置** 与 **GBA 游戏内 `HOME + A`** 中分别切换 **保持比例（fit）** 与 **整数缩放（integer）**：
     - 保持比例下仅能选到 `fit/gba/` 里的样式（含 `sky_og`、`sky_holographic`、`krutz_*`、`mugwomp_gba`、`mugwomp_gba_sp`，**无** `integer` 独占样式如 `krutz_celebi`/`krutz_mario_luigi`）；
     - 在整数缩放选中仅 `integer` 存在的样式后切回保持比例，画面切回 `fit` 默认遮罩且面板正确显示 **`自动`**。
  2. 在 GBA 保持比例下分别预览 `mugwomp_gba` 与 `mugwomp_gba_sp`，目视确认底部 `GAME BOY ADVANCE` / `SP` LOGO 比例端正无压扁，且游戏画面与边框窗口对齐无裁切。

### 3. `waves` 动态背景快速翻页满帧验收（FluxUI PR #165）
- **修复内容**：
  - `PerfContext::MenuAnim`（1000ms 交互突发窗口）从 `Performance`（`schedutil` + GPU `simple_ondemand` 滞留 `500 MHz`）提升至 **`Max`**（瞬时钉满 CPU `2016 MHz` + GPU `800 MHz` + DMC `798 MHz`），消除快速翻页时的调频爬坡掉帧；停手后自动回落 `MenuDynamic`（`Balanced`）或 `Menu`（`PowerSave`）。
  - 动态背景帧前清屏 + 暗化由 `clear_transparent()` + 786k 逐像素 alpha 混合改为单次 `canvas.pixels.fill((dim_alpha as u32) << 24)`。
- **验收步骤**：
  1. 开启 `背景壁纸 = 动态 · 波纹`（`waves`）、`animation_speed = "fast"`、`perf_profile = "auto"`。
  2. 连续快速左右切平台与上下翻列表，同步高频采样 CPU/GPU/DMC 频点与温度：
     ```powershell
     adb shell 'for i in $(seq 1 20); do echo "S$i $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor) $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq)/$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq) gpu=$(cat /sys/class/devfreq/ff320000.gpu/governor):$(cat /sys/class/devfreq/ff320000.gpu/cur_freq)/$(cat /sys/class/devfreq/ff320000.gpu/max_freq) dmc=$(cat /sys/class/devfreq/dmc/cur_freq)/$(cat /sys/class/devfreq/dmc/max_freq) temp=$(cat /sys/class/thermal/thermal_zone0/temp)"; sleep 0.5; done'
     ```
  3. 确认：
     - 快速翻页期间 CPU/GPU 瞬间拉至 `performance` / `2016 MHz` + `800 MHz`，体感显著顺滑接近满帧；
     - 停手 > 1s 后自动回落 `MenuDynamic`（`1416 MHz` / `600 MHz`）；
     - 进一次游戏再退出返回主菜单，确认频率正常恢复（无锁死低频）。

### 4. 进/出游戏过渡滤镜、校色与遮罩一致性验收（FluxUI PR #165）
- **修复内容**：进/出直启 libretro 游戏过渡帧改用 `blit_styled_game_frame_to_canvas`，在过渡动画画面上同步应用当前 `VideoFilter`（`FourPass → Lcd3x`）、掌机 LCD 校色 / GB 4 色调色板（与 GLES2 片元着色器逐位一致）及当前遮罩。
- **验收步骤**：
  1. 在 **GB**（开启 DMG 绿调色板 + LCD 滤镜 + 遮罩）与 **GBA**（开启 GBA 掌机校色 + 滤镜 + 遮罩）各进出游戏 ≥ 3 次（含快捷键退出与暂停菜单退出）。
  2. 目视确认：
     - 进入游戏开屏/渐亮动画瞬间即带校色、滤镜与遮罩，**不再先闪原始高饱和/纯黑白画面再套滤镜**；
     - 退出游戏息屏/渐暗动画全程保持校色、滤镜与遮罩，**不再先撤掉着色器露出原始颜色**；
     - 退出游戏防闪帧（PR #163）仍保持无回闪。

### 5. 统一「背景壁纸」单入口与「背景暗化遮罩」验收（FluxUI PR #165）
- **改动说明**：外观设置页移除独立的「动态壁纸」行，合并为单一「背景壁纸」循环列表（`动态 · 极光 / 网格 / 星海 / 波纹 / CRT` ↔ `静态 · 内置深空光带` ↔ `图片 · <文件名>`），消除两行隐式互斥；「背景暗化遮罩」同步控制静态与动态背景的压暗层。
- **验收步骤**：
  1. 打开系统设置 → 显示与外观，确认仅保留 **1 行「背景壁纸」** + **1 行「背景暗化遮罩」**（无冗余「动态壁纸」行）。
  2. 左右切换「背景壁纸」，确认可顺畅循环经过 5 款动态预设 → `静态 · 内置深空光带`（画面真实切到静态内置壁纸，不再被极光盖住）→ 自定义图片（如有），显示文案与实际画面完全一致。
  3. 分别在动态壁纸（如 `波纹`）与静态壁纸下调节「背景暗化遮罩」，确认设置页实时压暗/提亮生效。

---

## 上一轮归档摘要（Run #491 · 2026-12-30）

- 固件：`Run #491 (52679178953)` / `FluxOS main @ 18346779`（PR #172 归档 `6652488b`），OTA `B → A`，eMMC 全程 `0/0/0/0`，二次冷启 `1245ms`。
- 结果：退出游戏防闪帧 **PASS**；`.seeded-community-v4` 158 张遮罩零差异释放 **PASS**；发现的 4 项问题 + 菜单壁纸/动态壁纸互斥重构已在本轮 PR #165 / PR #173 全量收口。

---

## 实机验收回填区（由 Antigravity 填写）

- **测试设备**：Pocket AIS (RK3562)
- **验收日期**：`2026-12-30`
- **实刷固件**：`Run #497 (52691544846)` / `BASEOS_BUILD=0817d9389cf1620832320e204d4e3f2c0268ceea`（内含 `FluxUI main @ bb9c84ea923d0f19663b591d00915133bdc16139`，PR #165）/ `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,270,080` B，SHA-256 `b3247f23a20ef11bc1e03d175496eee9e63744a510bebec8900abfee8b0c8492`；manifest `image-sha256=c5d16d8335414f3c9a65631aa301a49172062c39db88e5f5aabedc090a62b991`、`uimage-sha256=1e26a6021727a4aa8aaa21aaabda619022f399425b633b737a4fb4983f7fdc96`）
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：全程严格 **`0 / 0 / 0 / 0`**（刷前、OTA 首启、二次冷启、频点采样收尾、GPU 负载复查、帧率采集前/中/还原后全部为 0）
- **各项结果**：
  1. OTA 刷入 / `.seeded-community-v5` 清理 6 张 `rocknix.png` / 冷启耗时 / eMMC 零写入：**PASS**（复核确认 `/mnt/sdcard/Bezels/.seeded-community-v5` 存在，总 PNG `152` 张，6 个旧 `rocknix.png` 全删）
  2. 遮罩缩放模式隔离 & GBA `mugwomp_gba`/`mugwomp_gba_sp` 原生比例：**PASS**（用户实测「项 2 全正常」；IHDR 核验均为原生 `1024×768`）
  3. `waves` 动态背景快速翻页满帧 & `MenuAnim→Max` / 停手回落 / 退游戏恢复：**部分通过 / 实测重翻页跌至 47.7–55.2 FPS**（调频策略完全生效，停手与退游戏后均正常回落无锁低；**实时 `FLUXUI_BENCH_FPS=1` 已锁定瓶颈**：`waves` 静置满帧 **`59.3 FPS`**，但快速翻页期间 CPU `render` 飙升至 **`10.09–14.88ms`** 叠加 `present` **`5.60–7.61ms`**，总耗时 **`16.45–20.62ms`** 超出 `16.67ms` 帧预算，导致体感不满帧）
  4. 进/出游戏过渡着色器、掌机校色/GB 调色板与遮罩一致性（及退出无回闪）：**部分通过 / 发现新现象**（防闪帧有效无回闪，但**所有平台进出游戏均有轻微亮度提高 / 疑似暖色叠加的感觉**，请上游重点核查过渡路径是否漏叠加 `blue_light` / 亮度对比度 / gamma）
  5. 统一「背景壁纸」单入口切换 & 动态/静态通用「背景暗化遮罩」：**PASS**（用户实测「项五正常」）
- **详细记录与补充反馈**：

### 1. OTA 切槽、`.seeded-community-v5`、冷启耗时与 eMMC 零写入
- 切槽状态：`A (active LBA 294912)` → **`B (active LBA 819200, inactive LBA 294912, 524288 sectors)`**，`trial: none (committed)`，`payload: none on the card`。
- `/data/fluxui-override/`：无残留，实际运行 `/opt/fluxui/bin/fluxui`。
- `.seeded-community-v5`：OTA 首启自动生成（未手动拷贝/删除）；6 个旧 `rocknix.png`（`{integer,fit}/{gb,gba,psp}/rocknix.png`）全部自动删除（`No such file or directory`）；`integer/`（85 张）+ `fit/`（67 张）合计 **`152` 张**，与 `/opt/fluxui/assets/bezels` 全量 `sha256sum` **完全一致**；`fit/` 顶层不含 `fc.png`/`sfc.png`，`fbneo`/`mame` 仅子目录含竖屏样式。
- `fit/gba/mugwomp_gba.png`（`25527 → 34840 B`）与 `fit/gba/mugwomp_gba_sp.png`（`22992 → 35292 B`）IHDR 实测均为原生 **`1024×768`**（`0x00000400 × 0x00000300`）。
- `boot_timing` 对比：
  - OTA 前基线（Run #491 二次冷启）：`uptime_start=1190ms uptime_ui=2430ms total=1245ms`
  - **OTA 首启**（含 `.seeded-community-v5` 迁移与清理）：`uptime_start=1790ms uptime_ui=3040ms total=1263ms`（`sdl_init=134ms`, `first_render=21ms`）
  - **二次冷启**（跳过释放）：`uptime_start=3110ms uptime_ui=4330ms total=1229ms`（`sdl_init=119ms`, `first_render=21ms`，`total` 较 Run #491 基线 **`-16ms`**；注：本次 `uptime_start=3110ms` 高于上次 `1190ms`，但 `fluxui` 自身启动段无回退）
- `/sys/block/mmcblk0/stat` 第 5–8 列：
  - 刷前：`4383 232 80406 924 0 0 0 0 ...`
  - OTA 首启：`3863 144 12508 576 0 0 0 0 ...`
  - 二次冷启：`3863 144 12508 589 0 0 0 0 ...`
  - 采样收尾 & GPU 复查：`3921 151 16804 622 0 0 0 0 ...`
  - 帧率采集期间（`FLUXUI_BENCH_FPS=1` 启用）：`4386 251 69290 997 0 0 0 0 ...`
  - 清理临时 wrapper 还原后：`4424 318 72352 1021 0 0 0 0 ...`

### 2. `waves` 动态背景频点采样（180 点 × 0.5s，`06:24:07–06:25:39`）
采样前配置确认：`animation_speed = "fast"`、`perf_profile = "auto"`、`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.3`、`blue_light = "medium"`、`brightness = 0`、`contrast = 100`、`color_temp = 0`、`handheld_color = "auto"`、`gb_palette = "amber"`。

- **待机基线（`IDLE1–IDLE6`）**：`schedutil` `1008–1416 / 1416 MHz`、`gpu=simple_ondemand:300/600 MHz`、`dmc=528–798/798 MHz`、`48.95 °C`。
- **90s 实操采样（`S1–S180`，含 GB/GBA 进出）**：

| 状态 | 采样点数 / 区间 | CPU | GPU | DMC | 温度 |
| --- | --- | --- | --- | --- | --- |
| `Max`（突发/游戏） | **20 点**（`S56–S71`, `S76–S77`, `S85`, `S94`） | `performance` **`2016/2016 MHz`** | `performance` **`900/900 MHz`** | **`798/798 MHz`** | `54.9–59.5 °C` |
| `MenuDynamic`（`waves` 待机） | **152 点**（`S1–S55`, `S72–S75`, `S78–S84`, `S95–S180`） | `schedutil` `600–1416 / 1416 MHz` | `simple_ondemand` `300–600 / 600 MHz` | `324–798 / 798 MHz` | `53.1–55.6 °C` |
| `Menu` / `PowerSave` | **8 点**（`S86–S93`） | `schedutil` `1008/1008 MHz` | `simple_ondemand` `300–400 / 400 MHz` | `324–528 / 528 MHz` | `53.7–54.9 °C` |

- **排查线索（供上游参考）**：
  - 实际硬件 GPU `Max` 满频为 **`900 MHz`**（而非交接单预期的 `800 MHz`）；
  - `waves` 待机时 `/sys/class/devfreq/ff320000.gpu/load` 连续 5 次采样仅 **`22–26% @ 300 MHz`**（`cpu=1416/1416`），说明 GPU 算力并非瓶颈，快速翻页「不像满帧」根因已由下方实时帧率采样定量证实；
  - `S86–S93` 出现 8 点 `1008/400 MHz` 暂态（用户未记住当时具体操作，推测为瞬时切换至静态/无动态菜单状态），随后 `S94` 瞬时恢复 `2016/900 MHz`、`S95–S180` 稳定回到 `MenuDynamic` `1416/600 MHz`，退出 GB/GBA 后无锁低。

### 2b. `waves` 实时帧率采样（`FLUXUI_BENCH_FPS=1`，359 组 × 20f = 7,180 帧）
- **重要说明（脚本差异）**：Run #497（`0817d938` / `FluxUI bb9c84ea`）的 `/usr/sbin/frontend-session` 与 `/opt/fluxui/launch.sh` **均未接入 `/run/fluxui-bench-fps` 哨兵文件**；`FluxUI` 实际仅读取环境变量 `FLUXUI_BENCH_FPS=1`（`crates/flux-app/src/ui/mod.rs:714`、`ingame.rs:1340`）。本次采集通过 TF 卡 `/data/fluxui-override/fluxui` 临时 3 行 wrapper（`export FLUXUI_BENCH_FPS=1 && exec /opt/fluxui/bin/fluxui "$@"`）无损开启，测完间隔 >118s 已删除 wrapper 并 `killall fluxui` 还原验证（`/data/fluxui-override/` 已清空、环境无 `FLUXUI_BENCH_FPS`、eMMC 第 5–8 列仍为 `0/0/0/0`）。
- **统计口径**：`FluxUI perf` 日志里的 `~XXX FPS` 为 `1000 / (render + present)`，不含 vsync 等待时间；**真实墙钟帧率 = `20000 / wall_ms`**。

| 场景 | 样本数 (20f/组) | `render` (min/avg/max) | `present` (min/avg/max) | `total` (min/avg/max) | `wall` 20f (min/avg/max) | **真实墙钟 FPS** (min/avg/max) | 日志 `~FPS` (min/avg/max) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `waves` 静置（`render=0.00ms`） | **299** | `0.00 / 0.00 / 0.00 ms` | `5.37 / 6.52 / 14.58 ms` | `5.37 / 6.52 / 14.58 ms` | `333 / 337 / 344 ms` | `58.1 / 59.3 / 60.1` | `68.6 / 157.6 / 186.1` |
| 翻页活跃（`render>0`） | **60** | `1.60 / 9.08 / 14.88 ms` | `3.59 / 7.07 / 15.53 ms` | `6.48 / 16.15 / 20.62 ms` | `324 / 365 / 524 ms` | `38.2 / 55.2 / 61.7` | `48.5 / 65.4 / 154.4` |
| 重翻页突发（`render≥10ms`） | **30** | **`10.09 / 12.09 / 14.88 ms`** | **`5.60 / 6.09 / 7.61 ms`** | **`16.45 / 18.17 / 20.62 ms`** | **`346 / 372 / 419 ms`** | **`47.7 / 54.0 / 57.8`** | `48.5 / 55.3 / 60.8` |

- **结论**：`waves` 静置走 `shader_only_tick` 纯 GPU 合成稳跑 **`59.3 FPS`**（GPU `300 MHz` 负载仅 `24%`）；但快速连续翻页时 CPU `render_frame`（`10.09–14.88ms`）+ 整屏纹理上传/合成 `present`（`5.60–7.61ms`）合计 **`16.45–20.62ms`**（均值 `18.17ms`），明显超出 `16.67ms` 预算，导致实测墙钟帧率跌至 **`47.7–55.2 FPS`**（首个冷帧 `wall=524ms` / `38.2 FPS`）。瓶颈在 **CPU 软渲染 `render_frame`（占 ~66%）**，而非 GPU 动态背景着色器。
- **原始日志摘录（最后 18 条翻页 + 最后 12 条静置）**：
```text
FluxUI perf (20f): render=10.09ms present=6.72ms total=16.81ms (~59.5 FPS, wall=356ms)
FluxUI perf (20f): render=6.49ms present=9.87ms total=16.35ms (~61.1 FPS, wall=346ms)
FluxUI perf (20f): render=10.61ms present=6.75ms total=17.35ms (~57.6 FPS, wall=355ms)
FluxUI perf (20f): render=2.85ms present=4.10ms total=6.95ms (~143.8 FPS, wall=324ms)
FluxUI perf (20f): render=10.96ms present=5.71ms total=16.67ms (~60.0 FPS, wall=379ms)
FluxUI perf (20f): render=12.74ms present=7.61ms total=20.36ms (~49.1 FPS, wall=419ms)
FluxUI perf (20f): render=10.19ms present=6.45ms total=16.64ms (~60.1 FPS, wall=346ms)
FluxUI perf (20f): render=10.50ms present=6.86ms total=17.36ms (~57.6 FPS, wall=351ms)
FluxUI perf (20f): render=14.00ms present=5.80ms total=19.81ms (~50.5 FPS, wall=401ms)
FluxUI perf (20f): render=11.94ms present=5.83ms total=17.77ms (~56.3 FPS, wall=361ms)
FluxUI perf (20f): render=11.70ms present=5.97ms total=17.66ms (~56.6 FPS, wall=358ms)
FluxUI perf (20f): render=11.66ms present=5.89ms total=17.54ms (~57.0 FPS, wall=354ms)
FluxUI perf (20f): render=9.70ms present=8.27ms total=17.97ms (~55.6 FPS, wall=405ms)
FluxUI perf (20f): render=3.39ms present=9.14ms total=12.53ms (~79.8 FPS, wall=344ms)
FluxUI perf (20f): render=9.15ms present=5.24ms total=14.39ms (~69.5 FPS, wall=343ms)
FluxUI perf (20f): render=11.62ms present=5.65ms total=17.27ms (~57.9 FPS, wall=350ms)
FluxUI perf (20f): render=2.80ms present=11.30ms total=14.10ms (~70.9 FPS, wall=333ms)
FluxUI perf (20f): render=3.10ms present=8.95ms total=12.05ms (~83.0 FPS, wall=392ms)
FluxUI perf (20f): render=0.00ms present=5.77ms total=5.77ms (~173.4 FPS, wall=337ms)
FluxUI perf (20f): render=0.00ms present=8.63ms total=8.63ms (~115.9 FPS, wall=339ms)
FluxUI perf (20f): render=0.00ms present=5.98ms total=5.98ms (~167.3 FPS, wall=336ms)
FluxUI perf (20f): render=0.00ms present=5.46ms total=5.46ms (~183.3 FPS, wall=336ms)
FluxUI perf (20f): render=0.00ms present=5.57ms total=5.57ms (~179.5 FPS, wall=337ms)
FluxUI perf (20f): render=0.00ms present=5.77ms total=5.77ms (~173.5 FPS, wall=338ms)
FluxUI perf (20f): render=0.00ms present=8.82ms total=8.82ms (~113.4 FPS, wall=339ms)
FluxUI perf (20f): render=0.00ms present=5.89ms total=5.89ms (~169.9 FPS, wall=337ms)
FluxUI perf (20f): render=0.00ms present=5.73ms total=5.73ms (~174.7 FPS, wall=338ms)
FluxUI perf (20f): render=0.00ms present=5.72ms total=5.72ms (~174.9 FPS, wall=337ms)
FluxUI perf (20f): render=0.00ms present=7.68ms total=7.68ms (~130.3 FPS, wall=341ms)
FluxUI perf (20f): render=0.00ms present=6.21ms total=6.21ms (~161.0 FPS, wall=336ms)
```
- **附加建议**：建议上游在 `frontend-session` / `launch.sh` 中正式接入 `[ -e /run/fluxui-bench-fps ] && export FLUXUI_BENCH_FPS=1`，方便后续零 wrapper 一键开关帧率采集。

### 3. 项 4 补充线索（全平台进出游戏轻微提亮）
- 日志确认本轮多次进/出 GB（`gambatte_libretro.so`，`load 11–13ms`）与 GBA（`mgba_libretro.so`，`load 117–275ms`，`dim_ms=157–159ms`）。
- 退出游戏防闪帧（PR #163）**确认有效**；但用户反馈**所有平台进出游戏过渡帧都有轻微亮度提高 / 疑似暖色叠加感**。
- 现场 `user.toml` 启用了 `blue_light = "medium"`（`brightness = 0`, `contrast = 100`, `color_temp = 0`, `handheld_color = "auto"`, `gb_palette = "amber"`），建议上游重点核查 `blit_styled_game_frame_to_canvas` 是否与 GLES2 片元着色器在 **`blue_light` 护眼滤波 / 亮度对比度 / gamma 或 `dim` 叠层**上存在差异。
