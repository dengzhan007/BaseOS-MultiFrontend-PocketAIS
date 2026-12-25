# Pocket AIS 实机验收交接单（FluxUI PR #89：游戏 Shader 懒初始化与启动子打点）

- **Active Owner**: `Gemini-Web`（Antigravity 已完成实机验收并回填）
- **基线版本**:
  - BaseOS: `dengzhan007/BaseOS-MultiFrontend-PocketAIS` `main` @ `ecdec2659696df62b2ec75b2b6eb9b284925ce62`（PR #59，已通过实机验收）
  - FluxUI: `dengzhan007/FluxUI` `main` @ `24fe1140883918766c62d2eb414ead668d5e6744`（[PR #89](https://github.com/dengzhan007/FluxUI/pull/89) 已合并）
- **目标 CI 产物**:
  - `fluxui-pocket-ais`（`main` CI Run #537：[https://github.com/dengzhan007/FluxUI/actions/runs/51742317295](https://github.com/dengzhan007/FluxUI/actions/runs/51742317295)；若仍在构建中，可直接使用同源码的 PR #89 Run #536 产物：[https://github.com/dengzhan007/FluxUI/actions/runs/51741438093](https://github.com/dengzhan007/FluxUI/actions/runs/51741438093)）
- **Safety Boundary**:
  - **严禁写入内置 eMMC (`/dev/mmcblk0`)**，所有部署与日志操作仅限 TF 卡 (`/dev/mmcblk1`)。
  - 本次验证直接使用 CI 产物，**无需本地重新编译**。

---

## 1. 部署方式

1. 保持 TF 卡上已验收的 BaseOS PR #59 (`ecdec265`) 系统不变。
2. 下载上述 CI 中的 `fluxui-pocket-ais` 产物包，将新版 `flux-app` 替换到 TF 卡对应路径（通过 `adb push` 或读卡器覆盖），执行 `sync` 后重启。
3. 本次 PR #89 改动范围：
   - 将 `Gles2Pipeline` 中 8 个游戏内 GLSL shader（`GameShader`、`OverlayShader`、`GhostPass`、`GlowPass` ×2、`FourPass` ×4）、FBO 及 64×64 程序化纸纹贴图改为懒初始化；启动时仅编译 `UI_FRAGMENT_SHADER_SRC` 并创建 5 张 UI 基础贴图。
   - `SdlVideo::open` 延迟 `SDL_INIT_JOYSTICK`，仅在 `evdevs.is_empty()` 时调用 `SDL_InitSubSystem(SDL_INIT_JOYSTICK)`。
   - 保留原有 `FluxUI boot_timing:` 格式 100% 兼容，新增同行伴随日志 `FluxUI boot_timing_detail:` 输出 `sdl_open` 与 `first_render` 子阶段耗时及 `cpu_pre`/`cpu_post` 频率。
   - 为保证与 PR #88 纯净 A/B 对比，本次未改动 `PerfContext::Menu` 调用位置。

---

## 2. 核心验收清单

### A. 启动耗时与子打点实测（3× Warm Reboot + 3× Cold Boot 拔线冷启）

每次启动进入主界面后，从 `/tmp/fluxui.log` 提取 **完整原文** 的 `FluxUI boot_timing:` 与 `FluxUI boot_timing_detail:` 两行日志（并顺带记录 `/mnt/sdcard/baseos-boot.log` 中的 `Startup` / `CMD19` 确认无回归）：

1. **`sdl` 降幅与剩余瓶颈**：对比 PR #88 中位数 `2642 ms`，确认 `sdl` 耗时降幅，并记录 `sdl_open` 子打点（`dlopen` / `sdl_init` / `win_ctx` / `gles_dlopen` / `ui_shader` / `ui_tex` / `evdev` / `gles` / `handoff_present`）。
2. **`first_render` 双峰归因**：记录 `first_render` 子打点（`theme` / `mode` / `bg` / `topbar` / `list` / `stage` / `cover(ms/count)` / `rest`）以及 `cpu_pre` / `cpu_post`（`gov@MHz`），定位 PR #88 中 `81–82 ms` vs `948–1428 ms` 双峰的根因。
3. **端到端体验**：记录 `uptime_start` 与 `uptime_ui`（对比 PR #88 `5150–6500 ms`）。

### B. 懒初始化与输入功能回归（首次进游戏必测）

1. **手柄输入（`evdev`）**：开机后直接操作方向键 / A / B / 快捷键，确认延迟 `SDL_INIT_JOYSTICK` 后主界面与菜单响应完全正常。
2. **首次启动直连 libretro 游戏**：
   - 开机后首次启动一款直连 libretro 游戏，确认首帧渲染正常（无黑屏、花屏或崩溃），记录首次进游戏是否有明显卡顿。
   - 在游戏内依次触发/切换：
     - 画面滤镜（验证 `GameShader` / `GlowPass` / `FourPass` 懒编译）
     - 帧混合 / 残影（验证 `GhostPass`）
     - 边框 / 遮罩叠加（验证 `OverlayShader`）
   - 正常退出游戏返回 FluxUI 主界面，确认画面与输入正常。
3. **错误日志核查**：检查 `/tmp/fluxui.log` 确认无 GLES shader 编译失败、FBO 初始化错误或 EGL 报错。

---

## 3. 上轮实机验收基线（BaseOS PR #60）

- **参考 PR**：[BaseOS-MultiFrontend-PocketAIS PR #60](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/60)
- **BaseOS PR #59 (`ecdec265`)**：
  - Warm CMD19：`5–11 ms`（原 `1004 ms`）
  - Warm `Startup`：`1.973–1.975 s`
  - Cold `Startup`：中位数 `1.881 s`（最优 `1.842 s`）
- **FluxUI PR #88 (`dac4572a`)**：
  - `uptime_start`：`1180–1230 ms`（Warm #1 `2050 ms`）
  - `uptime_ui`：`5150–6500 ms`（Warm #1 `7330 ms`）
  - `sdl`：`2546–2824 ms`（中位数 **`2642 ms`**）
  - `first_render`：双峰 **`81–82 ms`**（Warm #2 / Cold #3） vs **`948–1428 ms`**（Warm #1, #3 / Cold #1, #2）
  - `state`：`348–441 ms`；`crossfade`：`340–355 ms`；`canvas`：`280–302 ms`；`fb0`：`79–106 ms`

---

## 4. 实机验收回填区（由 Antigravity 填写）

### 4.1 启动打点汇总表

- **部署信息**：保持 TF 卡上 BaseOS PR #59 (`ecdec265`) 不变；从 FluxUI `main` CI Run #537 (`51742317295`, commit `24fe1140883918766c62d2eb414ead668d5e6744`) 下载 `fluxui-pocket-ais.zip`，将旧版 `/opt/fluxui/bin/fluxui` 备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr88.bak` 后原子替换（SHA256：`0cedcba66520afe0e308c58024c0d96dd8288ff564769832084131198ecfcd6a`）。未写入 `/dev/mmcblk0`。

| 轮次 | 模式 | `Startup` (s) | CMD19 (ms) | `uptime_start` (ms) | `uptime_ui` (ms) | `sdl` (ms) | `first_render` (ms) | `cpu_pre` / `cpu_post` | 备注 |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Warm #1 | Warm | `2.82` (1.06+1.76) | `4` | `2070` | `6700` | `1965` | `953` | `schedutil@1008MHz` / `schedutil@1008MHz` | 替换二进制后首启（`pre_ui=554ms`） |
| Warm #2 | Warm | `1.98` (1.06+0.92) | `7` | `1240` | `5070` | `1661` | `952` | `schedutil@1008MHz` / `schedutil@1008MHz` | `ui_shader=451ms`，全场最优 |
| Warm #3 | Warm | `1.91` (1.06+0.85) | `5` | `1160` | `6110` | `2183` | `1429` | `schedutil@1008MHz` / `schedutil@1008MHz` | `ui_shader=910ms`，`rest=1351ms` |
| Cold #1 | Cold | `1.85` (0.96+0.89) | `4` | `1190` | `5720` | `2288` | `957` | `schedutil@1008MHz` / `schedutil@1008MHz` | `ui_shader=1060ms` |
| Cold #2 | Cold | `1.86` (0.97+0.89) | `3` | `1190` | `5610` | `2200` | `962` | `schedutil@1008MHz` / `schedutil@1008MHz` | `ui_shader=955ms` |
| Cold #3 | Cold | `1.85` (0.97+0.89) | `3` | `1190` | `5690` | `2251` | `950` | `schedutil@1008MHz` / `schedutil@1008MHz` | `ui_shader=983ms`；顺势完成回归 |

**统计对比（vs PR #88 基线）**：
- **BaseOS PR #59 无回归**：CMD19 稳定 `3–7 ms`；Cold `Startup` 稳定 `1.85–1.86 s`；Warm #2/#3 `Startup` `1.91–1.98 s`（Warm #1 为替换二进制后首启 `2.82 s`）。
- **`sdl` 降幅**：`1661–2288 ms`，6 轮中位数 **`2191.5 ms`**（Warm 中位数 `1965 ms`，Cold 中位数 `2251 ms`），较 PR #88 中位数 `2642 ms` 下降 **`450.5 ms`（`-17.1%`）**；最好成绩（Warm #2 `1661 ms`）下降 `981 ms`。
- **`sdl_open` 剩余瓶颈**：
  - `dlopen`：`826–909 ms`（中位数 `862 ms`），极其稳定，是第一大固定开销。
  - `ui_shader`：`451–1060 ms`（中位数 `932.5 ms`，Cold 三轮 `955–1060 ms`），波动最大且与 `sdl` 总耗时强相关；仅编译 1 个 `UI_FRAGMENT_SHADER_SRC` 却耗时近 1 秒，疑似受 `schedutil@1008MHz` 及 Mali GPU `simple_ondemand@300MHz` / 驱动编译器开销影响。
  - 其余子项稳定：`sdl_init=123–136ms`、`win_ctx=95–120ms`、`evdev=65–101ms`、`handoff_present=51–74ms`、`ui_tex=3–5ms`、`gles_dlopen=2ms`、`gles=3`。
- **`first_render` 归因**：
  - 6 轮均为 `theme=cover-gallery mode=decl`、`bg=48–53ms`、`topbar=1ms`、`list=12–15ms`、`stage=0–1ms`、`cover=0ms/0`、**`rest=876–1351ms`**（占 `first_render` 的 `92–95%`）。
  - 核查 `crates/flux-app/src/ui/render.rs` 可见，`render_declarative_layout` 中 `ElementKind::{Image, KeyHints, PlatformIcon, Rect, SuspendedPill, Text}` 与共享 toast 层全部计入 `rest_ms`，且 `cover_ms` 埋点仅包裹 classic `MediaStage` 分支（未包裹 declarative 元素）。
  - 6 轮 `cpu_pre` / `cpu_post` 全部停留在 `schedutil@1008MHz`（实机可选频点：`408–2016 MHz`；`dmc_ondemand@324MHz`；`gpu simple_ondemand@300MHz`）。

### 4.2 原始打点日志（`FluxUI boot_timing` & `FluxUI boot_timing_detail`）

```text
# Warm #1 (baseos.uboot_sd_uhs=sdr104,198,4 | Startup: 1.06 s before Linux, 1.76 s Linux to menu, 2.82 s total (FluxUI))
FluxUI boot_timing: uptime_start=2070ms uptime_ui=6700ms total=4632ms (pre_ui=554ms fb0=97ms sdl=1965ms canvas=267ms state=398ms assets=0ms audio=22ms sys_web=30ms first_render=953ms crossfade=341ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1888ms (dlopen=909ms sdl_init=126ms win_ctx=103ms gles_dlopen=2ms ui_shader=661ms ui_tex=4ms evdev=79ms gles=3) handoff_present=74ms first_render=952ms (theme=cover-gallery mode=decl bg=53ms topbar=1ms list=12ms stage=0ms cover=0ms/0 rest=877ms cpu_pre=schedutil@1008MHz cpu_post=schedutil@1008MHz)

# Warm #2 (baseos.uboot_sd_uhs=sdr104,198,7 | Startup: 1.06 s before Linux, 0.92 s Linux to menu, 1.98 s total (FluxUI))
FluxUI boot_timing: uptime_start=1240ms uptime_ui=5070ms total=3846ms (pre_ui=75ms fb0=95ms sdl=1661ms canvas=274ms state=400ms assets=0ms audio=20ms sys_web=23ms first_render=952ms crossfade=341ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1602ms (dlopen=826ms sdl_init=127ms win_ctx=112ms gles_dlopen=2ms ui_shader=451ms ui_tex=4ms evdev=78ms gles=3) handoff_present=53ms first_render=951ms (theme=cover-gallery mode=decl bg=49ms topbar=1ms list=13ms stage=0ms cover=0ms/0 rest=880ms cpu_pre=schedutil@1008MHz cpu_post=schedutil@1008MHz)

# Warm #3 (baseos.uboot_sd_uhs=sdr104,198,5 | Startup: 1.06 s before Linux, 0.85 s Linux to menu, 1.91 s total (FluxUI))
FluxUI boot_timing: uptime_start=1160ms uptime_ui=6110ms total=4965ms (pre_ui=87ms fb0=78ms sdl=2183ms canvas=273ms state=519ms assets=0ms audio=21ms sys_web=22ms first_render=1429ms crossfade=348ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=2127ms (dlopen=893ms sdl_init=131ms win_ctx=106ms gles_dlopen=2ms ui_shader=910ms ui_tex=3ms evdev=78ms gles=3) handoff_present=51ms first_render=1428ms (theme=cover-gallery mode=decl bg=53ms topbar=1ms list=13ms stage=0ms cover=0ms/0 rest=1351ms cpu_pre=schedutil@1008MHz cpu_post=schedutil@1008MHz)

# Cold #1 (baseos.uboot_sd_uhs=sdr104,198,4 | Startup: 0.96 s before Linux, 0.89 s Linux to menu, 1.85 s total (FluxUI))
FluxUI boot_timing: uptime_start=1190ms uptime_ui=5720ms total=4541ms (pre_ui=83ms fb0=104ms sdl=2288ms canvas=276ms state=439ms assets=0ms audio=21ms sys_web=15ms first_render=957ms crossfade=355ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=2213ms (dlopen=848ms sdl_init=136ms win_ctx=95ms gles_dlopen=2ms ui_shader=1060ms ui_tex=4ms evdev=65ms gles=3) handoff_present=71ms first_render=956ms (theme=cover-gallery mode=decl bg=48ms topbar=1ms list=14ms stage=0ms cover=0ms/0 rest=883ms cpu_pre=schedutil@1008MHz cpu_post=schedutil@1008MHz)

# Cold #2 (baseos.uboot_sd_uhs=sdr104,198,3 | Startup: 0.97 s before Linux, 0.89 s Linux to menu, 1.86 s total (FluxUI))
FluxUI boot_timing: uptime_start=1190ms uptime_ui=5610ms total=4428ms (pre_ui=84ms fb0=101ms sdl=2200ms canvas=273ms state=404ms assets=0ms audio=22ms sys_web=18ms first_render=962ms crossfade=360ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=2138ms (dlopen=839ms sdl_init=123ms win_ctx=110ms gles_dlopen=2ms ui_shader=955ms ui_tex=5ms evdev=101ms gles=3) handoff_present=58ms first_render=960ms (theme=cover-gallery mode=decl bg=49ms topbar=1ms list=15ms stage=1ms cover=0ms/0 rest=885ms cpu_pre=schedutil@1008MHz cpu_post=schedutil@1008MHz)

# Cold #3 (baseos.uboot_sd_uhs=sdr104,198,3 | Startup: 0.97 s before Linux, 0.89 s Linux to menu, 1.85 s total (FluxUI))
FluxUI boot_timing: uptime_start=1190ms uptime_ui=5690ms total=4504ms (pre_ui=88ms fb0=99ms sdl=2251ms canvas=270ms state=440ms assets=0ms audio=25ms sys_web=32ms first_render=950ms crossfade=345ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=2193ms (dlopen=876ms sdl_init=134ms win_ctx=120ms gles_dlopen=2ms ui_shader=983ms ui_tex=4ms evdev=70ms gles=3) handoff_present=55ms first_render=949ms (theme=cover-gallery mode=decl bg=49ms topbar=1ms list=12ms stage=0ms cover=0ms/0 rest=876ms cpu_pre=schedutil@1008MHz cpu_post=schedutil@1008MHz)

# Cold #3 回归期间触发的全部懒初始化日志 (/tmp/fluxui.log)
FluxUI GPU: lazy GhostPass compiled in 26ms
FluxUI GPU: lazy GameShader compiled in 354ms
FluxUI GPU: lazy OverlayShader compiled in 48ms
FluxUI GPU: lazy FourPass compiled in 147ms
FluxUI GPU: lazy GlowPass compiled in 92ms
```

### 4.3 功能回归与结论

- [x] 主界面 `evdev` 手柄输入正常（`evdev=3, sdl_joy=0`，延迟 `SDL_INIT_JOYSTICK` 后方向键/确认/返回/快捷键全部正常）
- [x] 首次启动直连 libretro 游戏首帧渲染正常（首次进 GBA `mgba_libretro.so` `load ok in 687ms`, `cpu=performance Some(2016)MHz`, `prewarm_ms=67ms`, `auto_load_ms=Some(63)ms`, `dim_ms=213ms`, `wait_after_dim_ms=0ms`, `frame_ready=true`；同游戏二次启动降至 `302–307ms`；体感一切正常）
- [x] 滤镜 / 帧混合 / 边框（`GameShader` / `GlowPass` / `FourPass` / `GhostPass` / `OverlayShader`）切换正常（5 组懒编译 shader 全部在 `/tmp/fluxui.log` 留下成功编译记录：合计 `667ms`，且为 `performance@2016MHz` 下耗时）
- [x] 退出游戏返回 FluxUI 正常，`/tmp/fluxui.log` 无 GLES/EGL/FBO/shader 报错（`dmesg` 亦无异常 GPU/OOM/segfault）
- **验收结论**：`PASS` — PR #89 的 8 个游戏内 shader 懒初始化与 `SDL_INIT_JOYSTICK` 延迟均已通过实机全项验收，`sdl` 中位数从 `2642ms` 降至 `2191.5ms`（最优 `1661ms`），5 组懒编译 shader 运行期全部按需编译成功且零报错。
  - **下一步优化建议**（供上游架构参考）：
    1. **启动期 CPU/GPU 升频（`performance@2016MHz`）**：目前整个 `sdl_open` 与 `first_render` 全程运行在 `schedutil@1008MHz`（仅最高频 50%），`gpu` 在 `300MHz`、`dmc` 在 `324MHz`；在 `flux-app` 入口临时拉高频率、首帧完成后再切回 `PerfContext::Menu`，预计可大幅压缩 `dlopen`（`862ms`）、`ui_shader`（`932.5ms`）及 `first_render`（`955ms`）。
    2. **细化 `mode=decl` 的 `rest_ms`（`876–1351ms`）**：当前 `cover-gallery` 模式下 `rest_ms` 占了 `first_render` 的 `92–95%`（`bg`/`topbar`/`list`/`stage` 合计仅 ~65ms），建议把 `ElementKind::{Image, KeyHints, PlatformIcon, Rect, SuspendedPill, Text}` 与 toast 层拆开打点，并给 declarative 分支的封面解码加上 `cover_ms` 计数，以精确定位这 ~900ms 花在哪个元素上。
    3. **调查 `ui_shader` 极值抖动（`451ms` vs `1060ms`）**：仅编译 1 个全屏 UI shader 就耗时 `0.45–1.06s`，建议排查 Mali-G52 驱动是否支持 `EGL_KHR_blob_cache` / `glProgramBinary` 持久化缓存。
    4. **排查 `dlopen` 固定 `~862ms`**：确认 `libSDL2` / 动态库符号加载与文件系统读取耗时来源（或考虑直接链接/减少无关驱动探测）。
