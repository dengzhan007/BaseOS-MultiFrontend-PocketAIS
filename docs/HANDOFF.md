# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #94：只读 `mmap` 字体显式顺序预读）

- **Active Owner**: `Antigravity`（等待完成 Run #547 部署与实机冷启动/内存/渲染验收后回填本文件并交回 `Gemini-Web`；**未确认前禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `5724ee102cb5852a2f876b85db243463c75933ac`（已合入 [FluxUI PR #94](https://github.com/dengzhan007/FluxUI/pull/94)）
  - **目标 CI 产物**：`FluxUI` CI **Run #547**（`51783934671`，`https://github.com/dengzhan007/FluxUI/actions/runs/51783934671`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  - 基于 PR #93 实机定位（Linux `5.10.226` 下 `madvise(MADV_WILLNEED)` 几乎未预读整文件，冷启 `first_render` 在 `t=2.76–4.26s` 撞上早期开机 I/O 竞争导致 `topbar = 1403–1407 ms`），`crates/flux-app/src/canvas.rs` 的 `load_font_mmap_unix` 移除 `madvise(MADV_WILLNEED)`，改为 Linux 下 `posix_fadvise(..., POSIX_FADV_SEQUENTIAL)` + `64 KiB` 栈缓冲区循环顺序 `file.read` 至 EOF（处理 `EINTR`）。
  - 在 `dlopen` 之后的后台 `Canvas::new()` 线程内顺序预热全部 3 个字体（`~19.2 MB`，约 `~340 ms`）进入干净 `RssFile` 页缓存，完整藏在 `sdl_init + win_ctx + handoff_present`（`~580 ms`）并行窗口内，同时保留 `mmap` 的 `-19.1 MB` `RssAnon`（`Private_Dirty = 0 kB`）收益。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #93 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #547**（`51783934671`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #93 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr93.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时 & `topbar` 缺页阻塞消除验证（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #91 / PR #93 基线）**：
  - `dlopen`：保持 **`~740–770 ms`**（不回退到 PR #91 的 `1072–1095 ms`）
  - `canvas` / `state` / `evdev` join 等待耗时：确认仍为 **`0 / ~2 / 0 ms`**（顺序预读不拖慢主线程）
  - `first_render`（`topbar`）：PR #93 冷启 `1501–1507 ms`（`1403–1407 ms`）→ 目标回落至 **`~50–60 ms`（`topbar ≈ 0–5 ms`）**
  - `majflt`：PR #93 冷启 `475` → 目标降至 **`~415–440`**（字体零额外主缺页，对齐 PR #91 基线）
  - FluxUI `total`：目标降至 **`~1750–1900 ms`**（快于 PR #91 的 `2037–2054 ms`）
  - `uptime_ui`：目标降至 **`~2950–3100 ms`**（冲刺 3 秒线，对比 PR #91 `3230–3240 ms`、PR #93 `4470–4480 ms`）
  - `crossfade`：`~182–186 ms` 无黑帧；`ui_shader` 继续 `hit`；静置 5–10s 后 CPU/GPU/DMC 三频正常回落。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [ ] **内存核验**：采样 `/proc/$(pidof fluxui)/status`（`VmRSS`、`RssAnon`、`RssFile`）及 `smaps` 中 3 个字体映射的 `Private_Dirty`，确认 `RssAnon` 仍保持 **`~18.4 MB`**（较 PR #91 省 **`~19.1 MB`**）且 `Private_Dirty = 0 kB`。
- [ ] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；GBA 启动/退出自动存档正常。

## 3. 上轮实机验收基线（PR #91 & PR #93）
- **PR #91（Run #541，`fs::read`）**：`uptime_ui = 3230–3240 ms`，`total = 2037–2054 ms`，`dlopen = 1072–1095 ms`，`sdl = 1568–1583 ms`，`first_render = 50–54 ms`（`topbar = 0 ms`），`RssAnon = 37,520 kB`。
- **PR #93（Run #545，`mmap`+`madvise`）**：`dlopen = 746–768 ms`，`sdl = 1339–1376 ms`，`canvas = 0 ms`，`RssAnon = 18,408–18,432 kB`（`-19.1 MB`），但冷启 `topbar = 1403–1407 ms`、`first_render = 1501–1507 ms`、`total = 3252–3707 ms`、`uptime_ui = 4470–5730 ms`；`drop_caches=3` 下 `topbar = 49–50 ms`、`total = 1882–1923 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（`uptime_start`, `uptime_ui`, `total`, `dlopen`, `sdl`, `canvas`, `first_render (topbar)`, `crossfade`, `ui_shader`, `majflt`）：
  - 静置 5–10s 后三频回落：[ ] 正常
- **2.2 字体 `mmap` 内存与基础回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认：
- **发现的问题 / 关键日志片段**：
