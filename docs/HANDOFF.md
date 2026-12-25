# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #96：首屏高频字形按需预热 `~4.5 MB` + `crossfade` 后后台补读剩余字体）

- **Active Owner**: `Antigravity`（完成 Run #552 实机部署与冷启动/内存/渲染/GBA 验收后回填第 4 节并将 `Active Owner` 改回 `Gemini-Web`；**未经用户明确确认禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `ba398eec52644b4790c9ead286631225c1187f1a`（已合入 [FluxUI PR #96](https://github.com/dengzhan007/FluxUI/pull/96)）
  - **目标 CI 产物**：`FluxUI` CI **Run #552**（`51790748463`，`https://github.com/dengzhan007/FluxUI/actions/runs/51790748463`）中的 `Build Pocket AIS (aarch64)` 产物（`fluxui-pocket-ais.zip`）
- **核心改动摘要**：
  - 基于 PR #95 实机定位（`handoff_present` 本身含 `~290–300 ms` 的 `libmali`/KMSDRM 首次绘制惰性缺页，`19.2 MB` 整包字体顺序预读导致 `handoff_present` 从 `335–355 ms` 涨至 `522–545 ms`；而 `smaps` 显示冷启动首帧实际仅命中 **`4.65 MB`** 字体页），PR #96 改为两阶段按需预热：
    1. `crates/flux-app/src/canvas.rs`：移除 `load_font_mmap_unix` 启动期全量 `19.2 MB` 顺序 `file.read`；在 `Canvas::new()` 末尾新增 `prewarm_boot_glyphs()`，仅对首屏 UI 常用字符（可打印 ASCII + 顶部/分类/底栏/统计中文与符号约 140 字）做一次 `h_advance` + `outline_glyph` 预热（仅触达 `~4.5 MB`，为 TF 卡省出 `~14.7 MB` 启动期带宽）；
    2. `crates/flux-app/src/ui/mod.rs`：新增 `canvas.spawn_background_font_preread()`，在 `crossfade` 结束并输出 `boot_timing`（`drop(boot_handoff)`）之后，再起独立后台线程以 `POSIX_FADV_SEQUENTIAL` + `64 KiB` 栈缓冲顺序补读完整 3 个字体文件，既不阻塞冷启动，也保证后续浏览任意中文游戏列表零卡顿；同时保留 `mmap` 的 `RssAnon ~18.4 MB` 与 `Private_Dirty = 0 kB`。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #95 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #552**（`51790748463`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #95 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr95.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时 & `< 3.0 s` 冲刺验证（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 1 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #95 基线）**：
  - `sdl_open`：保持 **`~974–999 ms`**（`win_ctx ~91–99 ms`、`sdl_init ~120–127 ms`、`ui_shader ~4–7 ms (hit)`、`state ~2 ms`）
  - `handoff_present`：PR #95 `522–545 ms` → 预期显著回落至 **`~330–400 ms`**（收回 `~140–200 ms`！）
  - `canvas` join：确认仍保持 **`0 ms`**（或 `< 20 ms`）
  - `first_render`（重点观察 `topbar`、`list`、`stage`、`text`）：确认主界面游戏标题中的非常用汉字是否引发额外缺页，以及整体是否仍保持在 **`~50–80 ms`**
  - FluxUI `total`：PR #95 `1946–1964 ms` → 目标压至 **`~1750–1830 ms`**
  - `uptime_ui`：PR #95 `3180 ms` → 目标冲刺 **`< 3.0 s`（`~2920–3000 ms`）**
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后（后台字体补读结束后）CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 字体 `mmap` 内存、后台补读与基础回归（必测）
- [ ] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [ ] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件。

## 3. 上轮实机验收基线（PR #95 Run #549）
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`（`dlopen = 741–767 ms`、`sdl_init = 120–127 ms`、`win_ctx = 91–99 ms`、`ui_shader = 4–7 ms (hit)`），`hp = 522–545 ms`（热缓存 `52 ms` / `drop_caches=3` `525 ms`），`canvas = 0 ms`，`state = 2 ms`，`first_render = 51 ms (topbar = 1 ms)`，`majflt = 431`，`RssAnon = 18,352–18,372 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（`uptime_start` / `uptime_ui` / `total` / `pre_ui` / `fb0` / `sdl` / `sdl_open` / `dlopen` / `sdl_init` / `win_ctx` / `ui_shader` / `hp` / `canvas` / `state` / `first_render (topbar)` / `crossfade` / `majflt`）：
  - 静置 5–10s 后三频回落：[ ] 正常 / [ ] 异常
- **2.2 字体 `mmap` 内存与基础回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认：
- **发现的问题 / 关键日志片段**：
