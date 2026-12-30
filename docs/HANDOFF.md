# 实机交接单 — 零克隆列表 + 防抖落盘 + 4 核光盘光栅化 + 十字键长按连发实机验收

> **目标对象**：Antigravity（实机真机验证）  
> **前置基线**：Run #506（`FluxOS main @ 65d28406` + `FluxUI main @ 844347d6`，A→B OTA 成功，二次冷启 `1250ms`，eMMC `0/0/0/0`；Phase A `md` `render=2.97ms` wall `58.83 FPS`，跨平台多游戏 `DOWN/UP` `render=5.05ms` / `present=9.51ms`（峰 `13.63ms`）wall `52.52 FPS`，Phase B `RIGHT/LEFT` `render=9.47ms`（重帧 `12.30ms` / 峰 `13.50ms`）wall `56.46 FPS`；十字键不支持长按连发）  
> **本次改动来源**：
> - `dengzhan007/FluxUI` PR #168（已合入 `main @ 72b36fc0441fef155ceb114936bbe1fc9eeb3bf2`）
> - `dengzhan007/FluxOS` 本次交接单 PR（`docs/run507-zero-clone-disc-mt-dpad-handoff`）
> - 合并后将触发 `FluxOS` 新一次 Pocket AIS OTA 构建（自动拉取 `FluxUI main @ 72b36fc0`）。

---

## 0. 硬件安全硬约束（必须遵守）
- **严禁触碰内部 eMMC（`/dev/mmcblk0*`）**。
- OTA 与测试完成后，必须采集并回传 `/sys/block/mmcblk0/stat` 第 5–8 列，确认严格为 `0 0 0 0`。

---

## 1. 本次改动摘要（`FluxUI main @ 72b36fc0`）

1. **零克隆列表渲染（`crates/flux-app/src/ui/state.rs`、`ui/render.rs`、`ui/mod.rs`）**
   - 新增 O(1) `active_browse_len()`、可见窗口切片 `active_browse_window(start, end)` 与单点读取 `active_browse_item_at(idx)`；
   - 消除经典布局渲染与上下滚动输入中每帧克隆整库 `Vec<BrowseItem>` 及 `PlatformLibrary` 的内存拷贝与分配抖动。
2. **导航配置防抖落盘（`crates/flux-app/src/ui/state.rs`、`ui/mod.rs`）**
   - `remember_nav_state()` 改为标记脏时间并在空闲 `1500ms` 后异步合批落盘（`flush_nav_prefs_if_due`），进入休眠前强制刷盘；
   - 消除快速 `RIGHT/LEFT` 切平台与连续翻页时的同步 TF 卡写入卡顿。
3. **光盘封面 4 核并行光栅化 + 收紧工作线程自旋（`crates/flux-app/src/canvas.rs`、`canvas_mt.rs`）**
   - `Canvas::draw_image_circle_rotated`（用于 PS1/PSP/DC/SS/PCECD/SegaCD/3DO 等 `MediaType::Disc` 平台）接入 4 核 `canvas_mt::parallel_rows_mut` 并加入 `alpha_mul == 255 && img.is_opaque` 无分支快路径；
   - `canvas_mt::SPIN_BEFORE_PARK` 从 `4096` 收紧至 `512`，降低多游戏快速翻页时 4 核自旋与 Mali/DDR 的带宽竞争。
4. **手柄十字键与左摇杆软件长按连发（`crates/flux-app/src/sdl2/evdev.rs`）**
   - 新增 `NavRepeatTracker`（首延迟 `320ms`，上下连发 `75ms`，左右连发 `140ms`，按住任意快捷键/修饰键时自动抑制），覆盖 `BTN_DPAD_*`、`ABS_HAT0X/Y` 与 `ABS_X/Y`。

---

## 2. 实机验收项（共 3 项）

