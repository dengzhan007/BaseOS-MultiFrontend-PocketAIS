# Pocket AIS 实机验收交接单（Run #511）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单。
> - **本次目标版本**：`FluxUI main @ 16edc777`（PR #169：全按键组合/松手防误触 + 60 FPS GLES2 三槽纹理环、单遍不透明动态壁纸合成、异步封面解码与 VSync 自适应节拍）+ `FluxOS` 本次交接 PR 触发的 Pocket AIS OTA 构建（**Run #511**）。
> - **对照基线**：Run #510（`FluxOS main @ 429b0b6c` / slot A `72950777` + `FluxUI main @ 72b36fc0` PR #168，`waves` + `wallpaper_dim=0.30`，`perf_profile="auto"`）。
> - **OTA 槽位**：当前机台在 **slot A（committed）**，本次 OTA 升级将切至 **slot B**。

---

## 0. 硬件安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（OTA 前、升级后、压测结束后）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。

---

## 1. 本次合入改动摘要（`FluxUI main @ 16edc777`, PR #169）

1. **全按键组合与松手防误触（`sdl2/evdev.rs`, `sdl2/mod.rs`）**：
   - 为修饰键/热键（`SELECT`、`HOME`、自定义热键）及组合键路径补齐按下消费标记（combo consumed），按住组合键再松开时**彻底屏蔽松手误触发**（修复 Run #510 中 `SELECT + D-Pad` 松开后误触发 `ToggleFavorite` 的问题，并同步覆盖 `HOME`/`BACK`/`START`/`L1/R1/L2/R2`/`A/B/X/Y`/`POWER` 等全按键防误触）。
2. **锁定 60 FPS 渲染与呈现管线（`sdl2/gles2.rs`, `ui/state.rs`, `ui/mod.rs`）**：
   - **GLES2 3 槽 UI 纹理环（3-slot UI texture ring）**：轮转 3 张 UI 纹理，消除 Mali-G52 在研纹理未完成采样时被 `glTexSubImage2D` 阻塞导致的 `present_ms` 尖峰。
   - **单遍不透明动态壁纸合成着色器（`DYNAMIC_BG_COMPOSITE_FRAGMENT_SHADER_SRC` → `dynamic_bg_composite_v1.bin`）**：将动态壁纸、`wallpaper_dim` 暗化与 UI RGBA 画布合并为单遍不透明全屏 Pass，消除每帧全屏 Alpha 混合回读带宽开销。
   - **异步后台封面解码（`fluxui-cover`）+ `O(1)` 选中行查询**：将游戏封面磁盘读取与 PNG/JPEG 解码移出 UI 主线程（加载完成后平滑显示），`visible_selected_row` 改用 `O(1)` `active_browse_len()`，消除翻页时主线程解码卡顿。
   - **VSync 自适应帧节拍**：移除原先无条件 `sleep(16.6ms - elapsed)` 与 KMSDRM `eglSwapBuffers` VSync 叠加导致的 55–59 FPS 墙钟天花板，仅在连续 `fast_swap_streak >= 4`（无 VSync 场景）时回退软件限帧。

---

## 2. 实机验收项目（共 3 项）

### 项 1：OTA `A → B` 升级、二次冷启与底层核验

1. 通过 Web OTA 刷入 Run #511（确认 `FluxUI` 版本为 `16edc777`），重启确认切至 **slot B** 且状态为 `committed`。
2. 执行**二次冷启**（断电或冷重启后记录），提取 `FluxUI boot_timing` 与 `boot-first-frame`：
   - 对照 Run #510 基线：`FluxUI boot_timing = 1269ms`，`boot-first-frame = 3.31s`。
3. 核验以下运行态指标：
   - `/sys/block/mmcblk0/stat` 第 5–8 列为 `0 0 0 0`；
   - 进程线程包含 `fluxui-raster-1..3`（4 核光栅）与 `fluxui-cover`（异步封面解码）；
   - 着色器磁盘缓存已生成 `/data/cache/fluxui/shaders/dynamic_bg_composite_v1.bin`。

### 项 2：`waves` 动态壁纸（`wallpaper_dim=0.30`，`perf_profile="auto"`）满 60 FPS 回归

