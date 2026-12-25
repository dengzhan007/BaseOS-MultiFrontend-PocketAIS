# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #92：开机 TF 卡 I/O 错峰 + 只读 `mmap` 字体）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #543 部署与实机冷启/热缓存/内存/渲染验收回填，交回上游审阅；**未合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `c93187011a6d2f51a3f7aa52667ed763b75a23a1`（已合入 [FluxUI PR #92](https://github.com/dengzhan007/FluxUI/pull/92)）
  - **目标 CI 产物**：`FluxUI` CI **Run #543**（`51765601447`，`https://github.com/dengzhan007/FluxUI/actions/runs/51765601447`）中的 `Build Pocket AIS (aarch64)` 产物
- **核心改动摘要**：
  1. **错峰调度 `Canvas::new()` 与 `AppState::new()`（`sdl2/mod.rs`、`ui/mod.rs`）**：
     - 新增 `SdlVideo::open_with_post_dlopen_hook`，在 `Library::new("libSDL2-2.0.so.0")` 完成瞬间触发回调；`EvdevDevice::open_all` 仍与 `dlopen` 并行（仅访问 devtmpfs/sysfs，不争抢 TF 卡）。
     - `run_ui()` 在 `on_after_dlopen` 回调内启动 `Canvas::new()` 和 `AppState::new()`，消除 PR #91 实机定位到的 `+325 ms` TF 卡（`mmc1`）读带宽争抢，同时让两个线程继续完整隐藏在 `sdl_init`（~105 ms）+ `win_ctx`（~82 ms）+ `handoff_present`（~299 ms）≈ `486 ms` 窗口内。
  2. **只读 `mmap` 按需分页加载字体（`canvas.rs`）**：
     - Unix 平台改用 `libc::mmap(PROT_READ, MAP_PRIVATE)` + `ab_glyph::FontArc::try_from_slice` + 进程级 `MMAP_FONT_CACHE`（按 `(canonical_path, len, mtime)` 去重），消除启动时一次性 `fs::read` 18.8 MB 字体（`NotoSansCJKsc-Regular.otf` 15.7M + `NotoEmoji` 1.9M + `NotoSansSymbols2` 1.2M）与私有堆拷贝；无效字体或并发重复映射安全 `munmap`，失败自动回退 `fs::read`。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份旧版 PR #91 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #543**（`51765601447`）的 `Build Pocket AIS (aarch64)` 产物包（含新 `fluxui` aarch64 二进制）。
