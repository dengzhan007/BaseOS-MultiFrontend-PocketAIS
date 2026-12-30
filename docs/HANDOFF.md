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

## 4. 实机验收回填区（待 Antigravity 回填）
