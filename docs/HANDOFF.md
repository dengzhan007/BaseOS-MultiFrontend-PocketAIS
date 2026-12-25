# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #96：首屏高频字形按需预热 `~4.5 MB` + `crossfade` 后后台补读剩余字体）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #552 部署与实机冷启动/内存/渲染/GBA 验收并回填本文件；**未确认前禁止合并 PR**）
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
- [x] **完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [x] **关键指标对比（对比 PR #95 基线）**：
  - `sdl_open`：保持 **`~974–999 ms`**（`win_ctx ~91–99 ms`、`sdl_init ~120–127 ms`、`ui_shader ~4–7 ms (hit)`、`state ~2 ms`）
  - `handoff_present`：PR #95 `522–545 ms` → 预期显著回落至 **`~330–400 ms`**（收回 `~140–200 ms`！）
  - `canvas` join：确认仍保持 **`0 ms`**（或 `< 20 ms`）
  - `first_render`（重点观察 `topbar`、`list`、`stage`、`text`）：确认主界面游戏标题中的非常用汉字是否引发额外缺页，以及整体是否仍保持在 **`~50–80 ms`**
  - FluxUI `total`：PR #95 `1946–1964 ms` → 目标压至 **`~1750–1830 ms`**
  - `uptime_ui`：PR #95 `3180 ms` → 目标冲刺 **`< 3.0 s`（`~2920–3000 ms`）**
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后（后台字体补读结束后）CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 字体 `mmap` 内存、后台补读与基础回归（必测）
- [x] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [x] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件。