### 验收项 1：OTA 升级 + 二次冷启 + eMMC 零写入 + `raster_threads=4` 确认
1. 刷入本次 `FluxOS` 新构建的 OTA 包，确认 `B → A` 切槽成功并 `committed`，`/data/fluxui-override/` 为空。
2. 记录二次冷启动 `FluxUI boot_timing` 与 `boot-clock-handoff`（对照 Run #506 `1250ms`），确认无明显回退。
3. 确认 `/tmp/fluxui.log` 输出 `raster_threads=4` 且 `fluxui-raster-1..3` 正常常驻；全程 `/sys/block/mmcblk0/stat` 第 5–8 列严格 `0 0 0 0`。

### 验收项 2：`waves` 动态壁纸高速翻页 / 切平台 / 多游戏列表实测 FPS + 频温对比
1. 通过零 wrapper 开关开启帧率日志：
   ```sh
   touch /run/fluxui-bench-fps && killall fluxui
   ```
2. 在 `waves` 动态壁纸（`wallpaper_dim = 0.30`、`perf_profile = "auto"`）下执行与 Run #506 同口径对比：
   - **空闲 15–20s**：记录 `render`、`present`、`total`、真实墙钟 FPS 与 `fluxui-raster-1..3` ticks 增量。
   - **自动化 Phase A（`DOWN/UP`）**：
     - 小列表（`md`）：对比 Run #506（`render=2.97ms`、wall `58.83 FPS`）。
     - **多游戏大列表**：重点对比 Run #506 Step 3–5（`render=5.05ms`、`present=9.51ms` 峰 `13.63ms`、wall `52.52 FPS`），验证零克隆 + `SPIN_BEFORE_PARK=512` 是否明显压低 `render` 与 `present`。
   - **自动化 Phase B（`RIGHT/LEFT` 连续切平台，覆盖含光盘平台）**：重点对比 Run #506（`render=9.47ms` 均 / `12.30ms` 重帧 / `13.50ms` 峰、wall `56.46 FPS`、重帧 `51.17 FPS`、CPU `@1800=66/96`、SoC `55.5 °C`），验证防抖落盘 + 4 核光盘光栅化是否消除重帧毛刺。
   - **手操快速翻页/切平台**：**请先截取 `/tmp/fluxui.log` 中的 `FluxUI perf (20f):` 手操段再执行 `killall fluxui` 收尾**，同时记录频温采样与用户主观流畅度反馈。
3. 测试完毕后 `rm -f /run/fluxui-bench-fps && killall fluxui` 关闭开关并复查 eMMC `0 0 0 0`。

### 验收项 3：十字键与左摇杆长按连发（Hold-to-Repeat）及防抖落盘验证
1. **上下长按连发（游戏列表）**：按住十字键 `上`/`下`（以及左摇杆上下），确认约 `0.3s` 后开始平滑连续滚动，松手立即停止无残留滑行。
2. **左右长按连发（平台切换）**：按住十字键 `左`/`右`（以及左摇杆左右），确认约 `0.3s` 后按较稳节奏连续切平台，画面无撕裂/卡死。
3. **快捷键抑制验证**：按住 `HOME` / `SELECT` / `START` 等修饰键再按方向键，确认不触发长按连发误滚动，原有组合快捷键（如亮度/音量）正常。
4. **防抖落盘持久化验证**：连续切平台/选游戏后静置 `> 2s`，重启 `fluxui`（或重启机器），确认自动恢复到最后停留的平台与游戏。

---

## 3. 回传格式要求
完成实机验收后，请新建分支将 Run #506 vs 本次实测对比表、手操 `[bench_fps]` 汇总、频温采样、长按连发与防抖持久化验证结果、eMMC `0 0 0 0` 全程表与 PASS/FAIL 结论回填到本文件第 4 节，并提 PR 到 `dengzhan007/FluxOS`。

---

## 4. 实机验收回填区（Run #510）

