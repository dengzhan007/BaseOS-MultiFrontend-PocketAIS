# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #93：只读 `mmap` 字体 `madvise(MADV_WILLNEED)` 顺序预读）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #545 部署与实机冷启动/热缓存/`drop_caches=3` 对照/内存/渲染验收回填，交回上游审阅；**未合并 PR**）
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
- [x] **完整冷/重启 3 次**（外加 1 次热页缓存对照及 `drop_caches=3` 三版本横评）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing`、`boot_timing_detail` 及 `/proc/$(pidof fluxui)/stat` 中的 `majflt`。
- [x] **关键指标对比（对比 PR #91 / PR #92 基线）**：
  - `dlopen`：保持 **`746–768 ms`**（达标，未回退到 PR #91 的 `1072–1095 ms`）
  - `majflt`：PR #92 `479` → 实测 **`475`**（仅降 **4**；`drop_caches=3` 下 PR #92 `501` → PR #93 `497`，而 PR #91 亦有 `437`）
  - `first_render`（`topbar`）：PR #92 `1514–1887 ms`（`1414–1787 ms`）→ 实测冷启仍为 **`1501–1507 ms`（`1403–1407 ms`）**（**未达标**；但 **`drop_caches=3` 下仅 `150–155 ms`（`49–50 ms`）**，详见第 4 节重大定位）
  - `canvas` / `state` / `evdev` join 等待耗时：实测 **`0 / 2 / 0 ms`**（达标）
  - FluxUI `total`：实测冷启 **`3252–3707 ms`**（**未达标**；`drop_caches=3` 下 **`1882–1923 ms`**，较 PR #91 同条件 `2108 ms` 快 `~200 ms`）
  - `uptime_ui`：实测冷启 **`4470–5730 ms`**（**未达标**，未跌破 3 秒）
  - `crossfade`：`182–186 ms` 无黑帧（达标）；`ui_shader` 继续 `hit`（`3–7 ms` 冷启 / `0 ms` 热启）；静置后 CPU/GPU/DMC 三频正常回落。

### 2.2 字体 `mmap` 内存与基础回归（必测）
- [x] **内存核验**：采样 `/proc/$(pidof fluxui)/status`（`VmRSS`、`RssAnon`、`RssFile`）及 `smaps` 中 3 个字体映射的 `Private_Dirty`，确认 `RssAnon` 仍保持 **`18.4 MB`**（`18,408–18,432 kB`，较 PR #91 省 **`~19.1 MB`**）且字体页全部为干净 `Private_Clean` / `RssFile`（`Private_Dirty = 0 kB`）。
- [x] **基础回归**：确认 `evdev=3`、抓帧确认主界面中文/符号清晰无缺字/错位；GBA 启动/存档自动加载/退出自动保存正常（物理手持 `BACK` 退出返回主界面与实体按键手感待用户按需复核）。

## 3. 上轮实机验收基线（PR #91 Run #541 & PR #92 Run #543）
- **PR #91（Run #541）**：`uptime_ui = 3230–3240 ms`，`total = 2037–2054 ms`，`dlopen = 1072–1095 ms`，`sdl = 1568–1583 ms`，`first_render = 50–54 ms`（`topbar = 0 ms`），`RssAnon = 37,520 kB`。
- **PR #92（Run #543）**：`dlopen = 739–757 ms`，`sdl = 1317–1345 ms`，`canvas = 0 ms`，`state = 2 ms`，`evdev = 0 ms`，`RssAnon = 18,412–18,424 kB`（`-19.1 MB`），但冷启 `majflt = 479` 导致 `topbar = 1414–1787 ms`、`first_render = 1514–1887 ms`、`total = 3231–3601 ms`、`uptime_ui = 4440–4780 ms`；热页缓存 `majflt = 0`、`topbar = 1 ms`、`total = 474–495 ms`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
    - `FluxUI` CI **Run #545**（`51779870004`，commit `c619c1bc365ad3d607221b2a1cd093ba393d4fa3`）`fluxui-pocket-ais.zip`（`22,780,121 B`，SHA256 `12abb23973b735bf6ebbb55395a9d3ba821af7f56172afe70b84ce056041bf03`）
    - 新版 PR #93 `/opt/fluxui/bin/fluxui`：`10,526,448 B`，SHA256 `4c5fae73f21d0d30720fb847d7ed1f9f4c08a80199221c9731043e5090426e74`（原子替换 `fluxui.new` → `mv` + `chmod 755` + `sync`，设备端 `sha256sum` 校验一致；确认二进制含 `madvise` 符号，不含 `posix_fadvise`）
    - 已有 shader 缓存保留完好：`/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（`3,708 B`）
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是
    - PR #92 备份：`/mnt/sdcard/_bak_frontends_verify/fluxui-pr92.bak`（`10,526,448 B`，SHA256 `eacab0843caa34f429d7330ab11d63ba5babecd052272bb665639c0251fdeb27`）
    - `stat -c %d` 实测：`/` 与 `/opt/fluxui/bin/fluxui` 为 `45922`（`179:98` = `/dev/mmcblk1p2`）、`/data` 为 `45923`（`179:99` = `/dev/mmcblk1p3`）、`/mnt/sdcard` 为 `45924`（`179:100` = `/dev/mmcblk1p4`）；`/dev/mmcblk0p3` 仅 `ro` 挂载于 `/run/emmc-boot`，全程零写入 `/dev/mmcblk0`。
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [x] 部分达标 / [ ] FAIL
  - 关键指标汇总表（单位均为 `ms`）：

