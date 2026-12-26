# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #101：异步 Boot DVFS + `/dev/fb0` `mmap` 快速抓帧，冲刺 `< 3.0 s`）

- **Active Owner**: `Antigravity`（请完成 Run #562 真机部署与冷启动/跨帧淡入/DVFS/内存/GBA 验收并回填第 4 节，完成后改回 `Gemini-Web` 并推送到本分支；**禁止直推 `main`，未经用户明确确认禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `1d9f914879c97cd8c557a4d60ded58dd83474ddb`（已合入 [FluxUI PR #101](https://github.com/dengzhan007/FluxUI/pull/101)）
  - **目标 CI 产物**：`FluxUI` CI **Run #562**（`51887869376`，`https://github.com/dengzhan007/FluxUI/actions/runs/51887869376`）中的 `Build Pocket AIS (aarch64)` 产物（`fluxui-pocket-ais.zip`）
- **核心改动摘要**：
  - 基于 PR #100（Run #560）实机结论（`total = 1801–1804 ms` 创历次新低、`uptime_ui = 3010–3020 ms` 距 `< 3.0 s` 仅差 `10–20 ms`，但即便热缓存下 `pre_ui` 仍固定占 `41 ms`、`fb0` 仍固定占 `63 ms`），PR #101 直接消除这两处**零 TF 卡 I/O 争抢**的纯 sysfs / 显存同步阻塞：
    1. **异步 `PerfContext::Boot` 三频升频**（`crates/flux-app/src/main.rs`）：将 `apply_perf_profile_for_context(..., PerfContext::Boot)`（同步写 CPU + GPU + DMC sysfs 约 `40–65 ms`）移至 `"boot-dvfs"` 后台线程执行，使 `ui::run_ui()` 立即启动（由 `hwctrl::LAST_APPLIED_STATE` 互斥锁保证与后续 `Menu` 降频串行）。
    2. **`/dev/fb0` 只读 `mmap` + 小端原生 `XRGB8888` 快速路径**（`crates/flux-app/src/ui/boot_fx.rs`）：跳过慢速内核 `fb_read` 与 3 MB 中间 `Vec<u8>` 缓冲，改用 `libc::mmap(..., PROT_READ, MAP_SHARED, ...)` 直接交由 `decode_fb0_xrgb8888_bytes`；在同分辨率标准 stride 下用 `copy_nonoverlapping` + `| 0xFF00_0000` 批量拷贝置 Alpha（失败自动回退 `read_exact`）。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份当前 PR #100 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #562**（`51887869376`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #100 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr100.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）与字形缓存 `/mnt/sdcard/.fluxui/boot_glyphs.txt`（`156` bytes）。

## 2. 核心验收清单

### 2.1 `< 3.0 s` 真冷启动实测（必测 · 核心目标）
- [ ] **完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [ ] **关键指标对比（对比 PR #100 最佳基线）**：
  - `pre_ui`：确认从 PR #100 的 `43–66 ms`（热缓存 `41 ms`）降至 **`~0–5 ms`**
  - `fb0`：确认从 PR #100 的 `73–76 ms`（热缓存 `63 ms`）显著下降（记录冷/热实测耗时），并确认启动画面 `crossfade` 过渡色彩正常、无花屏/黑帧
  - `dlopen` / `sdl_open` / `hp`：确认无新增 TF 卡争抢（观察异步 Boot DVFS 对 `dlopen` / `sdl_init` 是否有额外影响）
  - `cpu_pre` / `cpu_post`：确认后台 `"boot-dvfs"` 在 `first_render` 前已完成升频（仍为 `performance@2016MHz`），且静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态
  - `audio` / `sys_web` / `gap` / `first_render`（`list`） / `crossfade`：维持 `0 ms` / `1 ms` / `0–1 ms` / `~50–52 ms (list=6–7 ms)` / `~183–185 ms`
  - FluxUI `total`：目标压降至 **`~1705–1745 ms`**（对比 PR #100 `1801–1804 ms`）
  - **`uptime_ui`**：目标正式稳定跌破 **`< 3.0 s`（`~2.91–2.96 s`）**