- **测试设备**：Pocket AIS (`RK3562`)
- **验收日期**：`2026-12-30`
- **实刷固件**：`Run #510 (52726783904)` / `BASEOS_BUILD=72950777cd65d08566b1d2fc559043cdaaa3e8b1`（CI `Checkout FluxUI repository` 实核 `FluxUI main @ 72b36fc0441fef155ceb114936bbe1fc9eeb3bf2` / PR #168）
  - OTA 包：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,290,560` B，SHA-256 `3a1bfc591795875b1382297eebf7255c10541b24fd5ad42627861d1fbf8a0f2d`）
  - manifest：`image-size=268435456`、`image-sha256=f2c36a03bf5168c156b2db1c9c99e9a18843cf2b9cbd80932332812e4521b71e`、`uimage-size=7634140`、`uimage-sha256=2e4f0368ebfe780fc11175e2a28bc8ad1a17a9ea921f8c5936a03f4150860225`
- **测试环境配置**：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30000001192092896`、`perf_profile = "auto"`、`last_category = "all"`、`browse_mode = "flat"`、`dynamic_bg_v3.bin`（cache hit）
- **总评**：

| 验收项 | 结论 | 摘要 |
| --- | --- | --- |
| 1. OTA 升级 + 二次冷启 + eMMC 零写入 + `raster_threads=4` 确认 | **PASS** | `B → A` 切槽成功（slot `A`，`committed`），`/data/fluxui-override/` 为空；二次冷启 `boot_timing` **`1269ms`**（vs Run #506 `1250ms`，`+19ms`）；日志确认 `raster_threads=4`、`fluxui-raster-1..3` 常驻；全程 eMMC 第 5–8 列严格 **`0 0 0 0`** |
| 2. `waves` 动态壁纸高速翻页 / 切平台 / 多游戏列表实测 FPS + 频温对比 | **PASS** | 全面提速且降温明显：`md` `render` **`2.97 → 1.04ms`（`-65.0%`）** wall **`59.28 FPS`**；光盘平台 Step 3–5（`ps1/ss/dc`）`render` **`5.05 → 2.47–2.58ms`（`~-50%`）** wall **`52.52 → 55.63–55.74 FPS`（`+3.1 FPS`）**（`present` 仍 `8.12–10.57ms` 峰 `14.79ms`）；Phase B `render` **`9.47 → 8.37ms`（`-11.6%`）** 重帧 `34→27` 组 / 均 **`12.30 → 11.25ms`**，CPU `@1800` **`66/96 → 17/96`（`-74%`）**、SoC **`55.5 → 50.1 °C`（`-5.4 °C`）**；手操 419 组已完整截取（活跃 `n=90` `render=6.03ms`、wall `56.91 FPS`，重帧仅 `4` 组），用户主观反馈 **「流畅了」** |
| 3. 十字键与左摇杆长按连发 + 防抖落盘验证 | **部分通过** | ① **防抖落盘持久化 PASS**：自动化 `3×dpad_rt` 后 `0.3s` 仍为 `gba`、`2.8s` 落盘 `gg` 且 `killall fluxui` 重启保持 `gg`；手操停在 `gb` 关闭 bench 重启后保持 `gb`。② **修饰键抑制连发 PASS（含小问题）**：用户实测「按 `SEL` 不会连发方向键，但松手以后会收藏当前停在的游戏」（`select_combo_used` 未在方向键组合下置位）。③ **异常待查**：通过 `/dev/input/event4` 注入长按 `1.0–1.5s`（`BTN_DPAD_RIGHT/LEFT/DOWN`、`ABS_X/Y`）均只触发 `1` 次移动未连发（详见 4.3 节） |

---

### 4.1 验收项 1：OTA / 二次冷启 / eMMC 零写入 / `raster_threads=4`

