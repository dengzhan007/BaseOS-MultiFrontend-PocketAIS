# 实机交接单 — Run #497 后续回归验收（GPU Dim / MenuAnim 降频 / GPU LCD 过渡 / 零 Wrapper FPS 开关）

> **目标对象**：Antigravity（实机真机验证）  
> **前置基线**：Run #497（`FluxOS main @ 0817d938` + `FluxUI main @ bb9c84ea`，A→B OTA 成功，二次冷启 `1229ms`，eMMC `0/0/0/0`）  
> **本次改动来源**：
> - `dengzhan007/FluxUI` PR #166（`fix/run497-gpu-dim-menu-perf-and-gpu-lcd-transition`）
> - `dengzhan007/FluxOS` 本次 PR（`feat/run497-bench-fps-and-handoff`）
> - 合并顺序：先合并 `FluxUI` PR #166，再合并 `FluxOS` PR 触发新 OTA 构建。

---

## 0. 硬件安全硬约束（必须遵守）
- **严禁触碰内部 eMMC（`/dev/mmcblk0*`）**。
- OTA 与测试完成后，必须采集并回传 `/sys/block/mmcblk0/stat` 第 5–8 列，确认严格为 `0 0 0 0`。

---

## 1. 本次改动摘要

1. **`waves` 快速翻页掉帧根因修复（GPU 端 Dim + 透明画布快速路径）**
   - 根因：此前 `render.rs` 在动态壁纸模式下用 `0x4C00_0000`（`da=76`）填充 CPU `canvas.pixels` 实现暗化，导致后续所有 `fill_rect` / `fill_round_rect` / `draw_drop_shadow` / 抗锯齿字体全部落入慢速 Porter-Duff 分支（每像素 3 次 `div_by_u8`），造成快速翻页时 CPU `render_frame` 高达 `10.09–14.88ms`（实测 `47.7–55.2 FPS`）。
   - 修复：将 `dim` 移入 `dynamic_bg` GLES2 fragment shader（`dynamic_bg_v3.bin`），CPU 端恢复纯 `clear_transparent()`（`da==0` 零除法快速路径），并在 `canvas.rs::darken_span` 为纯黑阴影叠加增加零除法分支。
2. **`MenuAnim` 退出满载锁定（`Max -> Performance`）**
   - `hwctrl.rs` 将 `PerfContext::MenuAnim` 从 `PerfProfile::Max` 回调至 `PerfProfile::Performance`（CPU `schedutil` 最高 `2016 MHz`，GPU `simple_ondemand 300–600 MHz`），避免空闲/翻页时 GPU 无故拉满 `900 MHz`。
3. **全平台进出游戏过渡轻微提亮/偏暖修复**
   - 掌机 `HandheldLcd` 进出游戏过渡改走 live GLES2 `sdl.present_game_frame_with_bg`，与实机游戏管线（`Lcd3x` / `LcdGrid` / `FourPass` / `gb_palette` / `handheld_color` / `bezel` / `glow` / `blue_light`）100% 一致，仅平滑衰减 `color.tint`；
   - CRT 关机过渡延迟 `phosphor boost` 至 `t1 > 0.25` 并将峰值由 `150.0` 降至 `85.0`；
   - 游戏内 `DisplayPanelItem::BlueLight` 切换时立即同步 `sdl.set_display_color(...)`。
4. **零 Wrapper 实时帧率采集开关**
   - `FluxOS` `overlay/usr/sbin/frontend-session` 新增 `[ -e /run/fluxui-bench-fps ] && export FLUXUI_BENCH_FPS=1`，实机只需 `touch /run/fluxui-bench-fps` 并重启前端即可开启 `[bench_fps]` 日志输出。

---

## 2. 实机验收项（共 3 项）

### 验收项 1：OTA 升级 + eMMC 零写入 + `/run/fluxui-bench-fps` 开关
1. 执行最新构建的 OTA 升级，确认槽位切换成功、正常进入前端。
2. 记录二次冷启动耗时（对照 Run #497 基线 `1229ms`）与 `/sys/block/mmcblk0/stat` 第 5–8 列（必须严格为 `0 0 0 0`）。
3. 验证零 wrapper 开关：
   ```sh
   touch /run/fluxui-bench-fps
   # 重启前端（按当前系统服务方式重启 fluxui）
   ```
   确认无需修改二进制或写 wrapper 脚本，日志中即出现 `[bench_fps]` 20 帧统计行。测试全部完成后执行 `rm -f /run/fluxui-bench-fps` 并重启前端，确认日志停止输出。

