# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #99：将 `AppState::new()` 提前到 `fb0` 与 `dlopen` 之前，消除 `handoff_present` 并发争抢，稳破 `< 3.0 s`）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #558 实机部署与冷启动/内存/渲染/GBA 验收并回填第 4 节；**未经用户明确确认禁止合并 PR**）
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
- [x] **完整冷/重启 3 次**（外加 2 次 `drop_caches=3` 与 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [x] **关键指标对比（对比 PR #98 基线）**：
  - `sdl_open`：核验 `dlopen` 是否保持稳定（无显著额外争抢），整体 `~965–995 ms`（**实测回归**：`dlopen` 从 `736–742 ms` 升至 **`850–865 ms`**，`sdl_open = 1041–1062 ms`；详见第 4 节 TF 卡并发争抢分析）
  - `handoff_present`：确认从 PR #98 的 `407–410 ms`（`drop_caches=3` `427–433 ms`）回落至 **`~340–370 ms`**（**达标**：冷启 **`348–350 ms`**，`drop_caches=3` **`347–349 ms`**）
  - `gap = sdl - (sdl_open + hp)`：保持 **`0–1 ms`**（**达标**：冷启 **`0–1 ms`**，`drop_caches=3` **`0–2 ms`**）
  - `canvas` / `state` join：保持 **`~0–3 ms`**（**达标**：`canvas=0ms`, `state=2ms`）
  - `first_render`（`list`）：保持 **`~50–54 ms`（`list = 7–8 ms`）**（**达标**：冷启 `51–53 ms (list=7 ms)`）
  - FluxUI `total`：目标压降至 **`~1745–1785 ms`**（对比 PR #98 `1816–1821 ms`；实测冷启 #2/#3 **`1839–1855 ms`**，冷启 #1 因 `pre_ui=575 ms` 为 `2305 ms`）
  - **`uptime_ui`**：目标正式突破 **`< 3.0 s`（`~2.94–2.98 s`）**（实测冷启 #2/#3 **`3040–3050 ms`**，较 PR #98 `+10–40 ms`）
  - `crossfade`：`~184 ms` 无黑帧；静置 5–10s 后 CPU/GPU/DMC 三频正常回落至空闲态（**达标**）。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [x] **内存核验**：采样 `/proc/$(pidof fluxui)/status` 与 `smaps`，确认 `RssAnon` 仍保持 **`~18.4 MB`** 且 3 个字体映射 `Private_Dirty = 0 kB`。
- [x] **基础回归**：确认 `evdev=3`、`/mnt/sdcard/.fluxui/boot_glyphs.txt` 未被重复重写、主界面文字渲染正常；进退一次 GBA 游戏确认自动读档/存档与 DVFS 切换正常，结束后还原存档与配置文件，并清理 `/tmp` 临时文件（注：`.srm` 文件位置见第 4 节说明）。

