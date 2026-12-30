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