### 验收项 2：`waves` 动态壁纸快速翻页 FPS + `MenuAnim` 频率/温度回归
1. 开启 `/run/fluxui-bench-fps`，在壁纸设为 `waves`（可保持常用暗化度如 `30%`）下：
   - **空闲 15–20 秒**：记录 `render`、`present`、`total` 与 wall FPS。
   - **持续快速翻页/列表滚动 30–60 秒**：重点采集重绘活跃窗口（`render > 0`）的 `render`、`present`、`total` 及实测 wall FPS。
   - 对照 Run #497 基线（重绘组 `render=10.09–14.88ms` avg `12.09ms`, `present=5.60–7.61ms`, `total=16.45–20.62ms`, wall `47.7–55.2 FPS`），验收标准：`render` 显著下降且快速翻页实测 FPS 稳定接近 `59–60 FPS`。
2. 在空闲与快速翻页期间同步采样 CPU 频率、GPU 频率、GPU 负载与 SoC 温度，确认 GPU 不再无故锁在 `900 MHz`（应处于 `300–600 MHz` 动态区间）。

### 验收项 3：全平台进出游戏过渡色温/亮度一致性 + 退出防白闪回归
1. 将护眼模式设为 `blue_light = "medium"`，分别在掌机（GB / GBC / GBA，测试默认滤镜如 `Lcd3x` / `LcdGrid` / `FourPass`）和主机（FC / SFC / MD / PS1，测试 CRT 过渡）下多次进出游戏：
   - **肉眼 + 必要时对比**：进入游戏与热键退出游戏瞬间，画面亮度与色温是否与游戏内完全一致，是否彻底消除轻微提亮/偏暖跳变；
   - **退出防白闪**：热键退出回到主菜单是否仍保持零白屏闪烁；
   - **游戏内护眼切换**：在游戏内快捷菜单切换 `BlueLight` 档位（如 `off` ↔ `medium` ↔ `warm`），确认立即生效且退出过渡无跳变。

---

## 3. 回传格式要求
完成实机测试后，请新建分支更新本文件 `docs/HANDOFF.md`（保留本单编号与实测结论）并提交 PR 到 `dengzhan007/FluxOS`：
- 给出 **OTA / 冷启 / eMMC `0/0/0/0`** 实测表；
- 给出 **`waves` 空闲 vs 快速翻页 `[bench_fps]` 汇总**（组数、min/avg/max `render` / `present` / `total` / wall FPS）及 CPU/GPU 频率与负载采样；
- 给出 **各平台进出游戏过渡 & 游戏内 `BlueLight` 切换** 的 PASS/FAIL 与肉眼观感说明；
- 若仍有异常，附上对应日志片段或复现路径。

---

## 4. 实机验收回填区（Run #502）

- **测试设备**：Pocket AIS (`RK3562`)
- **验收日期**：`2026-12-30`
- **实刷固件**：`Run #502 (52700650788)` / `BASEOS_BUILD=c0542e9bbf196b8c27fe712de5b70389085c4bb9`（内含 `FluxUI main @ 6c7d136b` / PR #166）
  - OTA 包：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,270,080` B，SHA-256 `85f029aaf4cbd3eef99f6faf4837b568f4a953e9171bff345fcf388dbae8bd45`）
  - manifest：`image-sha256=92af5a9f4e230d2ee948a3bbfae8a6670cdaab0c7ec494e78e21ca8d57f441fb`、`uimage-sha256=af35e55530a69afeee35e235c7c4af003ea409f823aca601c9c1ed53a43e8260`
- **测试环境配置**：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30`、`blue_light = "medium"`、`perf_profile = "auto"`、`gb/gbc/gba = "lcd3x"`、`fc/sfc = "scanline"`、`dynamic_bg_v3.bin`（`10,964` B，cache hit）
- **总评**：