| 检查点 | 结果 / 数值 |
| --- | --- |
| 切槽状态 | `B (active LBA 819200)` → **`A (active LBA 294912, inactive LBA 819200, 524288 sectors)`**，`trial: none (committed)`，`payload: none on the card` |
| `/data/fluxui-override/` | 全程为空，直接运行 `/opt/fluxui/bin/fluxui`（`11,378,480` B） |
| OTA 首启（含 trial confirm） | `boot-clock-handoff`: `3.53 1.085 3.531 4.616`，`boot-first-frame`: `4.81`；`FluxUI boot_timing`: `total=1235ms`（`uptime_start=3590ms`、`uptime_ui=4810ms`、`pre_ui=13ms`、`fb0=34ms`、`sdl=820ms`[`dlopen=557ms`、`sdl_init=130ms`、`win_ctx=119ms`]、`canvas=217ms`、`first_render=29ms`、`crossfade=114ms`） |
| 二次冷启 `boot-clock-handoff` | `1.79 1.083 1.799 2.882`（`boot-first-frame`: `3.31`、`frontend_exec=1.79`；对照 Run #506 `0.95 1.072 0.958 2.030` / `2.43`，Run #502 `1.80 1.080 1.802 2.882` / `3.27`） |
| 二次冷启 `FluxUI boot_timing` | **`total=1269ms`**（`uptime_start=2050ms`、`uptime_ui=3310ms`、`pre_ui=17ms`、`fb0=40ms`、`sdl=833ms`[`dlopen=564ms`、`sdl_init=131ms`、`win_ctx=121ms`]、`canvas=214ms`、`first_render=28ms`、`crossfade=130ms`）；对照 Run #506 `1250ms`（`+19ms`，属正常波动） |
| `raster_threads=4` 日志确认 | `FluxUI fonts: primary=/opt/fluxui/assets/fonts/NotoSansCJKsc-Regular.otf fallbacks=2 raster_threads=4` |
| 常驻工作线程确认 | 二次冷启 `pid=216` 下可见 `237: fluxui-raster-1`、`238: fluxui-raster-2`、`239: fluxui-raster-3`；开启 bench 重启 `pid=922` 下可见 `929/930/931: fluxui-raster-1..3` |
| `/run/fluxui-bench-fps` 启停 | 开启后 `/proc/922/environ` 含 `FLUXUI_BENCH_FPS=1` 并正常输出 `FluxUI perf (20f):`；收尾先截取手操段再 `rm -f /run/fluxui-bench-fps && killall fluxui`，复查文件已删、`post_close_env_bench=0`、`post_close_log_perf=0`、`raster_threads=4` 正常 |

**`/sys/block/mmcblk0/stat` 全程采样（第 5–8 列写计数必须严格 `0 0 0 0`）**：

| 阶段 | 前 4 列（读） | 第 5–8 列（写） |
| --- | --- | --- |
| 刷前（`65d28406` slot B） | `4182 150 57728 784` | **`0 0 0 0`** |
| OTA 首启（`72950777` slot A） | `3860 145 12058 573` | **`0 0 0 0`** |
| 二次冷启 | `4188 144 57784 785` | **`0 0 0 0`** |
| 开启 bench / 自动化空闲 / Phase A / 跨平台 / Phase B 后 | `4226 211 60846 809` | **`0 0 0 0`** |
| 验收项 3 结束（重启 `pid=18334`）/ 手操前 / 收尾前 | `4264 278 63908 833` | **`0 0 0 0`** |
| 关闭开关重启复验（最终 `pid=25577`） | `4302 345 66970 857` | **`0 0 0 0`** |

---

### 4.2 验收项 2：`waves` FPS（Run #506 vs Run #510 对比）与频温采样

> 口径说明：与 Run #506 一致，真实墙钟 FPS = `20000 / wall_ms`；日志 `~FPS` 为 `1000 / (render + present)`（不含 vsync 等待）。