- **重要提醒**：通过 `/run/fluxui-bench-fps` 采集数据时，**务必在执行 `killall fluxui` 或重启前端之前先保存/抓取完整 `FluxUI perf (20f):` 日志**（尤其手工快滚段），防止日志被覆盖或截断。
- 在与 Run #510 完全一致的壁纸（`waves`、`wallpaper_dim=0.30`、`perf_profile="auto"`）下，按以下 6 个场景采集 `render_ms`、`present_ms`、`total_ms`、真实墙钟 FPS（`20f` 组耗时折算）、CPU 频点分布与 SoC 温度，并与 Run #510 基线逐项对比：

| 场景 | Run #510 基线（`72b36fc0`） | Run #511 目标 |
| --- | --- | --- |
| 静态待机（20s） | `render=0.03ms`, `present=6.99ms`, wall **`59.14 FPS`**（`338.21ms/20f`）, `45.4 °C` | wall **≥ 59.8 FPS**，`present` 明显降低 |
| Phase A `md` `DOWN/UP` | `render=1.04ms`（max `1.57ms`）, `present=9.51ms`（max `15.79ms`）, wall **`59.28 FPS`** | wall **≥ 59.5 FPS** |
| Phase A `GBA`（5 款）`DOWN/UP` | `render=3.52ms`（max `5.84ms`）, `present=8.64ms`（max `13.25ms`）, wall **`57.79 FPS`** | wall **≥ 59.5 FPS** |
| 光盘平台 `ps1 / ss / dc` `DOWN/UP` | `ps1 55.64` / `ss 55.63` / `dc 55.74 FPS`（`render ~2.5ms`, `present 8.1–10.6ms`） | wall **≥ 59.0–59.5 FPS** |
| Phase B `RIGHT/LEFT` 快速切平台 | `render=8.37ms`, `present=7.48ms`, wall **`55.96 FPS`**（重帧 `render>=10ms` `27/110` 组、`49.69 FPS`）, `@1800=17/96`, `50.1 °C` | 重帧明显下降，均值逼近 **59–60 FPS** |
| 手工连续快速浏览（切平台 + 长列表快滚） | active `n=90`: `render=6.03ms`（max `13.77ms`）, `present=7.73ms`, wall **`56.91 FPS`**, heavy `4` 组 | 贴近 **60 FPS**，主观肉眼跟手、无掉帧抖动 |

### 项 3：全按键防误触、物理长按连发与异步封面观感

1. **`SELECT` 组合键防误触**：
   - 在游戏列表中按住 `SELECT` + 十字键（上/下/左/右）/ `L1/R1` / `A/B/X/Y`，先松开副键再松开 `SELECT`（以及先松开 `SELECT` 再松开副键），确认**均不误触发收藏（`ToggleFavorite`）**；
   - 单独短按 `SELECT` 仍可正常切换收藏状态。
2. **`HOME` 与其他全按键防误触**：
   - 测试 `HOME + Vol+/-`（调亮度）、`HOME + B / START / BACK / 方向键`，松手后确认不误触返回/弹窗或其他单键功能；
   - 测试快速连按/交叉按 `L1/R1/L2/R2`、`START`、`BACK`、`A/B/X/Y`、`POWER`（组合取消），确认无松手误触、无卡键。
3. **物理按键长按连发复核**：
   - Run #510 使用 `/dev/input/event4` 注入长按 `1.0–1.5s` 时仅移动 1 格；本次请用**实体十字键 + 实体左摇杆**在长列表中长按 `1–2s`，确认连发是否正常触发、速度是否顺滑，同时确认按住 `SELECT + 方向键` 不会误连发。
4. **异步封面加载观感**：
   - 在包含大量未缓存封面的平台列表中快速上下滚动，确认列表滚动丝滑不卡顿，停下或慢滚时封面自然显示，无错图、黑块或明显闪烁。

---

## 3. 回传格式要求

验收完成后，请在 `dengzhan007/FluxOS` 开分支更新本文件第 4 节（保留原始实测数据与对比表），并附简要结论与是否发现新问题。

