# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #95：两段式错峰——推迟 `Canvas` 字体预读至 `handoff_present` 窗口）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #549 部署与实机冷启动/内存/渲染/GBA 验收并回填本文件；**未确认前禁止合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `15ee06635be77dc312b1aeb51a0458518d9daa5b`（已合入 [FluxUI PR #95](https://github.com/dengzhan007/FluxUI/pull/95)）
  - **目标 CI 产物**：`FluxUI` CI **Run #549**（`51786821902`，`https://github.com/dengzhan007/FluxUI/actions/runs/51786821902`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  - 基于 PR #94 实机定位（`dlopen` 结束后立即并发 `19.2 MB` 顺序字体预读，与主线程 `win_ctx`、`ui_shader`、`state` 争抢 TF 卡队列导致 `win_ctx` 涨 `+110 ms`、`ui_shader` 涨 `+10–20 ms`、`state` 涨 `+4–30 ms`），`crates/flux-app/src/ui/mod.rs` 的 `run_ui` 改为两段式错峰调度：
    1. `boot_handoff.is_some()` 时，`dlopen` 结束后仅先启动 `AppState::new()`，与 `sdl_init + win_ctx + ui_shader`（`~255 ms`）并行且无 `19.2 MB` 字体 I/O 争抢；
    2. `SdlVideo::open_with_post_dlopen_hook` 返回、主线程即将进入无磁盘 I/O 的 KMSDRM `handoff_present`（`~335–355 ms`）窗口前，再启动 `Canvas::new()` 顺序预读（`~340 ms`），实现 1:1 错峰重叠，同时保留 `mmap` 的 `-19.1 MB` `RssAnon`（`Private_Dirty = 0 kB`）与 `topbar = 1 ms`。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #94 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #549**（`51786821902`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #94 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr94.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时 & `< 3.0 s` 冲刺验证（必测 · 核心目标）
- [x] **完整冷/重启 3 次**（外加 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [x] **关键指标对比（对比 PR #94 基线）**：
  - `dlopen`：保持 **`~750–775 ms`**
  - `win_ctx`：PR #94 `199–205 ms` → 目标回落至 **`~90–105 ms`**（收回 `~100–110 ms`！）
  - `ui_shader`：PR #94 `7–25 ms` → 目标回落至 **`~3–7 ms`**（`hit`）
  - `state` join：PR #94 `4–30 ms` → 目标回落至 **`~0–3 ms`**
  - `canvas` join：确认 `handoff_present`（`~340 ms`）基本吃满预读（目标 **`~0–25 ms`**）
  - `first_render`（`topbar`）：保持 **`~51–53 ms`（`topbar = 1 ms`）**，`majflt` 保持 **`~430`**
  - FluxUI `total`：PR #94 `1955–1973 ms` → 目标压至 **`~1780–1860 ms`**
  - `uptime_ui`：PR #94 `3120–3160 ms` → 目标冲刺 **`< 3.0 s`（`~2940–3020 ms`）**
  - `crossfade`：`~184–187 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [x] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [x] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；GBA 启动/退出自动存档正常。

## 3. 上轮实机验收基线（PR #94 Run #547）
- **PR #94（Run #547）**：`uptime_ui = 3120–3160 ms`（#2/#3），`total = 1955–1973 ms`，`dlopen = 754–772 ms`，`sdl_init = 161–171 ms`，`win_ctx = 199–205 ms`，`ui_shader = 7–25 ms (hit)`，`hp = 335–355 ms`，`canvas = 0 ms`，`state = 4–30 ms`，`first_render = 51–53 ms (topbar = 1 ms)`，`majflt = 430–431`，`RssAnon = 18,360–18,376 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：`FluxUI` CI Run #549（`51786821902`，commit `15ee06635be77dc312b1aeb51a0458518d9daa5b`），`/opt/fluxui/bin/fluxui`（`10,526,448` bytes，SHA256: `e44cf95378fa4805d8c6123b50807bffafb689113cf4a24e53fcc2791e6e9b48`）；保留 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3,708` bytes，冷/热均 `hit`）。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（旧版 PR #94 已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr94.bak`，`10,526,448` bytes，SHA256: `85a7310025017b6eb88a2f0b7cfbb0ceb121ed63b022ae57efb35c52cceeb457`；`/` 为 `/dev/mmcblk1p2`、`/mnt/sdcard` 为 `/dev/mmcblk1p4`，`/run/emmc-boot`（`/dev/mmcblk0p3`）全程 `ro` 挂载，零写入 `/dev/mmcblk0`）。
- **2.1 冷启动 3 次实测明细**：[x] 部分达标（`sdl_open` 阶段目标全部超额达成：`win_ctx=91–99ms`、`ui_shader=4–7ms(hit)`、`state=2ms`、`sdl_init=120–127ms`、`canvas=0ms`、`first_render=51ms (topbar=1ms)`、`majflt=431`；但 `handoff_present` 从 `335–355ms` 上涨至 **`522–545ms`**，几乎 1:1 抵消收益，`total` 仍为 `1946–1964ms`、`uptime_ui=3180ms`，未破 `< 3.0s`，详见下方根因定位）
  - 汇总表（单位均为 `ms`，除 `majflt`）：