| 场景 | 样本数 (20f/组) | `render` (min/avg/max) | `present` (min/avg/max) | `total` (min/avg/max) | `wall` 20f (min/avg/max) | **真实墙钟 FPS** (min/avg/max) | 日志 `~FPS` (min/avg/max) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Run #506 `waves` 空闲 | `66`（另 1 组 `2.23ms`） | `0.00 / 0.00 / 0.00 ms` | `5.03 / 6.72 / 10.96 ms` | `5.03 / 6.72 / 10.96 ms` | `327 / 338.0 / 344 ms` | `58.14 / 59.17 / 61.16` | `91.3 / 152.6 / 199.0` |
| **Run #510 `waves` 空闲 (20s)** | `62`（含 1 组 `1.55ms`） | `0.00 / 0.03 / 1.55 ms` | `5.49 / 6.99 / 14.67 ms` | `5.49 / 7.02 / 14.67 ms` | `332 / 338.21 / 367 ms` | **`54.50 / 59.14 / 60.24`** | `68.2 / 149.2 / 182.3` |
| Run #506 Phase A（`md` `DOWN/UP`） | `139` | `2.03 / 2.97 / 3.99 ms` | `4.62 / 9.08 / 12.81 ms` | `7.07 / 12.05 / 15.78 ms` | `324 / 340.2 / 356 ms` | `56.18 / 58.83 / 61.73` | `63.4 / 86.1 / 141.4` |
| **Run #510 Phase A（`md` `DOWN/UP`）** | `111`（活跃 `109`） | **`0.00 / 1.04 / 1.57 ms`** | `3.38 / 9.51 / 15.79 ms` | `3.38 / 10.55 / 16.41 ms` | `329 / 337.47 / 352 ms` | **`56.82 / 59.28 / 60.79`** | `61.0 / 108.5 / 296.0` |
| **Run #510 `GBA` 多游戏（5 游戏 4 下 4 上）** | `80`（活跃 `79`） | **`0.00 / 3.52 / 5.84 ms`** | `4.67 / 8.64 / 13.25 ms` | `7.62 / 12.16 / 17.29 ms` | `328 / 346.39 / 365 ms` | **`54.79 / 57.79 / 60.98`** | `57.8 / 85.6 / 131.2` |
| Run #506 跨平台 Step 1–2 小列表 | `12` | `1.06 / 2.68 / 3.51 ms` | `5.24 / 9.19 / 11.61 ms` | `8.14 / 11.87 / 14.75 ms` | `333 / 339.0 / 351 ms` | `56.98 / 59.02 / 60.06` | `67.8 / 87.2 / 122.9` |
| **Run #510 Step 1 `pce` (`DOWN/UP`)** | `15` | **`0.96 / 1.41 / 2.09 ms`** | `4.04 / 9.47 / 14.72 ms` | `5.07 / 10.88 / 16.29 ms` | `327 / 337.67 / 351 ms` | **`56.98 / 59.26 / 61.16`** | `61.4 / 107.8 / 197.3` |
| **Run #510 Step 2 `n64` (`DOWN/UP`)** | `16` | **`0.00 / 1.32 / 2.19 ms`** | `4.84 / 9.50 / 14.81 ms` | `6.48 / 10.81 / 16.01 ms` | `334 / 338.50 / 351 ms` | **`56.98 / 59.11 / 59.88`** | `62.5 / 101.2 / 154.3` |
| Run #506 跨平台 Step 3–5 多游戏/光盘 | `18` | `0.86 / 5.05 / 6.91 ms` | `3.72 / 9.51 / 13.63 ms` | `4.58 / 14.56 / 18.88 ms` | `358 / 381.1 / 401 ms` | `49.88 / 52.52 / 55.87` | `53.0 / 77.3 / 218.5` |
| **Run #510 Step 3 `ps1` (`DOWN/UP`)** | `14` | **`1.76 / 2.55 / 3.64 ms`** | `3.68 / 9.72 / 14.79 ms` | `5.51 / 12.27 / 16.61 ms` | `349 / 359.71 / 383 ms` | **`52.22 / 55.64 / 57.31`** | `60.2 / 90.9 / 181.6` |
| **Run #510 Step 4 `ss` (`DOWN/UP`)** | `14` | **`1.72 / 2.58 / 3.73 ms`** | `5.08 / 10.57 / 14.72 ms` | `7.42 / 13.15 / 16.62 ms` | `346 / 359.93 / 384 ms` | **`52.08 / 55.63 / 57.80`** | `60.2 / 80.1 / 134.8` |
| **Run #510 Step 5 `dc` (`DOWN/UP`)** | `14` | **`1.76 / 2.47 / 3.57 ms`** | `3.81 / 8.12 / 14.66 ms` | `5.59 / 10.59 / 16.49 ms` | `350 / 359.07 / 385 ms` | **`51.95 / 55.74 / 57.14`** | `60.7 / 105.0 / 179.0` |
| Run #506 Phase B（`RIGHT/LEFT`） | `111` | `3.33 / 9.47 / 13.50 ms` | `6.02 / 6.73 / 7.53 ms` | `9.35 / 16.19 / 20.36 ms` | `331 / 356.0 / 414 ms` | `48.31 / 56.46 / 60.42` | `49.1 / 62.8 / 106.9` |
| ↳ Run #506 Phase B 重帧（`render>=10ms`） | `34` | `10.12 / 12.30 / 13.50 ms` | `6.51 / 6.66 / 6.89 ms` | `16.63 / 18.95 / 20.36 ms` | `360 / 391.2 / 414 ms` | `48.31 / 51.17 / 55.56` | `49.1 / 52.9 / 60.1` |
| **Run #510 Phase B（`RIGHT/LEFT`）** | `110` | **`3.57 / 8.37 / 13.20 ms`** | `5.57 / 7.48 / 9.71 ms` | `11.11 / 15.85 / 20.55 ms` | `323 / 359.71 / 431 ms` | **`46.40 / 55.96 / 61.92`** | `48.7 / 64.4 / 90.0` |
| ↳ **Run #510 Phase B 重帧（`render>=10ms`）** | **`27`** | **`10.09 / 11.25 / 13.20 ms`** | `6.01 / 7.57 / 9.22 ms` | `16.65 / 18.82 / 20.55 ms` | `369 / 403.26 / 431 ms` | `46.40 / 49.69 / 54.20` | `48.7 / 52.3 / 57.1` |

