# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #97：动态预热首屏真实可见游戏标题与平台名，消除真冷启 `list` 缺页毛刺）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #554 实机部署与冷启动/内存/渲染/GBA 验收并回填第 4 节；**未经用户明确确认禁止合并 PR**）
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
- [x] **完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [x] **关键指标对比（对比 PR #95 / PR #96 基线）**：
  - `sdl_open`：保持 **`~970–995 ms`**（`win_ctx ~90–95 ms`、`sdl_init ~120–125 ms`、`ui_shader ~3–7 ms (hit)`）
  - `handoff_present`：保持 PR #96 收益 **`~380–410 ms`**（对比 PR #95 `522–545 ms`）
  - `canvas` / `state` join：保持 **`~0 ms`**
  - `first_render`（重点核验 `list`）：确认真冷启 `list` 从 PR #96 的 `1383–1406 ms` 彻底回落至 **`~7–10 ms`**、`first_render` 回到 **`~48–55 ms`**、`majflt` 回到 **`~430–450`**
  - FluxUI `total`：目标稳压至 **`~1800–1860 ms`**（对比 PR #95 `1946–1964 ms`）
  - `uptime_ui`：目标冲刺 **`~2.95–3.05 s`**（稳压 `< 3.05 s` 或突破 `< 3.0 s`！）
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 字体 `mmap` 内存、后台补读与基础回归（必测）
- [x] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [x] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件。