| 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `dlopen` | `sdl_init` | `win_ctx` | `hp` | `evdev` | `canvas` | `state` | `first_render` (`topbar`) | `crossfade` | `ui_shader` | `majflt` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: |
| PR #91 基线（#2/#3/#4） | `1200` | `3230–3240` | `2037–2054` | `128–130` | `69–83` | `1568–1583` | `1072–1095` | `102–105` | `81–82` | `283–300` | `0` | `0` | `2` | `50–54 (0)` | `184` | `2 (hit)` | — |
| PR #92 基线（Reboot #3） | `1220` | `4440` | `3231` | `120` | `67` | `1317` | `739` | `141` | `97` | `326` | `0` | `0` | `2` | `1518 (1418)` | `183` | `5 (hit)` | `479` |
| **PR #93 Reboot #1**（PID 229） | `2030` | `5730` | `3707` | `591` | `67` | `1339` | **`746`** | `161` | `91` | `329` | `0` | `0` | `2` | **`1503 (1407)`** | `182` | `3 (hit)` | **`475`** |
| **PR #93 Reboot #2**（PID 232） | `1210` | `4480` | `3282` | `124` | `66` | `1376` | **`768`** | `160` | `96` | `337` | `0` | `0` | `2` | **`1507 (1404)`** | `186` | `7 (hit)` | **`475`** |
| **PR #93 Reboot #3**（PID 233） | `1220` | `4470` | `3252` | `127` | `67` | `1348` | **`757`** | `155` | `92` | `331` | `0` | `0` | `2` | **`1501 (1403)`** | `185` | `6 (hit)` | **`475`** |
| **PR #93 热页缓存 #1**（PID 845） | `29800` | `30310` | **`503`** | `44` | `64` | `147` | `23` | `63` | `7` | `47` | `4` | `0` | `0` | **`47 (1)`** | `183` | `0 (hit)` | **`0`** |
| PR #93 热页缓存 #2（`TEST_HOOK`） | `260360` | `260890` | `524` | `57` | `63` | `147` | `23` | `63` | `6` | `40` | `11` | `0` | `0` | `51 (1)` | `188` | `0 (hit)` | — |
| PR #93 热页缓存 #3（还原常态） | `416730` | `417240` | `510` | `48` | `64` | `147` | `23` | `62` | `7` | `36` | `16` | `0` | `0` | `49 (1)` | `183` | `0 (hit)` | — |

  - `baseos-boot.log` 同期记录：Reboot #1 `1.72 s Linux to menu / 2.78 s total`、Reboot #2 `0.91 s / 1.97 s`、Reboot #3 `0.93 s / 1.98 s`（3 次重启均一次正常上线，无 PR #92 Reboot #2 的软重启卡死）。
  - **追加对照实验：`drop_caches=3` 三版本横评**（同设备同 TF 卡，消除早期开机时序变量后）：