**手操快速翻页/切平台 `[bench_fps]` 汇总（`killall fluxui` 前完整截取 `419` 组）**：

| 手操分段 | 样本数 (20f/组) | `render` (min/avg/max) | `present` (min/avg/max) | `total` (min/avg/max) | `wall` 20f (min/avg/max) | **真实墙钟 FPS** (min/avg/max) | 日志 `~FPS` (min/avg/max) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 全部 (`MANUAL_ALL`) | `419` | `0.00 / 1.29 / 13.77 ms` | `3.33 / 6.78 / 15.72 ms` | `3.33 / 8.07 / 20.61 ms` | `326 / 340.74 / 418 ms` | `47.85 / 58.77 / 61.35` | `48.5 / 142.0 / 300.2` |
| 静置 (`r==0`) | `329` | `0.00 / 0.00 / 0.00 ms` | `3.33 / 6.52 / 15.31 ms` | `3.33 / 6.52 / 15.31 ms` | `333 / 337.39 / 358 ms` | `55.87 / 59.28 / 60.06` | `65.3 / 159.6 / 300.2` |
| **活跃 (`r>0`)** | **`90`** | **`0.45 / 6.03 / 13.77 ms`** | `4.25 / 7.73 / 15.72 ms` | `5.18 / 13.76 / 20.61 ms` | `326 / 352.97 / 418 ms` | **`47.85 / 56.91 / 61.35`** | `48.5 / 77.4 / 192.9` |
| 中负载 (`2<=r<10`) | `71` | `2.73 / 6.69 / 9.76 ms` | `4.48 / 7.51 / 12.27 ms` | `7.21 / 14.21 / 18.22 ms` | `327 / 352.54 / 414 ms` | `48.31 / 56.96 / 61.16` | `54.9 / 72.3 / 138.8` |
| 重帧 (`r>=10`) | **`4`** | `10.86 / 11.96 / 13.77 ms` | `6.65 / 7.23 / 8.73 ms` | `17.50 / 19.19 / 20.61 ms` | `371 / 395.00 / 418 ms` | `47.85 / 50.78 / 53.91` | `48.5 / 52.4 / 57.1` |

