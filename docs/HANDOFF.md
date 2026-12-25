# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #98：首屏预热字形持久化缓存 + 恢复 `AppState::new()` 与 `handoff_present` 并发，冲刺 `< 3.0 s`）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #556 实机部署与冷启动/缓存/内存/渲染/GBA 验收并回填第 4 节；**未经用户明确确认禁止合并 PR**）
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
- [x] **缓存生成核验**：首次启动 Run #556 后，检查 `/mnt/sdcard/.fluxui/boot_glyphs.txt` 已自动生成（大小约 `50–250` bytes，有效 UTF-8 去重汉字/符号，且无残留 `boot_glyphs.txt.tmp`）；再次热重启确认文件 `mtime` 未被无意义重写（内容未变跳过写入）。
- [x] **命中缓存后的完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [x] **关键指标对比（对比 PR #97 基线）**：
  - `gap = sdl - (sdl_open + hp)`：确认从 PR #97 的 `152–173 ms` 彻底归零至 **`~0–5 ms`**
  - `handoff_present`：保持 **`~340–385 ms`**（实测 `407–410 ms`，见第 4 节并发竞争分析）
  - `canvas` / `state` join：保持 **`~0–5 ms`**
  - `first_render`（重点核验 `list`）：命中 `boot_glyphs.txt` 后，确认真冷启 `list` 继续稳在 **`7–10 ms`**、`first_render` 稳在 **`~48–55 ms`**
  - FluxUI `total`：目标压降至 **`~1750–1810 ms`**（对比 PR #97 `1919–1958 ms`；实测 **`1816–1821 ms`**）
  - **`uptime_ui`**：目标正式突破 **`< 3.0 s`（`~2.95–2.99 s`）**（实测 **`3010–3030 ms`**，距 `< 3.0 s` 仅差 `10 ms`！）
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态。

### 2.2 字体 `mmap` 内存、后台补读与基础回归（必测）
- [x] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.3 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [x] **基础回归**：确认 `evdev=3`、主界面中文/符号清晰无缺字/错位；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件，并清理 `/tmp` 临时文件。

## 3. 上轮实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`gap ≈ 0 ms`，`first_render = 51 ms (list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #97（Run #554）**：`uptime_ui = 3130–3150 ms`（#2/#3），`total = 1919–1958 ms`，`sdl_open = 969–989 ms`，`hp = 339–365 ms`，`gap = 152–162 ms`（`drop_caches=3` `171–173 ms`），`first_render = 51–54 ms (list = 7 ms)`，`majflt = 485`，`RssAnon = 18.3 MB`，`Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：`FluxUI` CI **Run #556**（`51808803863`，commit `85c576070c1b596d36188ac2dd5f064545f7d5ff`），`/opt/fluxui/bin/fluxui`（`10,526,448` bytes，SHA256: `5cfbd7254d151beaac140bc080c55914212469b16e12bc4c15ebc55f472d8703`）；保留 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3,708` bytes，所有冷/热测试均 `hit`）；无 `/data/fluxui-override/fluxui`。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（旧版 PR #97 已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr97.bak`，`10,526,448` bytes，SHA256: `4032f8490e7c3389dc9c1e9c62d3a26c1975c457dc0e097a453ebee5b309618e`；实机确认 `root=PARTUUID=614e0000-0000` 对应 TF 卡 `/dev/mmcblk1p2`（`rootfs`）、`/data` 为 `/dev/mmcblk1p3`、`/mnt/sdcard` 为 `/dev/mmcblk1p4`；`/dev/mmcblk0` 仅 `mmcblk0p3` 以 `ro` 挂载于 `/run/emmc-boot`，严格零写入。）
  - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 字节数与内容摘要 / 跳过重复写入确认：
    - 首次热启 Run #556 后自动生成，**`156` bytes**（52 个去重 UTF-8 中文字符），无残留 `boot_glyphs.txt.tmp`。
    - 内容：`全部最近收藏掌机卡带光盘街移植逆转裁判简小组宝可梦水银致年后的你釉色终完美汉化版重装骑士黄金太阳失落时代`
    - 跳过重写确认：`Inode: 2033`、`Modify: 2026-12-25 15:55:48.000000000 +0000`、`Change: 2026-12-25 15:55:49.060000000 +0000`；再次热重启（uptime `+12s`）后 `Inode`、`Modify`、`Change` **纳秒级完全一致**，经过 3 次真冷启、2 次 `drop_caches=3` 与 GBA 回归后 `Modify` 仍保持 `2026-12-25 15:55:48.000000000 +0000`。