## 3. 上轮实机验收基线（PR #95 Run #549）
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`（`dlopen = 741–767 ms`、`sdl_init = 120–127 ms`、`win_ctx = 91–99 ms`、`ui_shader = 4–7 ms (hit)`），`hp = 522–545 ms`（热缓存 `52 ms` / `drop_caches=3` `525 ms`），`canvas = 0 ms`，`state = 2 ms`，`first_render = 51 ms (topbar = 1 ms)`，`majflt = 431`，`RssAnon = 18,352–18,372 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：`FluxUI` CI Run #552（`51790748463`，commit `ba398eec52644b4790c9ead286631225c1187f1a`），`/opt/fluxui/bin/fluxui`（`10,526,448` bytes，SHA256: `26c8c3a9a6a800f87b5e7489b92d302d09921d44a74c130a4f7721236fc70279`）；保留 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3,708` bytes，所有冷/热测试均 `hit`）。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（旧版 PR #95 已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr95.bak`，`10,526,448` bytes，SHA256: `e44cf95378fa4805d8c6123b50807bffafb689113cf4a24e53fcc2791e6e9b48`；实机确认 `/` 为 TF 卡 `/dev/mmcblk1p2`、`/data` 为 `/dev/mmcblk1p3`、`/mnt/sdcard` 为 `/dev/mmcblk1p4`，`/dev/mmcblk0` 仅 `mmcblk0p3` 以 `ro` 挂载于 `/run/emmc-boot`，零写入。）
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [x] 部分达标 / [ ] FAIL
  - 结论速览：`handoff_present` **显著回落**（冷启 `522–545 ms` → **`378–398 ms`**，收回 **`124–167 ms`**；`drop_caches=3` `525 ms` → **`394–411 ms`**，**`total = 1860–1873 ms`**），`topbar` 保持 `0–1 ms`，`canvas = 0 ms`，`state = 2 ms`；**但真冷启动 3/3 次均在 `first_render -> list` 发生 `1383–1406 ms` 回退**（`total = 3213–3642 ms`、`uptime_ui = 4410–5690 ms`、`majflt = 482` vs PR #95 的 `431`），`< 3.0 s` 暂未达成。
  - 汇总表（单位 `ms`，除 `majflt`）：

    | 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `sdl_open` | `dlopen` | `sdl_init` | `win_ctx` | `ui_shader` | `hp` | `canvas` | `state` | `first_render` (`topbar`/`list`/`stage`/`text`) | `crossfade` | `majflt` |
    | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | --- | ---: | ---: |
    | PR #95 基线（#2/#3） | ~1240 | 3180 | 1946–1964 | 116 | 67 | 1504–1521 | 974–999 | 741–767 | 120–127 | 91–99 | 4–7 (hit) | 522–545 | 0 | 2 | 51 (`1`/`7`/`0`/`0`) | 184 | 431 |
    | PR #96 冷启 #1（PID 229） | 2050 | 5690 | 3642 | 596 | 66 | 1347 | 968 | 742 | 123 | 93 | 3 (hit) | **378** | 0 | 2 | **1426** (`0`/`1383`/`0`/`0`) | 183 | 482 |
    | PR #96 冷启 #2（PID 235） | 1220 | 4430 | 3213 | 117 | 66 | 1387 | 989 | 762 | 122 | 94 | 3 (hit) | **398** | 0 | 2 | **1432** (`0`/`1389`/`0`/`0`) | 186 | 482 |
    | PR #96 冷启 #3（PID 232） | 1200 | 4410 | 3219 | 108 | 79 | 1372 | 985 | 762 | 123 | 89 | 4 (hit) | **387** | 0 | 2 | **1451** (`1`/`1406`/`0`/`0`) | 184 | 482 |
    | PR #96 `drop_caches=3` #1（PID 1253） | 52880 | 54730 | **1860** | 93 | 64 | 1423 | 1029 | 810 | 109 | 99 | 4 (hit) | **394** | 0 | 2 | 72 (`1`/`28`/`0`/`0`) | 184 | 504 |
    | PR #96 `drop_caches=3` #2（PID 1733） | 80650 | 82520 | **1873** | 106 | 63 | 1424 | 1013 | 803 | 102 | 96 | 3 (hit) | **411** | 0 | 2 | 72 (`0`/`28`/`0`/`0`) | 185 | 504 |
    | PR #96 热页缓存（PID 879） | 32760 | 33260 | **501** | 42 | 64 | 147 | 112 | 23 | 62 | 6 | 0 (hit) | **34** | 0 | 0 | 47 (`0`/`7`/`0`/`0`) | 183 | 0 |

    > 注：`baseos-boot.log` 记录 3 次冷启 `Startup:` 为：#1 `1.06 s + 1.75 s = 2.81 s`、#2 `1.06 s + 0.91 s = 1.96 s`、#3 `1.06 s + 0.90 s = 1.96 s`（该行计时点在 FluxUI 启动交接前）。#1 为替换二进制后的首次启动，故 `pre_ui = 596 ms` 偏高，#2/#3 已恢复 `108–117 ms`。`evdev` 探测耗时冷启及 `drop_caches=3` 均为 `0 ms`（热页缓存重启为 `17 ms`）。
  - 静置 5–10s 后三频回落：[x] 正常 / [ ] 异常
    - `uptime ~12–24 s`（后台补读后）：CPU `schedutil @ 408–816 MHz`、DMC `dmc_ondemand @ 324 MHz`、GPU `simple_ondemand @ 300 MHz`；继续静置进入空闲态后进一步回落至三频 `powersave`（CPU `408 MHz` / DMC `324 MHz` / GPU `300 MHz`）。