| 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `sdl_open` | `dlopen` | `sdl_init` | `win_ctx` | `ui_shader` | `hp` | `evdev` | `canvas` | `state` | `first_render` (`topbar`) | `crossfade` | `majflt` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| PR #94 冷启 #1（PID 230） | `1880` | `3830` | `1955` | `114` | `67` | `1496` | `1161` | `754` | `171` | `202` | `25 (hit)` | `335` | `0` | `0` | `21` | `51 (1)` | `184` | `430` |
| PR #94 冷启 #2（PID 236） | `1210` | `3160` | `1965` | `107` | `66` | `1528` | `1181` | `772` | `171` | `205` | `25 (hit)` | `347` | `0` | `0` | `4` | `53 (1)` | `184` | `431` |
| PR #94 冷启 #3（PID 233） | `1160` | `3120` | `1973` | `119` | `68` | `1497` | `1142` | `763` | `161` | `199` | `7 (hit)` | `355` | `0` | `0` | `30` | `51 (1)` | `187` | `430` |
| PR #94 `drop_caches=3`（PID 1790） | `98390` | `100350` | `1963` | `85` | `64` | `1508` | `1169` | `797` | `138` | `212` | `15 (hit)` | `339` | `0` | `0` | `47` | `52 (1)` | `186` | `452` |
| **PR #95 冷启 #1（PID 231）*** | `2080` | `4500` | `2433` | `587` | `66` | `1521` | **`999`** | `767` | **`120`** | **`99`** | **`5 (hit)`** | **`522`** | `0` | `0` | **`2`** | **`51 (1)`** | `184` | **`431`** |
| **PR #95 冷启 #2（PID 232）** | `1220` | `3180` | `1964` | `117` | `67` | `1521` | **`975`** | `748` | **`121`** | **`94`** | **`4 (hit)`** | **`545`** | `0` | `0` | **`2`** | **`51 (1)`** | `184` | **`431`** |
| **PR #95 冷启 #3（PID 230）** | `1240` | `3180` | **`1946`** | `116` | `67` | `1504` | **`974`** | `741` | **`127`** | **`91`** | **`7 (hit)`** | **`529`** | `0` | `0` | **`2`** | **`51 (1)`** | `184` | **`431`** |
| PR #95 `drop_caches=3`（PID 1062） | `34450` | `36430` | `1987` | `102` | `63` | `1542` | **`1016`** | `807` | **`100`** | **`94`** | **`7 (hit)`** | **`525`** | `0` | `0` | `23` | `51 (1)` | `184` | `453` |
| PR #95 热页缓存（PID 835） | `27860` | `28410` | `549` | `55` | `64` | `181` | `128` | `23` | `63` | `7` | `0 (hit)` | **`52`** | `32` | `0` | `0` | `48 (1)` | `183` | `0` |

  > *注：PR #95 冷启 #1 为替换二进制后的首次启动，因 ext4/fs 日志回放导致 `pre_ui=587ms`；冷启 #2/#3 恢复常态 `pre_ui=117/116ms`。`baseos-boot.log` 菜单耗时：冷启 #1 `1.77 s`（总 `2.84 s`），冷启 #2 `0.91 s`（总 `1.97 s`），冷启 #3 `0.93 s`（总 `1.99 s`）。*
  - 静置 5–10s 后三频回落：[x] 正常（启动瞬间 `cpu_pre/cpu_post=performance@2016MHz`；静置采样 CPU `schedutil@1008 MHz`、DMC `dmc_ondemand@324 MHz`（偶见瞬时 `528 MHz`）、GPU `simple_ondemand@300 MHz`）。