2. 通过 `adb` 备份设备上现有 PR #91 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr91.bak`），替换 `/opt/fluxui/bin/fluxui` 并 `chmod +x` + `sync`。
3. 保留已有 shader 缓存 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin`（本次不改动 shader，应继续 `hit`）。

## 2. 核心验收清单

### 2.1 冷启动耗时与 TF 卡 I/O 错峰验证（必测 · 核心目标）
- [x] **完整冷/重启 3 次**（外加 1 次热页缓存对照）：抓取 `/tmp/fluxui.log` 与 `/mnt/sdcard/baseos-boot.log` 中的 `boot_timing` 与 `boot_timing_detail`。
- [x] **关键指标对比（对比 PR #91 / BaseOS PR #63 基线）**：
  - `dlopen`：基线 `1072–1095 ms` → 实测 **`739–757 ms`**（达成，收回 **`~323–356 ms`** I/O 争抢）
  - `canvas` / `state` / `evdev` join 等待耗时：实测 **`0 / 2 / 0 ms`**（达成，错峰后仍完整隐藏在 `~564–575 ms` 窗口内）
  - FluxUI `total`：基线 `2037–2054 ms` → 实测 **`3231–3721 ms`**（**未达标**：受冷启字体 `mmap` 随机缺页风暴影响，`first_render` 涨至 `1514–1887 ms`，详见第 4 节）
  - `uptime_ui`：基线 `3230–3240 ms` → 实测 **`4440–5760 ms`**（**未达标**，未跌破 3 秒；但扣除 `topbar` 缺页尖峰后理论值约 `~2.98 s`）
  - `crossfade`：`183–187 ms`（达标）；`ui_shader` 继续 `hit`（`5–6 ms` 冷启 / `0 ms` 热启）；启动静置 5–10s 后 CPU/GPU/DMC 三频正常回落。

### 2.2 字体 `mmap` 内存与渲染回归（必测）
- [x] **内存核验**：开机进入主界面后采样 `/proc/$(pidof fluxui)/status`（`VmRSS`、`RssAnon`、`RssFile`）、`smaps` 及 `/proc/$(pidof fluxui)/maps | grep fonts`，确认 3 个字体文件以 `r--p` 只读 `mmap` 映射，且 `RssAnon` 较 PR #91 直降 **`19.1 MB`**（无 18.8 MB 字体堆拷贝）。
- [x] **渲染与交互回归**：
  - 抓帧确认主界面（`cover-gallery`）中文游戏名、底栏按键符号、系统设置菜单文字渲染清晰，无缺字/方框/错位/崩溃。
  - 确认开机 `evdev=3`（`/dev/input/event{0,1,3,4}` 已打开）；用户手持确认物理按键响应正常、3 次游戏进出返回主界面无异常（`resume.state` 与 SRAM 正常保存）。

## 3. 上轮实机验收基线（FluxUI PR #91 / BaseOS PR #63，Run #541）
- **冷/重启正常样本（Reboot #2 / #3 / #4）**：
  - `uptime_ui`：`3230–3240 ms`（`uptime_start = 1200 ms`）
  - FluxUI `total`：`2037–2054 ms`（`pre_ui = 128–130 ms`、`fb0 = 69–83 ms`、`sdl = 1568–1583 ms`（`sdl_open = 1266–1286 ms` + `handoff_present = 283–300 ms`）、`dlopen = 1072–1095 ms`、`sdl_init = 102–105 ms`、`win_ctx = 81–82 ms`、`ui_shader = 2 ms (hit)`、`evdev = 0 ms`、`canvas = 0 ms`、`state = 2 ms`、`first_render = 50–54 ms`、`crossfade = 184 ms`）。
- **热页缓存对照（×3）**：`total = 510–537 ms`（`dlopen = 23 ms`、`crossfade = 184–188 ms`）。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
    - `FluxUI` CI **Run #543**（`51765601447`）`fluxui-pocket-ais.zip`（`BAE341E30B5B479833AC634F37E7AD499E684CDFBC04613651010798E8CEF4C1`）
    - 新版 PR #92 `/opt/fluxui/bin/fluxui`：`10,526,448 B`，SHA256 `eacab0843caa34f429d7330ab11d63ba5babecd052272bb665639c0251fdeb27`（原子替换 `fluxui.new` → `mv` + `chmod +x` + `sync`；保留 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin` `3708 B`）
    - 旧版 PR #91 备份：`/mnt/sdcard/_bak_frontends_verify/fluxui-pr91.bak`（`10,460,848 B`，SHA256 `d56913e9efb4ec7e74fbb6819db7912f6f3bf01fe8909ecf344b57c28b404784`）
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（`stat -c "%d"` 实测 `/` 与 `/opt/fluxui/bin/fluxui` 为 `45922` = `179:98` 即 `/dev/mmcblk1p2`，`/mnt/sdcard` 为 `45924` = `179:100` 即 `/dev/mmcblk1p4`；全程零写入 eMMC `/dev/mmcblk0`）
- **2.1 冷启动 3 次实测明细**：[ ] PASS / [x] 部分达标 / [ ] FAIL
  - 关键指标汇总表（对比 PR #91 基线）：

