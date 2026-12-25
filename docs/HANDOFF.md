# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #99：将 `AppState::new()` 提前到 `fb0` 与 `dlopen` 之前，消除 `handoff_present` 并发争抢，稳破 `< 3.0 s`）

- **Active Owner**: `Antigravity`（完成 Run #558 实机部署与冷启动/内存/渲染/GBA 验收并回填第 4 节后，推送到本分支并将 `Active Owner` 改回 `Gemini-Web`；**未经用户明确确认禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `0d10eee03b5517c4572c677e7e0b9ec85d6b9198`（已合入 [FluxUI PR #99](https://github.com/dengzhan007/FluxUI/pull/99)）
  - **目标 CI 产物**：`FluxUI` CI **Run #558**（`51813053864`，`https://github.com/dengzhan007/FluxUI/actions/runs/51813053864`）中的 `Build Pocket AIS (aarch64)` 产物（`fluxui-pocket-ais.zip`）
- **核心改动摘要**：
  - 基于 PR #98（Run #556）实机定位（`gap` 归零至 `0–1 ms`、`list = 7 ms`、`total = 1816–1821 ms`、`uptime_ui = 3010–3030 ms` 仅差 `10 ms` 破 3 秒，原因是 `AppState::new()` 在 `dlopen` 之后才启动导致仍在 `handoff_present` 窗口内运行，令 `handoff_present` 从 PR #97 的 `339–365 ms` 回升至 `407–410 ms`），PR #99 在 `crates/flux-app/src/ui/mod.rs` 中：
    - 将 `AppState::new()` 后台线程移至 `run_ui()` 最开头（在 `fb0` 的 `66–78 ms` 纯内存拷贝和 `dlopen` 的 `736–742 ms` 之前立即启动），保持 `state_handle.join()` 在 `handoff_present` + `canvas_handle.join()` 之后（零串行 `gap`），使 `AppState::new()` 在 `handoff_present` 启动前即完成，不再与 `handoff_present` 争抢。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #98 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #558**（`51813053864`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #98 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr98.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）与字形缓存 `/mnt/sdcard/.fluxui/boot_glyphs.txt`（`156` bytes）。

## 2. 核心验收清单

### 2.1 `< 3.0 s` 真冷启动实测（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #98 基线）**：
  - `sdl_open`：核验 `dlopen` 是否保持稳定（无显著额外争抢），整体 `~965–995 ms`
  - `handoff_present`：确认从 PR #98 的 `407–410 ms`（`drop_caches=3` `427–433 ms`）回落至 **`~340–370 ms`**
  - `gap = sdl - (sdl_open + hp)`：保持 **`0–1 ms`**
  - `canvas` / `state` join：保持 **`~0–3 ms`**
  - `first_render`（`list`）：保持 **`~50–54 ms`（`list = 7–8 ms`）**
  - FluxUI `total`：目标压降至 **`~1745–1785 ms`**（对比 PR #98 `1816–1821 ms`）
  - **`uptime_ui`**：目标正式突破 **`< 3.0 s`（`~2.94–2.98 s`）**！
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [ ] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [ ] **基础回归**：确认 `evdev=3`、`/mnt/sdcard/.fluxui/boot_glyphs.txt` 未被重复重写、主界面文字渲染正常；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件，并清理 `/tmp` 临时文件。

## 3. 上轮实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`gap ≈ 0 ms`，`first_render = 51 ms (list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #97（Run #554）**：`uptime_ui = 3130–3150 ms`（#2/#3），`total = 1919–1958 ms`，`sdl_open = 969–989 ms`，`hp = 339–365 ms`，`gap = 152–162 ms`，`first_render = 51–54 ms (list = 7 ms)`，`majflt = 485`。
- **PR #98（Run #556）**：`uptime_ui = 3010–3030 ms`（#1–#3），`total = 1816–1821 ms`，`sdl_open = 967–975 ms`，`hp = 407–410 ms`（`drop_caches=3` `427–433 ms`），`gap = 0–1 ms`，`first_render = 50–52 ms (list = 7 ms)`，`majflt = 485`，`RssAnon = 18,396 kB`，`Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（含 `uptime_start`、`uptime_ui`、`total`、`sdl`、`sdl_open`、`dlopen`、`hp`、`gap`、`canvas`、`state`、`first_render (list)`、`crossfade`、`majflt`）：
  - 静置 5–10s 后三频回落：[ ] 正常 / [ ] 异常
- **2.2 字体 `mmap` 内存与基础回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认：
- **发现的问题 / 关键日志片段**：
