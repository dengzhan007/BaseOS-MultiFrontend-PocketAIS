# 实机交接单 — 4 核 CPU 行分块并行光栅化（`canvas_mt`）实机验收

> **目标对象**：Antigravity（实机真机验证）  
> **前置基线**：Run #502（`FluxOS main @ c0542e9b` + `FluxUI main @ 6c7d136b`，B→A OTA 成功，二次冷启 `1236ms`，eMMC `0/0/0/0`；项 1 / 项 3 全 PASS，项 2 `waves` 翻页 `render=9.05–10.22ms` 峰值 `14.73ms`、wall `51.0–56.8 FPS`）  
> **本次改动来源**：
> - `dengzhan007/FluxUI` PR #167（`perf/canvas-multicore-row-raster`）
> - `dengzhan007/FluxOS` 本次 PR（`docs/run502-multicore-handoff`）
> - 合并顺序：先合并 `FluxUI` PR #167，再合并 `FluxOS` PR 触发新 OTA 构建。

---

## 0. 硬件安全硬约束（必须遵守）
- **严禁触碰内部 eMMC（`/dev/mmcblk0*`）**。
- OTA 与测试完成后，必须采集并回传 `/sys/block/mmcblk0/stat` 第 5–8 列，确认严格为 `0 0 0 0`。

---

## 1. 本次改动摘要

1. **轻量级 4 核常驻行条带光栅化线程池（`crates/flux-app/src/canvas_mt.rs`）**
   - 零外部依赖，在 RK3562（4× Cortex-A53）上常驻 3 个工作线程（`fluxui-raster-1..3`）+ 主线程作为 worker 0，组成 **4 核并行光栅化**；
   - 帧内连续大绘制采用短自旋（`4096` 次）极速唤醒（~1–2µs，零 futex 系统调用），空闲时自动 Dekker 顺序休眠至 `Condvar`（空闲 CPU 占用 `0%`）；
   - 小图元（`est_pixels < 20_000` 或 `rows < 16`）直接主线程内联执行，零同步开销。
2. **核心像素热路径多核化 + 不透明封面零分支快路径（`crates/flux-app/src/canvas.rs`）**
   - 将 `clear_transparent`、`clear_gradient`、`dim_pixels_into`、`draw_radial_glow`、`draw_drop_shadow`、`fill_rect`、`fill_round_rect`、`draw_image_fit`、`draw_image_cover`、`draw_image_round_cover_dimmed` 全部接入 `parallel_rows_mut` 按互不重叠的行条带并行绘制；
   - 为 `draw_image_fit` 与 `draw_image_cover` 增加 `img.is_opaque && alpha_mul == 255` 无分支快路径；
   - 启动时预热线程池并在 `/tmp/fluxui.log` 输出 `FluxUI fonts: ... raster_threads=4`。

---

## 2. 实机验收项（共 2 项）

### 验收项 1：OTA 升级 + eMMC 零写入 + 4 核线程池启动确认
1. 执行最新构建的 OTA 升级，确认槽位切换成功、正常进入前端。
2. 记录二次冷启动耗时（对照 Run #502 基线 `1236ms`，确认无明显回退）与 `/sys/block/mmcblk0/stat` 第 5–8 列（严格 `0 0 0 0`）。
3. 检查 `/tmp/fluxui.log` 启动行确认输出 `raster_threads=4`，确认无画面撕裂、错位、缺行等渲染异常。

### 验收项 2：`waves` 动态壁纸高速翻页/手操实测 FPS + 频率/温度回归
1. 通过零 wrapper 开关开启帧率采集：
   ```sh
   touch /run/fluxui-bench-fps && killall fluxui
   ```
