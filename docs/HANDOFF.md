# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #100：削减 `pre_ui` 冷盘 I/O + 延后音频/Web 启动，冲刺 `< 3.0 s`）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #560 实机部署与冷启动/音频/Web/内存/GBA 验收并回填第 4 节，现交回上游审阅；**禁止直推 `main`，未经用户明确确认禁止合并 PR**）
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
  - CI Run / 二进制 SHA256：`FluxUI` CI **Run #560**（`51883995780`，commit `422811c5b3555b3c99aa0c73ca4b996c1d9047b0`），`fluxui-pocket-ais.zip` → `/opt/fluxui/bin/fluxui`（`10,526,448` bytes，mode `0755`，SHA256 `908173a437bc09ff5be86e7917f2ddcc976d61fa77e82ead15603ada07fd6c83`）
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（已确认 `/` 为 `EXT4-fs (mmcblk1p2)`、`/data` 为 `mmcblk1p3`、`/mnt/sdcard` 为 `mmcblk1p4`；PR #99 原二进制 `f30de1c28e13fbbec64508c877cb4230bae5d451573b865020d11ea01ab60ca7` 已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr99.bak`）
  - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 核验：跨全部测试与重启未改写、无 `.tmp` 残留（`156` bytes，`Modify: 2026-12-25 15:55:48 +0000`，SHA256 `1f1e7c3b41602cc29e6c1fd38d100d9a6c682f9023e976b877e9af7fbf669041`）；`/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin` 保留且全程 `hit`（`3708` bytes，`Modify: 2026-12-25 07:40:54 +0000`，SHA256 `66de38d7b1d7d48d2e300e900844fa57fd306e97b142c8b9fdc95cf8f91e3b6c`）。
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [x] 部分达标 / [ ] FAIL
  - `total` 创历次新低（`1801–1804 ms`，比 PR #98 `1816–1821 ms` 快 `15–18 ms`，比 PR #99 `1839–1855 ms` 快 `36–51 ms`）；`audio` (`0 ms`) / `sys_web` (`1 ms`) / `gap` (`0–1 ms`) / `first_render` (`50–52 ms`, `list=6–7 ms`) / `crossfade` (`183–185 ms`) 均达标。
  - **未达标项（核心目标 `< 3.0 s`）**：常规冷重启 #2/#3 的 `uptime_ui` 为 **`3010–3020 ms`**（与 PR #98 `3010–3030 ms` 基本持平、比 PR #99 `3040–3050 ms` 快 ~30 ms，距稳定 `< 3.0 s` 仍差 ~15–20 ms；#1 因部署后首次启动 `uptime_start=1890 ms`、`baseos-boot.log` 记录 `1.56 s` 导致 `uptime_ui=3690 ms`）。`pre_ui` 从 `102–121 ms` 降至 `43–66 ms`（热缓存仍为 `41 ms`），且下沉到 `post_dlopen` 后台线程的 `init_clock_on_startup` + `PlatformCatalog::load_with_overlays` 再次与 `sdl_open` 竞争 TF 卡单队列 I/O（`dlopen` `757–781 ms`、`sdl_init` `123–140 ms`、`win_ctx` `95–97 ms`，`sdl_open` 升至 `1001–1017 ms`，较 PR #98 `+34–42 ms`；`hp` 升至 `412–424 ms`；`drop_caches=3` 下 `dlopen=808–809 ms`、`state` join 升至 `31–32 ms`）。
  - 汇总表（含 3 次冷启 + 2 次 `drop_caches=3` + 1 次热页缓存）：

