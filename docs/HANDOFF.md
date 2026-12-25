# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #94：只读 `mmap` 字体显式顺序预读）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #547 部署与 3 次冷启动/热缓存/`drop_caches=3` 对照/内存/渲染/GBA 验收回填，交回上游审阅；**未合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `5724ee102cb5852a2f876b85db243463c75933ac`（已合入 [FluxUI PR #94](https://github.com/dengzhan007/FluxUI/pull/94)）
  - **目标 CI 产物**：`FluxUI` CI **Run #547**（`51783934671`，`https://github.com/dengzhan007/FluxUI/actions/runs/51783934671`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  - 基于 PR #93 实机定位（Linux `5.10.226` 下 `madvise(MADV_WILLNEED)` 几乎未预读整文件，冷启 `first_render` 在 `t=2.76–4.26s` 撞上早期开机 I/O 竞争导致 `topbar = 1403–1407 ms`），`crates/flux-app/src/canvas.rs` 的 `load_font_mmap_unix` 移除 `madvise(MADV_WILLNEED)`，改为 Linux 下 `posix_fadvise(..., POSIX_FADV_SEQUENTIAL)` + `64 KiB` 栈缓冲区循环顺序 `file.read` 至 EOF（处理 `EINTR`）。
  - 在 `dlopen` 之后的后台 `Canvas::new()` 线程内顺序预热全部 3 个字体（`~19.2 MB`，约 `~340 ms`）进入干净 `RssFile` 页缓存，完整藏在 `sdl_init + win_ctx + handoff_present`（`~580 ms`）并行窗口内，同时保留 `mmap` 的 `-19.1 MB` `RssAnon`（`Private_Dirty = 0 kB`）收益。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #93 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #547**（`51783934671`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #93 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr93.bak`），原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时 & `topbar` 缺页阻塞消除验证（必测 · 核心目标）
- [x] **完整冷/重启 3 次**（外加热页缓存对照与 `drop_caches=3` 对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [x] **关键指标对比（对比 PR #91 / PR #93 基线）**：
  - `dlopen`：保持 **`754–772 ms`**（达标，未回退到 PR #91 的 `1072–1095 ms`）
  - `canvas` / `state` / `evdev` join 等待耗时：实测 **`0 / 4–30 / 0 ms`**（`canvas` 与 `evdev` 仍为 `0 ms`，`state` 较 PR #93 的 `2 ms` 小幅波动至 `4–30 ms`）
  - `first_render`（`topbar`）：PR #93 冷启 `1501–1507 ms`（`1403–1407 ms`）→ 实测 **`51–53 ms`（`topbar = 1 ms`）**（**核心目标完全达标**，彻底消除 `~1.4 s` 缺页阻塞！）
  - `majflt`：PR #93 冷启 `475` → 实测 **`430–431`**（**达标**，对齐 PR #91 `~437` 基线，`drop_caches=3` 下 PR #93 `497` → PR #94 `452`）
  - FluxUI `total`：实测 **`1955–1973 ms`**（**较 PR #93 `3252–3707 ms` 快 `~1.30–1.74 s`、较 PR #91 `2037–2054 ms` 快 `~70–85 ms`**；距 `1750–1900 ms` 预期差 `~55–120 ms`，原因已定位为后台顺序预读与 `win_ctx` / `ui_shader` / `state` 并发争抢 TF 卡 I/O，详见第 4 节）
  - `uptime_ui`：Reboot #2/#3 为 **`3120–3160 ms`**（对比 PR #91 `3230–3240 ms` 快 `~70–120 ms`、对比 PR #93 `4470–5730 ms` 快 `~1.3–2.6 s`；Reboot #1 因 `uptime_start=1880ms` 为 `3830ms`）
  - `crossfade`：`184–187 ms` 无黑帧；`ui_shader` 继续 `hit`（`7–25 ms` 冷启 / `0 ms` 热启）；静置后 CPU（`schedutil`，`adb` 唤醒采样 `816 MHz`）/ DMC（`dmc_ondemand@324 MHz`）/ GPU（`simple_ondemand@300 MHz`）三频正常回落。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [x] **内存核验**：采样 `/proc/$(pidof fluxui)/status`（`VmRSS`、`RssAnon`、`RssFile`）及 `smaps` 中 3 个字体映射的 `Private_Dirty`，确认 `RssAnon` 仍保持 **`18.4 MB`**（`18,360–18,376 kB`，较 PR #91 `37,520 kB` 省 **`~19.1 MB`**）且 3 个字体映射 `Private_Dirty = 0 kB`。