| 验收项 | 结论 | 摘要 |
| --- | --- | --- |
| 1. OTA 升级 + eMMC 零写入 + 零 wrapper 开关 | **PASS** | B→A 切槽成功，二次冷启 `1236ms`（基线 `1229ms`），全程 eMMC `0 0 0 0`，`/run/fluxui-bench-fps` 开关启停即生效 |
| 2. `waves` 快速翻页 FPS + `MenuAnim -> Performance` 频温回归 | **部分通过** | GPU 不再锁死 `900 MHz`（改为 `simple_ondemand 500–800 MHz` 动态区间，停手回落 `300/600 MHz`）；但重翻页 CPU `render` 仍为 `9.23–14.73ms`，实测 wall FPS `51.0–56.8 FPS`（**未稳定满 `59–60 FPS`**，主观感受「还是没满帧，但比刚才好」） |
| 3. 全平台进出游戏过渡色温/亮度一致性 + 退出防白闪 + 游戏内 `BlueLight` 切换 | **PASS** | 掌机（GB/GBC/GBA）与主机（FC/SFC/MD/PS1）进出游戏及快捷菜单切换 `BlueLight` 均「完全正常」，无提亮/偏暖跳变、无白闪 |

---

### 4.1 验收项 1：OTA / 二次冷启 / eMMC 零写入 / `/run/fluxui-bench-fps`

| 检查点 | 结果 / 数值 |
| --- | --- |
| 切槽状态 | `B (active LBA 819200)` → **`A (active LBA 294912, inactive LBA 819200, 524288 sectors)`**，`trial: none (committed)`，`payload: none on the card` |
| `/data/fluxui-override/` | 全程为空，实际直接运行 `/opt/fluxui/bin/fluxui` |
| OTA 首启（含 trial confirm） | `boot-clock-handoff`: `2.74 1.088 2.748 3.836`，`boot-first-frame`: `4.03` |
| 二次冷启 `boot-clock-handoff` | `1.80 1.080 1.802 2.882`（`1.08s` before Linux / `1.80s` Linux to menu / `2.88s` total），`boot-first-frame`: `3.27` |
| 二次冷启 `FluxUI boot_timing` | **`total=1236ms`**（`uptime_start=2040ms`、`uptime_ui=3270ms`、`sdl=809ms`[`sdl_init=125ms`]、`canvas=227ms`、`first_render=24ms`、`crossfade=114ms`）；对照 Run #497 基线 `1229ms`（`+7ms`，属正常波动） |
| `dynamic_bg_v3.bin` | `/mnt/sdcard/.fluxui/shader-cache/dynamic_bg_v3.bin`（`10,964` B）已生成，二次冷启 `cache=hit` |
| 零 wrapper 开关开启 | `touch /run/fluxui-bench-fps && killall fluxui` → `/proc/<pid>/environ` 确认存在 `FLUXUI_BENCH_FPS=1`，`/tmp/fluxui.log` 直接输出 `FluxUI perf (20f): ...` |
| 零 wrapper 开关关闭 | `rm -f /run/fluxui-bench-fps && killall fluxui` → 文件不存在，进程无 `FLUXUI_BENCH_FPS` 环境变量，重启后 `/tmp/fluxui.log` 中 `FluxUI perf (20f):` 行数为 **`0`** |

**`/sys/block/mmcblk0/stat` 全程采样（第 5–8 列写计数必须严格 `0 0 0 0`）**：

| 阶段 | 前 4 列（读） | 第 5–8 列（写） |
| --- | --- | --- |
| 刷前（`0817d938`） | `4424 318 72352 1021` | **`0 0 0 0`** |
| OTA 首启（`c0542e9b` slot A） | `3863 144 12508 570` | **`0 0 0 0`** |
| 二次冷启 | `3826 107 10234 552` | **`0 0 0 0`** |
| 开启 `/run/fluxui-bench-fps` 后 | `4271 217 60608 893` | **`0 0 0 0`** |
| 跑完自动化滚动/翻页基准后 | `4288 223 63120 908` | **`0 0 0 0`** |
| 手操验收后、关闭开关前 | `4361 238 70832 961` | **`0 0 0 0`** |
| 关闭开关重启复验（收尾） | `4399 305 73894 984` | **`0 0 0 0`** |

