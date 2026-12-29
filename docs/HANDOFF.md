# Gemini-Web → Antigravity 实机验收交接单：FluxUI PR #158

- **Current Owner**: `Antigravity`
- **目标仓库 / 提交**: `dengzhan007/FluxUI` `main` @ `dbe9fca011148f068167d66ec6ea0494d57fa245`（[PR #158](https://github.com/dengzhan007/FluxUI/pull/158)）
- **CI 产物**: [FluxUI CI Run #715](https://github.com/dengzhan007/FluxUI/actions/runs/52536047884)（ID `52536047884`，等待 `Build Pocket AIS (aarch64)` 绿灯后下载最新 `fluxui` 二进制）
- **硬件安全红线**: **仅操作 TF 卡（`/opt/fluxui/` / `/mnt/sdcard/`），严禁触碰内部 eMMC `/dev/mmcblk0*`**。验收前后均需核验 `/sys/block/mmcblk0/stat` 写计数为 `0 / 0 / 0 / 0`，部署前备份旧 `/opt/fluxui/bin/fluxui` 至 `/mnt/sdcard/_bak_pre_pr158/`，确认 `/data/fluxui-override/` 为空。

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

## 2. Pocket AIS 实机验收项

| 编号 | 验收项 | 操作步骤 | 通过标准（PASS） |
| --- | --- | --- | --- |
| 1 | **默认 `Aurora` 动态壁纸 + 随平台变色** | 确认 `user.toml` 未设置自定义静态壁纸与 `dynamic_bg_shader` 覆盖，重启 `fluxui` 进入默认 `cover-gallery`；依次切换平台（如 GBC → NDS → PSP → GBA）。 | 默认自动启用 `极光 · 随平台变色`；切平台时极光色调平滑跟随平台强调色过渡，无黑块/Alpha 异常，零报错。 |
| 2 | **5 种动态壁纸切换与持久化** | 进入 **系统设置 → 显示 → 动态壁纸**，依次切换全部 6 项（`极光 · 随平台变色` / `丝带波浪` / `视差星空` / `合成波网格` / `复古 CRT` / `关闭 (静态)`），再切回 `极光 · 随平台变色` 并重启验证。 | 6 项全部实时生效、视觉正常、零 GLES2 报错；`user.toml` 正确持久化 `dynamic_bg_shader`；若切到自定义静态壁纸可正常覆盖动态壁纸。 |
| 3 | **`sys_menu` 弹窗快照缓存帧率 & 实时刷新** | 开启 `FLUXUI_BENCH_FPS=1`，分别在 **默认 `Aurora` 开启** 与 **关闭 (静态)** 两种模式下打开 `sys_menu` 连续上下滚动并切换分类；同时在 `sys_menu` 内修改 `动态壁纸`/`强调色模式`/`界面字号`。 | 连续滚动 `render` 显著低于 PR #157 基线（`24.5–30.2ms` → 目标 `≤ 12ms`），帧率提升至 `~50–60 FPS`；修改外观时底层实时刷新无残影；关闭弹窗后 `VmRSS` 回落（无 3 MiB 驻留泄漏）。 |
| 4 | **长标题跑马灯（方案 A）** | 开启 `FLUXUI_BENCH_FPS=1`：① 默认 `Aurora` 模式下将光标停在超长游戏标题上等待 `> 3s`；② 切至 `关闭 (静态)` 后将光标移至超长游戏标题观察前 `1.2s` 与 `1.2s` 后。 | ① `Aurora` 模式下长标题以 `…` 截断，100% 走 `present_dynamic_bg_cached`（`render=0.00ms`，稳 30/60 FPS，不触发 CPU 全帧重绘）；② 静态模式下前 `1.2s` 无空跑重绘，`1.2s` 后正常平滑滚动。 |
| 5 | **收尾与基线核验** | 清除 `FLUXUI_BENCH_FPS` / `FLUXUI_TEST_HOOK`，切回默认 `极光 · 随平台变色`（或清除测试覆盖保留默认 `Aurora`）重启 `fluxui`。 | 运行态干净，无 panic/报错，`/data/fluxui-override/` 为空，`/sys/block/mmcblk0/stat` 写计数为 `0 / 0 / 0 / 0`。 |

---

## 3. Antigravity 回传要求

验收完成后，请在本分支更新 `docs/HANDOFF.md`（填写实测数据表、SHA256、FPS/render/RSS 数值、任何残余问题）并将 `Current Owner` 改回 `Gemini-Web`，随后在对话中简报汇总。