- [x] **基础回归**：确认 `evdev=3`、抓帧目视确认主界面中文/符号清晰无缺字/错位；GBA 启动/存档自动加载/退出自动保存正常（物理手持 `BACK` 退出返回主界面可由用户按需复核）。

## 3. 上轮实机验收基线（PR #91 & PR #93）
- **PR #91（Run #541，`fs::read`）**：`uptime_ui = 3230–3240 ms`，`total = 2037–2054 ms`，`dlopen = 1072–1095 ms`，`sdl = 1568–1583 ms`，`first_render = 50–54 ms`（`topbar = 0 ms`），`RssAnon = 37,520 kB`。
- **PR #93（Run #545，`mmap`+`madvise`）**：`dlopen = 746–768 ms`，`sdl = 1339–1376 ms`，`canvas = 0 ms`，`RssAnon = 18,408–18,432 kB`（`-19.1 MB`），但冷启 `topbar = 1403–1407 ms`、`first_render = 1501–1507 ms`、`total = 3252–3707 ms`、`uptime_ui = 4470–5730 ms`；`drop_caches=3` 下 `topbar = 49–50 ms`、`total = 1882–1923 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：`FluxUI` CI **Run #547**（`51783934671`，`headSha`: `5724ee102cb5852a2f876b85db243463c75933ac`），`fluxui-pocket-ais.zip` → `/opt/fluxui/bin/fluxui`（`10,526,448` B），SHA256 `85a7310025017b6eb88a2f0b7cfbb0ceb121ed63b022ae57efb35c52cceeb457`（本地与真机一致；`/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin` `3,708` B 完整保留）。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（旧版 PR #93 二进制已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr93.bak`，SHA256 `4c5fae73f21d0d30720fb847d7ed1f9f4c08a80199221c9731043e5090426e74`；`stat`/`sysfs` 确认 `/` 与 `/opt/fluxui` 挂载于 TF 卡 `/dev/mmcblk1p2`（`179:98`）、`/mnt/sdcard` 挂载于 TF 卡 `/dev/mmcblk1p4`（`179:100`），全程零写入 `/dev/mmcblk0`）。
- **2.1 冷启动 3 次实测明细**：[x] PASS（核心目标 `topbar` 缺页阻塞已 100% 消除、`total` 与 `uptime_ui` 均显著优于 PR #91 与 PR #93；仅 `win_ctx`/`ui_shader`/`state` 并发争抢使 `total` 比理想下界 `1750–1900 ms` 高出 `~55–120 ms`，详见下方根因定位）
  - 汇总表（单位均为 `ms`，除 `majflt`）：

| 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `dlopen` | `sdl_init` | `win_ctx` | `ui_shader` | `hp` | `evdev` | `canvas` | `state` | `first_render` (`topbar`) | `crossfade` | `majflt` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| PR #91 基线（#2/#3/#4） | `1200` | `3230–3240` | `2037–2054` | `128–130` | `69–83` | `1568–1583` | `1072–1095` | `102–105` | `81–82` | `2 (hit)` | `283–300` | `0` | `0` | `2` | `50–54 (0)` | `184` | — |
| PR #93 冷启 #3（`madvise`） | `1220` | `4470` | `3252` | `127` | `67` | `1348` | `757` | `155` | `92` | `6 (hit)` | `331` | `0` | `0` | `2` | `1501 (1403)` | `185` | `475` |
| PR #93 `drop_caches=3` #2 | `69830` | `71700` | `1882` | `85` | `63` | `1373` | `804` | `116` | `93` | `5 (hit)` | `348` | `0` | `0` | `2` | `151 (49)` | `185` | `497` |
| **PR #94 冷启 #1（PID 230）** | `1880` | `3830` | **`1955`** | `114` | `67` | `1496` | **`754`** | `171` | **`202`** | **`25 (hit)`** | `335` | `0` | **`0`** | `21` | **`51 (1)`** | `184` | **`430`** |
| **PR #94 冷启 #2（PID 236）** | `1210` | **`3160`** | **`1965`** | `107` | `66` | `1528` | **`772`** | `171` | **`205`** | **`25 (hit)`** | `347` | `0` | **`0`** | `4` | **`53 (1)`** | `184` | **`431`** |
| **PR #94 冷启 #3（PID 233）** | `1160` | **`3120`** | **`1973`** | `119` | `68` | `1497` | **`763`** | `161` | **`199`** | **`7 (hit)`** | `355` | `0` | **`0`** | `30` | **`51 (1)`** | `187` | **`430`** |
| PR #94 `drop_caches=3`（PID 1790） | `98390` | `100350` | `1963` | `85` | `64` | `1508` | `797` | `138` | **`212`** | **`15 (hit)`** | `339` | `0` | `0` | **`47`** | **`52 (1)`** | `186` | **`452`** |
| PR #94 热页缓存 #1（PID 1461） | `81380` | `81860` | **`483`** | `22` | `63` | `148` | `23` | `63` | `6` | `0 (hit)` | `45` | `6` | `0` | `0` | `47 (1)` | `185` | `0` |
| PR #94 热页缓存 #2（调试钩子） | `181180` | `181660` | **`479`** | `19` | `65` | `146` | `24` | `60` | `6` | `0 (hit)` | `47` | `5` | `0` | `0` | `48 (1)` | `183` | — |

  - `baseos-boot.log` 菜单时间：冷启 #1 `1.55 s`（总 `2.64 s`），冷启 #2 `0.87 s`（总 `1.96 s`），冷启 #3 `0.83 s`（总 `1.91 s`）。
  - 静置 5–10s 后三频回落：[x] 正常（启动瞬间 `cpu_pre/cpu_post=performance@2016MHz`；静置后 CPU 切换为 `schedutil`，`adb` 唤醒采样 `816 MHz` / `1008 MHz`，DMC `dmc_ondemand@324 MHz`，GPU `simple_ondemand@300 MHz`）。
