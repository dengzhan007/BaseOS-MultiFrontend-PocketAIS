# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #100：削减 `pre_ui` 冷盘 I/O + 延后音频/Web 启动，冲刺 `< 3.0 s`）

- **Active Owner**: `Antigravity`（完成 Run #560 实机部署与冷启动/音频/Web/内存/GBA 验收并回填第 4 节后，改回 `Gemini-Web` 并推送到本分支；**禁止直推 `main`，未经用户明确确认禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `422811c5b3555b3c99aa0c73ca4b996c1d9047b0`（已合入 [FluxUI PR #100](https://github.com/dengzhan007/FluxUI/pull/100)）
  - **目标 CI 产物**：`FluxUI` CI **Run #560**（`51883995780`，`https://github.com/dengzhan007/FluxUI/actions/runs/51883995780`）中的 `Build Pocket AIS (aarch64)` 产物（`fluxui-pocket-ais.zip`）
- **核心改动摘要**：
  - 基于 PR #99（Run #558）实机结论（证实 TF 卡单队列 I/O 争抢守恒：提前 `AppState::new()` 至 `fb0`/`dlopen` 前虽把 `hp` 压回 `348–350 ms`，但令 `dlopen` 上涨 `+108–129 ms` 至 `850–865 ms`，净耗时反比 PR #98 慢 `20–30 ms`），PR #100 改为直接削减主线程冷启动关键路径工作量：
    1. **恢复 `state_handle` 至 PR #98 的 `post_dlopen_hook` 位置**（`crates/flux-app/src/ui/mod.rs`）：消除与 `dlopen` 的 TF 卡争抢，收回 `+23–34 ms` 回到 `dlopen ~736–742 ms` 基线。
    2. **将 `pre_ui`（`102–121 ms`）中的冷盘读取下沉至 `state_handle` 后台线程**（`crates/flux-app/src/main.rs` + `ui/mod.rs`）：UI 启动模式下在 `PerfContext::Boot` 升频后立即进入 `ui::run_ui()`，把 `init_clock_on_startup`（读 `user.toml`）与 `PlatformCatalog::load_with_overlays`（读 `platforms.toml` + 扫 overlay/mods 目录）放入 `post_dlopen` 后台线程，且保证在 `SystemStatus::new()` 与 `first_render` 前完成。
    3. **延后 `AudioEngine::open_best_effort`（`~13 ms`）与 HTTP `spawn_server`（`~5–6 ms`）至首帧 `crossfade` 呈现之后**（`crates/flux-app/src/ui/mod.rs`）：仅在 `FastResumeStartup::Resume` 路径按需提前开音频，常规冷启直接省下 `~18 ms` 关键路径；进入主循环后首帧即刷新 `web_listen_addr` 并正常响应 `debug_screenshot`。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份当前 PR #99 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #560**（`51883995780`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #99 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr99.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）与字形缓存 `/mnt/sdcard/.fluxui/boot_glyphs.txt`（`156` bytes）。

## 2. 核心验收清单

### 2.1 `< 3.0 s` 真冷启动实测（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #98 最佳基线与 PR #99）**：
  - `pre_ui`：确认从 PR #98/99 的 `102–121 ms` 显著下降至 **`~10–35 ms`**
  - `dlopen`：确认从 PR #99 的 `850–865 ms` 回落至 PR #98 水平（**`~735–755 ms`**），整体 `sdl_open` 回到 `~965–995 ms`
  - `audio` / `sys_web`：确认从 `13 ms` + `5–6 ms` 降至 **`0 ms` + `~1–3 ms`**
  - `gap = sdl - (sdl_open + hp)`：保持 **`0–1 ms`**
  - `state` join：记录因吸收 `PlatformCatalog::load_with_overlays` 后 `state` join 与 `hp` 的实际表现（核验 `state` 是否仍接近 `0–15 ms`）
  - `first_render`（`list`）：保持 **`~50–54 ms`（`list = 7–8 ms`）**
  - FluxUI `total`：目标压降至 **`~1715–1765 ms`**（对比 PR #98 `1816–1821 ms`）
  - **`uptime_ui`**：目标正式稳定跌破 **`< 3.0 s`（`~2.91–2.96 s`）**
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 音频/Web 延后初始化、内存与基础回归（必测）
- [ ] **延后初始化功能核验**：
  - 确认进入主界面后 UI 音效 / BGM 与系统时间显示正常（`init_clock_on_startup` 生效）。
  - 确认 Web 管理后台（`:8080`）及临时 `FLUXUI_TEST_HOOK=1` 下 `GET /api/debug/screenshot`、`POST /api/debug/input` 均正常响应。
- [ ] **内存与字形缓存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`；确认 `/mnt/sdcard/.fluxui/boot_glyphs.txt`（`156 B`）跨重启未被重复写盘且无 `.tmp` 残留。
- [ ] **基础回归**：确认 `evdev=3`、主界面文字渲染正常；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后**一并还原 `/mnt/sdcard/Saves/gba/N*`、`/mnt/sdcard/Roms/GBA/*.srm` 及配置文件**，清理 `/tmp` 临时文件与 `adb forward`，重启常态 FluxUI。

## 3. 历史实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`gap ≈ 0 ms`，`first_render = 51 ms (list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #97（Run #554）**：`uptime_ui = 3130–3150 ms`（#2/#3），`total = 1919–1958 ms`，`sdl_open = 969–989 ms`，`hp = 339–365 ms`，`gap = 152–162 ms`，`first_render = 51–54 ms (list = 7 ms)`，`majflt = 485`。
- **PR #98（Run #556，当前最快基线）**：`uptime_ui = 3010–3030 ms`（#1–#3），`total = 1816–1821 ms`，`pre_ui = 102–115 ms`，`sdl_open = 967–975 ms (dlopen = 736–742 ms)`，`hp = 407–410 ms`（`drop_caches=3`: `427–433 ms`），`gap = 0–1 ms`，`first_render = 50–52 ms (list = 7 ms)`，`majflt = 485`，`RssAnon = 18,396 kB`，`Private_Dirty = 0 kB`。
- **PR #99（Run #558）**：`uptime_ui = 3040–3050 ms`（#2/#3），`total = 1839–1855 ms`，`pre_ui = 117–121 ms`，`sdl_open = 1041–1062 ms (dlopen = 850–865 ms)`，`hp = 348–350 ms`，`gap = 0–1 ms`，`first_render = 51–53 ms (list = 7 ms)`，`majflt = 483`，`RssAnon = 18,308 kB`，`Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
  - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 核验：
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（含 3 次冷启 + 2 次 `drop_caches=3` + 1 次热页缓存）：
  - 静置 5–10s 后三频回落：[ ] 正常 / [ ] 异常
- **2.2 音频/Web 延后初始化、内存与基础回归**：[ ] PASS / [ ] FAIL
  - Web UI / 音频 / 时钟核验：
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认（含 `.srm` 与 `.resume.state` 还原）：
- **发现的问题 / 关键日志片段**：
