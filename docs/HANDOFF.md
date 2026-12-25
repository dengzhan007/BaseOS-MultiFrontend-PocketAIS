# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #98：首屏预热字形持久化缓存 + 恢复 `AppState::new()` 与 `handoff_present` 并发，冲刺 `< 3.0 s`）

- **Active Owner**: `Antigravity`（完成 Run #556 实机部署与冷启动/缓存/内存/渲染/GBA 验收并回填第 4 节后，推送到本分支并将 `Active Owner` 改回 `Gemini-Web`；**未经用户明确确认禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `85c576070c1b596d36188ac2dd5f064545f7d5ff`（已合入 [FluxUI PR #98](https://github.com/dengzhan007/FluxUI/pull/98)）
  - **目标 CI 产物**：`FluxUI` CI **Run #556**（`51808803863`，`https://github.com/dengzhan007/FluxUI/actions/runs/51808803863`）中的 `Build Pocket AIS (aarch64)` 产物（`fluxui-pocket-ais.zip`）
- **核心改动摘要（Scheme A）**：
  - 基于 PR #97（Run #554）实机定位（`list = 7 ms` 彻底消除冷启毛刺、`handoff_present = 339–365 ms` 创历史新低，但提前 `state_handle.join()` 在 `handoff_present` 前引入了 `152–162 ms` 串行等待 `gap`，使 `total = 1919–1958 ms`、`uptime_ui = 3130–3150 ms`），PR #98 在 `crates/flux-app/src/ui/mod.rs` 中：
    1. **首屏预热字形缓存**：在 `drop(boot_handoff)` 后通过后台线程 `flux-glyph-cache` 将 `collect_boot_prewarm_text(&state)` 的去重非 ASCII 字符（约 100 字节）原子写入 `/mnt/sdcard/.fluxui/boot_glyphs.txt`（`.txt.tmp` -> `rename`，内容不变时跳过写入，仅写 TF 卡，零写入 `/dev/mmcblk0`）。
    2. **恢复完全并发**：将 `state_handle.join()` 移回 `handoff_present` 与 `canvas_handle.join()` 之后；`defer_canvas_to_handoff` 路径下直接在 `Canvas` 后台线程读取 `/mnt/sdcard/.fluxui/boot_glyphs.txt` 并调用 `Canvas::new_with_boot_text(&boot_text)`，与 `handoff_present` 和 `AppState::new()` 三路并发。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #97 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #556**（`51808803863`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #97 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr97.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 首屏字形缓存生成 & `< 3.0 s` 冷启动实测（必测 · 核心目标）
- [ ] **缓存生成核验**：首次启动 Run #556 后，检查 `/mnt/sdcard/.fluxui/boot_glyphs.txt` 已自动生成（大小约 `50–250` bytes，有效 UTF-8 去重汉字/符号，且无残留 `boot_glyphs.txt.tmp`）；再次热重启确认文件 `mtime` 未被无意义重写（内容未变跳过写入）。
- [ ] **命中缓存后的完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #97 基线）**：
  - `gap = sdl - (sdl_open + hp)`：确认从 PR #97 的 `152–173 ms` 彻底归零至 **`~0–5 ms`**
  - `handoff_present`：保持 **`~340–385 ms`**
  - `canvas` / `state` join：保持 **`~0–5 ms`**
  - `first_render`（重点核验 `list`）：命中 `boot_glyphs.txt` 后，确认真冷启 `list` 继续稳在 **`7–10 ms`**、`first_render` 稳在 **`~48–55 ms`**
  - FluxUI `total`：目标压降至 **`~1750–1810 ms`**（对比 PR #97 `1919–1958 ms`）
  - **`uptime_ui`**：目标正式突破 **`< 3.0 s`（`~2.95–2.99 s`）**！
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 字体 `mmap` 内存、后台补读与基础回归（必测）
- [ ] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.3 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [ ] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件，并清理 `/tmp` 临时文件。

## 3. 上轮实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`gap ≈ 0 ms`，`first_render = 51 ms (list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #97（Run #554）**：`uptime_ui = 3130–3150 ms`（#2/#3），`total = 1919–1958 ms`，`sdl_open = 969–989 ms`，`hp = 339–365 ms`，`gap = 152–162 ms`（`drop_caches=3` `171–173 ms`），`first_render = 51–54 ms (list = 7 ms)`，`majflt = 485`，`RssAnon = 18.3 MB`，`Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
  - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 字节数与内容摘要 / 跳过重复写入确认：
- **2.1 冷启动 3 次实测明细（命中 `boot_glyphs.txt`）**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（含 `uptime_start`、`uptime_ui`、`total`、`sdl`、`sdl_open`、`hp`、`gap`、`canvas`、`state`、`first_render (list)`、`crossfade`、`majflt`）：
  - 静置 5–10s 后三频回落：[ ] 正常 / [ ] 异常
- **2.2 字体 `mmap` 内存与基础回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认：
- **发现的问题 / 关键日志片段**：