| 版本（均 `echo 3 > /proc/sys/vm/drop_caches`） | `dlopen` | `majflt` | `first_render` (`topbar`) | `list` / `rest` / `decl.text` / `decl.keys` | `total` | `RssAnon` |
| --- | ---: | ---: | ---: | --- | ---: | ---: |
| PR #91（`fs::read`，PID 2698，`t=140s`） | `1190` | **`437`** | **`51 (0)`** | `7 / 5 / 0 / 0` | `2108` | `37,612 kB` |
| PR #92（`mmap` 无 `madvise`，PID 1927，`t=87s`） | `800` | **`501`** | **`165 (54)`** | `42 / 29 / 14 / 9` | `1913` | `~18.4 MB` |
| PR #92（`mmap` 无 `madvise`，`t=232s`） | `809` | — | `161 (53)` | `38 / 29 / 15 / 10` | `1909` | `~18.4 MB` |
| PR #93（`mmap`+`madvise`，PID 1239，`t=52s`） | `802` | **`497`** | **`155 (50)`** | `38 / 25 / 12 / 9` | **`1907`** | `~18.4 MB` |
| PR #93（`mmap`+`madvise`，PID 1590，`t=70s`） | `804` | **`497`** | **`150 (49)`** | `36 / 25 / 12 / 9` | **`1882`** | `~18.4 MB` |
| PR #93（`mmap`+`madvise`，`t=227s`） | `810` | — | `155 (50)` | `38 / 24 / 11 / 9` | `1923` | `~18.4 MB` |

  - **静置 5–10s 后三频回落**：[x] 正常（启动期 `cpu_pre/cpu_post=performance@2016MHz`；`uptime≈17.5s` 采样：Reboot #1/#2 CPU `schedutil@816MHz` / DMC `dmc_ondemand@324MHz` / GPU `simple_ondemand@300MHz`；Reboot #3 CPU `schedutil@1008MHz` / DMC `324MHz` / GPU `300MHz`）。