2. 在 `waves` 动态壁纸（`wallpaper_dim = 0.30`、`perf_profile = "auto"`）下执行与 Run #502 同口径测试：
   - **空闲 15–20 秒**：记录 `render`、`present`、`total` 与真实墙钟 FPS，并确认空闲 CPU 占用无异常上升（`fluxui-raster-*` 休眠）。
   - **自动化 Phase A（`DOWN/UP` 连续滚动）与 Phase B（`RIGHT/LEFT` 连续翻页）**：记录 20f 汇总（min/avg/max `render`、`present`、`total`、真实 wall FPS），直接对比 Run #502 基线（Phase A `render=9.05ms` wall `55.97 FPS`；Phase B `render=10.22ms` wall `56.78 FPS`）。
   - **手操快速翻页/切平台**：记录重绘峰值 `render`、wall FPS 与用户主观流畅度观感。
   - **频温采样**：同步采样 CPU（`schedutil 1008–1800 MHz`）、GPU（`simple_ondemand 500–800 MHz`）、GPU 负载与 SoC 温度。
3. 测试完毕后 `rm -f /run/fluxui-bench-fps && killall fluxui` 关闭日志并复查 eMMC `0 0 0 0`。

---

## 3. 回传格式要求
完成实机测试后，请新建分支将实测数据表（Run #502 vs 本次对比）、`raster_threads=4` 确认、频温采样与 PASS/FAIL 结论回填到 `docs/HANDOFF.md` 并提 PR 到 `dengzhan007/FluxOS`。

---

## 4. 实机验收回填区（Run #506）

- **测试设备**：Pocket AIS (`RK3562`)
- **验收日期**：`2026-12-30`
- **实刷固件**：`Run #506 (52708789289)` / `BASEOS_BUILD=65d28406e39c9b24745642d9e330e733a5362352`（内含 `FluxUI main @ 844347d6275d5f72d300337fadb5e25d0d9fd3bd` / PR #167 `canvas_mt`）
  - OTA 包：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,290,560` B，SHA-256 `7195b0d394ff12a8c3959ccfaa57eeee0ba814675a717255f3f8df7c4ac9eb9a`）
  - manifest：`image-size=268435456`、`image-sha256=9ec64b8bb39bab3fc5847c82bf231bc978e0e563b29a1b0901318d9127fbd636`、`uimage-size=7634140`、`uimage-sha256=b260874de373d4775302767235908383425edcd479776836c6a53ce110035e7d`
- **测试环境配置**：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30000001192092896`、`perf_profile = "auto"`、`last_category = "all"`、`last_platform_id = "md"`、`browse_mode = "flat"`、`dynamic_bg_v3.bin`（`10,964` B，cache hit）
- **总评**：

| 验收项 | 结论 | 摘要 |
| --- | --- | --- |
| 1. OTA 升级 + eMMC 零写入 + `raster_threads=4` 启动确认 | **PASS** | A→B 切槽成功（slot `B`，`committed`），二次冷启 `1250ms`（基线 `1236ms`，`+14ms`），全程 eMMC 第 5–8 列严格 **`0 0 0 0`**；日志确认 `raster_threads=4`、`fluxui-raster-1..3` 常驻且画面无撕裂/错位/缺行 |
| 2. `waves` 动态壁纸高速翻页/手操实测 FPS + 频温回归 | **部分通过** | 4 核光栅化在 `DOWN/UP` 滚动下显著降耗时（Phase A `render` `9.05 → 2.97ms`，`-67.2%`，wall `55.97 → 58.83 FPS`；空闲 `fluxui-raster-1..3` 仅 +1~2 ticks、`~0%` CPU）；但在多游戏列表（抽测 Step 3–5）`present` 升至 `10.9–13.6ms`（wall `52.52 FPS`），且 Phase B `RIGHT/LEFT` 切平台仍为 `render=9.47ms`（峰值 `13.50ms`，重帧 34 组均 `12.30ms`，wall `56.46 FPS`）；用户主观观感「画面正常，流畅度感觉和之前区别不大，应该没到60帧」 |

> [!WARNING]
> **附加输入问题（用户实测反馈）**：**现在左右切平台和上下翻游戏列表都不支持按住按键连续翻页（D-Pad 上下/左右缺乏长按连发 / hold-to-repeat）。**

---

### 4.1 验收项 1：OTA / 二次冷启 / eMMC 零写入 / `raster_threads=4`