### 2.2 音频/Web/内存与基础回归（必测）
- [ ] **延后初始化与交互核验**：确认进入主界面后 UI 音效（ALSA `pcmC0D0p`）、系统时钟、Web 管理后台（`:8080`）及临时 `FLUXUI_TEST_HOOK=1` 下 `GET /api/debug/screenshot`、`POST /api/debug/input` 均正常响应。
- [ ] **内存与字形缓存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`；确认 `/mnt/sdcard/.fluxui/boot_glyphs.txt`（`156 B`）跨重启未被重复写盘且无 `.tmp` 残留。
- [ ] **基础回归**：确认 `evdev=3`、主界面文字渲染正常；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后**一并还原 `/mnt/sdcard/Saves/gba/N*`、`/mnt/sdcard/Roms/GBA/*.srm` 及配置文件并校验 SHA256**，清理 `/tmp` 临时文件与 `adb forward`，重启常态 FluxUI。

## 3. 历史实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`gap ≈ 0 ms`，`first_render = 51 ms (list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #97（Run #554）**：`uptime_ui = 3130–3150 ms`（#2/#3），`total = 1919–1958 ms`，`sdl_open = 969–989 ms`，`hp = 339–365 ms`，`gap = 152–162 ms`，`first_render = 51–54 ms (list = 7 ms)`，`majflt = 485`。
- **PR #98（Run #556）**：`uptime_ui = 3010–3030 ms`（#1–#3），`total = 1816–1821 ms`，`pre_ui = 102–115 ms`，`sdl_open = 967–975 ms (dlopen = 736–742 ms)`，`hp = 407–410 ms`，`gap = 0–1 ms`，`first_render = 50–52 ms (list = 7 ms)`，`majflt = 485`，`RssAnon = 18,396 kB`，`Private_Dirty = 0 kB`。
- **PR #99（Run #558）**：`uptime_ui = 3040–3050 ms`（#2/#3），`total = 1839–1855 ms`，`pre_ui = 117–121 ms`，`sdl_open = 1041–1062 ms (dlopen = 850–865 ms)`，`hp = 348–350 ms`，`gap = 0–1 ms`，`first_render = 51–53 ms (list = 7 ms)`，`majflt = 483`，`RssAnon = 18,308 kB`，`Private_Dirty = 0 kB`。
- **PR #100（Run #560，当前最快 `total` 基线）**：`uptime_ui = 3010–3020 ms`（#2/#3），`total = 1801–1804 ms`，`pre_ui = 43–66 ms`（热 `41 ms`），`fb0 = 73–76 ms`（热 `63 ms`），`sdl_open = 1001–1017 ms (dlopen = 757–781 ms)`，`hp = 412–424 ms`，`gap = 0–1 ms`，`audio = 0 ms`，`sys_web = 1 ms`，`first_render = 50–51 ms (list = 6 ms)`，`crossfade = 183–184 ms`，`majflt = 483`，`RssAnon = 18,320–18,328 kB`，`Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
  - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 与 `ui_shader_v1.bin` 核验：
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [ ] 部分达标 / [ ] FAIL
  - 汇总表（含 3 次冷启 + 2 次 `drop_caches=3` + 1 次热页缓存）：
  - `baseos-boot.log` 末尾 3 次冷启记录：
  - 静置 5–10s 后三频回落：
- **2.2 音频/Web/内存与基础回归**：[ ] PASS / [ ] FAIL
  - Web UI / 音频 / 时钟核验：
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
  - 渲染与 `evdev=3` / GBA 交互确认（含 `.srm` 与 `.resume.state` SHA256 还原）：
- **发现的问题 / 关键日志片段**：