- **2.2 字体 `mmap` 内存与基础回归**：[x] PASS
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
    - 冷启 #1（PID 231）：`VmRSS=77,336 kB`、`RssAnon=18,352 kB`、`RssFile=58,984 kB`
    - 冷启 #2（PID 232）：`VmRSS=77,352 kB`、`RssAnon=18,368 kB`、`RssFile=58,984 kB`
    - 冷启 #3（PID 230）：`VmRSS=77,400 kB`、`RssAnon=18,372 kB`、`RssFile=59,028 kB`
    - `drop_caches=3`（PID 1062）：`VmRSS=77,356 kB`、`RssAnon=18,368 kB`、`RssFile=58,988 kB`
    - 热页缓存（PID 835）：`VmRSS=77,580 kB`、`RssAnon=18,392 kB`、`RssFile=59,188 kB`
    - 3 个字体 `smaps` 映射（冷启 #1/#2/#3、`drop_caches=3` 完全一致）：
      - `NotoSansCJKsc-Regular.otf`（`Size=16056 kB`）：`Rss=4380 kB`, `Private_Clean=4380 kB`, **`Private_Dirty=0 kB`**
      - `NotoEmoji-Regular.ttf`（`Size=1940 kB`）：`Rss=152–196 kB`, `Private_Clean=152–196 kB`, **`Private_Dirty=0 kB`**
      - `NotoSansSymbols2-Regular.ttf`（`Size=1208 kB`）：`Rss=124 kB`, `Private_Clean=124 kB`, **`Private_Dirty=0 kB`**
  - 渲染与 `evdev=3` / GBA 交互确认：
    - `evdev=3` 就绪：`FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`。
    - 主界面 `cover-gallery` 抓帧目视复核（临时开启 `FLUXUI_TEST_HOOK=1` 获取 `GET /api/debug/screenshot`，`428,824 B` PNG，结束后已还原常态重启）：顶栏（`Flux 全部 最近 收藏 掌机 卡带 光盘 街机 移植`、`67% 12:53`）、标题与游戏名（`Game Boy Advance`、`1 / 5 · GBA`、`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`）、参数与统计符号（`GBA · 240×160 · 3:2 · ARM7TDMI · 60Hz`、`核心: mgba · 游玩: 7m (22 次)`、`游玩时长 7m`、`游玩次数 22 次`、`运行核心 mgba`）、底栏按键提示（`A 启动 B 返回 X 搜索 Y 平台 SEL 收藏 ST 核心/云 BACK 菜单`）均清晰锐利，零缺字/方框/错位。
    - GBA 进退验证（*N 逆转裁判3[简] CGP小组*）：经 `POST /api/debug/input` `{"action":"confirm"}` 启动正常（`loaded SRAM (131072 bytes)`、`prewarm_ms=10ms`、`auto_load_ms=Some(3)ms`、`dim_ms=213ms`、`auto-loaded resume.state (528448 bytes) in 3ms (prewarmed)`、`GhostPass=85ms` / `GlowPass=93ms` / `GameShader=253ms` / `OverlayShader=36ms` 均正常编译、游戏态 DVFS 升至 CPU `1416 MHz` / DMC `528 MHz` / GPU `600 MHz`）；经 `SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)`，随后已完整还原原始 `.resume.state`/`.resume.state.png`/`.srm` 与 `cloud_sync.toml`/`play_stats.toml`/`user.toml`，清理 `/tmp` 临时文件并重启常态 FluxUI（PID `2224`）。