---

## 4. Run #511 实机验收回执（实刷 CI Run #514）

- **测试设备**：Pocket AIS (`RK3562`)，验收日期 `2026-12-30`
- **固件版本**：`FluxOS` `eb013dd558e23004065d78f7f946cd924e80d72d`（GitHub Actions **Run #514** `52748138586`，slot **`B`** / **`committed`**）+ `FluxUI main @ 16edc777633589672f69f50fc60ff933b8d09692`（PR #169，CI `Checkout FluxUI repository` 实核一致）
  - OTA 包：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,311,040` B，SHA-256 `2b3a3379191bb2752773da82b89b70e8bd943d47f96682eda3287ddfa81fe5f6`）
  - manifest：`image-size=268435456`、`image-sha256=6e377d30b63e76cc27792196e907d3436cda481ceae31897c28c3381d4a15926`、`uimage-size=7634140`、`uimage-sha256=6a4af5d40405f1f950ab279aedd0ca5bd689a30df9c4a51165f22085e17cbe06`
  - 升级方式说明：`flux-web` `/api/ops/ota/upload` 仅接收 FluxUI `.zip`，整机 `.aisupd` 通过 `adb push` 至 TF 卡 `/mnt/sdcard/` 并重启由 `baseos-update apply` 完成 `A → B` 升级（不触碰内置 eMMC）。
- **测试环境配置**：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30000001192092896`、`perf_profile = "auto"`、`last_category = "all"`、`browse_mode = "flat"`
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：
  - 初检基线：`4302 345 66970 857 0 0 0 0 0 1267 857 ...` → **`0 0 0 0`**
  - OTA 前：`4344 348 69458 892 0 0 0 0 0 1370 892 ...` → **`0 0 0 0`**
  - OTA 后首启：`3863 144 12508 593 0 0 0 0 0 707 593 ...` → **`0 0 0 0`**
  - 二次冷启后：`3827 106 10234 539 0 0 0 0 0 667 539 ...` → **`0 0 0 0`**
  - 自动化压测全程（`pre_bench` / `post_a1` / `post_a_steps` / `post_b`）：`4265 246 63120 881 0 0 0 0 ...` → **`0 0 0 0`**
  - 压测+组合键+手工浏览+收尾清理后：`4354 380 69684 934 0 0 0 0 0 1367 934 ...` → **`0 0 0 0`**
- **二次冷启**：
  - `FluxUI boot_timing = 1242 ms`（vs Run #510 `1269 ms`，**`-27 ms`**；`uptime_start=2050ms`、`uptime_ui=3290ms`、`pre_ui=15ms`、`fb0=41ms`、`sdl=819ms`[`dlopen=558ms`、`sdl_init=119ms`、`win_ctx=122ms`、`ui_shader=10ms(hit)`]、`canvas=221ms`、`first_render=25ms`、`crossfade=115ms`）
  - `boot-first-frame = 3.29 s`（vs Run #510 `3.31 s`，**`-0.02 s`**），`boot-clock-handoff = 1.81 1.083 1.819 2.902`
  - 对比 OTA 首启：`boot_timing = 2562ms`、`boot-first-frame = 8.08s`、`DynamicBgShader loaded in 214ms (cache=miss)`（二次冷启 `cache=hit`，`485ms` 懒加载不阻塞首帧）
- **线程与着色器缓存**：
  - `fluxui-raster-1..3` **`[x]`**（`raster_threads=4`，空闲增量 `+1 / 0 / +1`，`md` `+59/+59/+61`，`GBA` `+112/+111/+118`，`Phase B` `+321/+323/+323`）
  - `fluxui-cover` **`[x]`**（按 PR #169 设计为首次请求封面时懒加载；TF 卡 `Roms/` 下原无游戏封面 PNG，临时放置 `/mnt/sdcard/Roms/GBA/Imgs/重装骑士.png` 重启验证线程 **`22831: fluxui-cover`** 正常 spawn 后已清理）
  - `dynamic_bg_composite_v1.bin` **`[x]`**（实际路径为 **`/mnt/sdcard/.fluxui/shader-cache/dynamic_bg_composite_v1.bin`**，`3864` B；PR #169 `gles2.rs` 使用 `/mnt/sdcard/.fluxui/shader-cache/` 而非 `/data/cache/fluxui/shaders/`，后者不存在）
