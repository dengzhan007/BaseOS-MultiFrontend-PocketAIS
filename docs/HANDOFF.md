# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #97：动态预热首屏真实可见游戏标题与平台名，消除真冷启 `list` 缺页毛刺）

- **Active Owner**: `Antigravity`（完成 Run #554 实机部署与冷启动/内存/渲染/GBA 验收后回填第 4 节并将 `Active Owner` 改回 `Gemini-Web`；**未经用户明确确认禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `1632adcb7c55c6fb2b769456af1b534016e8edd1`（已合入 [FluxUI PR #97](https://github.com/dengzhan007/FluxUI/pull/97)）
  - **目标 CI 产物**：`FluxUI` CI **Run #554**（`51795169130`，`https://github.com/dengzhan007/FluxUI/actions/runs/51795169130`）中的 `Build Pocket AIS (aarch64)` 产物（`fluxui-pocket-ais.zip`）
- **核心改动摘要**：
  - 基于 PR #96（Run #552）实机定位（`handoff_present` 成功收回 `-124–167 ms` 至 `378–398 ms`、`drop_caches=3` 总耗时降至 `1860–1873 ms`，但真冷启 `first_render -> list` 因首屏游戏标题约 20 个未覆盖汉字在 `t ≈ 2.8–3.9 s` 触发 `+51` 缺页被放大成 `1383–1406 ms`），PR #97 改为：
    1. `crates/flux-app/src/canvas.rs`：新增 `Canvas::new_with_boot_text(extra_boot_text: &str)`，在 `prewarm_boot_glyphs` 中以 `HashSet<char>` 去重，一次性预热 `ASCII + BOOT_CHROME_EXTRA + extra_boot_text`；
    2. `crates/flux-app/src/ui/mod.rs`：新增 `collect_boot_prewarm_text(state)`，提取当前首屏可见分类标签、平台名及 `state.game_idx` 周边（含 `cover-gallery` 首尾循环相邻项）的游戏标题去重非 ASCII 字符；在 `defer_canvas_to_handoff` 路径下于 `handoff_present` 启动前直接 join 已就绪的 `state_handle`（`~2 ms`），将首屏真实文字喂给 `Canvas::new_with_boot_text(&boot_text)` 并行预热；其余全量字体仍在 `crossfade` 后后台补读。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #96 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #554**（`51795169130`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #96 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr96.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时 & `< 3.0 s` 冲刺验证（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 1–2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #95 / PR #96 基线）**：
  - `sdl_open`：保持 **`~970–995 ms`**（`win_ctx ~90–95 ms`、`sdl_init ~120–125 ms`、`ui_shader ~3–7 ms (hit)`）
  - `handoff_present`：保持 PR #96 收益 **`~380–410 ms`**（对比 PR #95 `522–545 ms`）
  - `canvas` / `state` join：保持 **`~0 ms`**
  - `first_render`（重点核验 `list`）：确认真冷启 `list` 从 PR #96 的 `1383–1406 ms` 彻底回落至 **`~7–10 ms`**、`first_render` 回到 **`~48–55 ms`**、`majflt` 回到 **`~430–450`**
  - FluxUI `total`：目标稳压至 **`~1800–1860 ms`**（对比 PR #95 `1946–1964 ms`）
  - `uptime_ui`：目标冲刺 **`~2.95–3.05 s`**（稳压 `< 3.05 s` 或突破 `< 3.0 s`！）
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 字体 `mmap` 内存、后台补读与基础回归（必测）
- [ ] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [ ] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件。

## 3. 上轮实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`first_render = 51 ms (topbar = 1 ms, list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #96（Run #552）**：`hp = 378–398 ms`（`-124–167 ms`），`drop_caches=3 total = 1860–1873 ms`，但真冷启 `first_render -> list = 1383–1406 ms`（`majflt = 482`），导致真冷启 `total = 3213–3642 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（`uptime_start` / `uptime_ui` / `total` / `pre_ui` / `fb0` / `sdl` / `sdl_open` / `dlopen` / `sdl_init` / `win_ctx` / `ui_shader` / `hp` / `canvas` / `state` / `first_render (topbar/list/stage/text)` / `crossfade` / `majflt`）：
  - 静置 5–10s 后三频回落：[ ] 正常 / [ ] 异常
- **2.2 字体 `mmap` 内存与基础回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认：
- **发现的问题 / 关键日志片段**：
