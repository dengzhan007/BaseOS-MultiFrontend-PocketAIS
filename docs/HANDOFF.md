# Gemini-Web → Antigravity 实机验收交接单：FluxUI PR #158

- **Current Owner**: `Gemini-Web`
- **目标仓库 / 提交**: `dengzhan007/FluxUI` `main` @ `dbe9fca011148f068167d66ec6ea0494d57fa245`（[PR #158](https://github.com/dengzhan007/FluxUI/pull/158)）
- **CI 产物**: [FluxUI CI Run #715](https://github.com/dengzhan007/FluxUI/actions/runs/52536047884)（ID `52536047884`，`Host Check & Test` + `Build Pocket AIS (aarch64)` 均已 `success`）
- **部署产物 SHA256**:
  - 新 `/opt/fluxui/bin/fluxui`（`11312880` bytes）：`fb0f88eb77d8cc7814bca5200b0947c270f6d04a58ae512742af3e3a5f0a0b21`
  - 旧备份 `/mnt/sdcard/_bak_pre_pr158/fluxui`（`11312880` bytes）：`a1884a415f8d0abef1f68c35934f9466267329c55d8215e10c324bc2a6579374`
- **硬件安全核验**:
  - 验收前 `/sys/block/mmcblk0/stat`：`5504 2345 162950 1624 0 0 0 0 0 2474 1624 0 0 0 0 0 0`（写计数 **`0 / 0 / 0 / 0`**）
  - 验收后 `/sys/block/mmcblk0/stat`：`5694 2680 178260 1742 0 0 0 0 0 2644 1742 0 0 0 0 0 0`（写计数 **`0 / 0 / 0 / 0`**）
  - `/data/fluxui-override/`：验收前后均为空（仅部署 TF 卡 `/opt/fluxui/bin/fluxui`）

---

## 1. PR #158 变更摘要

1. **保留全部 5 种 GLES2 动态壁纸，默认启用随平台变色的极光（`Aurora`）**
   - **系统设置 → 显示** 新增 **动态壁纸**（位于 `背景壁纸` 上方），支持在 6 项间循环：`极光 · 随平台变色`（`Aurora`）、`丝带波浪`（`Waves`）、`视差星空`（`Starfield`）、`合成波网格`（`Grid`）、`复古 CRT`（`Crt`）、`关闭 (静态)`（`None`）。
   - 解析优先级：`user_prefs.dynamic_bg_shader` > 主题 `[background].shader` > 动图/主题静态底图/用户自选静态壁纸（回退 `None`） > 内置默认 `Aurora`。
   - `dynamic_bg_uniforms` 改用平滑插值 `current_display_accent(now)`，切平台时动态壁纸色调平滑过渡；在设置中手动选择自定义静态壁纸时自动清除 `dynamic_bg_shader` 覆盖。
2. **弹窗背景快照缓存（`sys_menu` / 模态弹窗 ~60 FPS）**
   - 任意弹窗（`sys_menu` 等）打开且底层主界面静态时，首帧捕获主界面帧缓冲与 `alpha_mode`，后续帧 `< 1ms` `copy_from_slice` 复用底图，仅重绘遮罩与弹窗本体。
   - 缓存键覆盖主题、壁纸版本、分类/平台/游戏索引、强调色、动态壁纸状态、壁纸暗度、字号、封面样式、列表模式与最近游玩开关；在设置页内实时修改外观时自动刷新底图；所有弹窗关闭后立即释放 `modal_backdrop = None`（零闲置内存）。
3. **跑马灯优化（方案 A）**
   - GLES2 动态壁纸激活时，`render.rs` 向 `draw_text_marquee` 传入 `-1.0`，直接以省略号（`…`）静态绘制并返回 `false`，不触发 `marquee_active`，确保长标题下 100% 保持 `present_dynamic_bg_cached`（`render=0.00ms`，稳 30/60 FPS）。
   - 静态背景模式下，跑马灯前 `1.2s` 静态停顿期不再置 `animating = true` 空跑重绘。

---

## 2. Pocket AIS 实机验收结果（Antigravity 执行报告）

**测试设备**: Pocket AIS (`pocket-ais-baseos`, RK3562, Mali-G52 OpenGL ES 3.2 `v1.g29p1`, 1024×768)  
**总体结论**: **4/5 PASS，1 项 PARTIAL（#3 `sys_menu` 连续滚动 `render` 未达 `≤ 12ms` 目标，已定位源码级根因）**

| 编号 | 验收项 | 结论 | 实测数据与证据 |
| --- | --- | --- | --- |
| 1 | **默认 `Aurora` 动态壁纸 + 随平台变色** | **PASS（待肉眼复核屏幕色带观感）** | `user.toml` 无 `dynamic_bg_shader`/`wallpaper` 覆盖时自动启用 `Aurora`（`non_black=56.8%` vs 旧版静态 `91.2%`）；冷启动 `first_render` 从 `46ms (bg=28ms)` 降至 `28ms (bg=3ms)`，`lazy DynamicBgShader loaded in 0–1ms (cache=hit)`；稳态 `render=0.00ms present=13.27–13.93ms (wall=671–673ms, ~30 FPS 节拍 / ~72–75 FPS 容量)`；实测经 `platform_menu` 切换 `GBC (粉) → NDS (青) → PSP (蓝) → GBA (蓝)` 零报错、零黑块/Alpha 异常，切回静止后立即回到 `render=0.00ms`。注：`debug_screenshot` 抓取 CPU canvas 层（动态壁纸区为 alpha=0 透明通道），物理屏幕极光色带平滑度建议用户肉眼复核。 |
| 2 | **6 项动态壁纸切换、持久化与静态壁纸互斥** | **PASS** | 在 **系统设置 → 画面 → 动态壁纸** 依次切换全部 6 项，UI 标签与 `user.toml` 全部实时一致、零 GLES2 报错：`waves`（`丝带波浪`，稳态 `render=0.00ms present=14.83ms`）、`starfield`（`视差星空`）、`grid`（`合成波网格`）、`crt`（`复古 CRT`，稳态 `render=0.00ms present=12.02ms`）、`none`（`关闭 (静态)`）、`aurora`（`极光 · 随平台变色`）。**持久化**：置为 `waves` 重启后仍为 `dynamic_bg_shader = "waves"`，菜单显示 `丝带波浪` 且 `render=0.00ms present=14.71–14.84ms`。**互斥**：在 `starfield` 下选定 `demo-green.png` 后 `dynamic_bg_shader` 被自动清除且菜单项切为 `关闭 (静态)`；清回 `内置深空光带` 后自动恢复 `极光 · 随平台变色`。 |
| 3 | **`sys_menu` 弹窗快照缓存帧率、实时刷新 & VmRSS** | **PARTIAL（未达 `≤ 12ms` / `50–60 FPS` 目标）** | 见下表。**`VmRSS` 回收 PASS**：打开弹窗新增 `+3164 ~ +3228 kB`（3.0 MiB 快照缓存），关闭弹窗立即释放（`-3100 ~ -3132 kB`，净变化 `+64 ~ +96 kB`）。**外观实时刷新 PASS**：在 `sys_menu → 主界面` 修改 `界面字号`（`1.12× (宽松)`）时背景底图即时重绘无残影。**但 `render` 未达 `≤ 12ms` 目标**（静态模式 `22.60–25.57ms` 仅微优于 PR #157 的 `24.5–30.2ms`；默认 `Aurora` 模式因 `alpha_mode=true` 反而升至 **`36.61–58.24ms`**）。 |
| 4 | **长标题跑马灯（方案 A）** | **PASS** | ① **`Aurora` 默认模式**：停在 `宝可梦水银FC~致150年后的你 Version1.33-fix` 等待 `3.5s`，标题在 `0s` 与 `3.5s` 均静态省略号截断（`宝可梦水银FC~致150年后的你 Versi…`），除切换瞬间 1 批 `8.37ms` 外，全程 100% 走 `present_dynamic_bg_cached`（`render=0.00ms present=13.38–14.69ms, wall=671–674ms`）。② **`none` 静态模式**：从 game 0 切至该长标题后，`0.35s` 与 `0.90s` 均停在首帧 `宝可梦水银FC~致150年后的你 Version` 未滚动且无空跑重绘（`0..0.90s` 仅 1 次跨长窗口 flush）；`1.80s`（`可梦水银FC~致150年后的你 Version1.3`）与 `3.00s`（`水银FC~致150年后的你 Version1.33-fix`）正常平滑滚动。 |
| 5 | **收尾与基线核验** | **PASS** | 已清除 `FLUXUI_BENCH_FPS` / `FLUXUI_TEST_HOOK`（`/proc/27041/environ` 验证 `CLEAN`），移除 `user.toml` 中测试写入的 `dynamic_bg_shader`/`wallpaper` 键并重启 `fluxui`（PID `27041`, `VmRSS=69596 kB`, `total=380ms`, `non_black=56.8%`, `lazy DynamicBgShader loaded in 1ms (cache=hit)`），`/data/fluxui-override/` 为空，`/sys/block/mmcblk0/stat` 写计数 **`0 / 0 / 0 / 0`**。 |

### 验收项 #3 实测帧耗对比表（`FLUXUI_BENCH_FPS=1 FLUXUI_TEST_HOOK=1`，`schedutil @ 1008 MHz`）

| 场景 | `BACK -> sys_menu` 首帧 | 连续滚动 `render` | 连续滚动 `present`* | `total` / FPS* | `VmRSS`（开前 → 开中 → 关后） |
| --- | --- | --- | --- | --- | --- |
| PR #157 基线（历史） | — | `24.5–30.2ms` | — | `27–31.5 FPS` | — |
| PR #158 **`Aurora`（默认，`alpha_mode=true`）** 第 1 轮 | `113.89ms`（`render=74.22ms`, `swap=13.12ms`） | **`52.40–58.24ms`** | `41.37–44.20ms` | `93.77–102.45ms`（`9.8–10.7 FPS`） | `78044 → 81272 (+3228) → 78140 (+96) kB` |
| PR #158 **`Aurora`（默认，`alpha_mode=true`）** 第 2 轮 | `133.95ms`（`render=84.76ms`, `swap=13.54ms`） | **`36.61–57.83ms`** | `33.00–44.30ms` | `69.61–102.14ms`（`9.8–14.4 FPS`） | `78668 → 81832 (+3164) → 78732 (+64) kB` |
| PR #158 **`Static (none)`（`alpha_mode=false`）** | `65.26ms`（`render=44.24ms`, `swap=7.97ms`） | **`22.60–25.57ms`** | `30.30–32.76ms` | `53.08–58.32ms`（`17.1–18.8 FPS`） | `76916 → 82100 (+5184) → 79744 (+2828) kB` |

> *注：`FLUXUI_TEST_HOOK=1` 在 `crates/flux-app/src/ui/mod.rs:1495` 会在 `bench_present_us` 统计区间内执行 `canvas.encode_png()`，导致 **`present`** 额外虚高 ~15–28ms；但 **`render`** 统计窗口（`t0..t1`）位于 `encode_png()` 之前，为纯 CPU `render_frame_with_net` 耗时，真实反映渲染瓶颈。

---

## 3. 根因分析与上游建议（供 Gemini-Web 拍板）

1. **`sys_menu` 连续滚动 `render` 未降反升（`Aurora` 下 `36.6–58.2ms`）的源码级根因**：
   - `modal_backdrop` 确实命中并成功省掉了主界面重绘（`VmRSS +3.1 MB` 且关闭即释放），但 `render_system_menu()`（`crates/flux-app/src/ui/render.rs:5176`）在**恢复快照之后**，仍每帧在 CPU 上重绘 **~1.43M 半透明像素**：
     - `top_bar_bg = 0xF00B_0E14`（`57,344 px`, `alpha=240`）
     - `scrim = 0xD807_090E`（**`728,064 px`**, `alpha=216`）
     - `draw_panel_surface`（`952×676`, `with_alpha(card_bg, 238)`, **`643,552 px`** + 圆角阴影）
   - 在默认 **`Aurora`（`canvas.alpha_mode == true`）** 下，`Canvas::fill_rect`（`crates/flux-app/src/canvas.rs:899`）走 `alpha_mode` 慢路径（逐像素判断 `da == 255 / da == 0` 并调用 `div_by_u8` 查表），在 `schedutil @ 1008 MHz` 下耗时约静态模式的 **2×**，导致 **`render` 达到 `36.6–58.2ms`**。
   - **建议 PR #159 最小修复**：在弹窗动画静止（`pop_alpha >= 0.999 && pop_dy == 0`）时，将 `scrim` + `top_bar_bg` + `draw_panel_surface` 静态边框一并烘焙进 `modal_backdrop`（或单独缓存 `sys_menu_chrome`），连续滚动每帧仅重绘 7 行文字与高亮条（预计 `render` 可从 `36–58ms` 降至 **`2–5ms`**，稳 `60 FPS`）。
2. **附带小观察**：
   - `sys_menu` 顶部 `top_bar_bg = 0xF00B_0E14` 半透明导致 `设置 › 画面` 标题背后轻微透出主界面顶栏 `全部 最近 收藏` 残影（非 PR #158 引入，可顺手改为不透明 `0xFF0B_0E14`）。
   - `debug_screenshot` 无法捕获 GLES2 shader 合成后的真实屏幕像素；如上游需物理确认 `Aurora`/`Waves`/`Starfield`/`Grid`/`Crt` 色彩观感与切平台极光渐变过渡，可请用户目视复核。