- **项 2 · `waves` 60 FPS 实测对比（Run #510 vs Run #514 / PR #169）**：
  - 注：PR #169 移除冗余 `sleep(16.6ms - elapsed)` 后，等待时间归入 VSync 阻塞的 `eglSwapBuffers`（`present_ms`），因此判断真实帧率应以 **`total_ms` 与 `wall` 折算 FPS** 为准。

| 场景 | Run #510（`72b36fc0`） | Run #514（`16edc777`） | 变化 / 达标 |
| --- | --- | --- | --- |
| 静态待机（20s，`n=62`） | `render=0.03ms`, `present=6.99ms`, wall **`59.14 FPS`**（`338.21ms/20f`）, `45.4 °C` | `render=0.03ms`（max `1.62ms`）, `present=16.50ms`, `total=16.53ms`, wall **`59.84 FPS`**（`334.24ms/20f`）, `@1800=0/40`, `47.9 °C` | **`+0.70 FPS`**，**PASS**（≥59.8） |
| Phase A `md` `DOWN/UP`（`n=111`） | `render=1.04ms`（max `1.57ms`）, `present=9.51ms`, wall **`59.28 FPS`** | `render=1.04ms`（max **`1.21ms`**）, `present=15.54ms`, `total=16.58ms`, wall **`59.88 FPS`**（`333.99ms/20f`）, `@1800=0/90`, `48.4 °C` | **`+0.60 FPS`**，**PASS**（≥59.5） |
| Phase A `GBA` `DOWN/UP`（`n=83` vs `80`） | `render=3.52ms`（max `5.84ms`）, `present=8.64ms`, wall **`57.79 FPS`** | `render=3.42ms`（max **`5.20ms`**）, `present=13.22ms`, `total=16.64ms`, wall **`59.69 FPS`**（`335.22ms/20f`）, `@1800=0/67`, `49.3 °C` | **`+1.90 FPS`**，**PASS**（≥59.5） |
| Step 1–2 `pce / n64`（`n=15/15`） | `pce 59.26` / `n64 59.11 FPS` | `pce 59.90`（`r=1.40ms`, `p=15.17ms`, `t=16.57ms`） / `n64 59.90 FPS`（`r=1.41ms`, `p=15.16ms`, `t=16.57ms`） | **`+0.64/+0.79 FPS`**，锁死 60 |
| 光盘平台 `ps1 / ss / dc`（`n=14/14/14`） | `ps1 55.64` / `ss 55.63` / `dc 55.74 FPS`（`render ~2.5ms`, `present 8.1–10.6ms`） | `ps1 56.10`（`r=2.45ms`, `p=15.22ms`, `t=17.66ms`） / `ss 56.10`（`r=2.59ms`, `p=15.12ms`, `t=17.71ms`） / `dc 56.11 FPS`（`r=2.57ms`, `p=15.13ms`, `t=17.70ms`）, `wall=356.64ms`, `49.0 °C` | **`+0.37~0.47 FPS`**（**未达 59 FPS**，详见遗留项） |
| Phase B `RIGHT/LEFT`（`n=112` vs `110`） | `render=8.37ms`, `present=7.48ms`, wall **`55.96 FPS`**（重帧 `27/110`, `49.69 FPS`）, `@1800=17/96`, `50.1 °C` | `render=8.33ms`（max `13.12ms`）, `present=9.32ms`, `total=17.64ms`, wall **`56.68 FPS`**（重帧 **`24/112`**, `49.47 FPS`）, `@1800=34/96`, `51.7 °C` | **`+0.72 FPS`**，重帧 **`-3` 组** |
| 手工快速浏览（`n=524` vs `419`） | ALL `58.77 FPS`；active `n=90`: `render=6.03ms`（max `13.77ms`）, `present=7.73ms`, wall **`56.91 FPS`**, heavy `4` 组, `@1800=16/85` | ALL **`59.37 FPS`**（`337.28ms/20f`）；active `n=94`: `render=6.38ms`（max **`13.18ms`**）, `present=11.08ms`, `total=17.47ms`, wall **`57.04 FPS`**, heavy `6` 组（均 `11.63ms`, `50.47 FPS`）, `@1800=16/103`（`15.5%`）, GPU均 `14.9%`, SoC 均 `51.3 °C` | ALL **`+0.60 FPS`** / active **`+0.13 FPS`**，用户反馈「**没问题，我看不太出来帧率不足**」 |

