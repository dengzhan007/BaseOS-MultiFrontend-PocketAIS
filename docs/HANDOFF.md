# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #91：Mali-G52 单 Pass TBDR + 并行开机 & GPU Crossfade）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #541 部署与实机数据回填，交回上游审阅）
- **目标版本**：
  - `FluxUI` `main` @ `f460418b57ba109fd9cd898a2c6c1eb4efa4799b`（已合入 [FluxUI PR #91](https://github.com/dengzhan007/FluxUI/pull/91)）
  - **目标 CI 产物**：`FluxUI` CI **Run #541**（`51755372112`，`https://github.com/dengzhan007/FluxUI/actions/runs/51755372112`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  1. **Track A — Mali-G52 单 Pass TBDR 游戏管线（修复 GBA 开 GPU 帧混合掉 57 FPS）**（`crates/flux-app/src/sdl2/gles2.rs`）：
     - 重排 `draw_game_frame`：Phase A 先跑完所有离屏 FBO（`GhostPass::apply`、`GlowPass::prepare_blur`、`FourPass::prepare_offscreen`），Phase B 再绑定并清空一次 FBO 0，顺序绘制游戏画面 → 边框 → `GlowPass::draw_reflect` → HUD，彻底消除帧中 FBO 0 tile 写回/重载。
     - 所有离屏 FBO 绘制前均执行 `glClear`，让 Mali-G52 TBDR 跳过 DRAM tile-load；移除每帧 `glGetIntegerv(GL_FRAMEBUFFER_BINDING / GL_VIEWPORT)` 同步停顿。
     - `GlowPass` 模糊 FBO 降采样至半分辨率并限幅 `[16..=120] × [16..=90]`（`glow_blur_dimensions`），3×3 模糊采样量减少 4×–16×。
     - 修复 `GhostPass::apply` 未对 `prev_tex`（`GL_TEXTURE1`）显式设置 `GL_NEAREST` 的过滤泄漏。
  2. **Track B — 开机并行化与零编译开销 GPU Crossfade**（`ui/mod.rs`、`ui/boot_fx.rs`、`sdl2/mod.rs`、`sdl2/gles2.rs`）：
     - `Canvas::new()`（~269 ms）与 `AppState::new()`（~326–342 ms）在 `mark_fb0()` 后立刻后台线程并行初始化，与 `SdlVideo::open` + `handoff_present` 完全重叠。
     - `EvdevDevice::open_all()`（~75–94 ms）在 `SdlVideo::open` 开头后台扫描，与 `libSDL2` `dlopen` 重叠。
     - `boot_crossfade_duration_ms` 缩短为 `Full: 160 ms / Fast: 100 ms / Off: 0 ms`，复用已缓存的 `UI_FRAGMENT_SHADER_SRC` + `glBlendColor(GL_CONSTANT_ALPHA)` 在 `tex_ids[0/1]` 上进行 GPU 混合（循环前各上传一次，循环内零 CPU 混色与零纹理上传，不新增 shader 也不使 `ui_shader_v1.bin` 缓存失效）。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #541**（`51755372112`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 `fluxui` 二进制（例如保留 `.bak`），替换为 Run #541 的新 `fluxui` 并 `chmod +x` + `sync`。
3. 确认已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin` 保持存在（本次不破坏缓存键，应继续 3/3 命中）。

## 2. 核心验收清单

### 2.1 Track A — GBA 帧混合满帧验证（必测 · 核心目标）
- [ ] **复现场景（与 PR #62 同条件）**：启动 GBA 游戏（如 *Ace Attorney 3* / `mGBA`），开启 `lcd3x` + `FrameBlend::Mix` + `reflective_bezel`：
  - 在 `balanced` 档位实测稳定帧率（目标：**恢复 ~59.7 FPS**，对比 PR #62 掉帧 57 FPS），记录 CPU / GPU / DMC 频率与负载。
  - 在默认 `PowerSave`（`1008 / 400 / 528 MHz`）档位同场景实测帧率与三频占用，观察较 PR #62 的改善幅度。
- [ ] **画质与多 Pass 回归**：
  - 分别抽检 `FrameBlend::Ghosting`、`VideoFilter::FourPass` + `reflective_bezel`、`VideoFilter::SharpBilinear` + `reflective_bezel`，确认画面清晰无糊化（验证 `prev_tex` `GL_NEAREST` 修复）、边沿光晕过渡平滑无噪点（验证降采样 `GlowPass`）、无黑屏/闪烁/边框错位。

### 2.2 Track B — 冷启动耗时 & GPU Crossfade 实测（必测 · 核心目标）
- [ ] **冷启动 3 次**：彻底关机后冷启进入 FluxUI 主界面，连续测 3 次，抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的时间明细。
- [ ] **关键指标对比（对比 PR #90 / BaseOS PR #62 基线）**：
  - `uptime_ui`：基线 `3740–3760 ms` → 预期 **`~2850–3000 ms`**
  - FluxUI `total`：基线 `2531–2558 ms` → 预期 **`~1650–1750 ms`**
  - `crossfade`（`Full` 模式）：基线 `347–353 ms` → 预期 **`~160–175 ms`**（肉眼确认过渡丝滑、无黑帧/花屏，且 `gpu` 路径生效）
  - `canvas` + `state` 等待耗时：基线串行 `269 ms + 326–342 ms ≈ 600 ms` → 预期主线程 join 等待接近 **`0 ms`**
  - `evdev` 等待耗时：基线 `75–94 ms` → 预期接近 **`0 ms`**
  - `ui_shader` 缓存：确认 3/3 `hit`（~4 ms），未触发重编译；启动 5 秒静置后三频正常回落。

### 2.3 基础功能回归（必测）
- [ ] 开机进入主界面后手柄/按键立刻响应（确认后台 `EvdevDevice::open_all` 无丢失设备）。
- [ ] 封面墙（`cover-gallery`）首帧渲染完整、无缺图/错位；游戏启动/暂停菜单/HUD 叠加层/退出返回主界面均正常。

## 3. 上轮实机验收基线（FluxUI PR #90 / BaseOS PR #62，Run #539）
- **冷启动（3 次）**：`uptime_ui = 3740–3760 ms`，FluxUI `total = 2531–2558 ms`（`dlopen = 752–766 ms`，`crossfade = 347–353 ms`，`state = 326–342 ms`，`handoff_present = 286–300 ms`，`canvas = 269 ms`，`evdev = 75–94 ms`，`first_render = 50–53 ms`，`ui_shader` 缓存 3/3 命中 `4 ms`）。
- **GBA 掉帧现象**：*Ace Attorney 3*（`mGBA`）开启 `lcd3x + mix + reflective_bezel` 时，即使在 `balanced` 档位仍掉至 `57 FPS`（`PowerSave` 档位下 CPU/GPU/DMC 三频全顶满）。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：FluxUI Run #541（`51755372112`，`fluxui-pocket-ais.zip` -> `fluxui/bin/fluxui`，`10,460,848` 字节）
    - SHA256：`d56913e9efb4ec7e74fbb6819db7912f6f3bf01fe8909ecf344b57c28b404784`（设备端 `sha256sum /opt/fluxui/bin/fluxui` 已核对一致）
    - 已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3708` 字节）保留完好，全程 `ui_shader=2ms(hit)`（热缓存 `0ms(hit)`）
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是
    - 旧版（PR #90）备份：`/mnt/sdcard/_bak_frontends_verify/fluxui-pr90.bak`（SHA256 `f67da41ec10b8f6f1d7128705f523b962fe2196a3d9975420711fbc04445f81c`）
    - 核实 `/` 挂载自 `179:98`（`/dev/mmcblk1p2` TF 卡 rootfs），`/mnt/sdcard` 为 `/dev/mmcblk1p4`，`/data` 为 `/dev/mmcblk1p3`；`/dev/mmcblk0p3` 仅 `ro` 挂载于 `/run/emmc-boot`，零写入 `/dev/mmcblk0`。
    - 测试期间临时使用的 `/data/fluxui-override/fluxui`（注入 `FLUXUI_BENCH_FPS=1 FLUXUI_TEST_HOOK=1`）已删除，原始 `user.toml`、`play_stats.toml` 及 `N 逆转裁判3[简] CGP小组.{resume.state,srm}` 已完整还原并 `sync && reboot` 回到洁净运行态。
- **2.1 Track A — GBA 帧混合与多 Pass 实测**：[x] PASS（核心 `lcd3x + mix + reflective_bezel` 目标达成；`PowerSave` 开头动画与 `FourPass` 动画峰值仍有轻度掉帧，肉眼画质项待用户复核）
  - **测试方式**：使用 `FLUXUI_BENCH_FPS=1` + `FLUXUI_TEST_HOOK=1`（`POST /api/debug/input` 启动 *N 逆转裁判3[简] CGP小组.gba* / `mGBA`），同时对比**读档续玩**与用户提示的**无存档从头播放开头动画**（`auto_load_state = false`、`auto_save_state = false`、`bios_boot_anim = true`，采样 25 秒）。
  - **`balanced` 档位（`lcd3x + mix + reflective_bezel`，CPU 600–1416 / GPU 300–600 / DMC 324–798 MHz）**：
    - 读档稳态：`eff = 59.6–59.7 FPS`（首窗含 lazy shader 编译为 `45.4 FPS`），`core = 10.56–10.77 ms`、`blit = 0.32–0.34 ms`、`submit = 0.16–0.18 ms`；CPU `1008–1416 MHz`、GPU `60–70% @ 600 MHz`、DMC `19–39% @ 528–798 MHz`。
    - **无存档开头动画（25s）**：全程 **`eff = 59.3–59.8 FPS`**（最低 `59.3 FPS`，稳态 `59.6–59.7 FPS`，完全无 PR #62 的 `57 FPS` 掉帧）；`core = 9.40–10.96 ms`、`blit = 0.23–0.33 ms`、`submit = 0.13–0.17 ms`；CPU `816–1416 MHz`、GPU `55–70% @ 600 MHz`、DMC `18–61% @ 528–798 MHz`。
  - **`PowerSave` 档位（`perf_profile = "auto"` 默认，CPU 408–1008 / GPU 300–400 / DMC 324–528 MHz，同配置）**：
    - 读档稳态：`eff = 59.2–59.6 FPS`（首窗含编译 `44.4 FPS`），`core = 11.86–12.18 ms`、`blit = 0.32–0.34 ms`、`submit = 0.18–0.20 ms`；CPU `1008 MHz`、GPU `54–61% @ 400 MHz`、DMC `24–38% @ 528 MHz`。
    - **无存档开头动画（25s）**：动画高负载段（`t≈9–14s`）`core` 升至 **`12.36–13.21 ms`**，导致 **`eff` 短暂掉至 `58.3–59.1 FPS`**（最低 `58.3 FPS`）；动画结束后恢复 **`59.5–59.6 FPS`**（`core = 11.81–11.95 ms`、`blit = 0.31–0.33 ms`、`submit = 0.18–0.19 ms`）。CPU 全程顶满 `1008 MHz`、GPU `51–61% @ 400 MHz`、DMC 峰值 `55–56% @ 528 MHz`（稳态 `26–49%`）。
  - **`Ghosting` / `FourPass` / `SharpBilinear` 回归（`balanced` + `reflective_bezel`，无存档开头动画 18s）**：
    - `lcd3x + ghosting`：`eff = 58.9–59.9 FPS`（仅 1 窗 `58.9`，稳态 `59.5–59.7 FPS`），`core = 9.90–11.23 ms`、`blit = 0.22–0.32 ms`、`submit = 0.13–0.17 ms`；稳态 GPU `60% @ 600 MHz`、DMC `22% @ 798 MHz`。
    - `four_pass + mix`：**开头动画峰值连续 4 窗（~4s）掉至 `55.8 / 56.5 / 56.8 / 56.7 FPS`**（`core` 仅 `10.17–10.39 ms`、`blit = 0.24–0.31 ms`、`submit = 0.14–0.17 ms`，表明系 `FourPass` + `GhostPass` + `GlowPass` 叠加在 GPU 端超出 `16.74 ms` 预算），动画过后恢复 **`59.4–59.7 FPS`**（稳态 GPU `39% @ 600 MHz`、DMC `17% @ 528 MHz`）。
    - `sharp_bilinear + mix`：`eff = 58.9–59.9 FPS`（仅 1 窗 `58.9`，稳态 `59.6–59.7 FPS`），`core = 9.88–11.18 ms`、`blit = 0.22–0.33 ms`、`submit = 0.14–0.18 ms`；稳态 GPU `58% @ 600 MHz`、DMC `42% @ 798 MHz`。
    - **Lazy Shader 编译时间（无报错/无 `disabled` 降级）**：`GhostPass = 22–31 ms`、`GlowPass = 65–119 ms`、`GameShader = 247–356 ms`、`OverlayShader = 36–63 ms`、`FourPass = 141 ms`。
    - **待用户目视复核**：ADB 无硬件截屏通道捕获 GLES3 游戏帧，故 `prev_tex` `GL_NEAREST` 清晰度、降采样 `GlowPass` 光晕噪点与边框对齐请用户在真机屏幕目视确认。
- **2.2 Track B — 3 次冷启动实测明细**：[x] 部分达标（并行化与 GPU crossfade 全部命中目标；但发现 `dlopen` 与并行读字体/扫卡争抢 TF 卡 I/O 导致 +325 ms 抵消，净省 ~500 ms 而非 ~850 ms）
  - *说明*：远程无法物理断电按键冷启，以下为 3 次完整 `adb shell 'sync && reboot'` + 1 次还原后洁净重启（#4）+ 热页缓存对照。
  - **关键指标汇总表**：
    | 轮次 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` (`sdl_open` + `hp`) | `dlopen` | `evdev` | `canvas` | `state` | `first_render` | `crossfade` | `ui_shader` | `baseos-boot` Linux→menu |
    | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
    | 基线 (Run #539) | ~1200ms | 3740–3760ms | 2531–2558ms | — | — | `hp` 286–300ms | 752–766ms | 75–94ms | 269ms | 326–342ms | 50–53ms | 347–353ms | 4ms (hit) | 0.87–0.92s |
    | **Reboot #1** | 2040ms | 4520ms | 2488ms | 583ms | 68ms | 1574ms (1286+283) | **1095ms** | **0ms** | **0ms** | **2ms** | 54ms | **184ms** | **2ms(hit)** | 1.70s（异常波动） |
    | **Reboot #2** | 1200ms | **3230ms** | **2040ms** | 128ms | 69ms | 1580ms (1278+299) | **1085ms** | **0ms** | **0ms** | **2ms** | 54ms | **184ms** | **2ms(hit)** | 0.87s |
    | **Reboot #3** | 1200ms | **3240ms** | **2054ms** | 129ms | 83ms | 1583ms (1280+300) | **1091ms** | **0ms** | **0ms** | **2ms** | 50ms | **184ms** | **2ms(hit)** | 0.87s |
    | **Reboot #4 (还原后)** | 1630ms | 3660ms | **2037ms** | 130ms | 81ms | 1568ms (1266+299) | **1072ms** | **0ms** | **0ms** | **2ms** | 50ms | **184ms** | **2ms(hit)** | 1.30s |
    | 热缓存对照 (×3) | — | — | **510–537ms** | 26–52ms | 63–66ms | 161–178ms (109–131+34–51) | **23ms** | 13–39ms | 0ms | 0ms | 46–52ms | **184–188ms** | **0ms(hit)** | — |
  - **静置 5–10s 后三频回落**：全部正常回落至 CPU `schedutil @ 1008000 kHz`、GPU `simple_ondemand @ 300000000 Hz`、DMC `dmc_ondemand @ 324000000 Hz`。
  - **肉眼观感（GPU crossfade 流畅度、有无黑帧/闪屏）**：`crossfade=184ms`（热/冷一致，相比 CPU 基线 `347–353ms` 稳定提速 ~165ms，约等于 `upload` + 10 帧 vsync），待用户物理断电冷启时肉眼确认丝滑度与无黑帧。
- **2.3 基础功能回归**：[x] 部分验证（自动化通过；物理手柄体感/暂停菜单待用户抽检）
  - 每次启动均正确打开 `evdev=3`（`rk805 pwrkey` / `adc-keys` / `rk3562-joystick` 节点均就绪）。
  - 通过 `GET /api/debug/screenshot` 抓帧目视检查 `cover-gallery` 主界面首帧（430 KB PNG）：字体、图标、封面卡片、底栏按键提示渲染完整清晰，无缺图/错位/黑块。
  - 通过 `POST /api/debug/input` 触发 GBA 游戏启动全程正常、无崩溃；物理按键实时响应、暂停菜单与 HUD 退回主界面请用户在手持端顺手抽检。
- **发现的问题 / 日志摘要**：
  1. **【重要根因发现 · 供 PR #92 优化】并行启动导致 `dlopen` 从 `755 ms` 涨至 `1072–1095 ms`（+325 ms）**：
     - 4 次冷/重启下 `dlopen` 稳定为 `1072–1095 ms`，而热页缓存下仅 **`23 ms`**；`canvas=0ms`、`state=2ms`、`evdev=0ms`、`crossfade=184ms` 全部达标。
     - 根因：`Canvas::new()` 在启动同时从 `/opt/fluxui/assets/fonts/`（`mmcblk1p2`）读取 **18.8 MB** 字体（`NotoSansCJKsc-Regular.otf` `15.7M` + `NotoEmoji` `1.9M` + `NotoSansSymbols2` `1.2M`），`AppState::new()` 同步扫描 `/mnt/sdcard/Roms`（`mmcblk1p4`），与 `dlopen("libSDL2")` 从同张 TF 卡 `loop0` 缺页加载 `libSDL2` + **58 MB** `libmali-bifrost-g52-g29p1.so` 发生 **SD 卡总线（`mmc1` SDR104 198 MHz）I/O 争抢**，吃掉了约 **325 ms** 的预期收益。
     - 建议下游优化：验证让 `dlopen` 先独占读取（或将 `Canvas::new()` / `AppState::new()` 延后到 `dlopen` 完成后与 `sdl_init` + `win_ctx` + `handoff_present` 并行，或按需流式读取 CJK 字体），有望进一步逼近 `~1.70 s`。
  2. **【GBA 开头动画】**：*逆转裁判3* 无存档开头动画期间，`PowerSave`（`1008 MHz` 上限）下 `mGBA` `core` 冲至 `13.21 ms` 引起短暂 `58.3–59.1 FPS`；`balanced`（`1416 MHz`）下稳在 **`59.3–59.8 FPS`**。而 `four_pass + mix + reflective_bezel` 即使在 `balanced` 下开头动画也有 ~4s 掉至 `55.8–56.8 FPS`（GPU 管线压力，后续可按需评估 `four_pass` 降采样或提示档位）。
  3. **【关键日志片段（Reboot #2）】**：
     ```text
     FluxUI boot_timing: uptime_start=1200ms uptime_ui=3230ms total=2040ms (pre_ui=128ms fb0=69ms sdl=1580ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=54ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1278ms (dlopen=1085ms sdl_init=105ms win_ctx=82ms gles_dlopen=0ms ui_shader=2ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=299ms first_render=54ms (theme=cover-gallery mode=decl bg=32ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段（Reboot #3）】**：
     ```text
     FluxUI boot_timing: uptime_start=1200ms uptime_ui=3240ms total=2054ms (pre_ui=129ms fb0=83ms sdl=1583ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=50ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1280ms (dlopen=1091ms sdl_init=102ms win_ctx=81ms gles_dlopen=0ms ui_shader=2ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=300ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【注】**：`dmesg` 提示 `FAT-fs (mmcblk1p4): Volume was not properly unmounted`（历史残留脏位），`Reboot #1`/`#4` 的 `uptime_start`（`2040ms` / `1630ms`）较 `#2`/`#3`（`1200ms`）波动属于 BaseOS 早期阶段变量，建议后续另行跟进。