- **手操主观观感（用户反馈）**：**「流畅了」**。

**工作线程（`fluxui-raster-1..3`）CPU ticks 验证（`pid=922`）**：
- **空闲 20s 增量**：`fluxui-raster-1`: `24 → 24`（**`+0`**）、`fluxui-raster-2`: `24 → 25`（**`+1`**）、`fluxui-raster-3`: `23 → 24`（**`+1`**）；主线程 `fluxui`: `4755 → 4984`（`+229`）、`mali-cmar-backe`: `3422 → 3591`（`+169`）。空闲休眠极佳。
- **各阶段工作增量**：Phase A `md`（`+60 / +59 / +60`）、Phase A `GBA`（`+113 / +113 / +117`）、Phase B `RIGHT/LEFT`（`+319 / +321 / +320`），三核负载高度均衡。

**CPU / GPU 频率、负载与温度采样**：

| 阶段 | 样本数 | CPU 策略 / 频率 (`cur / max`) | GPU 策略 / 频率 (`cur / max`) | GPU 负载 | SoC 温度 |
| --- | --- | --- | --- | --- | --- |
| `waves` 空闲（每 0.5s） | `40` | `schedutil` `1200–1416 / 1416 MHz`（`@1800=0/40`） | `simple_ondemand` `300 / 600 MHz`（`40/40`） | `19–27%`（均 `24.0%`） | `44.9–46.2 °C`（均 `45.4 °C`） |
| 自动化 Phase A `md`（每 0.4s） | `90` | `schedutil` `1008–1800 / 1800 MHz`（`@1800=1/90`） | `simple_ondemand` `500 / 800 MHz`（`89/90`） | `11–23%`（均 `13.6%`） | `45.6–46.7 °C`（均 `46.3 °C`） |
| 自动化 Phase A `GBA`（每 0.4s） | `67` | `schedutil` `1008–1800 / 1800 MHz`（`@1800=2/67`） | `simple_ondemand` `500 / 800 MHz`（`66/67`） | `10–24%`（均 `15.1%`） | `46.7–47.8 °C`（均 `47.3 °C`） |
| 跨平台 Step 1–5 采样（各 1） | `5` | `1200–1416 / 1800 MHz`（`@1800=0/5`） | `500 / 800 MHz`（`5/5`） | `12–13%` | `47.3–47.8 °C` |
| **自动化 Phase B `RIGHT/LEFT`（每 0.4s）** | `96` | `schedutil` `1008–1800 / 1800 MHz`（**`@1800=17/96`**，vs Run #506 **`66/96`**） | `simple_ondemand` `500 / 800 MHz`（`96/96`） | `0–22%`（均 `17.1%`） | **`47.8–52.4 °C`（均 `50.1 °C`**，vs Run #506 **`55.5 °C`**） |
| 手操总览（每 0.4s） | `343` | `600–1800 MHz`（`@1800=16/343`） | `300MHz=258 / 500MHz+=85` | `0–31%`（均 `21.6%`） | `47.3–51.8 °C`（均 `48.1 °C`） |
| ↳ 手操活跃段（`cmax=1800`） | `85` | `1008–1800 MHz`（**`@1800=16/85`**，vs Run #506 `23/108`） | `500 / 800 MHz`（`85/85`） | `0–21%`（均 `15.6%`） | **`47.8–51.8 °C`（均 `49.3 °C`**） |
| 停手恢复（`rest_after_b`） | `1` | `1200 / 1416 MHz` | `300 / 600 MHz` | `26%@300MHz` | `48.4 °C` |