## 3. 上轮实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`first_render = 51 ms (topbar = 1 ms, list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #96（Run #552）**：`hp = 378–398 ms`（`-124–167 ms`），`drop_caches=3 total = 1860–1873 ms`，但真冷启 `first_render -> list = 1383–1406 ms`（`majflt = 482`），导致真冷启 `total = 3213–3642 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：`FluxUI` CI Run #554（`51795169130`，commit `1632adcb7c55c6fb2b769456af1b534016e8edd1`），`/opt/fluxui/bin/fluxui`（`10,526,448` bytes，SHA256: `4032f8490e7c3389dc9c1e9c62d3a26c1975c457dc0e097a453ebee5b309618e`）；保留 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3,708` bytes，Dec 25 07:40，所有冷/热测试均 `hit`）。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（旧版 PR #96 已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr96.bak`，`10,526,448` bytes，SHA256: `26c8c3a9a6a800f87b5e7489b92d302d09921d44a74c130a4f7721236fc70279`；实机 `blkid`/`mount` 确认 `/` 为 `/dev/mmcblk1p2`、`userdata` 为 `/dev/mmcblk1p3`、`/mnt/sdcard` 为 `/dev/mmcblk1p4`，`/dev/mmcblk0` 仅 `mmcblk0p3` 以 `ro` 挂载于 `/run/emmc-boot`，零写入。）
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [x] 部分达标 / [ ] FAIL
  - **结论速览**：
    - **✅ 核心目标达成（真冷启 `list` 毛刺彻底消除）**：3/3 次真冷启及 2/2 次 `drop_caches=3` 中 **`first_render -> list` 全部稳在 `7 ms`**（`first_render = 51–54 ms`），较 PR #96 的 `1383–1406 ms` 彻底回落！
    - **✅ `handoff_present` 再创新低**：真冷启 **`339–365 ms`**（较 PR #95 `522–545 ms` 累计收回 **`157–206 ms`**，较 PR #96 `378–398 ms` 再快 `13–39 ms`）；`drop_caches=3` 稳在 **`353 ms`**。
    - **⚠️ 新发现 `sdl` 隐形等待 `+152–173 ms`（唯一阻碍 `< 3.0 s` 的原因）**：PR #97 在 `handoff_present` **启动前**提前调用 `state_handle.join()`，但实机上 `AppState::new()` 并未在 `sdl_open` 内结束，反而在主线程阻塞了 **`152–162 ms`**（真冷启）/ **`171–173 ms`**（`drop_caches=3`），而热页缓存下该间隙归零（`0–1 ms`）。该耗时直接计入了 `sdl`（`1460–1514 ms` vs `sdl_open + hp = 1308–1352 ms`），导致真冷启 `total = 1919–1958 ms`、`uptime_ui = 3130–3150 ms`（仅较 PR #95 快 `30–50 ms`），未能如预期直接压进 `~1767–1797 ms` / **`~2.97–2.99 s`（`< 3.0 s`）**！
  - 汇总表（单位 `ms`，除 `majflt`；新增 `gap = sdl - (sdl_open + hp)` 列直观呈现提前 `state_handle.join()` 引入的阻塞）：

    | 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `sdl_open` | `dlopen` | `sdl_init` | `win_ctx` | `ui_shader` | `hp` | `gap` | `canvas` | `state` | `first_render` (`topbar`/`list`/`stage`/`text`) | `crossfade` | `majflt` |
    | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | --- | ---: | ---: |
    | PR #95 基线（#2/#3） | ~1240 | 3180 | 1946–1964 | 116 | 67 | 1504–1521 | 974–999 | 741–767 | 120–127 | 91–99 | 4–7 (hit) | 522–545 | ~0 | 0 | 2 | 51 (`1`/`7`/`0`/`0`) | 184 | 431 |
    | PR #96 基线（冷启 #2/#3） | 1200–1220 | 4410–4430 | 3213–3219 | 108–117 | 66–79 | 1372–1387 | 985–989 | 762 | 122–123 | 89–94 | 3–4 (hit) | 387–398 | ~0 | 0 | 2 | 1432–1451 (`0–1`/`1389–1406`/`0`/`0`) | 184–186 | 482 |
    | PR #97 冷启 #1（PID 233） | 2030 | 4450 | 2423 | 581 | 66 | 1514 | 987 | 765 | 113 | 98 | 3 (hit) | **365** | **162** | 0 | 2 | **51** (`0`/`**7**`/`0`/`0`) | 186 | 485 |
    | PR #97 冷启 #2（PID 232） | 1200 | **3150** | 1958 | 130 | 67 | 1498 | 989 | 768 | 111 | 99 | 4 (hit) | **348** | **161** | 0 | 3 | **54** (`0`/`**7**`/`0`/`0`) | 185 | 485 |
    | PR #97 冷启 #3（PID 233） | 1220 | **3130** | **1919** | 120 | 79 | 1460 | 969 | 732 | 124 | 100 | 4 (hit) | **339** | **152** | 0 | 2 | **51** (`1`/`**7**`/`0`/`0`) | 184 | 485 |
    | PR #97 `drop_caches=3` #1（PID 1317） | 64780 | 66750 | 1987 | 107 | 63 | 1556 | 1032 | 805 | 117 | 97 | 4 (hit) | **353** | **171** | 0 | 2 | **52** (`0`/`**7**`/`0`/`0`) | 184 | 507 |
    | PR #97 `drop_caches=3` #2（PID 1743） | 85340 | 87300 | 1971 | 91 | 63 | 1556 | 1030 | 805 | 114 | 98 | 5 (hit) | **353** | **173** | 0 | 2 | **53** (`1`/`**7**`/`0`/`0`) | 184 | 507 |
    | PR #97 热页缓存（PID 2159） | 104600 | 105140 | 537 | 60 | 64 | 165 | 121 | 23 | 63 | 7 | 0 (hit) | **43** | **1** | 0 | 0 | **48** (`0`/`**7**`/`0`/`0`) | 184 | 0 |

    > 注：`baseos-boot.log` 记录 3 次冷启 `Startup:` 为：#1 `1.06 s + 1.72 s = 2.78 s`、#2 `0.96 s + 0.90 s = 1.86 s`、#3 `1.06 s + 0.91 s = 1.97 s`（计时点在 FluxUI 启动交接前）。`majflt` 为 `485`（与 PR #96 的 `482` 基本一致，较 PR #95 整包预读时的 `431` 多 `+54`，主要对应按需 `mmap` 触达的 `~4.6 MB` 字体页）。此外两次额外热重启（`FLUXUI_TEST_HOOK=1` PID `2689` / 恢复常态 PID `3175`）验证 `gap` 均为 `0 ms`（`sdl=163=127+36`、`sdl=131=96+35`）。
  - 静置 5–10s 后三频回落：[x] 正常 / [ ] 异常
    - 冷启 #2（约 15s 后）：CPU `schedutil @ 408 MHz`、DMC `dmc_ondemand @ 324 MHz`、GPU `simple_ondemand @ 300 MHz`。
    - 退出 GBA 重启常态后静置 12s+：CPU `schedutil @ 1008 MHz`、DMC `dmc_ondemand @ 324 MHz`、GPU `simple_ondemand @ 300 MHz`（与 PR #96 同一阶段一致；测试前设备长时间静置态 `uptime 32 min` 为 DMC/GPU `powersave`）。