- **2.2 字体 `mmap` 内存与基础回归**：[x] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
    - 冷启 #1–#3：`VmSize = 1,144,828 kB`、`VmRSS = 77,176–77,220 kB`、**`RssAnon = 18,384–18,392 kB`**、`RssFile = 58,784–58,836 kB`、`RssShmem = 0 kB`、`Threads = 16`。
    - `drop_caches=3` #1：`VmRSS = 77,176 kB`、`RssAnon = 18,384 kB`、`RssFile = 58,792 kB`。
    - 热页缓存：`VmRSS = 77,560 kB`、`RssAnon = 18,380 kB`、`RssFile = 59,180 kB`。
    - 3 个字体映射（冷启 #2/#3 稳定值，均 **`Private_Dirty = 0 kB`**）：
      - `NotoSansCJKsc-Regular.otf`（`Size=16056 kB`）：`Rss=4168 kB`, `Private_Clean=4168 kB`, **`Private_Dirty=0 kB`**（热页缓存 `4472 kB`）
      - `NotoEmoji-Regular.ttf`（`Size=1940 kB`）：`Rss=152–196 kB`, **`Private_Dirty=0 kB`**（热页缓存 `200 kB`）
      - `NotoSansSymbols2-Regular.ttf`（`Size=1208 kB`）：`Rss=116–124 kB`, **`Private_Dirty=0 kB`**（热页缓存 `128 kB`）
    - 注：后台补读使用 `POSIX_FADV_SEQUENTIAL` + `file.read()` 将文件载入内核 page cache（未触发本进程 PTE 映射），因此 `smaps` 的字体 `Rss` 仅反映本进程已触达的 `~4.4–4.5 MB` 页，`RssAnon` 未增加。
  - 渲染与 `evdev=3` / GBA 交互确认：
    - `evdev=3` 就绪：`FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`。
    - 主界面 `cover-gallery` 抓帧目视复核（临时 `FLUXUI_TEST_HOOK=1` + `adb forward tcp:18080 tcp:8080` 获取 `GET /api/debug/screenshot`，`429,189 B` PNG，已删除临时截图）：顶栏（`Flux 全部 最近 收藏 掌机 卡带 光盘 街机 移植`、`90% 13:29`）、平台与游戏卡片标题（`Game Boy Advance`、`1 / 5 · GBA`、`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`、`釉色最`）、规格与统计栏、底栏按键提示全部清晰锐利，零缺字/方框/错位。
    - GBA 进退验证（*N 逆转裁判3[简] CGP小组*）：经 `POST /api/debug/input` `{"action":"confirm"}` 启动正常（`loaded SRAM (131072 bytes)`、`direct libretro load ok ... in 272ms`、`prewarm_ms=10ms`、`auto_load_ms=Some(3)ms`、`dim_ms=210ms`、`auto-loaded resume.state (528448 bytes) in 3ms (prewarmed)`、`GhostPass=73ms` / `GlowPass=98ms` / `GameShader=265ms` / `OverlayShader=39ms`；游戏态 DVFS 升至 CPU `schedutil @ 1416 MHz` / DMC `dmc_ondemand @ 798 MHz` / GPU `simple_ondemand @ 600 MHz`）；经 `SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)`；随后已完整还原原始 `.resume.state`/`.resume.state.png`/`.srm` 与 `cloud_sync.toml`/`play_stats.toml`/`user.toml`，清理 `/tmp` 与端口转发并重启常态 FluxUI（PID `3939`）。