- **2.2 字体 `mmap` 内存与基础回归**：[x] PASS
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty` 核验：

| 指标 | PR #91 基线 | PR #93 Reboot #1（PID 229） | PR #93 Reboot #2（PID 232） | PR #93 Reboot #3（PID 233） | PR #93 热缓存 #1（PID 845） |
| --- | ---: | ---: | ---: | ---: | ---: |
| `VmRSS` | `91,640 kB` | `77,036 kB` | `77,064 kB` | `77,024 kB` | `77,080 kB` |
| `RssAnon` | **`37,520 kB`** | **`18,408 kB`**（`-19.1 MB`） | **`18,432 kB`**（`-19.1 MB`） | **`18,412 kB`**（`-19.1 MB`） | **`18,324 kB`**（`-19.2 MB`） |
| `RssFile` | `54,120 kB` | `58,628 kB` | `58,632 kB` | `58,612 kB` | `58,756 kB` |
| `VmSize` | `1,141,648 kB` | `1,144,804 kB` | `1,144,820 kB` | `1,144,804 kB` | `1,079,284 kB` |

    - `smaps` 核验（PID 229 & PID 233 一致，合计 `Private_Dirty = 0 kB`，均为 `r--p` 只读 `Private_Clean` 映射）：
      - `NotoSansCJKsc-Regular.otf`（`Size=16056 kB`）：`Rss=4072 kB`, `Private_Clean=4072 kB`, `Private_Dirty=0 kB`（热缓存 `4108 kB`）
      - `NotoEmoji-Regular.ttf`（`Size=1940 kB`）：`Rss=168 kB`, `Private_Clean=168 kB`, `Private_Dirty=0 kB`（热缓存 `204 kB`）
      - `NotoSansSymbols2-Regular.ttf`（`Size=1208 kB`）：`Rss=124 kB`, `Private_Clean=124 kB`, `Private_Dirty=0 kB`
  - 渲染与 `evdev=3` / GBA 交互确认：
    - 主界面 `cover-gallery` 抓帧目视复核（`428,800 B` PNG，`FLUXUI_TEST_HOOK=1` 临时开启，结束后已还原常态重启）：顶栏（`Flux 全部 最近 收藏 掌机 卡带 光盘 街机 移植`、`33% 11:59`）、游戏名（`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`）、参数符号（`240×160 · 3:2 · ARM7TDMI · 60Hz`）、底栏按键提示（`A 启动 B 返回 X 搜索 Y 平台 SEL 收藏 ST 核心/云 BACK 菜单`）清晰完整，零缺字/方框/错位。
    - `evdev=3` 就绪：`FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`。
    - GBA 进退验证（*N 逆转裁判3[简] CGP小组*）：经 `/api/debug/input` `confirm` 启动正常（`273ms` 加载、`prewarm=10ms`、自动加载 `resume.state` `430,144 B` 仅 `3ms`、`GhostPass=58ms` / `GlowPass=92ms` / `GameShader=250ms` / `OverlayShader=35ms` 均正常编译、DVFS 升至 CPU `1200 MHz` / DMC `798 MHz` / GPU `600 MHz`）；经 `SIGTERM` 退出正常触发 `auto-saved resume.state on exit (430144 bytes)` 并完整还原原始存档/`user.toml`/`play_stats.toml` 后重启 PR #93 常态运行。（注：`ingame.rs` 不消费 `debug_input_rx`，故本次未远程触发游戏内 `BACK` 菜单返回主界面，实体按键与手动 `BACK` 返回可由用户按需复核。）
- **发现的问题 / 关键日志片段**：
  1. **【核心结论 #1：`madvise(MADV_WILLNEED)` 未把 `16.4 MB` 字体完整预读进页缓存】**：
     - 实测证据（Linux `5.10.226`，`CONFIG_ADVISE_SYSCALLS=y`，`/sys/block/mmcblk1/queue/read_ahead_kb=128`）：
       - `drop_caches=3` 后直接 `time cat /opt/fluxui/assets/fonts/NotoSansCJKsc-Regular.otf > /dev/null`：**`0.29 s`**（`~56 MB/s`，`Cached` `+16,252 kB`）。
       - `drop_caches=3` 后启动 **PR #93**（含 `madvise`）再立即 `time cat NotoSansCJKsc-Regular.otf > /dev/null`：**`0.18 s`**。
       - `drop_caches=3` 后启动 **PR #92**（无 `madvise`）再立即 `time cat NotoSansCJKsc-Regular.otf > /dev/null`：**`0.19 s`**。
     - `0.18 s` vs `0.19 s` 证明 `madvise(MADV_WILLNEED)` 几乎未多预读字体页（那 ~0.10 s 差值正是 `ab_glyph` 首帧已缺页换入的 `4,072 kB`）；`majflt` 也仅减少 **4**（冷启 `479 → 475`，`drop_caches=3` `501 → 497`）。
  2. **【核心结论 #2：真正导致冷启 `topbar = 1403–1407 ms` 的不是 `475` 次 font 缺页，而是早期开机 `t≈2.7–4.2s` 窗口内 `mmap` 首帧缺页触发 `~1.35s` 阻塞等待！】**：
     - **证据 A（`majflt` 拆分）**：`drop_caches=3` 下 PR #91（`fs::read`）也有 `majflt = 437`（`fluxui` + `libSDL2` + `libmali`），`mmap` 字体仅额外增加 **`~60` 次 `majflt`**（`497 - 437 = 60`）。
     - **证据 B（`topbar` 时间对比）**：在 `drop_caches=3` 下，**PR #92 与 PR #93 的 `topbar` 均只有 `49–54 ms`（`first_render=150–165 ms`，`total=1882–1923 ms`，已经比 PR #91 同条件 `2108 ms` 快 `~200 ms`！）**，而 `list=36–38ms`、`rest=24–25ms`、`decl.text=11–12ms`、`decl.keys=9ms` 与真实重启几乎完全一致；**唯有 `topbar` 在真实重启时暴涨 `+1350 ms`（`49–50 ms → 1403–1407 ms`）**。
     - **证据 C（非 CPU 开销）**：真实重启时 `utime/stime` 为 `14/30–31`（140/300–310 ms），反而**低于** `drop_caches=3` 时的 `18–20/40`，证明这 `~1.35 s` 是 `render_layout_category_bar` / `StatusBar` 首次字形查表缺页时在内核态发生的 **I/O 阻塞等待**（对照 `dmesg`，真实重启在 `t=2.77–3.88s` 正值 `dwc3` USB 复位、`mali` 初始化与 `EXT4-fs (mmcblk0p4)` 挂载期，与 `first_render` 窗口 `2.76–4.26s` 完全重合）。
     - **后续修复建议（供 PR #94 评估）**：在 `dlopen` 后的后台 `Canvas::new()` 线程内，放弃不可靠的 `madvise(MADV_WILLNEED)`，改为显式顺序读入丢弃缓冲区（例如 `std::io::copy(&mut file, &mut std::io::sink())` 或分块 `read` 至栈上 64 KB buffer，冷读 `16.4 MB` 实测仅需 **`~290 ms`**，可完整藏入 `sdl_init + win_ctx + hp ≈ 564 ms` 窗口），既能保证字体 100% 进入干净页缓存 `RssFile`（保持 `RssAnon = 18.4 MB`、`Private_Dirty = 0`），又能彻底避免 `first_render` 在 `t=2.7–4.2s` 撞上随机缺页阻塞，理论 `total ≈ 1800 ms`、`uptime_ui ≈ 3.0 s`（同时也可排查 `baseos` / `EXT4-fs (mmcblk0p4)` 在 `t=3.88s` 附近触发的并发负载）。
  3. **【关键日志片段 · PR #93 Reboot #3】**：
     ```text
     FluxUI boot_timing: uptime_start=1220ms uptime_ui=4470ms total=3252ms (pre_ui=127ms fb0=67ms sdl=1348ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=1501ms crossfade=185ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1017ms (dlopen=757ms sdl_init=155ms win_ctx=92ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=331ms first_render=1500ms (theme=cover-gallery mode=decl bg=30ms topbar=1403ms list=35ms stage=1ms cover=0ms/0 rest=24ms decl=(img=0ms icon=3ms text=11ms keys=9ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **【关键日志片段 · PR #93 `drop_caches=3` #2（PID 1590）】**：
     ```text
     FluxUI boot_timing: uptime_start=69830ms uptime_ui=71700ms total=1882ms (pre_ui=85ms fb0=63ms sdl=1373ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=5ms first_render=151ms crossfade=185ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1025ms (dlopen=804ms sdl_init=116ms win_ctx=93ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=348ms first_render=150ms (theme=cover-gallery mode=decl bg=28ms topbar=49ms list=36ms stage=2ms cover=0ms/0 rest=25ms decl=(img=0ms icon=3ms text=12ms keys=9ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【关键日志片段 · PR #93 热页缓存 #1（PID 845）】**：
     ```text
     FluxUI boot_timing: uptime_start=29800ms uptime_ui=30310ms total=503ms (pre_ui=44ms fb0=64ms sdl=147ms canvas=0ms state=0ms assets=0ms audio=12ms sys_web=1ms first_render=47ms crossfade=183ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=100ms (dlopen=23ms sdl_init=63ms win_ctx=7ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=4ms gles=3) handoff_present=47ms first_render=47ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=2ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
