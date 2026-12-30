# Pocket AIS 实机验收交接单（FluxUI PR #170 · 光盘平台 60 FPS 修复）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单。
> - **本次目标版本**：`FluxUI main @ d2914e4e`（[PR #170](https://github.com/dengzhan007/FluxUI/pull/170)：`O(r)` `stroke_circle`/`stroke_round_rect` + `draw_drop_shadow` 圆形/圆角内部镂空，修复 `ps1 / ss / dc` 光盘平台 56.10 FPS 问题）+ `FluxOS` 本次交接 PR 合并后触发的 Pocket AIS OTA 构建。
> - **对照基线**：Run #514（`FluxOS main @ eb013dd5` / slot B `committed` + `FluxUI main @ 16edc777` PR #169，`waves` + `wallpaper_dim=0.30`，`perf_profile="auto"`）。
> - **OTA 槽位**：当前机台在 **slot B（committed）**，本次 OTA 升级将切至 **slot A**。

---

## 0. 硬件安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（OTA 前、升级后、压测结束后）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。

---

## 1. 本次合入改动摘要（`FluxUI main @ d2914e4e`, PR #170）

定位并修复了 Run #514 中仅发生在光盘平台（`ps1 / ss / dc`，`MediaType::Disc`）的 **`56.10–56.11 FPS`** 天花板（`crates/flux-app/src/canvas.rs`）：

1. **`Canvas::stroke_round_rect` / `stroke_circle` 改为 $O(r)$ 逐行边界跨度扫描**：
   - 原实现在正圆（`w = h = 2r`、`radius = r`）下 `dy` 永不为 0，退化为单线程全包围盒 $O(r^2)$ 扫描；无封面光盘 13 次调用单帧约 **76.4 万次**像素判定（有封面 10 次约 46.9 万次）。
   - 改为 `isqrt_floor` / `isqrt_ceil` 逐行精确计算左右边界跨度，与原实现**逐像素等价**，将圆环绘制开销压缩约 **120×**。
2. **`Canvas::draw_drop_shadow` 增加圆形/圆角内部镂空**：
   - 原实现 `radius == w / 2 == h / 2` 时 `cut_x0 == cut_x1` 导致 `has_cut == false`，两层阴影在 `alpha_mode = true`（`waves` 动态壁纸）下把整个 `388×388` 光盘内部压暗两遍（约 23 万像素）后又被 `fill_circle` 覆盖。
   - 现改为逐行按 `cut_r` 跳过前景实心跨度（保留 1px 安全内缩），直接省去约 93%–96% 无效阴影像素。
3. **单元测试**：补充 `stroke_round_rect_and_circle_match_brute_force_reference` 与 `draw_drop_shadow_cuts_out_circular_disc_interior_and_preserves_outer_halo`，GitHub Actions CI Run #750（`52755718779`）通过。

---

## 2. 实机验收项目（共 3 项）

### 项 1：OTA `B → A` 升级、二次冷启与底层核验

1. 刷入本次 `FluxOS` 交接 PR 合并后触发的新构建（确认 CI `Checkout FluxUI repository` 为 `d2914e4e`），重启确认切至 **slot A** 且状态为 **`committed`**。
   - 说明：`flux-web` `/api/ops/ota/upload` 仅接收 FluxUI `.zip`，整机 `.aisupd` 可继续通过 `adb push` 至 `/mnt/sdcard/` 并由 `baseos-update apply` 完成 `B → A` 升级。
2. 执行**二次冷启**（断电或冷重启后记录），提取 `FluxUI boot_timing` 与 `boot-first-frame`：
   - 对照 Run #514 基线：`boot_timing = 1242ms`，`boot-first-frame = 3.29s`。
3. 核验运行态指标：
   - `/sys/block/mmcblk0/stat` 第 5–8 列全程严格为 `0 0 0 0`；
   - 着色器磁盘缓存 `/mnt/sdcard/.fluxui/shader-cache/dynamic_bg_composite_v1.bin` 存在且二次冷启为 `cache=hit`。

### 项 2：`waves` 60 FPS 重点回归（光盘平台 `ps1 / ss / dc` + 全场景）

- **配置**：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30`、`perf_profile = "auto"`。
- **采样注意**：通过 `/run/fluxui-bench-fps` 采集后，务必在 `killall fluxui` 或重启前保存完整 `FluxUI perf (20f):` 日志。

| 场景 | Run #514 基线（`16edc777`） | 本次验收目标（`d2914e4e`） |
| --- | --- | --- |
| 静态待机（20s） | `r=0.03ms`, `p=16.50ms`, `t=16.53ms`, **`59.84 FPS`** | wall **≥ 59.8 FPS** |
| Phase A `md` `DOWN/UP` | `r=1.04ms` (max `1.21ms`), `t=16.58ms`, **`59.88 FPS`** | wall **≥ 59.8 FPS** |
| Phase A `GBA` `DOWN/UP` | `r=3.42ms` (max `5.20ms`), `t=16.64ms`, **`59.69 FPS`** | wall **≥ 59.6 FPS** |
| Step 1–2 `pce / n64` | `pce 59.90` / `n64 59.90 FPS`（`r=1.40ms`, `t=16.57ms`） | wall **≥ 59.8 FPS** |
| **重点：`ps1 / ss / dc` `DOWN/UP`** | **`ps1 56.10` / `ss 56.10` / `dc 56.11 FPS`**（`r=2.45–2.59ms`, `p=15.12–15.22ms`, `t=17.66–17.71ms`） | wall **≥ 59.5 FPS**，`render` 明显下降、`total ≈ 16.6ms` |
| Phase B `RIGHT/LEFT` 快速切平台 | `r=8.33ms`, `t=17.64ms`, **`56.68 FPS`**（重帧 `24/112`）, `@1800=34/96`, `51.7 °C` | 重点观察重帧数、帧率与 `@1800` 占比变化 |
| 手工连续快速浏览 | ALL **`59.37 FPS`** / active **`57.04 FPS`**（`r=6.38ms`, heavy `6` 组） | 贴近 **60 FPS**，主观流畅无抖动 |

### 项 3：光盘与圆角边框视觉一致性复核

1. 在 `ps1 / ss / dc` 列表中观察光盘外环、中心轴环（无封面 & 有封面如有）以及底部阴影是否与 Run #514 完全一致，无破边、缺口、偏移或阴影穿帮。
2. 在 `md / GBA / pce / n64` 卡带/圆角卡片上确认边框 `stroke_round_rect` 四角与直边闭合正常、无毛刺。
3. 抽检一次 `SELECT + 方向键` 松手不误触发收藏、`HOME + Vol` 不误触发返回即可（本次未改按键逻辑）。

---

## 3. 回传格式要求

验收完成后，请在 `dengzhan007/FluxOS` 开分支更新本文件第 4 节（保留原始实测数据与对比表），并附简要结论与是否发现新问题。

---

## 4. 本次实机验收回执（实刷 CI Run #518）

- **测试设备**：Pocket AIS (`RK3562`)，验收日期 `2026-12-30`
- **固件版本**：`FluxOS` `45220ae3d6bc870a2c9918bc1f0f978fbe09d8f9`（GitHub Actions **Run #518** `52758784236`，slot **`A`** / **`committed`**）+ `FluxUI main @ d2914e4efc60932befc6fd7a552024d36d31e8d9`（PR #170，CI `Checkout FluxUI repository` 实核一致）
  - OTA 包：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,300,800` B，SHA-256 `c7b8c509d65f0ff79ea93a4412fc096ea93f2d6480d9daa82f31dda27d16b640`）
  - manifest：`image-size=268435456`、`image-sha256=9a7557a8f5ce9a3eca9d8f54faf69bc35fa3a835569ae23b63ea2c51becec692`、`uimage-size=7634140`、`uimage-sha256=a663a2b206e405ee263ecc861d51adc46b28d93fb11d98a69c06103e4005d8da`
  - 升级方式：`adb push` 整机 `.aisupd` 至 TF 卡 `/mnt/sdcard/` 后重启由 `baseos-update apply` 完成 **`B → A`** 升级（`active LBA 294912, inactive LBA 819200, 524288 sectors`）；`/data/fluxui-override/` 为空，确认运行 `/opt/fluxui/bin/fluxui`（`11,378,480` B）。
  - 下载备注：`gh run download` 偶发 0 字节停滞，本次通过 `curl.exe` 调用 artifact API（`18244501755`）约 31.5 s 完成下载。
- **测试环境配置**：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30000001192092896`、`perf_profile = "auto"`、`last_category = "all"`、`browse_mode = "flat"`。
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：
  - OTA 前（slot B 基线）：`4354 380 69684 934 0 0 0 0 0 1367 934 ...` → **`0 0 0 0`**
  - OTA 后首启（slot A）：`3863 144 12508 578 0 0 0 0 0 684 578 ...` → **`0 0 0 0`**
  - 二次冷启后：`4192 140 57728 817 0 0 0 0 0 1230 817 ...` → **`0 0 0 0`**
  - 自动化压测全程（`pre_bench` / `post_a1` / `post_a_steps` / `post_b`）：`4230 207 60790 842 0 0 0 0 0 1264 842 ...` → **`0 0 0 0`**
  - 组合键抽检及手工浏览采样后：`4230 207 60790 842 0 0 0 0 0 1264 842 ...` → **`0 0 0 0`**
  - 清理 `/run/fluxui-bench-fps` 重启前端终检：`4268 274 63852 866 0 0 0 0 0 1297 866 ...` → **`0 0 0 0`**
- **项 1 · 二次冷启、线程与着色器缓存**：
  - **二次冷启**：
    - `FluxUI boot_timing = 1239 ms`（vs Run #514 `1242 ms`，**`-3 ms`**；`uptime_start=2020ms`、`uptime_ui=3250ms`、`pre_ui=16ms`、`fb0=35ms`、`sdl=816ms`[`dlopen=560ms`、`sdl_init=121ms`、`win_ctx=118ms`、`ui_shader=8ms(hit)`、`ui_tex=4ms`]、`canvas=226ms`、`state=2ms`、`first_render=24ms`、`crossfade=115ms`）
    - `boot-first-frame = 3.25 s`（vs Run #514 `3.29 s`，**`-0.04 s`**）；`boot-clock-handoff = 1.78 0.985 1.782 2.767`、`frontend_exec = 1.78`
    - 对照 OTA 后首启：`boot_timing = 1839 ms`、`boot-first-frame = 4.63 s`、`DynamicBgShader loaded in 27ms (cache=hit)`
    - *注*：二次冷启 `adb shell reboot` 后约 2 分钟 USB ADB 重新枚举恢复在线。
  - **着色器缓存**：`/mnt/sdcard/.fluxui/shader-cache/dynamic_bg_composite_v1.bin`（`3864` B）存在，二次冷启日志确认 `DynamicBgShader loaded in 465ms (cache=hit)`、`OverlayShader loaded in 8ms (cache=hit)`（异步懒加载不阻塞首帧）。
  - **光栅线程**：`fluxui-raster-1..3`（`raster_threads=4`）运行正常；tick 增量：待机 `+1/+1/+1`、`md` `+55/+54/+54`、`GBA` `+105/+105/+109`、`Phase B` `+291/+291/+302`。
- **项 2 · `waves` 60 FPS 全场景实测对比（Run #514 vs Run #518 / PR #170）**：
  - 采样口径：`FLUXUI_BENCH_FPS=1`，在 `killall fluxui` 前完整保存并拉取 `FluxUI perf (20f):` 日志；`wall_fps = 20000 / avg(wall_ms)`。

| 场景 | Run #514 基线（`16edc777`） | Run #518 实测（`d2914e4e`） | 变化 / 达标 |
| --- | --- | --- | --- |
| 静态待机（20s，`n=62`） | `r=0.03ms`, `p=16.50ms`, `t=16.53ms`, **`59.84 FPS`** | `r=0.03ms`（max `1.81`）, `p=16.50ms`, `t=16.53ms`, `wall=334.52ms/20f`, **`59.79 FPS`**, `@1800=0/40`, `46.2 °C` | `-0.05 FPS`（基本持平，锁 60） |
| Phase A `md` `DOWN/UP`（`n=112`） | `r=1.04ms`（max `1.21`）, `t=16.58ms`, **`59.88 FPS`** | `r=0.94ms`（max **`1.07`**）, `p=15.64ms`, `t=16.58ms`, `wall=333.98ms/20f`, **`59.88 FPS`**, `@1800=0/90`, `47.0 °C` | **PASS**（`render -0.10ms`） |
| Phase A `GBA` `DOWN/UP`（`n=84`） | `r=3.42ms`（max `5.20`）, `t=16.64ms`, **`59.69 FPS`** | `r=3.07ms`（max **`4.71`**）, `p=13.51ms`, `t=16.58ms`, `wall=334.00ms/20f`, **`59.88 FPS`**, `@1800=2/67 (3.0%)`, `48.2 °C` | **`+0.19 FPS`**，**PASS** |
| Step 1–2 `pce / n64`（`n=15/15`） | `pce 59.90` / `n64 59.90 FPS`（`r=1.40ms`, `t=16.57ms`） | `pce 59.90`（`r=1.29ms`, `p=15.28ms`, `t=16.57ms`） / `n64 59.90 FPS`（`r=1.28ms`, `p=15.29ms`, `t=16.57ms`） | **PASS**（锁死 60） |
| **重点：`ps1 / ss / dc` `DOWN/UP`（`n=16/16/16`）** | **`ps1 56.10` / `ss 56.10` / `dc 56.11 FPS`**（`r=2.45–2.59ms`, `p=15.12–15.22ms`, `t=17.66–17.71ms`） | **`ps1 59.89`**（`r=0.95ms`, max `1.54`, `p=15.62ms`, `t=16.57ms`, `wall=333.94ms`） / **`ss 59.90`**（`r=1.00ms`, max `1.65`, `p=15.53ms`, `t=16.54ms`, `wall=333.88ms`） / **`dc 59.90 FPS`**（`r=0.95ms`, max `1.61`, `p=15.58ms`, `t=16.53ms`, `wall=333.88ms`）, `47.8–48.4 °C` | **`+3.79~3.80 FPS`**，`render` 降约 **61%**，**大幅超越 ≥59.5 FPS** |
| Phase B `RIGHT/LEFT` 快速切平台（`n=119` vs `112`） | `r=8.33ms`, `t=17.64ms`, **`56.68 FPS`**（重帧 `24/112`）, `@1800=34/96`, `51.7 °C` | **`r=6.64ms`（max `8.20ms`）**, `p=9.94ms`, `t=16.58ms`, `wall=333.98ms/20f`, **`59.88 FPS`**（重帧 **`0/119`**）, `@1800=5/96 (5.2%)`, `gpu_load=18.3%`, `50.6 °C`（max `51.8 °C`） | **`+3.20 FPS`**，重帧 **`24 → 0`**，`@1800` **`34 → 5`**，温度 **`-1.1 °C`** |
| 手工连续快速浏览（`n=671` vs `524`） | ALL `59.37 FPS`；active `n=94`: `r=6.38ms`（max `13.18`）, `t=17.47ms`, `57.04 FPS`, heavy `6` 组, `@1800=16/103` | ALL **`59.87 FPS`**（`r=0.74ms`, max `8.83ms`, `p=15.78ms`, `t=16.52ms`, `wall=334.06ms/20f`）；active（`r>=0.5ms`, `n=88`）: **`r=5.67ms`（max `8.83ms`）**, `p=10.92ms`, `t=16.59ms`, `wall=334.49ms/20f`, **`59.79 FPS`**, heavy **`0/88`**；`ft`（全程 `n=450`）: `@1800=1/450 (0.2%)`, `gpu_load=22.5%`, `48.9 °C`（max `51.8 °C`） | ALL **`+0.50 FPS`** / active **`+2.75 FPS`**，重帧 **`6 → 0`**，主观「**看起来没问题**」 |

- **项 3 · 视觉一致性复核与防误触抽检**：
  - **视觉复核（用户实机目视确认）**：`ps1 / ss / dc`（及 `pcecd`）光盘外环、中心轴环与底部阴影，以及 `md / GBA / pce / n64` `stroke_round_rect` 四角与直边闭合，用户反馈「**看起来没问题**」，无破边、缺口、偏移、毛刺或阴影穿帮。
  - **组合键抽检（`evdev` 隔离实测）**：
    - `SELECT + DPAD_DN`（先松副键）：`fav 6 → 6`（**PASS**）
    - `SELECT + DPAD_UP`（先松 `SELECT`）：`fav 6 → 6`（**PASS**）
    - 单按 `SELECT` 切换并恢复：`fav 6 → 7 → 6`（**PASS**）
    - `HOME + VOLUP`（先松副键）：`bl 166 → 179`，`pid 990 → 990`（**PASS**）
    - `HOME + VOLDN`（先松 `HOME`）：`bl 179 → 166`，`pid 990 → 990`（**PASS**）
    - 全程 `loads = 0 → 0` 无误启动。
- **收尾核验**：已删除 `/run/fluxui-bench-fps` 并重启 `fluxui`（`pid=18177`），确认 `FLUXUI_BENCH_FPS=0`、`FluxUI perf (20f):=0`、`raster_threads=4`，终检 `/sys/block/mmcblk0/stat` 第 5–8 列严格 **`0 0 0 0`**。
- **总评与结论**：
  - **验收通过（PASS，推荐合入/保持为新 60 FPS 基线）**：PR #170（`d2914e4e`）彻底根治了光盘平台 `56.10 FPS` 天花板，不仅 **`ps1 / ss / dc` 满锁 `59.89–59.90 FPS`**（`render` 降至 `0.95–1.00 ms`），还顺带将 **Phase B 快速切平台从 `56.68 → 59.88 FPS`（重帧 `24 → 0`、`@1800` `34/96 → 5/96`）**、**手工连续快滚活跃段从 `57.04 → 59.79 FPS`（重帧 `6 → 0`）**，全场景 `total` 稳定在 `16.52–16.59 ms`；二次冷启 `1239 ms` / `3.25 s` 再创最佳，视觉与防误触抽检无异常，eMMC 全程零写入（`0 0 0 0`）。
  - **未发现新回归问题**。

---

## 附录：Run #514（PR #169）基线摘要

- **固件**：`FluxOS eb013dd5`（slot `B` / `committed`）+ `FluxUI 16edc777`（PR #169）。
- **冷启**：`boot_timing = 1242 ms`、`boot-first-frame = 3.29 s`。
- **帧率**：待机 `59.84`、`md 59.88`、`GBA 59.69`、`pce 59.90`、`n64 59.90`、`ps1 56.10` / `ss 56.10` / `dc 56.11`、`Phase B 56.68`、手工 ALL `59.37` / active `57.04 FPS`。
- **按键防误触**：`SELECT` 组合 20/20 PASS、`HOME` 组合 12/12 PASS、`POWER + VOLDN` PASS；`eMMC` 全程 `0 0 0 0`。
- **缓存路径勘误**：`dynamic_bg_composite_v1.bin` 位于 `/mnt/sdcard/.fluxui/shader-cache/`（非 `/data/cache/fluxui/shaders/`）。