- **2.2 字体 `mmap` 内存与基础回归**：[x] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
    - 冷启 #1–#3：`VmSize = 1,144,820–1,144,832 kB`、`VmRSS = 77,208–77,240 kB`、**`RssAnon = 18,268–18,280 kB`**（比 PR #96 还略低 `~100 kB`）、`RssFile = 58,928–58,972 kB`、`RssShmem = 0 kB`、`Threads = 16`。
    - `drop_caches=3` #1/#2：`VmRSS = 77,196–77,228 kB`、`RssAnon = 18,268–18,284 kB`、`RssFile = 58,928–58,944 kB`。
    - 热页缓存：`VmRSS = 77,836 kB`、`RssAnon = 18,384 kB`、`RssFile = 59,452 kB`。
    - 3 个字体映射（冷启 #1–#3 稳定值，均 **`Private_Dirty = 0 kB`**）：
      - `NotoSansCJKsc-Regular.otf`（`Size=16056 kB`）：`Rss=4340 kB`, `Private_Clean=4340 kB`, **`Private_Dirty=0 kB`**（热页缓存 `4728 kB`；较 PR #96 冷启 `4168 kB` 多 `+172 kB`，正好对应首屏游戏标题动态预热字形！）
      - `NotoEmoji-Regular.ttf`（`Size=1940 kB`）：`Rss=152–196 kB`, **`Private_Dirty=0 kB`**（热页缓存 `200 kB`）
      - `NotoSansSymbols2-Regular.ttf`（`Size=1208 kB`）：`Rss=124 kB`, **`Private_Dirty=0 kB`**（热页缓存 `128 kB`）
  - 渲染与 `evdev=3` / GBA 交互确认：
    - `evdev=3` 就绪：`FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`。
    - 主界面 `cover-gallery` 抓帧目视复核（临时 `FLUXUI_TEST_HOOK=1` + `GET /api/debug/screenshot`，`429,470 B` PNG，已删除临时截图）：顶栏（`Flux 全部 最近 收藏 掌机 卡带 光盘 街机 移植`、`100% 14:05`）、平台与卡片标题（`Game Boy Advance`、`1 / 5 · GBA`、`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`、`釉色最`）、规格统计与底栏按键提示全部清晰锐利，零缺字/方框/错位。
    - GBA 进退验证（*N 逆转裁判3[简] CGP小组*）：经 `POST /api/debug/input` `{"action":"confirm"}` 启动正常（`loaded SRAM (131072 bytes)`、`direct libretro load ok ... in 265ms`、`prewarm_ms=10ms`、`auto_load_ms=Some(3)ms`、`dim_ms=210ms`、`auto-loaded resume.state (528448 bytes) in 3ms (prewarmed)`、`GhostPass=62ms` / `GlowPass=94ms` / `GameShader=257ms` / `OverlayShader=36ms`；游戏态 DVFS 升至 CPU `schedutil @ 1416 MHz` / DMC `dmc_ondemand @ 528 MHz` / GPU `simple_ondemand @ 600 MHz`）；经 `SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)`；随后已完整还原原始 `.resume.state`/`.resume.state.png`/`.srm` 与 `cloud_sync.toml`/`play_stats.toml`/`user.toml`，清理 `/tmp` 临时脚本/备份与端口转发，并恢复常态 FluxUI（PID `3175`）。