- **发现的问题 / 关键日志片段**：
  1. **【核心结论 #1：按需预热确实收回了 `handoff_present` 的 `124–167 ms`】**：
     - 真冷启 `hp`：`522–545 ms`（PR #95）→ **`378–398 ms`**（PR #96，**`-124–167 ms`** ✅）。
     - `drop_caches=3`：`hp` `525 ms` → **`394–411 ms`**，FluxUI `total` `1987 ms` → **`1860–1873 ms`**（**`-114–127 ms`** ✅）。
     - 热页缓存：`hp` `52 ms` → **`34 ms`**，`total` `549 ms` → **`501 ms`**（**`-48 ms`** ✅）。
  2. **【核心阻塞 #2：真冷启 `list = 1383–1406 ms` 复现（3/3 次），根因为 `BOOT_CHROME_EXTRA` 未覆盖首屏游戏标题汉字】**：
     - 核对 PR #96 diff 与主界面截图：`BOOT_CHROME_EXTRA` 覆盖了顶栏与固定标签（故 `topbar = 0–1 ms`），但 `cover-gallery` 首屏 `GameList` 可见游戏名中的约 20 个汉字（`逆转裁判简小组宝可梦水银致年后的你釉色最` 等）**均不在 `BOOT_CHROME_EXTRA` 内**。
     - 对照实验直接定性：
       - **热页缓存**：`list = 7 ms`（`majflt = 0`）
       - **`drop_caches=3`（系统空闲 `uptime = 52–80 s`）**：`list = 28 ms`（`+21 ms`，虽 `majflt = 504`）
       - **真冷启 #1–#3（`uptime ≈ 2.8–4.2 s`）**：`list = 1383–1406 ms`（**`majflt = 482`**，较 PR #95 的 `431` 增 **`+51`**）——与 PR #93（`madvise`）当年 `topbar` 卡 **`+1.35 s`** 如出一辙。结合 `dmesg`，真冷启 `t = 2.76–3.87 s` 正处于 `dwc3` USB reset/枚举（`2.763–2.871 s`）、`mali` 初始化（`3.426 s`）、`smbd` 启动与 `/dev/mmcblk0p4` 挂载（`3.874 s`）窗口，把空闲下仅 `21 ms` 的未预热字形随机缺页放大成 **`~1.38–1.41 s`** 阻塞。
     - **给 PR #97 的精准建议**：`AppState::new()` 在 `dlopen` 完成后仅 ~`120 ms` 即返回，完全可以在 `handoff_present` 并发窗口里，把**首屏实际要绘制的可见元素文本（含当前选中平台名 + `cover-gallery` 可见行游戏标题 + `BOOT_CHROME_EXTRA`）**一并喂给 `prewarm_boot_glyphs()`（额外只触达几十个汉字的少量字体页，仍远低于 `19.2 MB`），即可同时保住 **`hp ~380–400 ms`** 且消除 **`list = 1383–1406 ms`** 缺页毛刺，将 `total` 稳压在 **`~1800–1850 ms`**、`uptime_ui` 压进 **`~3.00–3.05 s`**。
  3. **【关键日志片段 · PR #96 冷启 #3（PID 232）】**：
     ```text
     FluxUI boot_timing: uptime_start=1200ms uptime_ui=4410ms total=3219ms (pre_ui=108ms fb0=79ms sdl=1372ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=1451ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=985ms (dlopen=762ms sdl_init=123ms win_ctx=89ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=387ms first_render=1451ms (theme=cover-gallery mode=decl bg=31ms topbar=1ms list=1406ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段 · PR #96 `drop_caches=3` #1（PID 1253）】**：
     ```text
     FluxUI boot_timing: uptime_start=52880ms uptime_ui=54730ms total=1860ms (pre_ui=93ms fb0=64ms sdl=1423ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=72ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1029ms (dlopen=810ms sdl_init=109ms win_ctx=99ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=394ms first_render=71ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=28ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【关键日志片段 · PR #96 热页缓存（PID 879）】**：
     ```text
     FluxUI boot_timing: uptime_start=32760ms uptime_ui=33260ms total=501ms (pre_ui=42ms fb0=64ms sdl=147ms canvas=0ms state=0ms assets=0ms audio=12ms sys_web=2ms first_render=47ms crossfade=183ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=112ms (dlopen=23ms sdl_init=62ms win_ctx=6ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=17ms gles=3) handoff_present=34ms first_render=46ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=2ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  6. **【关键 `dmesg` 片段（冷启 #3 真冷启动期并发事件）】**：
     ```text
     [    2.646468] baseos: usb adb (ewdbd) bound to fe500000.usb
     [    2.762991] dwc3 fe500000.usb: device reset
     [    2.859381] android_work: sent uevent USB_STATE=CONNECTED
     [    2.871123] android_work: sent uevent USB_STATE=CONFIGURED
     [    3.425991] mali ff320000.gpu: Clearing BASE_MEM_UNCACHED_GPU flag to avoid MMA violation
     [    3.874023] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)
     ```