- **2.1 冷启动 3 次实测明细（命中 `boot_glyphs.txt`）**：[ ] PASS / [x] 部分达标 / [ ] FAIL
  - **结论速览**：
    - **✅ `gap` 彻底归零**：3/3 次真冷启 `gap = 0–1 ms`（PR #97 `152–162 ms`），2/2 次 `drop_caches=3` `gap = 1 ms`（PR #97 `171–173 ms`），热页缓存 `gap = 0–1 ms`。
    - **✅ `list = 7 ms` 稳如磐石**：3/3 次真冷启 `first_render = 50–52 ms (list = 7 ms)`；2/2 次 `drop_caches=3` `first_render = 51–54 ms (list = 7–8 ms)`。
    - **✅ 真冷启净省 `~100–140 ms`**：`total = 1816–1821 ms`（对比 PR #97 #2/#3 `1919–1958 ms`），**`uptime_ui = 3010–3030 ms`**（对比 PR #97 #2/#3 `3130–3150 ms`），`drop_caches=3 total = 1897–1908 ms`（对比 PR #97 `1971–1987 ms`）。
    - **⚠️ 距 `< 3.0 s` 仅差 `10 ms`**：并发恢复后，`handoff_present` 从 PR #97 的 `339–365 ms` 变为 **`407–410 ms`**（`+42–71 ms`；`drop_caches=3` `353 ms` → `427–433 ms`，`+74–80 ms`），原因见下方发现 #1。因此 `(hp + gap)` 净收益仍为 **`-84–117 ms`**（`491–527 ms` → `407–410 ms`），但真冷启 `uptime_ui` 停在 `3010–3030 ms`（差 `10–30 ms` 突破 `< 3.0 s`）。
  - 汇总表（单位 `ms`，除 `majflt`）：

    | 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `sdl_open` | `dlopen` | `sdl_init` | `win_ctx` | `ui_shader` | `hp` | `gap` | `canvas` | `state` | `first_render` (`topbar`/`list`/`stage`/`text`) | `crossfade` | `majflt` |
    | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | --- | ---: | ---: |
    | PR #95 基线（#2/#3） | ~1240 | 3180 | 1946–1964 | 116 | 67 | 1504–1521 | 974–999 | 741–767 | 120–127 | 91–99 | 4–7 (hit) | 522–545 | ~0 | 0 | 2 | 51 (`1`/`7`/`0`/`0`) | 184 | 431 |
    | PR #97 基线（#2/#3） | 1200–1220 | 3130–3150 | 1919–1958 | 120–130 | 67–79 | 1460–1498 | 969–989 | 732–768 | 111–124 | 99–100 | 4 (hit) | 339–348 | 152–161 | 0 | 2–3 | 51–54 (`0–1`/`7`/`0`/`0`) | 184–185 | 485 |
    | **PR #98 冷启 #1（PID 232）** | 1210 | **3030** | **1821** | 102 | 78 | 1381 | 973 | 742 | 120 | 98 | 5 (hit) | 407 | **1** | 0 | 2 | 52 (`0`/`**7**`/`0`/`0`) | 184 | 485 |
    | **PR #98 冷启 #2（PID 232）** | 1190 | **3010** | **1821** | 115 | 66 | 1382 | 975 | 736 | 126 | 101 | 4 (hit) | 407 | **0** | 0 | 2 | 50 (`0`/`**7**`/`0`/`0`) | 184 | 485 |
    | **PR #98 冷启 #3（PID 236）** | 1200 | **3010** | **1816** | 114 | 66 | 1377 | 967 | 739 | 121 | 95 | 4 (hit) | 410 | **0** | 0 | 2 | 50 (`1`/`**7**`/`0`/`0`) | 184 | 485 |
    | **PR #98 `drop_caches=3` #1（PID 16824）** | 6813090 | 6814990 | **1908** | 111 | 63 | 1474 | 1040 | 808 | 116 | 103 | 4 (hit) | 433 | **1** | 0 | 2 | 51 (`1`/`**7**`/`0`/`0`) | 185 | 507 |
    | **PR #98 `drop_caches=3` #2（PID 17053）** | 6820320 | 6822210 | **1897** | 114 | 63 | 1457 | 1029 | 804 | 116 | 97 | 4 (hit) | 427 | **1** | 0 | 2 | 54 (`0`/`**8**`/`0`/`0`) | 184 | 507 |
    | **PR #98 热页缓存（PID 16348）** | 6785400 | 6785910 | **515** | 53 | 65 | 146 | 102 | 24 | 60 | 7 | 0 (hit) | 43 | **1** | 0 | 0 | 50 (`0`/`**8**`/`0`/`0`) | 185 | 0 |

    > 注：`baseos-boot.log` 记录 3 次真冷启 `Startup:` 为：#1 `1.06 s + 0.91 s = 1.97 s`、#2 `1.06 s + 0.89 s = 1.94 s`、#3 `1.06 s + 0.90 s = 1.95 s`（计时点在 FluxUI 启动交接前）。因首次替换后已先执行热启生成 `boot_glyphs.txt`，冷启 #1 未再出现 `pre_ui ~580 ms` 毛刺。另 2 次额外热重启（`FLUXUI_TEST_HOOK=1` `sdl=129=94+35`、`gap=0`；恢复常态 `sdl=162=126+36`、`gap=0`）均正常。`majflt = 485`（真冷启）/ `507`（`drop_caches=3`），与 PR #97 完全一致。
  - 静置 5–10s 后三频回落：[x] 正常 / [ ] 异常
    - 热启静置 ~10s 与冷启 #3 静置 ~10s 后均为：CPU `schedutil @ 1008 MHz`、GPU `simple_ondemand @ 300 MHz`、DMC `dmc_ondemand @ 324 MHz`（测试前长时间空闲软休眠态为三频 `powersave`：`408 MHz / 300 MHz / 324 MHz`）。