| 检查点 | 结果 / 数值 |
| --- | --- |
| 切槽状态 | `A (active LBA 294912)` → **`B (active LBA 819200, inactive LBA 294912, 524288 sectors)`**，`trial: none (committed)`，`payload: none on the card` |
| `/data/fluxui-override/` | 全程为空，直接运行 `/opt/fluxui/bin/fluxui` |
| OTA 首启（含 trial confirm） | `boot-clock-handoff`: `1.15 1.086 1.156 2.242`，`boot-first-frame`: `2.45`；`FluxUI boot_timing`: `total=1248ms`（`uptime_start=1210ms`、`uptime_ui=2450ms`、`sdl=826ms`[`sdl_init=130ms`]、`canvas=226ms`、`first_render=26ms`、`crossfade=114ms`） |
| 二次冷启 `boot-clock-handoff` | `0.95 1.072 0.958 2.030`（`boot-first-frame`: `2.43`；对照 Run #502 `1.80 1.080 1.802 2.882` / `3.27`） |
| 二次冷启 `FluxUI boot_timing` | **`total=1250ms`**（`uptime_start=1190ms`、`uptime_ui=2430ms`、`sdl=817ms`[`sdl_init=119ms`]、`canvas=229ms`、`first_render=25ms`、`crossfade=115ms`）；对照 Run #502 基线 `1236ms`（`+14ms`，属正常波动） |
| `raster_threads=4` 日志确认 | `FluxUI fonts: primary=/opt/fluxui/assets/fonts/NotoSansCJKsc-Regular.otf fallbacks=2 raster_threads=4` |
| 常驻工作线程确认 | 二次冷启 `pid=213` 下可见 `234: fluxui-raster-1`、`235: fluxui-raster-2`、`236: fluxui-raster-3`；开启 bench 重启 `pid=722` 下可见 `729/730/731: fluxui-raster-1..3` |
| 画面完整性目检 | 用户实测「画面正常」（无撕裂、错位、缺行、闪烁） |
| `/run/fluxui-bench-fps` 启停 | 开启后 `/proc/722/environ` 含 `FLUXUI_BENCH_FPS=1` 且日志正常输出 `FluxUI perf (20f):`；收尾 `rm -f /run/fluxui-bench-fps && killall fluxui` 后文件已删、`env_FLUXUI_BENCH_FPS=0`、`log_perf_lines=0`、`raster_threads=4` 仍在 |

**`/sys/block/mmcblk0/stat` 全程采样（第 5–8 列写计数必须严格 `0 0 0 0`）**：

| 阶段 | 前 4 列（读） | 第 5–8 列（写） |
| --- | --- | --- |
| 刷前（`c0542e9b` slot A） | `4399 305 73894 984` | **`0 0 0 0`** |
| OTA 首启（`65d28406` slot B） | `3854 106 11712 574` | **`0 0 0 0`** |
| 二次冷启 | `3829 78 9243 559` | **`0 0 0 0`** |
| 开启 `/run/fluxui-bench-fps` 后 | `3905 150 13791 598` | **`0 0 0 0`** |
| 跑完自动化空闲 / Phase A / Phase B 后 | `3905 150 13791 598` | **`0 0 0 0`** |
| 手操验收后、关闭开关前 | `3905 150 13791 598` | **`0 0 0 0`** |
| 关闭开关重启复验（收尾） | `3981 222 18339 636` | **`0 0 0 0`** |

---

### 4.2 验收项 2：`waves` FPS（Run #502 vs Run #506 对比）与频温回归

> 口径说明：与 Run #502 一致，真实墙钟 FPS = `20000 / wall_ms`；日志 `~FPS` 为 `1000 / (render + present)`（不含 vsync 等待）。