| 场景 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl_open` (`dlopen`/`sdl_init`/`win_ctx`) | `hp` | `gap` | `state` | `audio` | `sys_web` | `first_render` (`list`) | `crossfade` | `majflt` | `RssAnon` |
| --- | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| Cold #1（部署后首启） | 1890 | 3690 | 1804 | 66 | 73 | 1001 (`757`/`136`/`95`) | 424 | 1 | 2 | 0 | 1 | 50 (`6`) | 183 | 483 | 18320 kB |
| Cold #2 | 1230 | 3020 | 1801 | 43 | 76 | 1017 (`768`/`140`/`97`) | 424 | 1 | 2 | 0 | 1 | 51 (`6`) | 184 | 483 | 18328 kB |
| Cold #3 | 1210 | 3010 | 1803 | 63 | 75 | 1012 (`781`/`123`/`95`) | 412 | 1 | 2 | 0 | 1 | 51 (`6`) | 183 | 483 | 18328 kB |
| `drop_caches=3` #1 | 29800 | 31640 | 1848 | 75 | 64 | 1027 (`808`/`113`/`96`) | 409 | 0 | 31 | 0 | 1 | 52 (`7`) | 185 | 506 | 18300 kB |
| `drop_caches=3` #2 | 37060 | 38860 | 1812 | 56 | 63 | 1024 (`809`/`109`/`94`) | 397 | 0 | 32 | 0 | 1 | 52 (`7`) | 185 | 505 | 18312 kB |
| Warm Cache #1 | 42980 | 43450 | 469 | 41 | 63 | 101 (`23`/`68`/`7`) | 35 | 1 | 0 | 0 | 0 | 45 (`7`) | 181 | 0 | 18296 kB |

  - `baseos-boot.log` 末尾 3 次冷启记录：
    - Cold #1：`1.56 unified FluxUI direct-boot from /opt/fluxui` / `1.59 Startup: 1.06 s before Linux, 1.59 s Linux to menu, 2.66 s total (FluxUI)`
    - Cold #2：`0.89 unified FluxUI direct-boot from /opt/fluxui` / `0.92 Startup: 1.06 s before Linux, 0.92 s Linux to menu, 1.98 s total (FluxUI)`
    - Cold #3：`0.87 unified FluxUI direct-boot from /opt/fluxui` / `0.90 Startup: 1.06 s before Linux, 0.90 s Linux to menu, 1.96 s total (FluxUI)`
  - 静置 5–10s 后三频回落：[x] 正常（启动期 `cpu_pre=performance@2016MHz cpu_post=performance@2016MHz`；静置 10s 后回落至 `cpu=schedutil@816000–1008000`、`gpu=simple_ondemand@300000000`、`dmc=dmc_ondemand@324000000`；注：`policy0` 可用档位最低为 `408000`，静置 10s 时 `schedutil` 停在 `816–1008 MHz`、`gpu`/`dmc` 已回落最低档）
- **2.2 音频/Web 延后初始化、内存与基础回归**：[x] PASS / [ ] FAIL
  - Web UI / 音频 / 时钟核验：
    - Web UI：设备存在 `/data/wifi-disabled`，无 `wlan0` 接口；通过 `adb forward tcp:8080 tcp:8080` 验证 `:8080` 正常监听（`/proc/net/tcp` `00000000:1F90`），`GET http://127.0.0.1:8080/` → `200`（`216,031` bytes），`GET /api/status` → `200`（`game_count: 27, platform_count: 46, port: 8080`）。
    - `FLUXUI_TEST_HOOK=1` 下 `GET /api/debug/screenshot` → `200`（`428,848` bytes，home 截图；导航后 `434,815` / `412,966` / `428,160` bytes）；`POST /api/debug/input`（`{"action":"down"}` / `"right"` / `"left"` / `"up"` / `"a"`）均返回 `200 {"ok":true,"queued":1}`。
    - 音频：`user.toml` 当前 `bgm_enabled = false, bgm_volume = 0`，因此静止待机时 ALSA PCM 为 `closed`；发送导航输入触发 UI 音效后，`fd 29 -> /dev/snd/pcmC0D0p` 立即打开且 `/proc/asound/card0/pcm0p/sub0/status` 显示 `state: RUNNING`（`hw_ptr` 由 `23664` 持续推进至 `41272`，进入 GBA 后推进至 `585656`），证明延后音频初始化正常。
    - 时钟：系统时间 `Sat Dec 26 02:39:19 UTC 2026`，主界面右上角同步显示 `02:40`；离线环境下 `SNTP startup sync skipped/offline` 按预期不阻塞启动。
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
    - Cold #1：`VmRSS = 76,952 kB`，`RssAnon = 18,320 kB`，`RssFile = 58,632 kB`，`RssShmem = 0 kB`。
    - Cold #2：`VmRSS = 77,012 kB`，`RssAnon = 18,328 kB`，`RssFile = 58,684 kB`。
    - Cold #3：`VmRSS = 76,968 kB`，`RssAnon = 18,328 kB`，`RssFile = 58,640 kB`。
    - `smaps` 字体映射核验（Cold #1）：`NotoSansCJKsc-Regular.otf`、`NotoEmoji-Regular.ttf`、`NotoSansSymbols2-Regular.ttf` 三者均 **`Private_Dirty: 0 kB`**。
  - 渲染与 `evdev=3` / GBA 交互确认（含 `.srm` 与 `.resume.state` 还原）：
    - 全部启动均输出 `FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`、`fallbacks=2`；截图目视确认中文/标签栏/卡片/按键提示渲染锐利正常。
    - GBA 回归：测试前已备份 `/mnt/sdcard/Roms/GBA/*.srm`、`/mnt/sdcard/Saves/gba/N*` 及 `user.toml` / `play_stats.toml` 至 `/tmp/gba_bak/`；启动 `N 逆转裁判3[简] CGP小组.gba`（`mgba_libretro.so`）成功 `loaded SRAM (32768 bytes)`、`direct libretro load ok ... in 265ms (cpu=performance Some(2016)MHz, async=true)`、`auto-loaded resume.state (528448 bytes) in 3ms (prewarmed)`、`Lazy GhostPass/GlowPass/GameShader/OverlayShader` 正常编译，运行期 DVFS 切换至 `cpu=schedutil@1416000 gpu=simple_ondemand@600000000 dmc=dmc_ondemand@528000000`；`SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)` 并刷写 `.srm`。
    - 还原核验：已全部还原并逐一校验 SHA256 与测试前完全一致（`N 逆转裁判3[简] CGP小组.srm`: `2d864c0b...`、`N 逆转裁判3[简] CGP小组.resume.state`: `30dd46e5...`、`N 逆转裁判3[简] CGP小组.resume.state.png`: `c2e39825...` 及其他 4 个 `.srm`）；已清理 `/tmp/gba_bak`、移除 `adb forward tcp:8080`、重启不带 `FLUXUI_TEST_HOOK` 的常态 FluxUI（`PID=3497`）。