---

### 4.3 验收项 3：长按连发 / 修饰键抑制 / 防抖持久化结果

| 测试项 | 方式 | 结果 | 备注 |
| --- | --- | --- | --- |
| 防抖落盘（`1500ms`） | 自动化 `3×dpad_rt` | **PASS** | `start=gba` → `0.3s` 时仍为 `gba` → `2.8s` 后落盘为 `gg` |
| 重启记忆最后位置 | 自动化 + 手操 | **PASS** | 自动化 `killall fluxui` 重启后保持 `gg`；手操用户停在 **`gb`**，关闭 `/run/fluxui-bench-fps` 并 `killall fluxui` 重启后 `last_platform_id = "gb"` |
| `SELECT` + 方向键抑制连发 | **真机手操** | **PASS（附小问题）** | 用户确认「按 `sel` 不会连发方向键」，但**「松手以后会收藏当前停在的游戏」**（建议上游在 `SELECT` 按住期间若触发方向键/导航操作时标记 `select_combo_used = true`） |
| `evdev` 注入长按连发 | 自动化 `/dev/input/event4` | **异常（仅走 1 步）** | 实测 `usleep 1000000` 确为 `1.00s`；注入 `BTN_DPAD_RIGHT` `1.0s`/`1.5s`（`pce→n64`、`gg→ngp`、`nds→psp`、`psp→gg`）、`BTN_DPAD_LEFT` `1.0s`（`n64→pce`）、`ABS_X` `1.0s`/`1.5s`（`n64→ps1`、`gba→nds`）、`BTN_DPAD_DOWN` `0.9s`/`1.2s`（仅 1 次 `render=2.5–3.0ms`）、`ABS_Y` `0.9s`（仅 1 次 `render=2.73ms`）均未触发连发（清空 `L1/R1/L2/R2/HOME/BACK/SELECT/START` 与 `ABS_Z/ABS_RZ=-32768` 后仍仅走 1 步）。*备注：用户在手操反馈中未单独说明实体十字键/左摇杆长按是否连发，建议上游排查 `evdev.rs` `NavRepeatTracker` 与 `evdev_write` 路径，并在真机侧复核实体键长按。* |

---

### 4.4 后续跟进建议（供上游参考）

1. **显著收益已落地**：零克隆列表 + `SPIN_BEFORE_PARK=512` + 4 核光盘光栅化 + 防抖落盘把 `md` `render` 压到 **`1.04ms`**、光盘平台 `ps1/ss/dc` `render` 砍半至 **`~2.53ms`**、Phase B CPU `@1800` 占比从 `68.8%` 暴降至 **`17.7%`**、SoC 温度下降 **`5.4 °C`**，用户主观明确反馈「流畅了」。
2. **光盘平台 `present` 仍偏高**：`ps1/ss/dc` 在 `render` 已压至 `2.47–2.58ms` 的情况下，`present` 仍达 `8.12–10.57ms`（峰值 `14.79ms`），拉低 `wall FPS` 至 `55.6–55.7 FPS`。建议后续继续排查 GLES3 上传/双缓冲同步或 `mali-cmar-backe` 带宽竞争。
3. **`SELECT` 组合松手误收藏**：按住 `SELECT` 抑制方向键连发后，松手仍会触发收藏当前游戏；建议在按住 `SELECT` 且收到方向键/导航事件时置位 `select_combo_used`。
4. **长按连发复核**：排查为何 `/dev/input/event4` 注入长按 `1.0–1.5s`（`BTN_DPAD_*` 与 `ABS_X/Y`）均只触发 1 步（未触发 `320ms` 后的软件连发）。