| 样本 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl` | `dlopen` | `sdl_init` | `win_ctx` | `hp` | `evdev` | `canvas` | `state` | `first_render` (`topbar`) | `crossfade` | `ui_shader` | `majflt` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: |
| PR #91 基线（#2/#3/#4） | `1200` | `3230–3240` | `2037–2054` | `128–130` | `69–83` | `1568–1583` | `1072–1095` | `102–105` | `81–82` | `283–300` | `0` | `0` | `2` | `50–54 (0)` | `184` | `2 (hit)` | — |
| **PR #92 Reboot #1** | `2050` | `5760` | `3721` | `582` | `68` | `1345` | **`757`** | `136` | `100` | `339` | `0` | `0` | `2` | **`1514 (1414)`** | `187` | `6 (hit)` | — |
| **PR #92 Cold Boot #2**（长按重启后） | `1190` | `4780` | `3601` | `105` | `67` | `1333` | **`750`** | `146` | `92` | `331` | `0` | `0` | `2` | **`1887 (1787)`** | `184` | `6 (hit)` | **`479`** |
| **PR #92 Reboot #3** | `1220` | `4440` | `3231` | `120` | `67` | `1317` | **`739`** | `141` | `97` | `326` | `0` | `0` | `2` | **`1518 (1418)`** | `183` | `5 (hit)` | **`479`** |
| **PR #92 热页缓存 #1** | `110460` | `110940` | **`474`** | `13` | `64` | `147` | `23` | `81` | `6` | `34` | `0` | `0` | `0` | **`48 (1)`** | `184` | `0 (hit)` | **`0`** |
| **PR #92 热页缓存 #2**（`TEST_HOOK`） | `129120` | `129610` | `495` | `52` | `63` | `131` | `23` | `63` | `7` | `35` | `0` | `0` | `0` | `47 (1)` | `183` | `0 (hit)` | — |

  - 单位均为 `ms`；`baseos-boot.log` 同期记录：Reboot #1 `1.74 s Linux to menu / 2.80 s total`、Cold Boot #2 `0.88 s / 1.84 s`、Reboot #3 `0.92 s / 1.97 s`。
  - **I/O 错峰子项达标**：`dlopen` 从 `1072–1095 ms` 降至 **`739–757 ms`**（收回 **`~325–356 ms`**）；`sdl_init + win_ctx + hp` 由 `~486 ms` 略增至 `~564–575 ms`（`+83 ms`，并发隐藏 `Canvas::new()` / `AppState::new()` 的预期成本），净 `sdl` 从 `1568–1583 ms` 降至 **`1317–1345 ms`**（净省 **`~245–265 ms`**）；`canvas=0ms / state=2ms / evdev=0ms` 仍完整隐藏；热页缓存 `total=474–495 ms`（较 PR #91 的 `510–537 ms` 快 `36–63 ms`）。
  - **静置 5–10s 后三频回落**：[x] 正常（启动期 `cpu_pre/cpu_post=performance@2016MHz`；静置采样：Reboot #1 `uptime=7.28s` CPU `schedutil@1008MHz` / DMC `324MHz` / GPU `300MHz`；Reboot #3 `uptime=10.13s` CPU `schedutil@816MHz` / DMC `324MHz` / GPU `300MHz`；`uptime=23.53s` 仍稳在 DMC `324MHz` / GPU `300MHz` / CPU `schedutil@1008MHz`；软休眠时可降至 `powersave@408MHz`）。
- **2.2 字体 `mmap` 内存与渲染回归**：[x] PASS
  - `VmRSS` / `RssAnon` / `RssFile` 与 `maps` 字体映射确认：

| 指标 | PR #91 基线（PID 231） | PR #92 Reboot #1（PID 234） | PR #92 Cold Boot #2（PID 235） | PR #92 Reboot #3（PID 233） | PR #92 热缓存 #1（PID 1779） |
| --- | ---: | ---: | ---: | ---: | ---: |
| `VmRSS` | `91,640 kB` | `77,012 kB` | `77,024 kB` | `77,016 kB` | `77,060 kB` |
| `RssAnon` | **`37,520 kB`** | **`18,412 kB`**（`-19.1 MB`） | **`18,420 kB`**（`-19.1 MB`） | **`18,424 kB`**（`-19.1 MB`） | **`18,316 kB`**（`-19.2 MB`） |
| `RssFile` | `54,120 kB` | `58,600 kB` | `58,604 kB` | `58,592 kB` | `58,744 kB` |
| `VmSize` | `1,141,648 kB` | `1,144,808 kB` | `1,144,820 kB` | — | — |

    - `/proc/$(pidof fluxui)/maps` 确认 3 个字体均为 `r--p` 只读 `mmap`（且文件 fd 在映射后已正常关闭，零 fd 泄漏）：
      ```text
      7f9b052000-7f9c000000 r--p 00000000 b3:62 142  /opt/fluxui/assets/fonts/NotoSansCJKsc-Regular.otf
      7fa405b000-7fa4240000 r--p 00000000 b3:62 141  /opt/fluxui/assets/fonts/NotoEmoji-Regular.ttf
      7fac032000-7fac160000 r--p 00000000 b3:62 143  /opt/fluxui/assets/fonts/NotoSansSymbols2-Regular.ttf
      ```
    - `smaps` 实测（PID 235，合计映射 `19,204 kB`，实际换入 **`4,344 kB` / 22.6%**，`Private_Dirty=0 kB`）：
      - `NotoSansCJKsc-Regular.otf`：`Size=16056 kB`, `Rss=4068 kB`, `Private_Clean=4068 kB`, `Private_Dirty=0 kB`
      - `NotoEmoji-Regular.ttf`：`Size=1940 kB`, `Rss=152 kB`, `Private_Clean=152 kB`, `Private_Dirty=0 kB`
      - `NotoSansSymbols2-Regular.ttf`：`Size=1208 kB`, `Rss=124 kB`, `Private_Clean=124 kB`, `Private_Dirty=0 kB`
  - 字体渲染与交互回归结果：
    - 抓帧（`/api/debug/screenshot`，`FLUXUI_TEST_HOOK=1` 临时启动，结束后已重启恢复常态）：
      - 主界面 `cover-gallery`（`429 KB`）：顶栏中文导航、电量/时间、游戏名（`N 逆转裁判3[简] CGP小组`、`宝可梦水银FC~致150年后的你 Version1.33-fix`）、参数符号（`240×160 · 3:2`）、底栏按键提示（`A 启动 B 返回 X 搜索 Y 平台 SEL 收藏 ST 核心/云 BACK 菜单`）清晰无缺字/方框/错位。
      - 系统设置菜单（`270 KB`）：分类标题、副标题、项数、底栏 `[A] / [B / BACK]`、`Web 管理: 未联网` 渲染完整清晰。
    - `evdev=3`：日志确认 `FluxUI GLES3 ready: 1024x768 (canvas 1024x768), evdev=3, sdl_joy=0`（`/dev/input/event{0,1,3,4}` 已打开）。
    - 游戏进出回归（用户手持实测确认无异常）：GBA《逆转裁判3》连续 3 次启动/退出返回主界面正常（冷加载 `274ms`、热加载 `110–120ms`，`prewarm=3–7ms`，退出均正常写出 `auto-saved resume.state` `430144–528448 bytes` 与 SRAM `32768–131072 bytes`；运行期间 `GhostPass/GlowPass/GameShader/OverlayShader` 正常编译，DMC/GPU 升频至 `528MHz`/`400MHz`）。
- **发现的问题 / 关键日志片段**：
  1. **【核心回退定位 · 供 PR #93 修复】冷启字体只读 `mmap` 触发随机缺页风暴（`majflt=479`，`topbar=1414–1787 ms`）**：
     - 现象：冷启 `first_render` 从 PR #91 的 `50–54 ms` 飙升至 **`1514–1887 ms`**（`topbar` 独占 `1414–1787 ms`，`list` 由 `7 ms` 涨至 `34–35 ms`，`rest` 由 `4–5 ms` 涨至 `24–26 ms`，`decl.text` 由 `0–1 ms` 涨至 `13 ms`，`decl.keys` 由 `0 ms` 涨至 `8–9 ms`）。
     - 实锤证据：Cold Boot #2 与 Reboot #3 均精准记录 **`majflt = 479`**，而热页缓存对照（PID 1779）为 **`majflt = 0`**、`topbar = 1 ms`、`first_render = 48 ms`、`total = 474 ms`。
     - 根因：PR #91 用 `fs::read` 顺序预读 18.8 MB 字体（Linux VFS 自动大块 read-ahead）；PR #92 改为 `mmap(PROT_READ, MAP_PRIVATE)` 后无顺序预取，`topbar` 首帧字形查找在 `NotoSansCJKsc-Regular.otf` 的 CFF/cmap/hmtx 表间随机跳转，触发 ~479 次同步 SD 卡（`mmc1`）major page fault，吞掉了 I/O 错峰省下的 `~250 ms` 并额外拖慢 **`~1.5 s`**。
     - **优化建议（有望直接跌破 `3.0 s`）**：保留 PR #92 的 `dlopen` 后错峰调度（实测已稳定省 `~250 ms`）与 `mmap` 低 `RssAnon` 优势，同时在 `dlopen` 完成后的后台 `Canvas::new()` 线程中增加顺序预读/提示（如 `madvise(MADV_WILLNEED)` / `readahead(fd, ...)` 或仅预热所需表区域/字形页）——理论上 `uptime_ui` 可从 `4440 ms` 降至 **`1220 + 1763 ≈ 2983 ms`**，正式突破 3 秒大关并保持 `RssAnon` `-19.1 MB`（`MADV_WILLNEED` 仅填充可回收干净页缓存 `RssFile`）。
  2. **【偶发硬件事件记录】Reboot #2 软重启卡死**：在 Reboot #1 后执行 `adb shell 'sync && reboot'` 时，设备出现黑屏、摇杆灯不亮、电源灯常亮红色，超过 90s 未重新上线，经用户长按电源键关机重启恢复（恢复后即为表内 Cold Boot #2，后续 Reboot #3 正常 18s 上线；`dmesg` 无异常）。
  3. **【游戏帧率补充反馈】均衡模式下《逆转裁判3》开头动画仍掉帧**：用户手持确认按键与游戏进出均无异常，但在**均衡模式**下《逆转裁判3》开头动画仍会出现掉帧（与 PR #91 记录的 `four_pass + mix + reflective_bezel` GPU 管线压力现象一致，供后续独立优化评估）。
  4. **【关键日志片段 · PR #92 Reboot #3（最典型冷启样本）】**：
     ```text
     FluxUI boot_timing: uptime_start=1220ms uptime_ui=4440ms total=3231ms (pre_ui=120ms fb0=67ms sdl=1317ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=7ms first_render=1518ms crossfade=183ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=990ms (dlopen=739ms sdl_init=141ms win_ctx=97ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=326ms first_render=1517ms (theme=cover-gallery mode=decl bg=28ms topbar=1418ms list=35ms stage=1ms cover=0ms/0 rest=24ms decl=(img=0ms icon=2ms text=13ms keys=8ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **【关键日志片段 · PR #92 Cold Boot #2】**：
     ```text
     FluxUI boot_timing: uptime_start=1190ms uptime_ui=4780ms total=3601ms (pre_ui=105ms fb0=67ms sdl=1333ms canvas=0ms state=2ms assets=0ms audio=13ms sys_web=7ms first_render=1887ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1001ms (dlopen=750ms sdl_init=146ms win_ctx=92ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=331ms first_render=1886ms (theme=cover-gallery mode=decl bg=29ms topbar=1787ms list=34ms stage=1ms cover=0ms/0 rest=25ms decl=(img=0ms icon=2ms text=13ms keys=9ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  6. **【关键日志片段 · PR #92 热页缓存对照 #1】**：
     ```text
     FluxUI boot_timing: uptime_start=110460ms uptime_ui=110940ms total=474ms (pre_ui=13ms fb0=64ms sdl=147ms canvas=0ms state=0ms assets=0ms audio=13ms sys_web=2ms first_render=48ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=113ms (dlopen=23ms sdl_init=81ms win_ctx=6ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=0ms gles=3) handoff_present=34ms first_render=47ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=8ms stage=0ms cover=0ms/0 rest=2ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
