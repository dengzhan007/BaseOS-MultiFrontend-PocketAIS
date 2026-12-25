# Pocket AIS 实机验收交接单（FluxUI PR #90：启动升频 + UI Shader 磁盘缓存 + 声明式子打点）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 FluxUI PR #90 实机部署与全项验收并回填结果，交回审阅）
- **基线版本**:
  - BaseOS: `dengzhan007/BaseOS-MultiFrontend-PocketAIS` `main` @ `ecdec2659696df62b2ec75b2b6eb9b284925ce62`（PR #59，已通过实机验收）
  - FluxUI: `dengzhan007/FluxUI` `main` @ `e9a8a6394b699adb1d3aef21a8d621e4b77aba5b`（[PR #90](https://github.com/dengzhan007/FluxUI/pull/90) 已合并）
- **目标 CI 产物**:
  - `fluxui-pocket-ais`（`main` CI Run #539：[https://github.com/dengzhan007/FluxUI/actions/runs/51747885941](https://github.com/dengzhan007/FluxUI/actions/runs/51747885941)；若仍在构建中，可直接使用同源码且已全绿的 PR #90 Run #538 产物：[https://github.com/dengzhan007/FluxUI/actions/runs/51746626667](https://github.com/dengzhan007/FluxUI/actions/runs/51746626667)）
- **Safety Boundary**:
  - **严禁写入内置 eMMC (`/dev/mmcblk0`)**，所有部署与日志操作仅限 TF 卡 (`/dev/mmcblk1`)。
  - 本次验证直接使用 CI 产物，**无需本地重新编译**。

---

## 1. 部署方式

1. 保持 TF 卡上已验收的 BaseOS PR #59 (`ecdec265`) 系统不变。
2. 下载上述 CI 中的 `fluxui-pocket-ais` 产物包，将旧版 `/opt/fluxui/bin/fluxui` 备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr89.bak` 后原子替换新版 `fluxui`，执行 `sync` 后重启。
3. 本次 PR #90 改动范围：
   - **启动期全速升频 (`PerfContext::Boot`)**：在 `main.rs` UI 启动最前端立即切入 `PerfContext::Boot`（`PerfProfile::Max`：CPU 2016 MHz / GPU 900 MHz / DMC 798 MHz），全程覆盖目录加载、`SdlVideo::open`、`state`、`first_render` 与启动交接，直到 `ui/mod.rs` 执行 `drop(boot_handoff);` 后再回落 `PerfContext::Menu`（`PowerSave`）。
   - **UI 着色器持久化 `glProgramBinary` 磁盘缓存**：`sdl2/gles2.rs` 基于 `GL_VENDOR | GL_RENDERER | GL_VERSION | VERTEX_SHADER_SRC | UI_FRAGMENT_SHADER_SRC` 生成 FNV-1a 64-bit 键，在 GLES 3.0 核心或 `OES_get_program_binary` 可用时读写磁盘缓存（`.tmp` + `rename` 原子落盘，失配/损坏无感回退编译），并在 `boot_timing_detail` 输出 `ui_shader={}ms(hit|miss)`。
   - **声明式 `rest_ms` 细项拆分与 `cover_ms` 接入**：`ui/boot_fx.rs` & `ui/render.rs` 在保留 `rest_ms` 汇总值与 `FluxUI boot_timing:` 行格式 100% 不变的前提下，为 `mode=decl` 新增 `decl=(img=.. icon=.. text=.. keys=.. rect=.. pill=.. ov=..)` 子打点，并将 `cover_ms`/`cover_count` 接入声明式 `MediaStage` 与 `Grid`/`Carousel` 封面加载。

---

## 2. 核心验收清单

### A. 启动耗时与子打点实测（3× Warm Reboot + 3× Cold Boot 拔线冷启）

每次启动进入主界面后，从 `/tmp/fluxui.log` 提取 **完整原文** 的 `FluxUI boot_timing:` 与 `FluxUI boot_timing_detail:` 两行日志（并顺带记录 `/mnt/sdcard/baseos-boot.log` 中的 `Startup` / `CMD19` 确认无回归）：

1. **启动期升频与首帧后回落验证**：
   - 核对 `boot_timing_detail` 中的 `cpu_pre` / `cpu_post` 是否在启动期拉升至 `performance@2016MHz`（对比 PR #89 全程 `schedutil@1008MHz`）。
   - 进入主界面静置 ~5 秒后，通过 `adb shell` 读取 CPU / GPU / DMC 当前 governor 与频率，确认 `drop(boot_handoff)` 后已正确回落至 `PerfContext::Menu`（省电档），无待机锁高频回归。
2. **UI Shader 缓存命中与降幅验证**：
   - **Warm #1（首启）**：预期 `ui_shader=...ms(miss)`，同时生成磁盘缓存文件；请记录实际落盘路径与文件大小（如 `$XDG_CACHE_HOME/fluxui/shaders/*.bin` 或 `$HOME/.cache/fluxui/shaders/*.bin` 或 `/tmp/fluxui-shaders/*.bin`；注意确认是否落在持久目录，断电冷启后仍能命中！）。
   - **Warm #2 / #3 & Cold #1 / #2 / #3**：预期 `ui_shader=...ms(hit)`，重点对比 PR #89 的 `ui_shader=451–1060ms`（中位数 `932.5 ms`）与 `sdl` 中位数 `2191.5 ms`。
   - **关键排查点**：如果 Cold #1 出现 `(miss)` 而非 `(hit)`，说明缓存目录落在了易失的 `/tmp`（因环境变量 `XDG_CACHE_HOME`/`HOME` 未指向持久分区），请在回填区明确记录 `env | grep -E 'HOME|XDG'` 与实际缓存路径，便于下轮直接修正。
3. **声明式 `rest_ms` 瓶颈定位**：
   - 记录 `decl=(img=.. icon=.. text=.. keys=.. rect=.. pill=.. ov=..)` 与 `cover=..ms/..`，定位 PR #89 中 `cover-gallery` 下 `rest=876–1351ms` 的真正耗时大头。
4. **端到端体验**：
   - 对比 PR #89 的 `uptime_ui`（`5070–6700 ms`）、`dlopen`（`826–909 ms`）、`first_render`（`949–1428 ms`）和 `total`。

### B. 缓存容错与基础功能回归

1. **画面与色彩正常**：`miss` 首启和 `hit` 命中启动后，主界面渲染、色彩/亮度/色调（`u_bcsh` / `u_color_tint`）均无黑屏、花屏或偏色。
2. **缓存损坏回退测试（可选，建议做 1 次）**：将缓存 `.bin` 文件截断或写入垃圾字节后重启 FluxUI，确认能无感回退 `ui_shader=...ms(miss)` 并自动覆写合法缓存，无崩溃。
3. **手柄输入与进退游戏回归**：主界面 `evdev` 操作正常，启动并退出任意直连 libretro 游戏正常，`/tmp/fluxui.log` 无 GLES/EGL/shader 报错。

---

## 3. 上轮实机验收基线（FluxUI PR #89 / BaseOS PR #61，已全项 PASS）

- **参考 PR**：[BaseOS-MultiFrontend-PocketAIS PR #61](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/61)
- **BaseOS PR #59 (`ecdec265`)**：CMD19 `3–7 ms`；Cold `Startup` `1.85–1.86 s`；Warm #2/#3 `Startup` `1.91–1.98 s`。
- **FluxUI PR #89 (`24fe1140`)（6 轮：3× Warm + 3× Cold）**：
  - `uptime_ui`：`5070–6700 ms`（Cold `5610–5720 ms`）
  - `sdl`：`1661–2288 ms`（中位数 **`2191.5 ms`**，Cold 中位数 `2251 ms`）
  - `sdl_open` 子项：`dlopen=826–909ms`（中位数 `862 ms`）、`ui_shader=451–1060ms`（中位数 **`932.5 ms`**，Cold `955–1060 ms`）、`sdl_init=123–136ms`、`win_ctx=95–120ms`、`evdev=65–101ms`、`handoff_present=51–74ms`、`ui_tex=3–5ms`、`gles_dlopen=2ms`、`gles=3`
  - `first_render`：`949–1428 ms`（`theme=cover-gallery mode=decl`：`bg=48–53ms`、`topbar=1ms`、`list=12–15ms`、`stage=0–1ms`、`cover=0ms/0`、**`rest=876–1351ms`**）
  - `cpu_pre` / `cpu_post`：6 轮全部停留在 `schedutil@1008MHz`（GPU `300MHz`、DMC `324MHz`）

---

## 4. 实机验收回填区（由 Antigravity 填写）

### 4.1 启动打点汇总表

- **部署信息**：
  - CI 产物：`fluxui-pocket-ais`（FluxUI `main` Run #539 / `51747885941`，commit `e9a8a6394b699adb1d3aef21a8d621e4b77aba5b`，`10,460,848` bytes）
  - 新版 SHA256：`/opt/fluxui/bin/fluxui` = `f67da41ec10b8f6f1d7128705f523b962fe2196a3d9975420711fbc04445f81c`
  - 旧版备份：`/mnt/sdcard/_bak_frontends_verify/fluxui-pr89.bak`（SHA256 `0cedcba66520afe0e308c58024c0d96dd8288ff564769832084131198ecfcd6a`）
  - 安全边界确认：`/dev/root` 为 `/dev/mmcblk1p2`（TF 卡），原子替换（`fluxui.new` → `chmod 755` → `sha256sum` → `mv` → `sync`），**零写入 `/dev/mmcblk0`（内置 eMMC）**。
- **Shader 缓存路径与持久性**：
  - 实际落盘路径：`/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3708` bytes，SHA256 `66de38d7b1d7d48d2e300e900844fa57fd306e97b142c8b9fdc95cf8f91e3b6c`）
  - 环境变量：ADB shell `HOME=/root`，FluxUI 进程 `HOME=/`（未设 `XDG_CACHE_HOME`）；因 PR #90 优先检测 `/mnt/sdcard` 并直接落盘至 TF 卡持久目录，**断电冷启 3/3 全部 `hit`**。
- **首帧后 5s 稳态频点**：
  - 全部 6 轮（+ 缓存损坏回退轮）在首帧静置 ~5 秒后均为：`cpu_gov=schedutil cpu_freq=1008000`、`gpu_gov=simple_ondemand gpu_freq=300000000`、`dmc_gov=dmc_ondemand dmc_freq=324000000`，确认 `drop(boot_handoff)` 后正确回落 `PerfContext::Menu`（`PowerSave`），无待机锁高频回归。

| 轮次 | 模式 | `Startup` (s) | CMD19 (ms) | `uptime_start` (ms) | `uptime_ui` (ms) | `sdl` (ms) | `ui_shader` (ms / hit\|miss) | `first_render` (ms) | `cpu_pre` / `cpu_post` | 备注 |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Warm #1 | Warm | 2.80 | 4 | 2050 | 5170 | 1458 | 366 (miss) | 50 | `performance@2016MHz` / `performance@2016MHz` | 首启生成 `ui_shader_v1.bin` (3708B)；`handoff_present=43ms` |
| Warm #2 | Warm | 2.38 | 4 | 1630 | 4190 | 1329 | 4 (hit) | 53 | `performance@2016MHz` / `performance@2016MHz` | `handoff_present=294ms`；`sdl_open=1030ms` |
| Warm #3 | Warm | 1.92 | 3 | 1160 | **3720** | 1332 | 4 (hit) | 50 | `performance@2016MHz` / `performance@2016MHz` | `handoff_present=296ms`；`sdl_open=1034ms` |
| Cold #1 | Cold | 1.86 | 5 | 1190 | **3740** | 1341 | 4 (hit) | 51 | `performance@2016MHz` / `performance@2016MHz` | `handoff_present=300ms`；上电→主界面约 `4.71 s` |
| Cold #2 | Cold | 1.88 | 5 | 1210 | **3740** | 1328 | 4 (hit) | 51 | `performance@2016MHz` / `performance@2016MHz` | `handoff_present=286ms`；上电→主界面约 `4.72 s` |
| Cold #3 | Cold | 1.89 | 5 | 1230 | **3760** | 1318 | 4 (hit) | 52 | `performance@2016MHz` / `performance@2016MHz` | `handoff_present=290ms`；上电→主界面约 `4.73 s` |
| Corrupt Recovery | Warm | 1.99 | — | 1240 | 3850 | 1414 | 349 (miss) | 51 | `performance@2016MHz` / `performance@2016MHz` | 写入 25B 垃圾数据后重启自动回退并覆写合法 3708B（SHA256 一致）；`handoff_present=33ms` |

**与 PR #89 基线核心对比：**
- `uptime_ui`：PR #89 `5070–6700 ms`（Cold `5610–5720 ms`）→ PR #90 **`3720–4190 ms`（hit 稳定轮；Cold `3740–3760 ms`，降幅 ~1.9 s / -33%！）**
- `sdl`：PR #89 中位数 `2191.5 ms` → PR #90 hit 稳定轮 **`1318–1341 ms`（降幅 ~860 ms）**
- `first_render`（`cover-gallery` `mode=decl`）：PR #89 `949–1428 ms`（`rest=876–1351ms`）→ PR #90 **`50–53 ms`（`rest=4–5ms`、`bg=28–31ms`、`list=7ms`、`decl=(img=0ms icon=3–4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms)`、`cover=0ms/0`）**——说明 PR #89 的 `rest=876–1351ms` 瓶颈几乎全部是 `1008MHz` 降频所致，启动升频后直接降到 50 ms！
- `dlopen`：PR #89 `826–909 ms`（中位数 `862 ms`）→ PR #90 `735–766 ms`（降幅 ~100 ms）
- BaseOS `Startup` 与 `CMD19` 无回归（Cold `1.86–1.89 s`、`CMD19=5 ms`；Warm #3 `1.92 s`、`CMD19=3 ms`；Warm #1 为替换二进制首启 `2.80 s`，与 PR #89 Warm #1 `2.82 s` 一致）。

### 4.2 原始打点日志（`FluxUI boot_timing` & `FluxUI boot_timing_detail`）

```text
# Warm #1 (baseos.uboot_sd_uhs=sdr104,198,4 | Startup: 1.06 s before Linux, 1.74 s Linux to menu, 2.80 s total)
FluxUI boot_timing: uptime_start=2050ms uptime_ui=5170ms total=3125ms (pre_ui=583ms fb0=70ms sdl=1458ms canvas=268ms state=327ms assets=0ms audio=13ms sys_web=5ms first_render=50ms crossfade=346ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1413ms (dlopen=762ms sdl_init=106ms win_ctx=81ms gles_dlopen=0ms ui_shader=366ms(miss) ui_tex=2ms evdev=93ms gles=3) handoff_present=43ms first_render=50ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# Warm #2 (baseos.uboot_sd_uhs=sdr104,198,4 | Startup: 1.06 s before Linux, 1.33 s Linux to menu, 2.38 s total)
FluxUI boot_timing: uptime_start=1630ms uptime_ui=4190ms total=2568ms (pre_ui=131ms fb0=69ms sdl=1329ms canvas=269ms state=342ms assets=0ms audio=13ms sys_web=5ms first_render=53ms crossfade=353ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1030ms (dlopen=753ms sdl_init=100ms win_ctx=80ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=87ms gles=3) handoff_present=294ms first_render=52ms (theme=cover-gallery mode=decl bg=31ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# Warm #3 (baseos.uboot_sd_uhs=sdr104,198,3 | Startup: 1.06 s before Linux, 0.86 s Linux to menu, 1.92 s total)
FluxUI boot_timing: uptime_start=1160ms uptime_ui=3720ms total=2558ms (pre_ui=128ms fb0=83ms sdl=1332ms canvas=270ms state=326ms assets=0ms audio=13ms sys_web=5ms first_render=50ms crossfade=347ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1034ms (dlopen=756ms sdl_init=103ms win_ctx=81ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=85ms gles=3) handoff_present=296ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# Cold #1 (baseos.uboot_sd_uhs=sdr104,198,5 | Startup: 0.97 s before Linux, 0.89 s Linux to menu, 1.86 s total)
FluxUI boot_timing: uptime_start=1190ms uptime_ui=3740ms total=2555ms (pre_ui=123ms fb0=69ms sdl=1341ms canvas=269ms state=331ms assets=0ms audio=13ms sys_web=5ms first_render=51ms crossfade=349ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1038ms (dlopen=766ms sdl_init=100ms win_ctx=82ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=81ms gles=3) handoff_present=300ms first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# Cold #2 (baseos.uboot_sd_uhs=sdr104,198,5 | Startup: 0.98 s before Linux, 0.90 s Linux to menu, 1.88 s total)
FluxUI boot_timing: uptime_start=1210ms uptime_ui=3740ms total=2537ms (pre_ui=116ms fb0=70ms sdl=1328ms canvas=269ms state=328ms assets=0ms audio=13ms sys_web=5ms first_render=51ms crossfade=352ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1040ms (dlopen=752ms sdl_init=103ms win_ctx=81ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=94ms gles=3) handoff_present=286ms first_render=50ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# Cold #3 (baseos.uboot_sd_uhs=sdr104,198,5 | Startup: 0.97 s before Linux, 0.93 s Linux to menu, 1.89 s total)
FluxUI boot_timing: uptime_start=1230ms uptime_ui=3760ms total=2531ms (pre_ui=122ms fb0=68ms sdl=1318ms canvas=269ms state=331ms assets=0ms audio=13ms sys_web=5ms first_render=52ms crossfade=348ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1026ms (dlopen=763ms sdl_init=99ms win_ctx=80ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=75ms gles=3) handoff_present=290ms first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# Corrupt Cache Recovery (25B garbage -> auto-fallback miss -> rewrote valid 3708B SHA256 66de38d7...)
FluxUI boot_timing: uptime_start=1240ms uptime_ui=3850ms total=2614ms (pre_ui=110ms fb0=69ms sdl=1414ms canvas=269ms state=330ms assets=0ms audio=13ms sys_web=5ms first_render=51ms crossfade=349ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1376ms (dlopen=735ms sdl_init=103ms win_ctx=81ms gles_dlopen=0ms ui_shader=349ms(miss) ui_tex=2ms evdev=103ms gles=3) handoff_present=33ms first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 4.3 功能回归与结论

- [x] 启动期升频生效且进入主界面后正确回落 `PerfContext::Menu`
- [x] `ui_shader` 缓存命中正常（`Warm #1` miss → 后续 5 轮含 3× Cold 全部 hit），画面与色彩无异常
- [x] 缓存损坏自动回退验证（25B 垃圾数据 → `miss` 回退并原子覆写合法 3708B，SHA256 与原缓存完全一致）
- [x] `decl=(img=.. icon=.. text=.. keys=.. rect=.. pill=.. ov=..)` 与 `cover=..ms/..` 已完整记录
- [x] 手柄输入与进退游戏回归正常，`/tmp/fluxui.log` 无 GLES/EGL/shader 报错
- **验收结论**：**`PASS`**（附 2 项高价值实机新发现供下轮优化）

#### 实机新发现（供 Gemini-Web 排期）
1. **Mali-G52 `glProgramBinary` 延迟加载现象（净省 ~95–109 ms 而非 362 ms）**：
   - `miss` 轮：`ui_shader=349–366ms(miss)` + `handoff_present=33–43ms` = **`382–409 ms`**。
   - `hit` 轮：`ui_shader=4ms(hit)` + `handoff_present=286–300ms` = **`290–304 ms`**。
   - 表明 Mali-G52 GLES3 驱动把约 `250 ms` 的二进制着色器校验/管线准备延迟到了首次绘制（`handoff_present`）。后续冷启剩余最大头为 `dlopen=752–766ms`、`state=326–342ms`、`canvas=269ms`、`crossfade=347–353ms` 及上述 `handoff_present=286–300ms`。
2. **GBA 游戏内掉帧到 57 FPS（与 PR #90 无关，系 `default_platform_perf("gba") = PowerSave` + GPU 帧混合叠加所致）**：
   - 回归实测《逆转裁判3》（`mGBA`）在 `user.toml` 默认 `perf_profile="auto"`、`platform_filters.gba="lcd3x"`、`platform_frame_blends.gba="mix"`、`reflective_bezel=true`、`rewind_enabled=true`（48MB）下动态画面掉帧至 57 FPS 且拖影明显。
   - 游戏中实时采样显示三项频点**全部顶死在 `PowerSave` 上限**：`cpu_freq=1008000/1008000`（`schedutil`）、`gpu_freq=400000000/400000000`（`simple_ondemand`）、`dmc_freq=528000000/528000000`（`dmc_ondemand`），SoC 温度 `50.1°C`（无过热降频）。
   - 用户临时复测 `gba = "balanced"` 后仍反馈：**只要开启 GPU 帧混合就会在同一个位置掉帧**（已将 `user.toml` 恢复为原 `user.toml.bak`）。建议上游专项排查 `GhostPass`（GPU 帧混合 `mix`）在 Mali-G52 上的多 Pass 开销/同步瓶颈，并评估是否在启用 `lcd3x` + `mix` + `reflective_bezel` 时提升 `gba` 默认性能档或优化 `GhostPass`。