- **2.2 字体 `mmap` 内存与基础回归**：[x] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
    - 冷启 #3（PID `236`）：`VmSize = 1,212,484 kB`、`VmRSS = 77,388 kB`、**`RssAnon = 18,396 kB`**（`~18.0 MB`）、`RssFile = 58,992 kB`、`RssShmem = 0 kB`。
    - 3 个字体映射（均 **`Private_Dirty = 0 kB`**）：
      - `NotoSansCJKsc-Regular.otf`（`Size=16056 kB`）：`Rss=4340 kB`, `Private_Clean=4340 kB`, **`Private_Dirty=0 kB`**
      - `NotoEmoji-Regular.ttf`（`Size=1940 kB`）：`Rss=152 kB`, `Private_Clean=152 kB`, **`Private_Dirty=0 kB`**
      - `NotoSansSymbols2-Regular.ttf`（`Size=1208 kB`）：`Rss=124 kB`, `Private_Clean=124 kB`, **`Private_Dirty=0 kB`**
  - 渲染与 `evdev=3` / GBA 交互确认：
    - `evdev=3` 就绪：`FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`（冷启及 `drop_caches=3` 下 `evdev=0ms`）。
    - 主界面 `cover-gallery` 抓帧目视复核（临时 `FLUXUI_TEST_HOOK=1` + `GET /api/debug/screenshot`，`429,776 B` PNG，未写入仓库）：顶栏（`Flux 全部 最近 收藏 掌机 卡带 光盘 街机 移植`、`100% 16:00`）、平台与卡片标题（`Game Boy Advance`、`1 / 5 · GBA`、`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`、`釉色最`）、规格统计（`GBA · 240×160 · 3:2 · ARM7TDMI · 60Hz`、`核心: mgba · 游玩: 7m (22 次)`）及底栏按键提示全部清晰锐利，零缺字/方框/错位。
    - GBA 进退验证（*N 逆转裁判3[简] CGP小组*）：经 `POST /api/debug/input` `{"action":"confirm"}` 启动正常（`loaded SRAM (131072 bytes)`、`direct libretro load ok ... in 262ms`、`prewarm_ms=10ms`、`auto_load_ms=Some(3)ms`、`dim_ms=210ms`、`auto-loaded resume.state (528448 bytes) in 3ms (prewarmed)`、`GhostPass=60ms` / `GlowPass=97ms` / `GameShader=266ms` / `OverlayShader=37ms`；游戏态 DVFS 升至 CPU `schedutil @ 1416 MHz` / GPU `simple_ondemand @ 600 MHz` / DMC `dmc_ondemand @ 798 MHz`）；经 `SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)`；随后已完整还原所有 `.resume.state`/`.resume.state.png`/`.srm` 与 `cloud_sync.toml`/`play_stats.toml`/`user.toml`（时间戳均恢复至 `Dec 25 13:29`），清理 `/tmp/gba_bak` 与 `adb forward`，重启常态 FluxUI（PID `2635`）。