- **发现的问题 / 关键日志片段**：
  1. **【核心结论 #1：PR #95 的两段式错峰 100% 证实了 `win_ctx`/`sdl_init`/`ui_shader`/`state` 的争抢根因，但也证伪了“`handoff_present` 无磁盘 I/O”的假设】**：
     - 对比 PR #94 → PR #95 冷启（#1/#2/#3）：
       - `win_ctx`：`199–205 ms` → **`91–99 ms`**（**`-103–111 ms`** ✅）
       - `sdl_init`：`161–171 ms` → **`120–127 ms`**（**`-40–50 ms`** ✅）
       - `ui_shader`：`7–25 ms` → **`4–7 ms (hit)`**（**`0–21 ms` 回收** ✅）
       - `state` join：`4–30 ms` → **`2 ms`**（**`-2–28 ms`** ✅）
       - `sdl_open` 合计：`1142–1181 ms` → **`974–999 ms`**（**`-162–206 ms`** ✅）
       - **但 `handoff_present`**：`335–355 ms` → **`522–545 ms`**（**`+174–198 ms`** ❌）
       - 两者完全抵消：`sdl` 总耗时 `1496–1528 ms`（PR #94）→ **`1504–1521 ms`**（PR #95），`total` `1955–1973 ms` → **`1946–1964 ms`**（#2/#3），`uptime_ui` `3120–3160 ms` → **`3180 ms`**（#2/#3）。
  2. **【新发现 · `handoff_present` 本身含 `~290–300 ms` 冷 I/O / 缺页开销（供 PR #96 评估）】**：
     - 同条件对比热页缓存 vs `drop_caches=3`：热页缓存下 `handoff_present = 52 ms`（PR #94 为 `45–47 ms`），而 `drop_caches=3` 下 PR #94 为 `339 ms`、PR #95 为 **`525 ms`**（`+186 ms`）。
     - 结合源码 `crates/flux-app/src/sdl2/mod.rs` 的 `SdlVideo::present()` 调用 `target.gles.draw_argb(...)` + `SDL_GL_SwapWindow`，冷启动首次绘制/交换会触发 `libmali` / KMSDRM / GBM 大量惰性代码页缺页（`~290–300 ms` 的 TF 卡读 I/O），因此只要仍在这个窗口并发预读全量 **`19.2 MB`** 字体，争抢只是从 `sdl_open` 平移到了 `handoff_present`。
     - **值得关注的新线索（`smaps` 实测）**：冷启动首帧实际映射入进程 RSS 的字体页仅 **`4.65 MB`**（`NotoSansCJKsc-Regular.otf` **`4.38 MB / 15.68 MB`**、`NotoEmoji` `0.15 MB`、`NotoSansSymbols2` `0.12 MB`），而非全部 `19.2 MB`！PR #96 若改为 **只预读首帧实际命中的热点页区间（或仅预读 CJK 前部/常用页，将剩余 `~14.5 MB` 延迟到 `crossfade` 之后异步预读）**，才有可能真正砍掉 `~200–250 ms` 的无效冷启动 TF 卡读取，把 `uptime_ui` 稳压进 **`< 3.0 s`（`~2.85–2.95 s`）**。
  3. **【关键日志片段 · PR #95 冷启 #3（PID 230）】**：
     ```text
     FluxUI boot_timing: uptime_start=1240ms uptime_ui=3180ms total=1946ms (pre_ui=116ms fb0=67ms sdl=1504ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=51ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=974ms (dlopen=741ms sdl_init=127ms win_ctx=91ms gles_dlopen=0ms ui_shader=7ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=529ms first_render=51ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段 · PR #95 `drop_caches=3`（PID 1062）】**：
     ```text
     FluxUI boot_timing: uptime_start=34450ms uptime_ui=36430ms total=1987ms (pre_ui=102ms fb0=63ms sdl=1542ms canvas=0ms state=23ms assets=0ms audio=13ms sys_web=5ms first_render=51ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1016ms (dlopen=807ms sdl_init=100ms win_ctx=94ms gles_dlopen=0ms ui_shader=7ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=525ms first_render=51ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=1ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【关键日志片段 · PR #95 热页缓存（PID 835）】**：
     ```text
     FluxUI boot_timing: uptime_start=27860ms uptime_ui=28410ms total=549ms (pre_ui=55ms fb0=64ms sdl=181ms canvas=0ms state=0ms assets=0ms audio=13ms sys_web=2ms first_render=48ms crossfade=183ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=128ms (dlopen=23ms sdl_init=63ms win_ctx=7ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=32ms gles=3) handoff_present=52ms first_render=48ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=2ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
