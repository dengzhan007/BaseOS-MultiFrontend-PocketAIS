# Pocket AIS 实机验收交接单（FluxUI PR #89：游戏 Shader 懒初始化与启动子打点）

- **Active Owner**: `Antigravity`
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

| 轮次 | 模式 | `Startup` (s) | `uptime_start` (ms) | `uptime_ui` (ms) | `sdl` (ms) | `first_render` (ms) | `cpu_pre` / `cpu_post` | 备注 |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| Warm #1 | Warm | | | | | | | |
| Warm #2 | Warm | | | | | | | |
| Warm #3 | Warm | | | | | | | |
| Cold #1 | Cold | | | | | | | |
| Cold #2 | Cold | | | | | | | |
| Cold #3 | Cold | | | | | | | |

### 4.2 原始打点日志（`FluxUI boot_timing` & `FluxUI boot_timing_detail`）

```text
# 请粘贴 6 轮测试的完整 FluxUI boot_timing: 与 FluxUI boot_timing_detail: 原文
```

### 4.3 功能回归与结论

- [ ] 主界面 `evdev` 手柄输入正常
- [ ] 首次启动直连 libretro 游戏首帧渲染正常（首次进游戏体感耗时：___）
- [ ] 滤镜 / 帧混合 / 边框（`GameShader` / `GlowPass` / `FourPass` / `GhostPass` / `OverlayShader`）切换正常
- [ ] 退出游戏返回 FluxUI 正常，`/tmp/fluxui.log` 无 GLES/EGL 报错
- **验收结论**：`[PASS / FAIL]`（简要说明与下一步建议）
