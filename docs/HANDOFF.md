# Pocket AIS 实机验收交接单（FluxUI PR #90：启动升频 + UI Shader 磁盘缓存 + 声明式子打点）

- **Active Owner**: `Antigravity`（待实机部署验收并回填结果后提交 PR 交回 `Gemini-Web`）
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

- **部署信息**：（填写 CI Run ID、SHA256、备份路径，并确认零写入 `/dev/mmcblk0`）
- **Shader 缓存路径与持久性**：（填写实际缓存文件路径、大小，以及 `HOME` / `XDG_CACHE_HOME` 环境变量）
- **首帧后 5s 稳态频点**：（填写 CPU / GPU / DMC governor 与频率，验证 `PerfContext::Menu` 回落）

| 轮次 | 模式 | `Startup` (s) | CMD19 (ms) | `uptime_start` (ms) | `uptime_ui` (ms) | `sdl` (ms) | `ui_shader` (ms / hit\|miss) | `first_render` (ms) | `cpu_pre` / `cpu_post` | 备注 |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Warm #1 | Warm | | | | | | | | | |
| Warm #2 | Warm | | | | | | | | | |
| Warm #3 | Warm | | | | | | | | | |
| Cold #1 | Cold | | | | | | | | | |
| Cold #2 | Cold | | | | | | | | | |
| Cold #3 | Cold | | | | | | | | | |

### 4.2 原始打点日志（`FluxUI boot_timing` & `FluxUI boot_timing_detail`）

```text
# 粘贴 6 轮完整原始日志
```

### 4.3 功能回归与结论

- [ ] 启动期升频生效且进入主界面后正确回落 `PerfContext::Menu`
- [ ] `ui_shader` 缓存命中正常（`Warm #1` miss → 后续 hit），画面与色彩无异常
- [ ] 缓存损坏自动回退验证（可选）
- [ ] `decl=(img=.. icon=.. text=.. keys=.. rect=.. pill=.. ov=..)` 与 `cover=..ms/..` 已完整记录
- [ ] 手柄输入与进退游戏回归正常，`/tmp/fluxui.log` 无 GLES/EGL/shader 报错
- **验收结论**：`PASS / FAIL`（附下一步优化建议）