---

### 4.2 验收项 2：`waves` FPS（空闲 vs 自动化高速滚翻 vs 手操）与 `MenuAnim` 频温回归

> 口径说明：与 Run #497 一致，真实墙钟 FPS = `20000 / wall_ms`；日志中的 `~FPS` 为 `1000 / (render + present)`（不含 vsync 等待）。

| 场景 | 样本数 (20f/组) | `render` (min/avg/max) | `present` (min/avg/max) | `total` (min/avg/max) | `wall` 20f (min/avg/max) | **真实墙钟 FPS** (min/avg/max) | 日志 `~FPS` (min/avg/max) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Run #497 重翻页基线（`render>=10ms`） | `30` | `10.09 / 12.09 / 14.88 ms` | `5.60 / 6.09 / 7.61 ms` | `16.45 / 18.17 / 20.62 ms` | `346 / 372 / 419 ms` | `47.7 / 54.0 / 57.8` | `48.5 / 55.3 / 60.8` |
| **Run #502 `waves` 空闲**（`render=0`） | `65` | `0.00 / 0.00 / 0.00 ms` | `5.04 / 6.51 / 9.68 ms` | `5.04 / 6.51 / 9.68 ms` | `333 / 337.7 / 342 ms` | **`58.48 / 59.22 / 60.06`** | `103.3 / 157.1 / 198.5` |
| **Run #502 自动化 Phase A（`DOWN/UP` 滚动）** | `82` | `7.13 / 9.05 / 10.85 ms` | `5.98 / 7.38 / 9.50 ms` | `14.51 / 16.42 / 18.45 ms` | `334 / 357.7 / 385 ms` | **`51.95 / 55.97 / 59.88`** | `54.2 / 61.0 / 68.9` |
| ↳ Phase A 重帧（`render>=10ms`） | `5` | `10.05 / 10.40 / 10.85 ms` | `6.60 / 6.90 / 7.37 ms` | `16.80 / 17.30 / 17.71 ms` | `344 / 360.4 / 371 ms` | `53.91 / 55.54 / 58.14` | `56.5 / 57.8 / 59.5` |
| **Run #502 自动化 Phase B（`RIGHT/LEFT` 翻页）** | `84` | `9.23 / 10.22 / 11.59 ms` | `6.37 / 6.68 / 7.09 ms` | `15.59 / 16.90 / 18.29 ms` | `336 / 352.8 / 406 ms` | **`49.26 / 56.78 / 59.52`** | `54.7 / 59.3 / 64.1` |
| ↳ Phase B 重帧（`render>=10ms`） | `43` | `10.12 / 10.82 / 11.59 ms` | `6.52 / 6.67 / 6.97 ms` | `16.71 / 17.49 / 18.29 ms` | `348 / 362.9 / 376 ms` | `53.19 / 55.13 / 57.47` | `54.7 / 57.2 / 59.8` |
| **Run #502 手操活跃**（剔除 9 组进出游戏间隔） | `60` | `0.49 / 7.44 / 14.73 ms` | `3.77 / 7.26 / 14.50 ms` | `5.02 / 14.70 / 21.37 ms` | `324 / 368.0 / 549 ms` | **`36.43 / 54.81 / 61.73`** | `46.8 / 73.3 / 199.0` |
| ↳ 手操重帧（`render>=10ms`） | `13` | `10.20 / 12.18 / 14.73 ms` | `6.18 / 6.82 / 8.20 ms` | `16.84 / 19.00 / 21.37 ms` | `344 / 394.7 / 435 ms` | **`45.98 / 51.02 / 58.14`** | `46.8 / 53.1 / 59.4` |

**CPU / GPU 频率、负载与温度采样**：

