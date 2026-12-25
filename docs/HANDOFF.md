# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #91：Mali-G52 单 Pass TBDR + 并行开机 & GPU Crossfade）

- **Active Owner**: `Antigravity`（负责从 GitHub Actions 拉取 `FluxUI` Run #541 产物、通过 `adb` 部署到 Pocket AIS TF 卡并完成真机验收回填）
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
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 Track A — GBA 帧混合与多 Pass 实测**：[ ] PASS / [ ] FAIL
  - `balanced` 档位（`lcd3x + mix + reflective_bezel`）FPS & 三频：
  - `PowerSave` 档位（同配置）FPS & 三频：
  - `Ghosting` / `FourPass` / `GlowPass` 画质与稳定性：
- **2.2 Track B — 3 次冷启动实测明细**：[ ] PASS / [ ] FAIL
  - 3 次 `uptime_ui` / `total` / `dlopen` / `evdev` / `canvas` / `state` / `handoff_present` / `first_render` / `crossfade` / `ui_shader_cached`：
  - 肉眼观感（GPU crossfade 流畅度、有无黑帧/闪屏）：
- **2.3 基础功能回归**：[ ] PASS / [ ] FAIL
- **发现的问题 / 日志摘要**：
  - （附 `/tmp/fluxui.log` 关键片段或异常）