## 3. 上轮实机验收基线
- **PR #95（Run #549）**：`uptime_ui = 3180 ms`（#2/#3），`total = 1946–1964 ms`，`sdl_open = 974–999 ms`，`hp = 522–545 ms`，`gap ≈ 0 ms`，`first_render = 51 ms (list = 7 ms)`，`majflt = 431`，`RssAnon = 18.4 MB`。
- **PR #97（Run #554）**：`uptime_ui = 3130–3150 ms`（#2/#3），`total = 1919–1958 ms`，`sdl_open = 969–989 ms`，`hp = 339–365 ms`，`gap = 152–162 ms`，`first_render = 51–54 ms (list = 7 ms)`，`majflt = 485`。
- **PR #98（Run #556）**：`uptime_ui = 3010–3030 ms`（#1–#3），`total = 1816–1821 ms`，`sdl_open = 967–975 ms`，`hp = 407–410 ms`（`drop_caches=3` `427–433 ms`），`gap = 0–1 ms`，`first_render = 50–52 ms (list = 7 ms)`，`majflt = 485`，`RssAnon = 18,396 kB`，`Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：`FluxUI` CI **Run #558**（`51813053864`，commit `0d10eee03b5517c4572c677e7e0b9ec85d6b9198`），`/opt/fluxui/bin/fluxui`（`10,526,448` bytes，SHA256: `f30de1c28e13fbbec64508c877cb4230bae5d451573b865020d11ea01ab60ca7`）；保留 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3,708` bytes，全部冷/热样本均 `hit`）；无 `/data/fluxui-override/fluxui`。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（旧版 PR #98 已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr98.bak`，`10,526,448` bytes，SHA256: `5cfbd7254d151beaac140bc080c55914212469b16e12bc4c15ebc55f472d8703`；实机确认 `root=PARTUUID=614e0000-0000` 指向 TF 卡 `/dev/mmcblk1p2`（`rootfs`）、`/data` 为 `/dev/mmcblk1p3`、`/mnt/sdcard` 为 `/dev/mmcblk1p4`；`/dev/mmcblk0` 仅 `mmcblk0p3` 以 `ro` 挂载于 `/run/emmc-boot`，全程零写入 `/dev/mmcblk0`。）
  - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 核验：部署前、热启后、2 次 `drop_caches=3` 后、3 次冷重启后及 GBA 回归后均保持 `Size: 156`、`Modify: 2026-12-25 15:55:48.000000000 +0000`、`Change: 2026-12-25 15:55:49.060000000 +0000`，纳秒级未变更，未发生重复写盘；`/mnt/sdcard/.fluxui/` 下无 `.tmp` 残留。（注：vfat 在内存动态分配 inode，`drop_caches=3`/重启后 inode 号变化属正常现象。）
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [x] 部分达标 / [ ] FAIL
  - **结论速览**：
    - **✅ `handoff_present` 精准回落**：3/3 次真冷启 **`348–350 ms`**（对比 PR #98 `407–410 ms`，**`-57–62 ms`**），2/2 次 `drop_caches=3` **`347–349 ms`**（对比 PR #98 `427–433 ms`，**`-78–86 ms`**）；`sdl_init`（`103–116 ms`）与 `win_ctx`（`79–81 ms`）也同步下降 **`~15–20 ms`**。
    - **✅ `gap` / `list` / `crossfade` / `majflt` 均稳**：`gap = 0–1 ms`（`drop_caches=3`: `0–2 ms`），`first_render = 51–53 ms (list = 7 ms)`，`crossfade = 184 ms`，`majflt = 483`（`drop_caches=3`: `505`，较 PR #98 `485` / `507` 微降 2）。
    - **⚠️ 但 `dlopen` 争抢导致净微退、`uptime_ui` 未破 `< 3.0 s`**：将 `AppState::new()` 提前到 `fb0` 与 `dlopen` 前后，它从与 `handoff_present` 争抢变为与 `dlopen` 争抢 TF 卡单队列 I/O，**`dlopen` 从 PR #98 的 `736–742 ms` 涨至 `850–865 ms`（`+108–129 ms`；`drop_caches=3`: `804–808 ms` → `929–945 ms`，`+121–141 ms`）**，抵消并略超了 `hp`/`sdl_init`/`win_ctx` 的收益（冷启 #2/#3 `total = 1839–1855 ms` vs PR #98 `1816–1821 ms`，`uptime_ui = 3040–3050 ms` vs PR #98 `3010–3030 ms`）。
  - 汇总表（单位 `ms`，除 `majflt`）：

    | 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `sdl_open` | `dlopen` | `sdl_init` | `win_ctx` | `ui_shader` | `hp` | `gap` | `canvas` | `state` | `first_render` (`topbar`/`list`/`stage`/`text`) | `crossfade` | `majflt` |
    | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | --- | ---: | ---: |
    | PR #97 基线（#2/#3） | 1200–1220 | 3130–3150 | 1919–1958 | 120–130 | 67–79 | 1460–1498 | 969–989 | 732–768 | 111–124 | 99–100 | 4 (hit) | 339–348 | 152–161 | 0 | 2–3 | 51–54 (`0–1`/`7`/`0`/`0`) | 184–185 | 485 |
    | PR #98 基线（#1–#3） | 1190–1210 | 3010–3030 | 1816–1821 | 102–115 | 66–78 | 1377–1382 | 967–975 | 736–742 | 120–126 | 95–101 | 4–5 (hit) | 407–410 | 0–1 | 0 | 2 | 50–52 (`0–1`/`7`/`0`/`0`) | 184 | 485 |
    | **PR #99 冷启 #1（PID 233）** | 2030 | 4330 | 2305 | 575 | 67 | 1404 | 1055 | 851 | 116 | 80 | 2 (hit) | **348** | **1** | 0 | 2 | 51 (`0`/`**7**`/`0`/`0`) | 184 | 483 |
    | **PR #99 冷启 #2（PID 231）** | 1210 | **3040** | **1839** | 121 | 67 | 1392 | 1041 | 850 | 103 | 79 | 3 (hit) | **350** | **1** | 0 | 2 | 51 (`0`/`**7**`/`0`/`0`) | 184 | 483 |
    | **PR #99 冷启 #3（PID 229）** | 1200 | **3050** | **1855** | 117 | 66 | 1410 | 1062 | 865 | 107 | 81 | 3 (hit) | **348** | **0** | 0 | 2 | 53 (`0`/`**7**`/`0`/`0`) | 184 | 483 |
    | **PR #99 `drop_caches=3` #1（PID 24133）** | 1967120 | 1969020 | **1901** | 85 | 65 | 1488 | 1139 | 945 | 105 | 80 | 3 (hit) | **349** | **0** | 0 | 2 | 54 (`1`/`**7**`/`0`/`0`) | 184 | 505 |
    | **PR #99 `drop_caches=3` #2（PID 24488）** | 1982870 | 1984770 | **1909** | 112 | 65 | 1472 | 1123 | 929 | 104 | 81 | 3 (hit) | **347** | **2** | 0 | 2 | 51 (`0`/`**7**`/`0`/`0`) | 185 | 505 |
    | **PR #99 热页缓存 #1（PID 23809）** | 1952680 | 1953200 | **515** | 21 | 65 | 179 | 128 | 23 | 61 | 6 | 0 (hit) | 50 | **1** | 0 | 0 | 47 (`1`/`**7**`/`0`/`0`) | 184 | 0 |

    > 注：`baseos-boot.log` 记录 3 次真冷启 `Startup:` 为：#1 `1.06 s + 1.73 s = 2.79 s`（与 `pre_ui=575 ms` 异常同源，系替换二进制后首次冷启毛刺；扣除 `pre_ui` 后 FluxUI 耗时 `1730 ms` 与 #2 `1718 ms` / #3 `1738 ms` 一致）、#2 `1.06 s + 0.91 s = 1.96 s`、#3 `1.07 s + 0.90 s = 1.96 s`。另 2 次热重启（`FLUXUI_TEST_HOOK=1`: `total=511ms`, `sdl=144=106+38`, `gap=0`, `list=8ms`；恢复常态 PID `1647`: `total=543ms`, `sdl=178=132+46`, `gap=0`, `list=7ms`）均正常。
  - 静置 5–10s 后三频回落：[x] 正常 / [ ] 异常
    - 冷启 #1 静置 ~10s：`cpu=schedutil@816000`、`gpu=simple_ondemand@300000000`、`dmc=dmc_ondemand@324000000`。
    - 冷启 #2/#3、`WARM_1`、`DROP_1`、`DROP_2` 静置 ~10s：`cpu=schedutil@1008000`、`gpu=simple_ondemand@300000000`、`dmc=dmc_ondemand@324000000`。