- **2.2 字体 `mmap` 内存与基础回归**：[x] PASS
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
    - 冷启 #1（PID 230）：`VmRSS=77,396 kB`、`RssAnon=18,376 kB`、`RssFile=59,020 kB`
    - 冷启 #2（PID 236）：`VmRSS=77,328 kB`、`RssAnon=18,360 kB`、`RssFile=58,968 kB`
    - 冷启 #3（PID 233）：`VmRSS=77,348 kB`、`RssAnon=18,376 kB`、`RssFile=58,972 kB`
    - `drop_caches=3`（PID 1790）：`VmRSS=77,348 kB`、`RssAnon=18,372 kB`、`RssFile=58,976 kB`
    - 热页缓存 #1（PID 1461）：`VmRSS=77,632 kB`、`RssAnon=18,468 kB`、`RssFile=59,164 kB`
    - 3 个字体 `smaps` 映射（冷启 #1/#2/#3 均一致）：
      - `NotoSansCJKsc-Regular.otf`（`Size=16056 kB`）：`Rss=4380 kB`, `Private_Clean=4380 kB`, **`Private_Dirty=0 kB`**
      - `NotoEmoji-Regular.ttf`（`Size=1940 kB`）：`Rss=152–196 kB`, `Private_Clean=152–196 kB`, **`Private_Dirty=0 kB`**
      - `NotoSansSymbols2-Regular.ttf`（`Size=1208 kB`）：`Rss=124 kB`, `Private_Clean=124 kB`, **`Private_Dirty=0 kB`**
  - 渲染与 `evdev=3` / GBA 交互确认：
    - `evdev=3` 就绪：`FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`。
    - 主界面 `cover-gallery` 抓帧目视复核（临时开启 `FLUXUI_TEST_HOOK=1` 获取 `GET /api/debug/screenshot`，`428,890 B` PNG，结束后已还原常态重启）：顶栏（`Flux 全部 最近 收藏 掌机 卡带 光盘 街机 移植`、`53% 12:30`）、标题与游戏名（`Game Boy Advance`、`1 / 5 · GBA`、`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`）、参数与统计符号（`GBA · 240×160 · 3:2 · ARM7TDMI · 60Hz`、`核心: mgba · 游玩: 7m (21 次)`）、底栏按键提示（`A 启动 B 返回 X 搜索 Y 平台 SEL 收藏 ST 核心/云 BACK 菜单`）均清晰完整，零缺字/方框/错位。
    - GBA 进退验证（*N 逆转裁判3[简] CGP小组*）：经 `POST /api/debug/input` `{"action":"confirm"}` 启动正常（`loaded SRAM 32768 bytes`、核心加载 `272 ms`、`prewarm_ms=10ms`、`auto-loaded resume.state (430144 bytes) in 3ms (prewarmed)`、`GhostPass=68ms` / `GlowPass=91ms` / `GameShader=252ms` / `OverlayShader=35ms` 均正常编译、游戏态 DVFS 升至 CPU `1416 MHz` / DMC `528 MHz` / GPU `600 MHz`）；经 `SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)`，随后已完整还原原始 `.resume.state`/`.resume.state.png`/`.srm` 与 `cloud_sync.toml`/`play_stats.toml`/`user.toml`，清理 `/tmp` 临时脚本并重启常态 FluxUI（PID 3632）。