- **发现的问题 / 关键日志片段**：
  1. **【核心根因定位 · PR #98 可稳破 `< 3.0 s`（预计 `~2.97–2.99 s`）】**：
     - 对照 PR #97 diff（`crates/flux-app/src/ui/mod.rs` 第 469–486 行）与实机数据：`state_handle` 在 `dlopen` 之后启动，实际完成时间比 `sdl_open` 剩余阶段慢 **`152–173 ms`**（以往在 `handoff_present` 的 `340–390 ms` 期间并行完成，因此 `mark_state()` 只看到 `2 ms`）。
     - PR #97 在 `handoff_present` **启动前**同步 `state_handle.join()`，直接把 `152–173 ms` 串行等待压进了关键路径 `sdl`：
       - 冷启 #1：`sdl=1514 - (987 + 365) = +162 ms`
       - 冷启 #2：`sdl=1498 - (989 + 348) = +161 ms`
       - 冷启 #3：`sdl=1460 - (969 + 339) = +152 ms`
       - `drop_caches=3` #1：`sdl=1556 - (1032 + 353) = +171 ms`
       - `drop_caches=3` #2：`sdl=1556 - (1030 + 353) = +173 ms`
       - 热页缓存：`sdl=165 - (121 + 43) = +1 ms`（额外两次热重启均为 `0 ms`）
     - **给 PR #98 的建议（二选一或叠加）**：
       - **方案 A（推荐 · 改动最小）**：不阻塞 `handoff_present`，直接把 `collect_boot_prewarm_text(state)` 的去重字符缓存到一个小文件（如 `/mnt/sdcard/.fluxui/boot_glyphs.txt`，仅百余字节），下次启动时与 `BOOT_CHROME_EXTRA` 一起传给 `Canvas::new_with_boot_text` 立即与 `handoff_present` 并行启动；`state_handle.join()` 仍留在 `handoff_present` 之后（若首次无缓存或用户切换了游戏，在 `first_render` 前仅补预热差异字）。预期立即收回全部 **`152–162 ms`**，冷启 `total` 降至 **`~1767–1797 ms`**，**`uptime_ui` 稳定破 `< 3.0 s`（`~2.97–2.99 s`）**！
       - **方案 B**：将 `AppState::new()` 线程提前到 `dlopen` **之前**（与 `dlopen` `732–768 ms` 全程并行），确认其在 `sdl_open` 结束前已完全就绪后再在 `handoff_present` 前 join。
  2. **【其他记录 · 软重启偶发现象】**：
     - 冷启 #2 执行 `adb reboot` 后，掌机出现一次“仅电源绿灯亮、屏幕与 USB 全灭”状态，用户手动重启后正常恢复（非 FluxUI 启动逻辑问题，仅记录备查）。
  3. **【关键日志片段 · PR #97 冷启 #3（PID 233）】**：
     ```text
     FluxUI boot_timing: uptime_start=1220ms uptime_ui=3130ms total=1919ms (pre_ui=120ms fb0=79ms sdl=1460ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=6ms first_render=51ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=969ms (dlopen=732ms sdl_init=124ms win_ctx=100ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=339ms first_render=51ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段 · PR #97 `drop_caches=3` #2（PID 1743）】**：
     ```text
     FluxUI boot_timing: uptime_start=85340ms uptime_ui=87300ms total=1971ms (pre_ui=91ms fb0=63ms sdl=1556ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=53ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1030ms (dlopen=805ms sdl_init=114ms win_ctx=98ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=353ms first_render=52ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=1ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【关键日志片段 · PR #97 热页缓存（PID 2159）】**：
     ```text
     FluxUI boot_timing: uptime_start=104600ms uptime_ui=105140ms total=537ms (pre_ui=60ms fb0=64ms sdl=165ms canvas=0ms state=0ms assets=0ms audio=13ms sys_web=2ms first_render=48ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=121ms (dlopen=23ms sdl_init=63ms win_ctx=7ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=25ms gles=3) handoff_present=43ms first_render=47ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=2ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
