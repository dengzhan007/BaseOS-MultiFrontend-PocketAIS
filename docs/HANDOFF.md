# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #101：异步 Boot DVFS + `/dev/fb0` `mmap` 快速抓帧，冲刺 `< 3.0 s`）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #562 真机部署与冷启动/DVFS/音频/Web/内存/GBA 验收并回填第 4 节，现交回上游审阅；**禁止直推 `main`，未经用户明确确认禁止合并 PR**）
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
    - `FluxUI` CI **Run #562**（`51887869376`），`fluxui-pocket-ais.zip`（`22,789,085` bytes），SHA256：`baf29733ac58b98daf5523e04b8b002bf25a872d34e8556c8a743f2452d33e90`
    - `/opt/fluxui/bin/fluxui`（`10,526,448` bytes，`/dev/mmcblk1p2`），SHA256：`e7893c903282556feee91b9c34c1dc2a1ce5096d52871cf80822ff7f1ecd72ce`
    - 同包 `launch.sh` / `baseos-frontend.conf` / `config/platforms.toml` / `profiles/pocket-ais.conf` 与设备端 SHA256 完全一致，仅原子替换 `bin/fluxui`（`chmod 755` + `sync`）。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是
    - 原 PR #100 二进制已备份至 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr100.bak`（`10,526,448` bytes，SHA256：`908173a437bc09ff5be86e7917f2ddcc976d61fa77e82ead15603ada07fd6c83`）。
    - GBA 存档与配置已备份至 `/mnt/sdcard/_bak_frontends_verify/gba-saves-pr101/` 与 `/mnt/sdcard/_bak_frontends_verify/cfg-pr101/`。全程仅读写 TF 卡（`/dev/mmcblk1p2` 与 `/dev/mmcblk1p4`），零写入 `/dev/mmcblk0`。
  - `/mnt/sdcard/.fluxui/boot_glyphs.txt` 与 `ui_shader_v1.bin` 核验：
    - `ui_shader_v1.bin`：`3,708` bytes，mtime `Dec 25 07:40`，SHA256 `66de38d7b1d7d48d2e300e900844fa57fd306e97b142c8b9fdc95cf8f91e3b6c`，全过程未修改，每次启动均 `hit`（冷启 `2–6 ms`、热启 `0 ms`）。
    - `boot_glyphs.txt`：`156` bytes，SHA256 `1f1e7c3b41602cc29e6c1fd38d100d9a6c682f9023e976b877e9af7fbf669041`，在全部 3× 冷启 + 2× `drop_caches=3` + 1× 热启期间均保持 `Dec 25 15:55` 未重写且无 `.tmp` 残留（收尾还原 `user.toml` 时曾误触发一次默认主题 `editorial-dark` 启动重写，随后切回 `cover-gallery` 后内容与 SHA256 完全恢复为 `1f1e7c3b...`、`156 B`、无 `.tmp` 残留）。
