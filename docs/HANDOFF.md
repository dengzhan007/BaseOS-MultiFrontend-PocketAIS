# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #95：两段式错峰——推迟 `Canvas` 字体预读至 `handoff_present` 窗口）

- **Active Owner**: `Antigravity`（等待完成 Run #549 部署与实机冷启动/内存/渲染验收后回填本文件并交回 `Gemini-Web`；**未确认前禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `15ee06635be77dc312b1aeb51a0458518d9daa5b`（已合入 [FluxUI PR #95](https://github.com/dengzhan007/FluxUI/pull/95)）
  - **目标 CI 产物**：`FluxUI` CI **Run #549**（`51786821902`，`https://github.com/dengzhan007/FluxUI/actions/runs/51786821902`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  - 基于 PR #94 实机定位（`dlopen` 结束后立即并发 `19.2 MB` 顺序字体预读，与主线程 `win_ctx`、`ui_shader`、`state` 争抢 TF 卡队列导致 `win_ctx` 涨 `+110 ms`、`ui_shader` 涨 `+10–20 ms`、`state` 涨 `+4–30 ms`），`crates/flux-app/src/ui/mod.rs` 的 `run_ui` 改为两段式错峰调度：
    1. `boot_handoff.is_some()` 时，`dlopen` 结束后仅先启动 `AppState::new()`，与 `sdl_init + win_ctx + ui_shader`（`~255 ms`）并行且无 `19.2 MB` 字体 I/O 争抢；
    2. `SdlVideo::open_with_post_dlopen_hook` 返回、主线程即将进入无磁盘 I/O 的 KMSDRM `handoff_present`（`~335–355 ms`）窗口前，再启动 `Canvas::new()` 顺序预读（`~340 ms`），实现 1:1 错峰重叠，同时保留 `mmap` 的 `-19.1 MB` `RssAnon`（`Private_Dirty = 0 kB`）与 `topbar = 1 ms`。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #94 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #549**（`51786821902`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #94 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr94.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时 & `< 3.0 s` 冲刺验证（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #94 基线）**：
  - `dlopen`：保持 **`~750–775 ms`**
  - `win_ctx`：PR #94 `199–205 ms` → 目标回落至 **`~90–105 ms`**（收回 `~100–110 ms`！）
  - `ui_shader`：PR #94 `7–25 ms` → 目标回落至 **`~3–7 ms`**（`hit`）
  - `state` join：PR #94 `4–30 ms` → 目标回落至 **`~0–3 ms`**
  - `canvas` join：确认 `handoff_present`（`~340 ms`）基本吃满预读（目标 **`~0–25 ms`**）
  - `first_render`（`topbar`）：保持 **`~51–53 ms`（`topbar = 1 ms`）**，`majflt` 保持 **`~430`**
  - FluxUI `total`：PR #94 `1955–1973 ms` → 目标压至 **`~1780–1860 ms`**
  - `uptime_ui`：PR #94 `3120–3160 ms` → 目标冲刺 **`< 3.0 s`（`~2940–3020 ms`）**
  - `crossfade`：`~184–187 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [ ] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [ ] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；GBA 启动/退出自动存档正常。

## 3. 上轮实机验收基线（PR #94 Run #547）
- **PR #94（Run #547）**：`uptime_ui = 3120–3160 ms`（#2/#3），`total = 1955–1973 ms`，`dlopen = 754–772 ms`，`sdl_init = 161–171 ms`，`win_ctx = 199–205 ms`，`ui_shader = 7–25 ms (hit)`，`hp = 335–355 ms`，`canvas = 0 ms`，`state = 4–30 ms`，`first_render = 51–53 ms (topbar = 1 ms)`，`majflt = 430–431`，`RssAnon = 18,360–18,376 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（`uptime_start`, `uptime_ui`, `total`, `dlopen`, `sdl_init`, `win_ctx`, `ui_shader`, `hp`, `canvas`, `state`, `first_render (topbar)`, `crossfade`, `majflt`）：
  - 静置 5–10s 后三频回落：[ ] 正常
- **2.2 字体 `mmap` 内存与基础回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认：
- **发现的问题 / 关键日志片段**：