| 场景 | 样本数 (20f/组) | `render` (min/avg/max) | `present` (min/avg/max) | `total` (min/avg/max) | `wall` 20f (min/avg/max) | **真实墙钟 FPS** (min/avg/max) | 日志 `~FPS` (min/avg/max) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Run #502 `waves` 空闲（`render=0`） | `65` | `0.00 / 0.00 / 0.00 ms` | `5.04 / 6.51 / 9.68 ms` | `5.04 / 6.51 / 9.68 ms` | `333 / 337.7 / 342 ms` | `58.48 / 59.22 / 60.06` | `103.3 / 157.1 / 198.5` |
| **Run #506 `waves` 空闲（`render=0`）** | `66`（另 1 组 `2.23ms`） | `0.00 / 0.00 / 0.00 ms` | `5.03 / 6.72 / 10.96 ms` | `5.03 / 6.72 / 10.96 ms` | `327 / 338.0 / 344 ms` | **`58.14 / 59.17 / 61.16`** | `91.3 / 152.6 / 199.0` |
| Run #502 自动化 Phase A（`DOWN/UP`） | `82` | `7.13 / 9.05 / 10.85 ms` | `5.98 / 7.38 / 9.50 ms` | `14.51 / 16.42 / 18.45 ms` | `334 / 357.7 / 385 ms` | `51.95 / 55.97 / 59.88` | `54.2 / 61.0 / 68.9` |
| **Run #506 自动化 Phase A（`DOWN/UP`，起始 `md`）** | `139` | **`2.03 / 2.97 / 3.99 ms`** | `4.62 / 9.08 / 12.81 ms` | `7.07 / 12.05 / 15.78 ms` | `324 / 340.2 / 356 ms` | **`56.18 / 58.83 / 61.73`** | `63.4 / 86.1 / 141.4` |
| ↳ Run #506 跨平台抽测 `DOWN/UP` 小列表（Step 1–2） | `12` | `1.06 / 2.68 / 3.51 ms` | `5.24 / 9.19 / 11.61 ms` | `8.14 / 11.87 / 14.75 ms` | `333 / 339.0 / 351 ms` | **`56.98 / 59.02 / 60.06`** | `67.8 / 87.2 / 122.9` |
| ↳ Run #506 跨平台抽测 `DOWN/UP` 多游戏（Step 3–5） | `18` | `0.86 / 5.05 / 6.91 ms` | **`3.72 / 9.51 / 13.63 ms`** | `4.58 / 14.56 / 18.88 ms` | `358 / 381.1 / 401 ms` | **`49.88 / 52.52 / 55.87`** | `53.0 / 77.3 / 218.5` |
| Run #502 自动化 Phase B（`RIGHT/LEFT`） | `84` | `9.23 / 10.22 / 11.59 ms` | `6.37 / 6.68 / 7.09 ms` | `15.59 / 16.90 / 18.29 ms` | `336 / 352.8 / 406 ms` | `49.26 / 56.78 / 59.52` | `54.7 / 59.3 / 64.1` |
| ↳ Run #502 Phase B 重帧（`render>=10ms`） | `43` | `10.12 / 10.82 / 11.59 ms` | `6.52 / 6.67 / 6.97 ms` | `16.71 / 17.49 / 18.29 ms` | `348 / 362.9 / 376 ms` | `53.19 / 55.13 / 57.47` | `54.7 / 57.2 / 59.8` |
| **Run #506 自动化 Phase B（`RIGHT/LEFT`）** | `111` | `3.33 / 9.47 / 13.50 ms` | `6.02 / 6.73 / 7.53 ms` | `9.35 / 16.19 / 20.36 ms` | `331 / 356.0 / 414 ms` | **`48.31 / 56.46 / 60.42`** | `49.1 / 62.8 / 106.9` |
| ↳ Run #506 Phase B 重帧（`render>=10ms`） | `34` | `10.12 / 12.30 / 13.50 ms` | `6.51 / 6.66 / 6.89 ms` | `16.63 / 18.95 / 20.36 ms` | `360 / 391.2 / 414 ms` | **`48.31 / 51.17 / 55.56`** | `49.1 / 52.9 / 60.1` |

> **数据缺失说明（诚实记录）**：手操阶段因收尾命令中 `wc -l /tmp/fluxui.log` 输出含文件名，在 `killall fluxui` 重启前截取手操段 `[bench_fps]` 行失败（`/tmp/perf_manual.txt` 为空）；但手操全过程 `410` 组频温采样（其中活跃 `cmax=1800MHz` 共 `108` 组）与用户主观观感已完整采集。