- **发现的问题 / 关键日志片段**：
  1. **延后 `audio` / `sys_web` 收益完全兑现（`~17–18 ms` 净落袋），但 `pre_ui` 下沉仍触发 TF 卡单队列 I/O 争抢**：
     - 对比 PR #98，`pre_ui` 确实从 `102–115 ms` 降至 `43–66 ms`（冷）/`41 ms`（热），但 `state_handle` 多承担了 `init_clock_on_startup` + `PlatformCatalog::load_with_overlays` 后，与 `sdl_open` 竞争 TF 卡（`dlopen` `736–742 -> 757–781 ms`、`sdl_init` `99 -> 123–140 ms`、`win_ctx` `80 -> 95–97 ms`，`drop_caches=3` 下 `dlopen` `808–809 ms`、`state` join `31–32 ms`），抵消了大部分 `pre_ui` 下沉收益；因此 `total` 只净降 `15–18 ms`（基本等同 `audio` + `sys_web` 的实省量），`uptime_ui` 为 `3010–3020 ms`（距 `< 3.0 s` 仅差 `10–20 ms`）。
     - **后续建议**：若要稳定突破 `< 3.0 s`，方向应聚焦于**继续减少实际读盘/同步初始化量**而非挪动并行位置——例如：(a) 排查为何热缓存 `pre_ui` 仍占 `41 ms`（`main()` 到 `start_run_ui()` 之间的耗时）；(b) 将 `PlatformCatalog::load_with_overlays` 中非首屏必需的平台扫描或 overlay 枚举延后到首帧后（或做最小化缓存）；(c) 或将 `init_clock_on_startup` 与 `PlatformCatalog` 错峰至 `first_render` 之后（先用上次缓存/最小平台清单渲染首帧）。
  2. **Cold #2 原始日志**：
     ```text
     FluxUI boot_timing: uptime_start=1230ms uptime_ui=3020ms total=1801ms (pre_ui=43ms fb0=76ms sdl=1442ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1017ms (dlopen=768ms sdl_init=140ms win_ctx=97ms gles_dlopen=0ms ui_shader=3ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=424ms first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=6ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=5ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  3. **Cold #3 原始日志**：
     ```text
     FluxUI boot_timing: uptime_start=1210ms uptime_ui=3010ms total=1803ms (pre_ui=63ms fb0=75ms sdl=1425ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=183ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1012ms (dlopen=781ms sdl_init=123ms win_ctx=95ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=412ms first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=6ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=5ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **其他观察**：截图右上角电量图标显示 `0%`（USB 供电测试态既有读数）；`POST /api/debug/input` 仅作用于主 UI 循环，direct libretro 游戏内通过 `SIGTERM` 退出可正常触发 `auto-saved resume.state`。