- **发现的问题 / 关键日志片段**：
  1. **【核心定位 · 为何距 `< 3.0 s` 仅差 `10 ms`，以及 PR #99 稳破 `< 2.95 s` 方案】**：
     - 对比 PR #97 与 PR #98：`gap` 确实从 `152–162 ms`（`drop_caches=3` `171–173 ms`）**彻底归零至 `0–1 ms`**；但与此同时 **`handoff_present` 从 PR #97 的 `339–365 ms` 上升了 `+42–71 ms` 至 `407–410 ms`**（`drop_caches=3` `353 ms` → `427–433 ms`，`+74–80 ms`）。
     - 原因很清晰：PR #97 中 `state_handle.join()` 在 `handoff_present` **前**完成，因此 `handoff_present` 运行期间 CPU/TF 卡完全空闲；PR #98 恢复三路并发后，`AppState::new()`（以及 `Canvas` 读取 `boot_glyphs.txt` + 预热）恰好落在 `handoff_present` 窗口内，造成约 `45–80 ms` 的并发 CPU/I/O 争抢。尽管净收益极大（`total` `-100–137 ms`、`uptime_ui` `-120–140 ms`），真冷启 `uptime_ui` 仍以 `3010–3030 ms` 微差卡在 3.0 s 门槛外。
     - **给 PR #99 的建议**：把 `AppState::new()` 后台线程的 `spawn` 提前到 `dlopen` **之前**（与 `dlopen` `736–742 ms` 窗口全程重叠），既不引入串行 `gap`，又让 `AppState::new()` 在 `handoff_present` 启动前就基本收工，预期可把 `handoff_present` 收回至 PR #97 的 `~340–365 ms`，从而令 `total` 降至 **`~1750–1775 ms`**、**`uptime_ui` 稳破 `< 3.0 s`（`~2.94–2.97 s`）**！
  2. **【关键日志片段 · PR #98 冷启 #3（PID 236）】**：
     ```text
     FluxUI boot_timing: uptime_start=1200ms uptime_ui=3010ms total=1816ms (pre_ui=114ms fb0=66ms sdl=1377ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=50ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=967ms (dlopen=739ms sdl_init=121ms win_ctx=95ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=410ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  3. **【关键日志片段 · PR #98 `drop_caches=3` #2（PID 17053）】**：
     ```text
     FluxUI boot_timing: uptime_start=6820320ms uptime_ui=6822210ms total=1897ms (pre_ui=114ms fb0=63ms sdl=1457ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=54ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1029ms (dlopen=804ms sdl_init=116ms win_ctx=97ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=427ms first_render=53ms (theme=cover-gallery mode=decl bg=31ms topbar=0ms list=8ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段 · PR #98 热页缓存（PID 16348）】**：
     ```text
     FluxUI boot_timing: uptime_start=6785400ms uptime_ui=6785910ms total=515ms (pre_ui=53ms fb0=65ms sdl=146ms canvas=0ms state=0ms assets=0ms audio=13ms sys_web=2ms first_render=50ms crossfade=185ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=102ms (dlopen=24ms sdl_init=60ms win_ctx=7ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=8ms gles=3) handoff_present=43ms first_render=49ms (theme=cover-gallery mode=decl bg=30ms topbar=0ms list=8ms stage=0ms cover=0ms/0 rest=2ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