- **2.1 冷启动 3 次实测明细**：[x] PASS（正式稳定破 `< 3.0 s`！注：物理屏幕 `crossfade` 瞬态色彩建议用户肉眼复核）
  - 核心结论：
    - **✅ 正式稳定跌破 `< 3.0 s`**：常规冷重启 #2 与 #3 **`uptime_ui` 均为 `2940 ms`（`2.94 s`）**，**`total = 1735–1737 ms`**（对比 PR #100 `1801–1804 ms` 净降 **`64–69 ms`**，对比 PR #98 `1816–1821 ms` 净降 **`79–86 ms`**）。
    - **✅ `pre_ui` 与 `fb0` 双双大幅压降**：
      - `pre_ui`：冷启 **`14–15 ms`**（`drop_caches=3`: `13–18 ms`），**热缓存降至 `0 ms`**（对比 PR #100 冷 `43–66 ms` / 热 `41 ms`，净省 **`~30–50 ms`**，证明同步 DVFS sysfs 阻塞已完全脱离主线程）。
      - `fb0`：冷启 **`50–56 ms`**（`drop_caches=3`: `40–48 ms`，热缓存 `48 ms`），对比 PR #100 冷 `73–76 ms` / 热 `63 ms` **净省 `15–36 ms`**，同时去除了 3 MB 中间 `Vec<u8>` 缓冲，使常态 **`RssAnon` 从 `~18.3 MB` 骤降至 `14.66–14.85 MB`（省 `~3.6 MB`！）**。
    - **✅ `dlopen` / `sdl_open` / `hp` 无新增争抢**：冷启 #2/#3 `sdl_open = 1010–1014 ms (dlopen = 774–785 ms, sdl_init = 124–133 ms, win_ctx = 94–96 ms)`、`hp = 410–419 ms`、`gap = 0–1 ms`、`state = 2 ms`、`audio = 0 ms`、`sys_web = 1 ms`、`first_render = 51–52 ms (list = 6 ms)`、`crossfade = 184 ms`、`majflt = 482–483`；后台 `"boot-dvfs"` 在 `first_render` 前均已完成升频（`cpu_pre=performance@2016MHz cpu_post=performance@2016MHz`）。
  - 汇总表（含 3 次冷启 + 2 次 `drop_caches=3` + 1 次热页缓存；单位 `ms`，除 `majflt` 与 `RssAnon`）：

    | 场景 | `uptime_start` | `uptime_ui` | `total` | `pre_ui` | `fb0` | `sdl_open` (`dlopen`/`sdl_init`/`win_ctx`) | `hp` | `gap` | `state` | `audio` | `sys_web` | `first_render` (`list`) | `crossfade` | `majflt` | `RssAnon` |
    | --- | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: |
    | PR #100 基线（Cold #2/#3） | 1210–1230 | 3010–3020 | 1801–1804 | 43–66 | 73–76 | 1001–1017 (`757–781`/`123–140`/`95–97`) | 412–424 | 1 | 2 | 0 | 1 | 50–51 (`6`) | 183–184 | 483 | 18320–18328 kB |
    | **PR #101 Cold #1**（部署后首启, PID 237） | 2030 | 4340 | 2318 | **14** | **50** | 1587 (`1346`/`136`/`93`) | 427 | 1 | 2 | 0 | 1 | 50 (`6`) | 183 | 482 | **14668 kB** |
    | **PR #101 Cold #2**（PID 234） | 1210 | **2940** | **1735** | **14** | **51** | 1010 (`785`/`124`/`94`) | 419 | 1 | 2 | 0 | 1 | 51 (`6`) | 184 | 482 | **14660 kB** |
    | **PR #101 Cold #3**（PID 234） | 1210 | **2940** | **1737** | **15** | **56** | 1014 (`774`/`133`/`96`) | 410 | 0 | 2 | 0 | 1 | 52 (`6`) | 184 | 483 | **14668 kB** |
    | **PR #101 `drop_caches=3` #1**（PID 1308） | 68400 | 70170 | **1777** | **18** | **40** | 1021 (`803`/`113`/`97`) | 414 | 1 | 42 | 0 | 0 | 53 (`7`) | 183 | 504 | **14672 kB** |
    | **PR #101 `drop_caches=3` #2**（PID 1612） | 80020 | 81760 | **1756** | **13** | **48** | 1018 (`804`/`103`/`101`) | 409 | 0 | 28 | 0 | 0 | 51 (`7`) | 185 | 504 | **14676 kB** |
    | **PR #101 Warm #1**（PID 1893） | 90480 | 90900 | **426** | **0** | **48** | 97 (`23`/`57`/`7`) | 44 | 1 | 0 | 0 | 0 | 49 (`7`) | 184 | 0 | **14848 kB** |

  - `baseos-boot.log` 末尾 3 次冷启记录：
    ```text
    1.70 unified FluxUI direct-boot from /opt/fluxui
    1.72 Startup: 1.06 s before Linux, 1.73 s Linux to menu, 2.79 s total (FluxUI)
    0.88 unified FluxUI direct-boot from /opt/fluxui
    0.91 Startup: 1.06 s before Linux, 0.91 s Linux to menu, 1.97 s total (FluxUI)
    0.87 unified FluxUI direct-boot from /opt/fluxui
    0.90 Startup: 0.96 s before Linux, 0.91 s Linux to menu, 1.87 s total (FluxUI)
    ```
  - 静置 5–10s 后三频回落：
    - Cold #2（`uptime=12.56s`）：`CPU: schedutil@600000`、`GPU: simple_ondemand@300000000`、`DMC: dmc_ondemand@324000000`
    - Cold #1 / #3（`uptime=29.8–48.5s`）：`CPU: schedutil@816000`、`GPU: simple_ondemand@300000000`、`DMC: dmc_ondemand@324000000`
    - `drop_caches` / Warm / 常态菜单：`CPU: schedutil@1008000`、`GPU: simple_ondemand@300000000`、`DMC: dmc_ondemand@324000000`