**工作线程（`fluxui-raster-1..3`）CPU ticks 验证**：
- **空闲 22s 增量**：`fluxui-raster-1`: `9 → 11`（`+2`）、`fluxui-raster-2`: `10 → 11`（`+1`）、`fluxui-raster-3`: `9 → 11`（`+2`），仅对应 1 次 `render=2.23ms` 重绘，空闲休眠正常（`~0.05%` CPU）；主线程 `fluxui`: `371 → 625`，`mali-cmar-backe`: `227 → 409`。
- **自动化基准结束后累计**：`fluxui-raster-1`: `658`、`fluxui-raster-2`: `662`、`fluxui-raster-3`: `656`（三核负载高度均衡）。

**CPU / GPU 频率、负载与温度采样**：

| 阶段 | 样本数 | CPU 策略 / 频率 (`cur / max`) | GPU 策略 / 频率 (`cur / max`) | GPU 负载 | SoC 温度 |
| --- | --- | --- | --- | --- | --- |
| `waves` 空闲（每 0.5s） | `43` | `schedutil` `600–1416 / 1416 MHz`（`@1800=0/43`） | `simple_ondemand` `300 / 600 MHz`（`43/43`） | `21–27%`（均 `24.2%`） | `49.5–50.1 °C`（均 `49.5 °C`） |
| 自动化 Phase A（`DOWN/UP`，每 0.4s） | `115` | `schedutil` `1008–1800 / 1800 MHz`（`@1800=3/115`） | `simple_ondemand` `500 / 800 MHz`（`114/115`，1 次 `300/600`） | `11–22%`（均 `14.9%`） | `50.1–51.8 °C`（均 `51.1 °C`） |
| 自动化 Phase B（`RIGHT/LEFT`，每 0.4s） | `96` | `schedutil` `1200–1800 / 1800 MHz`（`@1800=66/96`） | `simple_ondemand` `500 / 800 MHz`（`95/96`，1 次 `300/600`） | `15–25%`（均 `19.1%`） | `51.2–57.3 °C`（均 `55.5 °C`） |
| 手操活跃段（`cmax=1800`，每 0.4s） | `108`（总 `410`） | `schedutil` `1008–1800 / 1800 MHz`（`@1800=23/108`） | `simple_ondemand` `500 / 800 MHz`（`108/108`） | `9–22%`（均 `16.4%`） | `52.4–56.7 °C`（总均 `52.8 °C`） |
| 停手恢复（`waves` 静置） | 复查 | `schedutil` `1200 / 1416 MHz` | `simple_ondemand` `300 / 600 MHz` | `26%@300MHz` | `51.8 °C` |

---

### 4.3 关键分析与上游跟进线索

1. **`canvas_mt` 对 `DOWN/UP` 纯滚动确有显著收益**：小列表 Phase A `render` 由 `9.05ms` 降至 `2.97ms`（**`-67.2%` / `3.05×`**），且仅 `3/115` 采样冲到 `1800 MHz`，温控仅 `51.1 °C`。
2. **多游戏列表与切平台仍未稳 `60 FPS` 的两个新线索**：
   - **多游戏列表 `present` 异常升高**：抽测 Step 3–5 中 `render` 已压至 `4.94–6.91ms`（均值 `5.05ms`），但 `present` 从常态 `~6.7ms` 升至 **`10.08–13.63ms`**（`wall=366–401ms`，仅 `49.9–54.6 FPS`），怀疑 4 核 `canvas_mt`（含 `4096` 次短自旋）与 `glTexSubImage2D` / `mali-cmar-backe` 或 DDR 带宽发生竞争，或存在额外掉 vsync 帧。
   - **Phase B `RIGHT/LEFT` 切平台仍为瓶颈**：`render` 仍达 `9.47ms` 均 / `13.50ms` 峰（34 组重帧均 `12.30ms`，`wall=48.3–55.6 FPS`），`66/96` 采样顶满 `1800 MHz`。说明切平台重绘的主耗时可能不在 `canvas_mt` 并行路径或 `is_opaque && alpha_mul == 255` 快路径内（如带透明混合的过渡/文字光栅化/封面解码或小图元）。
3. **输入交互缺项（用户实测反馈）**：**左右切平台与上下翻游戏列表目前均不支持按住按键连续翻页（hold-to-repeat）。**