- **2.2 字体 `mmap` 内存与基础回归**：[x] PASS / [ ] FAIL
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`（冷启 #3 PID `229`）：
    - `VmSize = 1,212,480 kB`、`VmRSS = 77,304 kB`、**`RssAnon = 18,308 kB`**（`~17.9 MB`）、`RssFile = 58,996 kB`、`RssShmem = 0 kB`。
    - 3 个字体映射（均 **`Private_Dirty = 0 kB`**）：
      - `NotoEmoji-Regular.ttf`（`Size=1940 kB`）：`Rss=152 kB`, `Private_Clean=152 kB`, **`Private_Dirty=0 kB`**
      - `NotoSansCJKsc-Regular.otf`（`Size=16056 kB`）：`Rss=4340 kB`, `Private_Clean=4340 kB`, **`Private_Dirty=0 kB`**
      - `NotoSansSymbols2-Regular.ttf`（`Size=1208 kB`）：`Rss=124 kB`, `Private_Clean=124 kB`, **`Private_Dirty=0 kB`**
  - 渲染与 `evdev=3` / GBA 交互确认：
    - `evdev=3` 全部样本就绪（冷启及 `drop_caches=3` 下 `evdev=1ms`）。
    - 主界面 `cover-gallery` 抓帧目视复核（临时 `FLUXUI_TEST_HOOK=1` + `GET /api/debug/screenshot`，`429,596` bytes PNG，未写入仓库）：顶栏（`Flux 全部 最近 收藏 掌机 卡带 光盘 街机 移植`、`100% 16:33`）、平台标题（`Game Boy Advance`、`1 / 5 · GBA`）、卡片标题与详情（`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`、`釉色最`、`GBA · 240×160 · 3:2 · ARM7TDMI · 60Hz`、`核心: mgba · 游玩: 7m (22 次)`）及底栏提示全部清晰锐利，零缺字/方框/错位。
    - GBA 进退回归（*N 逆转裁判3[简] CGP小组*）：经 `POST /api/debug/input` `{"action":"confirm"}` 正常启动（`loaded SRAM (131072 bytes)`、`direct libretro load ok ... in 267ms`、`prewarm_ms=11ms`、`auto_load_ms=Some(4)ms`、`dim_ms=210ms`、`auto-loaded resume.state (528448 bytes) in 4ms (prewarmed)`、`GhostPass=63ms` / `GlowPass=93ms` / `GameShader=256ms` / `OverlayShader=36ms`；游戏态 DVFS 升至 `cpu=schedutil@1416000` / `gpu=simple_ondemand@600000000` / `dmc=dmc_ondemand@798000000`）；经 `SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)`；已完整还原 `/mnt/sdcard/Saves/gba/N*` 及 `cloud_sync.toml`/`play_stats.toml`/`user.toml`（时间戳恢复 `Dec 25 13:29`），清理 `/tmp/gba_bak`、`/tmp/gba_bak_ra`、`/tmp/cache_tests.sh` 与 `adb forward`，重启常态 FluxUI（PID `1647`）。
- **发现的问题 / 关键日志片段**：
  1. **【核心结论 · 线程挪动已触及 TF 卡单队列 I/O 争抢守恒上限】**：
     - PR #99 100% 证实了 PR #98 的诊断：把 `AppState::new()` 挪到 `fb0`/`dlopen` 之前，确实把 `handoff_present` 从 `407–410 ms` 压回 **`348–350 ms`**（`drop_caches=3`: `427–433` → **`347–349 ms`**），并让 `sdl_init`/`win_ctx` 同步减掉 `~15–20 ms`。
     - 但代价是 `AppState::new()` 直接与 `dlopen` 争抢 TF 卡单队列带宽，令 `dlopen` 反而上涨 **`+108–129 ms`**（`736–742` → **`850–865 ms`**；`drop_caches=3`: `804–808` → **`929–945 ms`**），使净耗时不降反升 **`+23–34 ms`**（`total`: `1816–1821` → **`1839–1855 ms`**；`uptime_ui`: `3010–3030` → **`3040–3050 ms`**）。
     - **给上游（PR #100）的建议**：单纯在 `dlopen` 前/后搬动 `AppState::new()` 的 spawn 时机只是在搬运争抢位置（PR #98 表现优于 PR #99 约 `20–30 ms`）。后续若要稳破 `< 3.0 s`（甚至 `< 2.9 s`），应优先 **削减实际冷读/链接工作量**（例如：① 审计/精简 `dlopen` 加载链或对 `libSDL2`/`libmali` 关键页做顺序预读；② 削减 `AppState::new()` 启动期 TF 卡读盘字节或缓存目录索引；③ 优化 `pre_ui` `~115 ms` 或 `handoff_present` `~350 ms` 自身开销），并可评估是否保留 PR #98 的 spawn 位置作为更优基线。
  2. **【GBA 回归备注 · `.srm` 文件位置】**：`N 逆转裁判3[简] CGP小组.srm` 位于 ROM 同目录 `/mnt/sdcard/Roms/GBA/` 而非 `/mnt/sdcard/Saves/gba/`；退出时 mGBA 将原 `131,072` bytes 文件回写为 `32,768` bytes（经 `od -tx1` 查验全部字节为 `0xFF` 空数据，未影响原 `.resume.state` 游戏进度，且 `.resume.state` 已完整还原至 `Dec 25 13:29`）。后续回归脚本需一并备份 `/mnt/sdcard/Roms/GBA/*.srm`。
  3. **【关键日志片段 · PR #99 冷启 #2（PID 231）】**：
     ```text
     FluxUI boot_timing: uptime_start=1210ms uptime_ui=3040ms total=1839ms (pre_ui=121ms fb0=67ms sdl=1392ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=51ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1041ms (dlopen=850ms sdl_init=103ms win_ctx=79ms gles_dlopen=0ms ui_shader=3ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=350ms first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段 · PR #99 冷启 #3（PID 229）】**：
     ```text
     FluxUI boot_timing: uptime_start=1200ms uptime_ui=3050ms total=1855ms (pre_ui=117ms fb0=66ms sdl=1410ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=6ms first_render=53ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1062ms (dlopen=865ms sdl_init=107ms win_ctx=81ms gles_dlopen=0ms ui_shader=3ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=348ms first_render=52ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【关键日志片段 · PR #99 `drop_caches=3` #1（PID 24133）】**：
     ```text
     FluxUI boot_timing: uptime_start=1967120ms uptime_ui=1969020ms total=1901ms (pre_ui=85ms fb0=65ms sdl=1488ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=54ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1139ms (dlopen=945ms sdl_init=105ms win_ctx=80ms gles_dlopen=0ms ui_shader=3ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=349ms first_render=54ms (theme=cover-gallery mode=decl bg=32ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