- **2.2 音频/Web/内存与基础回归**：[x] PASS
  - Web UI / 音频 / 时钟核验：
    - Web 管理后台 `:8080`：`GET /` 返回 HTTP `200`（`216,031` bytes），`1F90` LISTEN 正常；`FLUXUI_TEST_HOOK=1` 下 `GET /api/debug/screenshot`（1024×768 PNG 正常）与 `POST /api/debug/input`（`{"action":"..."}` / `{"actions":[...]}` 返回 `200 {"ok":true,...}`，页面实际跳转 `GBA -> FC -> GB -> NGP -> GBC -> GBA`）均正常。
    - 延后音频（ALSA `pcmC0D0p` / `rockchip-rk817`）：闲置时自动 `closed`，触发导航音效与进游戏后立即切至 `state: RUNNING`（`owner_pid: 2747`, `hw_ptr: 32992 -> 267112`, `appl_ptr: 35040 -> 269136`, `delay: 2024–2048`）。
    - 系统时钟：`date` 与 `hwclock -r` 一致（`Sat Dec 26 03:19:51 UTC 2026`），离线环境下 SNTP 跳过不阻塞启动。
  - `VmRSS` / `RssAnon` / `RssFile` 与字体 `Private_Dirty`：
    - 常态 Cold #1–#3：`VmRSS = 73,392–73,444 kB`、**`RssAnon = 14,660–14,668 kB`**、`RssFile = 58,732–58,776 kB`、`Threads = 16`（对比 PR #100 `RssAnon = 18,320–18,328 kB`，因移除 `fb0` 的 3 MB 中间 `Vec<u8>` 缓冲而净降 **`~3.66 MB`**！）。
    - `drop_caches=3`：`VmRSS = 73,444–73,484 kB`、`RssAnon = 14,672–14,676 kB`、`RssFile = 58,768–58,812 kB`。
    - Warm：`VmRSS = 74,116 kB`、`RssAnon = 14,848 kB`（`FLUXUI_TEST_HOOK=1` 下 `VmRSS = 79,156 kB` / `RssAnon = 19,640 kB`；退出 test hook 回到常态启动后回落至 `14,748–14,820 kB`）。
    - 3 个字体映射（Cold #3 `smaps`）：
      - `NotoEmoji-Regular.ttf`：`Rss = 168 kB`, `Private_Dirty = 0 kB`, `Anonymous = 0 kB`
      - `NotoSansSymbols2-Regular.ttf`：`Rss = 124 kB`, `Private_Dirty = 0 kB`, `Anonymous = 0 kB`
      - `NotoSansCJKsc-Regular.otf`：`Rss = 4,340 kB`, `Private_Dirty = 0 kB`, `Anonymous = 0 kB`
  - 渲染与 `evdev=3` / GBA 交互确认（含 `.srm` 与 `.resume.state` SHA256 还原）：
    - `evdev=3`、`gles=3` 正常；`cover-gallery` 多平台截图（GBA/FC/GB/NGP/GBC）中文、配色、图标与底部按键提示渲染清晰无异常。
    - GBA 回归（`N 逆转裁判3[简] CGP小组.gba` / `mgba_libretro.so`）：
      - 启动时加载 SRAM `32,768 B`、`direct libretro load ok in 274ms (cpu=performance Some(2016)MHz, async=true)`、`auto-loaded resume.state (528448 bytes) in 11ms (prewarmed)`。
      - 游戏内 DVFS 升频至 `CPU: schedutil@1416000`、`GPU: simple_ondemand@600000000`、`DMC: dmc_ondemand@798000000`，ALSA `state: RUNNING`。
      - `SIGTERM` 退出触发 `auto-saved resume.state on exit (430144 bytes)`。
    - 存档与配置已全部还原并校验 SHA256 一致（且已清理临时文件、多余 `.srm` 与 `adb forward`，重启常态 `cover-gallery` FluxUI）：
      - `N 逆转裁判3[简] CGP小组.srm`: `2d864c0b789a43214eee8524d3182075125e5ca2cd527f3582ec87ffd94076bc`
      - `宝可梦水银FC~致150年后的你 Version1.33-fix.srm`: `b5a41c3758763bbec72769fab4a2533bf2db0b6312d93d25a695f9e4b9e02260`
      - `釉色最终完美汉化版.srm`: `c4ea804a19387469ed807aeb9870daa6ccea8eabb202b6d181a7e37aef1c289a`
      - `重装骑士.srm`: `b5a41c3758763bbec72769fab4a2533bf2db0b6312d93d25a695f9e4b9e02260`
      - `黄金太阳2 失落的时代.srm`: `71189f7fb6aed638640078fba3a35fda6c39c8962e74dcc75935aac948da9063`
      - `N 逆转裁判3[简] CGP小组.resume.state`: `30dd46e59fdfbde5719c188af28817e67f756610e5c84377d9b76cbf777f8352`
      - `N 逆转裁判3[简] CGP小组.resume.state.png`: `c2e39825aa6b60943da5ba2774545a74e3127c0863b94a42307e4a4b8dd5bf9f`
      - `user.toml`（`last_platform_id = "gba"`）: `1c8d86c3cd85e093b5aac5711f3704ab2a7dee502d16e30fd1e30271089b0893`
      - `play_stats.toml`: `b9c3fdab45558fb843ebe587990e530eab43d3a3e512f45c9e9965a633d93e5d`
      - `cloud_sync.toml`: `daeb7405eb8460a6096c467dd5b85e90c08d07c5cb888868c7c1a5e1b9c6f71f`