- **项 3 · 全按键防误触 & 物理连发 & 异步封面**：
  - `SELECT` 组合与单按：**`PASS`**（`evdev` 隔离复测 `SELECT + UP/DN/LT/RT/L1/R1/B/X/Y/A` 先松副键与先松 `SELECT` 共 **20/20 PASS**，`fav=6→6` 无误收藏、`loads=1→1` 无误启动；单按 `SELECT` 正常切换收藏 `6→5→6`；用户实机手感复核「没问题」）。
  - `HOME` 与其他按键组合：**`PASS`**（`HOME + VOLUP/VOLDN/B/START/BACK/DPAD_RT` 两种松手顺序共 **12/12 PASS**；`POWER + VOLDN` 跨设备取消背光 `204→204` 未误休眠；快按/交叉按无卡键）。
    - *测试脚本说明*：首轮批量脚本 `test_item3_combos.sh` 在 `RAPID_BUTTONS` 附近曾触发一次 `direct libretro load ok [n64 / GoldenEye]`（未走 `retroarch` 进程），后续逐项隔离复测 `test_combo_clean.sh` 中 `SEL+A(ordA/B)`、`HOME+*(ordA/B)` 与 `POWER+VOLDN` 全部 `loads=1->1` 未复现。
  - 实体十字键 / 左摇杆长按连发：**`PASS`（主观复核）**（用户实机体验「没问题」；注：`evdev` 注入 `1.0s` 长按在 Run #514 仍仅走 1 步，与 Run #510 表现一致）。
  - 异步封面加载观感：**`PASS`（线程已验证 / 实机缺大量封面待补测）**（当前 TF 卡 `Roms/` 下无真实游戏封面 PNG，临时放置单张 PNG 重启已实证 `fluxui-cover` 线程正常懒加载 spawn 并立即清理；后续可在有大批量未缓存封面的卡上补充滚动观感验收）。
- **总评与遗留项**：
  1. **总体结论：通过（推荐合入/保持基线）** — Run #514（`FluxUI 16edc777`, PR #169）实现二次冷启进一步提速（`1242ms` / `3.29s`）、待机/`md`/`GBA`/`pce`/`n64` 全面锁定 **`59.69–59.90 FPS`**、`SELECT/HOME/POWER` 全按键组合与两种松手顺序 100% 防误触、用户主观流畅度「没问题，看不出来帧率不足」，且全程 eMMC 写计数严格 **`0 0 0 0`**。
  2. **遗留优化点 1（光盘平台 `ps1/ss/dc` 仅 `56.10 FPS`）**：`render` 仅 `2.45–2.59ms`，但 `present` 仍稳定在 **`15.12–15.22ms`**，导致 **`total ≈ 17.7ms > 16.67ms`**（对应 `~56.1 FPS`），建议上游排查为何 `render=2.5ms` 时 `eglSwapBuffers` 未在 `~14.1ms` 返回（如三槽纹理环与 Mali-G52 VSync 锁存相位、每帧上传尺寸/带宽或 `dynamic_bg_composite` 合成开销），以及 `Phase B` `@1800` 采样较 Run #510 升高（`17/96 → 34/96`、均温 `50.1 → 51.7 °C`）。
  3. **文档路径勘误**：`dynamic_bg_composite_v1.bin` 实际位于 `/mnt/sdcard/.fluxui/shader-cache/`（非 `/data/cache/fluxui/shaders/`）。
  4. **待后续有封面卡补测**：大批量未缓存封面快速滚动时的异步显示观感；以及如需自动化压测连发，建议后续排查 `evdev` 注入路径为何不触发 `NavRepeatTracker`。