- **发现的问题 / 关键日志片段**：
  1. **【核心结论 #1：PR #94 顺序预读彻底消除冷启 `topbar = 1.4s` 缺页阻塞，同时 100% 保住 `mmap` `-19.1 MB` `RssAnon`】**：
     - 冷启 3 次全部稳定：`first_render = 51–53 ms`（`topbar = 1 ms`、`list = 7 ms`、`decl.text = 0 ms`、`decl.keys = 0 ms`），`majflt = 430–431`（较 PR #93 的 `475` 降 **`44–45`**），`canvas = 0 ms`，`RssAnon = 18,360–18,376 kB`（`Private_Dirty = 0 kB`）。
     - 相比 PR #93，冷启 `total` 从 **`3252–3707 ms → 1955–1973 ms`**（快 **`1.30–1.74 s`**），`uptime_ui`（#2/#3）从 **`4470–5730 ms → 3120–3160 ms`**，且全面快于 PR #91（`total 2037–2054 ms`、`uptime_ui 3230–3240 ms`、`RssAnon 37,520 kB`）。
  2. **【新发现 · PR #95 冲刺 3.0s 线的绝佳优化点：`19.2 MB` 顺序预读与 `win_ctx` / `ui_shader` / `state` 争抢 TF 卡队列（`+120–150 ms`）】**：
     - 对比 **PR #93 vs PR #94 同条件 `drop_caches=3`**（排除早期开机 `dwc3`/`mali`/`EXT4` 干扰），结果一目了然：
       - `win_ctx`：`93 ms` → **`212 ms`**（**`+119 ms`**）
       - `sdl_init`：`116 ms` → **`138 ms`**（**`+22 ms`**）
       - `ui_shader`：`5 ms` → **`15 ms`**（**`+10 ms`**）
       - `state` join：`2 ms` → **`47 ms`**（**`+45 ms`**）
       - 冷启 #1/#2/#3 亦 100% 复现：`win_ctx` 从 PR #93 的 `92 ms` 稳定涨至 **`199–205 ms`**（**`+107–113 ms`**），`ui_shader` 涨至 `7–25 ms`，`state` 涨至 `4–30 ms`。
     - 原因：后台 `Canvas::new()` 在 `dlopen` 一结束就立刻发起 `19.2 MB` 顺序 `read`（`/dev/mmcblk1p2`），正好与主线程 `sdl_init` / `win_ctx`（Mali EGL 上下文初始化）/ `ui_shader` 读取缓存 / `state` 线程争抢同一张 TF 卡 I/O 队列。
     - **后续建议（供 PR #95 评估）**：在 `Canvas::new()` 预读线程内加一个轻量 `AtomicBool` 门控或延迟（等待主线程完成 `win_ctx` / `ui_shader` 进入 `handoff_present` 再启动 `19.2 MB` 顺序预读，因为 `handoff_present` 窗口仍有 `335–355 ms` 足够藏入预读），有望把 `win_ctx` 拉回 `~92 ms`、`state` 拉回 `~2 ms`，将 FluxUI `total` 进一步压至 **`~1780–1830 ms`**、`uptime_ui` 稳进 **`< 3.0 s`（`~2.94–2.99 s`）**。
  3. **【关键日志片段 · PR #94 冷启 #3（PID 233）】**：
     ```text
     FluxUI boot_timing: uptime_start=1160ms uptime_ui=3120ms total=1973ms (pre_ui=119ms fb0=68ms sdl=1497ms canvas=0ms state=30ms assets=0ms audio=13ms sys_web=5ms first_render=51ms crossfade=187ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1142ms (dlopen=763ms sdl_init=161ms win_ctx=199ms gles_dlopen=0ms ui_shader=7ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=355ms first_render=50ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段 · PR #94 `drop_caches=3`（PID 1790）】**：
     ```text
     FluxUI boot_timing: uptime_start=98390ms uptime_ui=100350ms total=1963ms (pre_ui=85ms fb0=64ms sdl=1508ms canvas=0ms state=47ms assets=0ms audio=13ms sys_web=5ms first_render=52ms crossfade=186ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1169ms (dlopen=797ms sdl_init=138ms win_ctx=212ms gles_dlopen=0ms ui_shader=15ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=339ms first_render=51ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【关键日志片段 · PR #94 热页缓存 #1（PID 1461）】**：
     ```text
     FluxUI boot_timing: uptime_start=81380ms uptime_ui=81860ms total=483ms (pre_ui=22ms fb0=63ms sdl=148ms canvas=0ms state=0ms assets=0ms audio=12ms sys_web=2ms first_render=47ms crossfade=185ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=102ms (dlopen=23ms sdl_init=63ms win_ctx=6ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=6ms gles=3) handoff_present=45ms first_render=46ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=2ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