- **发现的问题 / 关键日志片段**：
  1. **一次低电量重启黑屏事件（非 FluxUI 问题）**：Cold #2 后执行 `adb reboot` 时真机出现黑屏、仅电源红灯亮（当时截图右上角电量仅 `1%`，随后充电回升至 `2%`），手动按电源键重启后正常进入 Cold #3；`/sys/fs/pstore` 为空且 `baseos-boot.log` 无中间失败记录，判断为进入 Linux 前的 PMIC/低电量复位现象。
  2. **物理屏幕 `crossfade` 瞬态色彩**：因无法从启动后截屏观测过渡帧，已请用户/上游人工肉眼复核冷启 `crossfade` 色彩无异常（主界面 `1024×768` 截图色彩与文字均完全正常）。
  3. **Cold #2 原始日志**：
     ```text
     FluxUI boot_timing: uptime_start=1210ms uptime_ui=2940ms total=1735ms (pre_ui=14ms fb0=51ms sdl=1430ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1010ms (dlopen=785ms sdl_init=124ms win_ctx=94ms gles_dlopen=0ms ui_shader=2ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=419ms first_render=50ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=6ms stage=0ms cover=0ms/0 rest=7ms decl=(img=0ms icon=5ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  4. **Cold #3 原始日志**：
     ```text
     FluxUI boot_timing: uptime_start=1210ms uptime_ui=2940ms total=1737ms (pre_ui=15ms fb0=56ms sdl=1424ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=52ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1014ms (dlopen=774ms sdl_init=133ms win_ctx=96ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=410ms first_render=51ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=6ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=5ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
  5. **Warm #1 原始日志（`pre_ui = 0 ms`, `fb0 = 48 ms`, `total = 426 ms`）**：
     ```text
     FluxUI boot_timing: uptime_start=90480ms uptime_ui=90900ms total=426ms (pre_ui=0ms fb0=48ms sdl=142ms canvas=0ms state=0ms assets=0ms audio=0ms sys_web=0ms first_render=49ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=97ms (dlopen=23ms sdl_init=57ms win_ctx=7ms gles_dlopen=0ms ui_shader=0ms(hit) ui_tex=0ms evdev=7ms gles=3) handoff_present=44ms first_render=48ms (theme=cover-gallery mode=decl bg=30ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=3ms decl=(img=0ms icon=1ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     ```
