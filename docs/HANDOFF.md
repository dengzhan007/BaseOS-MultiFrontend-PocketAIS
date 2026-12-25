# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #92：开机 TF 卡 I/O 错峰 + 只读 `mmap` 字体）

- **Active Owner**: `Antigravity`（执行本地 `adb` 部署与实机冷启动/内存/渲染验收后回填数据并交回 `Gemini-Web`）
- **目标版本**：
  - `FluxUI` `main` @ `c93187011a6d2f51a3f7aa52667ed763b75a23a1`（已合入 [FluxUI PR #92](https://github.com/dengzhan007/FluxUI/pull/92)）
  - **目标 CI 产物**：`FluxUI` CI **Run #543**（`51765601447`，`https://github.com/dengzhan007/FluxUI/actions/runs/51765601447`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  1. **错峰调度 `Canvas::new()` 与 `AppState::new()`（`sdl2/mod.rs`、`ui/mod.rs`）**：
     - 新增 `SdlVideo::open_with_post_dlopen_hook`，在 `Library::new("libSDL2-2.0.so.0")` 完成瞬间触发回调；`EvdevDevice::open_all` 仍与 `dlopen` 并行（仅访问 devtmpfs/sysfs，不争抢 TF 卡）。
     - `run_ui()` 在 `on_after_dlopen` 回调内启动 `Canvas::new()` 和 `AppState::new()`，消除 PR #91 实机定位到的 `+325 ms` TF 卡（`mmc1`）读带宽争抢，同时让两个线程继续完整隐藏在 `sdl_init`（~105 ms）+ `win_ctx`（~82 ms）+ `handoff_present`（~299 ms）≈ `486 ms` 窗口内。
  2. **只读 `mmap` 按需分页加载字体（`canvas.rs`）**：
     - Unix 平台改用 `libc::mmap(PROT_READ, MAP_PRIVATE)` + `ab_glyph::FontArc::try_from_slice` + 进程级 `MMAP_FONT_CACHE`（按 `(canonical_path, len, mtime)` 去重），消除启动时一次性 `fs::read` 18.8 MB 字体（`NotoSansCJKsc-Regular.otf` 15.7M + `NotoEmoji` 1.9M + `NotoSansSymbols2` 1.2M）与私有堆拷贝；无效字体或并发重复映射安全 `munmap`，失败自动回退 `fs::read`。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #91 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #543**（`51765601447`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #91 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr91.bak`），替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（本次不改动 shader，应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时与 TF 卡 I/O 错峰验证（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing` 与 `boot_timing_detail`。
- [ ] **关键指标对比（对比 PR #91 / BaseOS PR #63 基线）**：
  - `dlopen`：基线 `1072–1095 ms` → 预期 **`~750–770 ms`**（收回 `~325 ms` I/O 争抢）
  - `canvas` / `state` / `evdev` join 等待耗时：预期继续接近 **`0 ms`**（验证错峰后仍完整隐藏在 `~486 ms` 窗口内；若 `state` 有少量露出如 `10–30 ms` 也请如实记录）
  - FluxUI `total`：基线 `2037–2054 ms` → 预期 **`~1680–1750 ms`**
  - `uptime_ui`：基线 `3230–3240 ms` → 预期 **`~2880–2950 ms`**（验证是否跌破 3 秒）
  - `crossfade`：`~184 ms` 无黑帧；`ui_shader` 继续 `hit`（`0–2 ms`）；启动静置 5–10s 后 CPU/GPU/DMC 三频正常回落。

### 2.2 字体 `mmap` 内存与渲染回归（必测）
- [ ] **内存核验**：开机进入主界面后采样 `/proc/$(pidof fluxui)/status`（`VmRSS`、`RssAnon`、`RssFile`）及 `/proc/$(pidof fluxui)/maps | grep fonts`，确认 3 个字体文件以 `r--p` 只读 `mmap` 映射，且 `RssAnon` 无 18.8 MB 字体堆拷贝。
- [ ] **渲染与交互回归**：
  - 抓帧或目视确认主界面（`cover-gallery`）中文游戏名、底栏按键符号、系统设置菜单文字渲染清晰，无缺字/方框/错位/崩溃。
  - 确认开机后手柄按键（`evdev=3`）立刻响应；抽测一次游戏启动与退出返回主界面正常。

## 3. 上轮实机验收基线（FluxUI PR #91 / BaseOS PR #63，Run #541）
- **冷/重启正常样本（Reboot #2 / #3 / #4）**：
  - `uptime_ui`：`3230–3240 ms`（`uptime_start = 1200 ms`）
  - FluxUI `total`：`2037–2054 ms`（`pre_ui = 128–130 ms`、`fb0 = 69–83 ms`、`sdl = 1568–1583 ms`（`sdl_open = 1266–1286 ms` + `handoff_present = 283–300 ms`）、`dlopen = 1072–1095 ms`、`sdl_init = 102–105 ms`、`win_ctx = 81–82 ms`、`ui_shader = 2 ms (hit)`、`evdev = 0 ms`、`canvas = 0 ms`、`state = 2 ms`、`first_render = 50–54 ms`、`crossfade = 184 ms`）。
- **热页缓存对照（×3）**：`total = 510–537 ms`（`dlopen = 23 ms`、`crossfade = 184–188 ms`）。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 关键指标汇总表（`uptime_start` / `uptime_ui` / `total` / `dlopen` / `sdl_init` / `win_ctx` / `hp` / `evdev` / `canvas` / `state` / `first_render` / `crossfade` / `ui_shader`）：
  - 静置 5–10s 后三频回落：
- **2.2 字体 `mmap` 内存与渲染回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与 `maps` 字体映射确认：
  - 字体渲染与交互回归结果：
- **发现的问题 / 关键日志片段**：
