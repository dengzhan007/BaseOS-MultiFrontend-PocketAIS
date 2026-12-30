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