| 阶段 | 样本数 | CPU 策略 / 频率 (`cur / max`) | GPU 策略 / 频率 (`cur / max`) | GPU 负载 | SoC 温度 |
| --- | --- | --- | --- | --- | --- |
| `waves` 空闲（每 0.5s） | `40` | `schedutil` `600–1416 / 1416 MHz` | `simple_ondemand` `300 / 600 MHz` | `22–27%`（均 `24.1%`） | `49.5–50.1 °C`（均 `49.6 °C`） |
| 翻页/滚动（每 0.4s，含 2s 停顿） | `130` | `schedutil` `1008–1800 / 1800 MHz`（`80/130` 在 `1800 MHz`） | `simple_ondemand` **`500 / 800 MHz`**（`126/130` 在 `500 MHz`，停顿处回落 `300 / 600 MHz`） | `15–22%`（峰值瞬时 `45%@600MHz`） | `50.1–56.7 °C`（均 `54.0 °C`） |
| 停手恢复（`waves` 静置） | 复查 | `schedutil` `1416 / 1416 MHz` | `simple_ondemand` `300 / 600 MHz` | `25%@300MHz` | `51.8 °C` |

**关键发现与上游跟进线索**：
1. **GPU 锁 `900 MHz` 已彻底消除**，停手即回落 `300/600 MHz`，温升平稳（峰值 `56.7 °C`）。
2. **文档口径差异提醒**：`FluxUI` 实际源码 `crates/flux-app/src/ui/hwctrl.rs:414-421` 中，`PerfProfile::Performance` 定义为 **CPU `1008–1800 MHz` / GPU `500–800 MHz`**（`Balanced` 才是 CPU `600–1416 MHz` / GPU `300–600 MHz`），与本单文字中写的 `2016 MHz` / `300–600 MHz` 不一致。
3. **为何翻页仍未稳定满 `59–60 FPS`**：
   - 自动化翻页 `render` 峰值由 `14.88ms` 降至 `10.85–11.59ms`，但手操切平台/封面重载突发仍可达 **`14.17–14.73ms`**（`total=20.81–21.37ms`, wall `46.0–48.1 FPS`）；
   - 同时 `MenuAnim` CPU 上限由 `2016 MHz`（`Max`）降至 `1800 MHz`（`Performance`，`-10.7%` 主频），抵消了部分 `clear_transparent()` / `darken_span` 优化收益；
   - 加上整屏 CPU 软渲染 + `present` 上传（稳态 `~6.7ms`）合计仍略超 `16.67ms` 帧预算。若上游目标为重翻页稳跑 `60 FPS`，需进一步剖析 `render_frame`（非 dim 开销：如圆角阴影/文字光栅化/封面缩放混合/局部脏区重绘）。

**手操重翻页原始日志摘录（最后 4 组峰值）**：
```text
FluxUI perf (20f): render=14.61ms present=6.59ms total=21.20ms (~47.2 FPS, wall=430ms)
FluxUI perf (20f): render=14.25ms present=6.58ms total=20.83ms (~48.0 FPS, wall=422ms)
FluxUI perf (20f): render=14.73ms present=6.64ms total=21.37ms (~46.8 FPS, wall=435ms)
FluxUI perf (20f): render=14.17ms present=6.64ms total=20.81ms (~48.1 FPS, wall=421ms)
```

---

### 4.3 验收项 3：全平台进出游戏过渡色温/亮度一致性 + 退出防白闪 + 游戏内 `BlueLight` 切换

| 子项 | 结论 | 实机观感 |
| --- | --- | --- |
| 掌机（GB / GBC / GBA，含 `Lcd3x` / `LcdGrid` / `FourPass`）多次进出 | **PASS** | 用户实测「前三项完全正常」：进出游戏瞬间亮度与色温一致，无轻微提亮/偏暖跳变，退出回主菜单无白屏闪烁 |
| 主机（FC / SFC / MD / PS1，CRT 过渡）多次进出 | **PASS** | 用户实测「完全正常」：CRT 过渡亮度/色温一致，退出回主菜单无白屏闪烁 |
| 游戏内快捷菜单切换 `BlueLight` 档位 | **PASS** | 用户实测「完全正常」：立即生效，退出过渡无跳变 |
| （附加）手操 `waves` 快速翻页主观流畅度 | 参考项 2 | 用户实测「感觉还是没满帧，但比刚才好」（与实测 `46.0–59.9 FPS` / 均 `54.8–56.8 FPS` 吻合） |
