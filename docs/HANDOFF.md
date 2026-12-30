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

## 4. 本次实机验收回执（待回填）

- 待 Antigravity 实机验收后填入。

---

## 附录：Run #514（PR #169）基线摘要

- **固件**：`FluxOS eb013dd5`（slot `B` / `committed`）+ `FluxUI 16edc777`（PR #169）。
- **冷启**：`boot_timing = 1242 ms`、`boot-first-frame = 3.29 s`。
- **帧率**：待机 `59.84`、`md 59.88`、`GBA 59.69`、`pce 59.90`、`n64 59.90`、`ps1 56.10` / `ss 56.10` / `dc 56.11`、`Phase B 56.68`、手工 ALL `59.37` / active `57.04 FPS`。
- **按键防误触**：`SELECT` 组合 20/20 PASS、`HOME` 组合 12/12 PASS、`POWER + VOLDN` PASS；`eMMC` 全程 `0 0 0 0`。
- **缓存路径勘误**：`dynamic_bg_composite_v1.bin` 位于 `/mnt/sdcard/.fluxui/shader-cache/`（非 `/data/cache/fluxui/shaders/`）。
