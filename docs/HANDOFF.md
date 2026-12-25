# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #93：只读 `mmap` 字体 `madvise(MADV_WILLNEED)` 顺序预读）

- **Active Owner**: `Antigravity`（执行本地 `adb` 部署与实机冷启动/缺页/内存验收后回填数据并交回 `Gemini-Web`）
- **目标版本**：
  - `FluxUI` `main` @ `c619c1bc365ad3d607221b2a1cd093ba393d4fa3`（已合入 [FluxUI PR #93](https://github.com/dengzhan007/FluxUI/pull/93)）
  - **目标 CI 产物**：`FluxUI` CI **Run #545**（`51779870004`，`https://github.com/dengzhan007/FluxUI/actions/runs/51779870004`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  - 在 PR #92 已验证的 `dlopen` 错峰调度（`dlopen` 降至 `739–757 ms`）与只读 `mmap` 字体（`RssAnon` 直降 `19.1 MB`）基础上，`crates/flux-app/src/canvas.rs` 的 `load_font_mmap_unix` 在 `FontArc::try_from_slice` 校验通过并写入 `MMAP_FONT_CACHE` 后（持锁外、仅首次映射），新增 `libc::madvise(ptr, len, libc::MADV_WILLNEED)`。
  - 在 `dlopen` 完成后的后台 `Canvas::new()` 线程内发起内核顺序异步预读，将字体页以大块顺序 DMA 填入干净文件页缓存（`RssFile`，`Private_Dirty = 0`），覆盖在 `sdl_init + win_ctx + handoff_present`（`~564 ms`）窗口内，消除 PR #92 冷启 `first_render`（`topbar`）的 `majflt = 479` 随机缺页风暴。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #92 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #545**（`51779870004`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #92 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr92.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时 & 缺页风暴消除验证（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #91 / PR #92 基线）**：
  - `dlopen`：保持 **`~735–760 ms`**（确认未回退到 PR #91 的 `1072–1095 ms`）
  - `majflt`：从 PR #92 的 `479` → 预期接近 **`0`**（或大幅下降）
  - `first_render`（`topbar`）：从 PR #92 的 `1514–1887 ms`（`1414–1787 ms`）→ 预期回落至 **`~48–60 ms`**（`~0–2 ms`）
  - `canvas` / `state` / `evdev` join 等待耗时：预期继续接近 **`0 / 0–2 / 0 ms`**
  - FluxUI `total`：对比 PR #91 基线 `2037–2054 ms` → 预期 **`~1750–1850 ms`**
  - `uptime_ui`：对比 PR #91 基线 `3230–3240 ms` → 预期 **`~2950–3050 ms`**（冲击跌破 3 秒）
  - `crossfade`：`~184 ms` 无黑帧；`ui_shader` 继续 `hit`；静置 5–10s 后 CPU/GPU/DMC 三频正常回落。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [ ] **内存核验**：采样 `/proc/$(pidof fluxui)/status`（`VmRSS`、`RssAnon`、`RssFile`）及 `smaps` 中 3 个字体映射的 `Private_Dirty`，确认 `RssAnon` 仍保持 **`~18.4 MB`**（较 PR #91 省 `~19 MB`）且字体页全部为干净 `Private_Clean` / `RssFile`。
- [ ] **基础回归**：确认 `evdev=3` 手柄响应正常、主界面中文/符号清晰无缺字/错位。

## 3. 上轮实机验收基线（PR #91 Run #541 & PR #92 Run #543）
- **PR #91（Run #541）**：`uptime_ui = 3230–3240 ms`，`total = 2037–2054 ms`，`dlopen = 1072–1095 ms`，`sdl = 1568–1583 ms`，`first_render = 50–54 ms`（`topbar = 0 ms`），`RssAnon = 37,520 kB`。
- **PR #92（Run #543）**：`dlopen = 739–757 ms`，`sdl = 1317–1345 ms`，`canvas = 0 ms`，`state = 2 ms`，`evdev = 0 ms`，`RssAnon = 18,412–18,424 kB`（`-19.1 MB`），但冷启 `majflt = 479` 导致 `topbar = 1414–1787 ms`、`first_render = 1514–1887 ms`、`total = 3231–3601 ms`、`uptime_ui = 4440–4780 ms`；热页缓存 `majflt = 0`、`topbar = 1 ms`、`total = 474–495 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 关键指标汇总表（`uptime_start` / `uptime_ui` / `total` / `dlopen` / `sdl_init` / `win_ctx` / `hp` / `evdev` / `canvas` / `state` / `first_render` (`topbar`) / `crossfade` / `ui_shader` / `majflt`）：
  - 静置 5–10s 后三频回落：
- **2.2 字体 `mmap` 内存与基础回归**：[ ] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty` 核验：
  - 渲染与 `evdev=3` 交互确认：
- **发现的问题 / 关键日志片段**：
