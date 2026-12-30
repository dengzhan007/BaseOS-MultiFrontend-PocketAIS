# Pocket AIS 界面重构与功能差距分析完成报告（2026-12-31）

> **基线**：`FluxOS` Run #518（slot `A` `committed`）+ `FluxUI` 夜间待合 PR #171–#175 + `FluxOS` 夜间待合 PR #185–#188。
> **安全红线**：全程 **0 PR 自动合并**；内置 eMMC `/dev/mmcblk0*` 写计数第 5–8 列严格 **`0 0 0 0`**；两项新增 `FluxUI` PR（#176、#177）均经 WSL 本地验证与 GitHub Actions CI **100% 绿灯**（`Host Check & Test` + `Build Pocket AIS (aarch64)`）。

---

## 1. 新增待审阅 PR（均未合并，CI 全绿）

| 仓库 / PR | 分支 / Commit | 主题 | CI Run（状态） | 本地 WSL 验证 |
| --- | --- | --- | --- | --- |
| `FluxUI` [#176](https://github.com/dengzhan007/FluxUI/pull/176) | `feat/ui-menu-ia-redesign` (`d33c14a2`) | 掌机端设置菜单 IA 重构（6 分类 / Level-3 灯效 / `L1/R1` / `START` 快捷弹窗） | [52793650601](https://github.com/dengzhan007/FluxUI/actions/runs/52793650601) — **2/2 PASS** | `cargo test -p flux-app` **179/179 PASS**；`aarch64` check PASS；改动文件 **0 新增警告** |
| `FluxUI` [#177](https://github.com/dengzhan007/FluxUI/pull/177) | `feat/web-unslop-ia-redesign` (`1844aaea`) | Web 管理台（`:8080`）**Atelier Unslop** 视觉重绘 + 3×7 IA 重构 | [52793704880](https://github.com/dengzhan007/FluxUI/actions/runs/52793704880) — **2/2 PASS** | `RUSTFLAGS="-D warnings" cargo test -p flux-web` **47/47 PASS（0 警告）**；JS 5/5 语法 OK；366 DOM ID 0 重复 0 缺失 |

> **合并协调提示**：
> - `FluxUI` **PR #176** 与 PR #171 / #174 / #175 同触及 `crates/flux-app/src/ui/`，建议按 `#171 → #174 → #175 → #176` 顺序合并并关注少量上下文冲突。
> - `FluxUI` **PR #177** 重构了 `crates/flux-web/src/assets/index.html`：建议与 **PR #173**（ES-DE `gamelist.xml` 导入器）协调顺序——合并 #177 后，可将 PR #173 的 ES-DE 导入卡片顺畅挂载到新的 `游戏库 → 合集导入导出`（`sub-lib-col`）子标签页。

---

## 2. 核心交付内容摘要

### A. `FluxUI` PR #176 — 掌机端菜单 IA 重构（`crates/flux-app/src/ui/{menu.rs,state.rs,mod.rs,render.rs}`）
- **重平衡 6 大顶级分类**（1024×768 单页零滚动）：`界面与外观`、`屏幕与声音`、`游戏与画面`、`按键与操控`、`网络与共享`、`硬件与系统`。
- **新增全局实用项**：
  - `时光回溯`（`RewindMode`：`auto` / `on` / `off`）
  - `风扇模式`（`FanMode`：`Auto` / `FollowPerf` / `Quiet` / `Balanced` / `Performance` / `Turbo` / `Off`，通过 `flux_web::fan::apply_fan_for_user` 实时下发）
  - 合并原分散两处的帮助项为统一 **`按键与快捷键说明`**（`ControlsGuide`）
  - `摇杆灯效 ›`（`LedSubmenu`）入口
- **导航与交互打磨**：
  - 二级菜单支持 **`L1 / R1` 直接切换分类**（标题栏展示 `‹ X/6  Title ›`）；
  - 新增 **三级 `摇杆灯效` 子页面**（`SysSubPage::Led`），按 `B` 返回并精确恢复二级菜单光标，同步更新 `active_overlay_key` / `sys_menu_chrome` 缓存键；
  - 依赖项（`WallpaperDim`、`DynamicBezel`、`CloudSyncContent`、`Led*`）改为**真正条件隐藏**并安全钳制 `item_idx` / `item_scroll`；
  - 组标题改为紧凑不可聚焦分隔条，统一标签基线。
- **重构 `START` 快捷弹窗**：聚焦「当前平台 / 当前游戏」覆写（核心、平台/游戏性能、3D 渲染分辨率、**平台风扇模式**、**平台遮罩**、**平台 BIOS 文件**，以及精简后的单行 **`立即手动云同步`**），支持 `VISIBLE_ROWS = 7` 垂直滚动与滚动条。
- **单元测试**：补充/更新 6 分类、L1/R1 切换、三级灯效子页、条件隐藏与钳制、`START` 弹窗动态项与滚动单测（`179/179 PASS`）。

### B. `FluxUI` PR #177 — Web `:8080` Atelier Unslop + 3×7 IA 重构（`crates/flux-web/`）
- **Atelier Unslop 视觉语言**（署名 `heydamir/unslop`，CC BY 4.0）：
  - 暖中性暗色阶梯（`#161513` / `#1C1A18` / `#262421`、`rgba(239,233,222,0.08)` 细线）+ 单一陶土强调色（`#D46A43`），内置可选 **Archival Light 亮色切换**（`[data-theme="light"]`，持久化于 `localStorage`）；
  - 严格 4px 栅格、嵌套圆角（`12px / 8px / 6px`）、遥测数字 `tabular-nums`、细线子标签、移动端抽屉导航；零霓虹渐变、零光晕、零磨砂玻璃模糊与重阴影。
- **3 组 × 7 分区 IA 重组与交互修复**：
  - `工作台`：`概览`（新增 **PWM 风扇快捷切换**；修复 `详情 →` 跳转至 `文件与维护 → 远程服务`）、`游戏库`（`游戏列表与上传`、`合集导入导出`）；
  - `个性化与硬件`：`界面与外观`（`主题与布局` 统一保存 8 项外观参数+字体管理；`壁纸管理` 剥离硬件灯控；`声音与操控` 合并 SFX+BGM 统一保存 & 热键+防抖+扳机统一保存）、`硬件与显示`（`性能与散热` 将 16 预设自定义曲线与分平台规则折叠至 `<details class="adv-fold">`；`屏幕与游戏画面` 汇总亮度/BCSH/比例/滤镜/帧混合/遮罩；`摇杆灯效` 独立子页统一日常保存并折叠高级校准；`游戏体验与电源`）；
  - `生态与运维`：`平台与扩展`（迁入 `BIOS、边框与金手指`）、`云存档与联机`（移除 SMB/FTP/SSH）、`文件与维护`（迁入 `远程服务 (SMB/FTP/SSH)`）。
- **表单防漏存**：各卡片保存按钮新增 `is-dirty` 未保存高亮状态。
- **质量与兼容**：修复 `crates/flux-web/src/fan.rs` 既有 `unused_assignments` 警告（`rustc 1.100.1`），新增 `unslop_ia_html_and_prefs_roundtrip` 测试；`flux-web` 在 `-D warnings` 下 **47/47 PASS、0 警告**；`crates/flux-mod`、`crates/flux-app` 零改动。

### C. 掌机系统功能差距与架构对标分析（[`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md)）
- 完成对 **`llj503/dArkOS-PokectAis`**（Pocket AIS 同硬件社区移植）的源码级专项拆解，并与 **OnionOS / muOS / MinUI·NextUI / ROCKNIX / Knulli / CrossMix / Spruce / ES-DE** 横向矩阵对标。
- 输出 **P0（4 项）/ P1（7 项）/ P2（6 项）** 轻量落地方案及 **明确不做（Anti-Goals）清单**，**全部待人工审阅与拍板后排期**（详见 `docs/HANDOFF.md` 第 1.2 节）。
- 核心高 ROI 发现摘录：
  - **P0**：低电量自动存盘并安全关机保护、S3 休眠超时自动转关机（RK817 RTC）、镜像构建清除 TF 卡 FAT32 Dirty Bit（偏移 `0x41`）、RK817 `battery/status` vs `current_now` 滞回核验。
  - **P1**：基于 `.resume.state` + 缩略图的轻量 **Game Switcher**、接通 libretro **游戏内多盘换盘**、**撤销存/读档（Undo）+ 自动递增槽位**、**摇杆死区与校准测试**、**耳机/蓝牙自动切声道 & 独立记忆音量**、**USB OTG 手动角色切换**（无 8s 后台轮询）、**随机选游 + 筛选排序 + 游玩时长看板**。
  - **P2 / P3 亮点**：`dArkOS-PokectAis` 验证的 **`bmdhacks/malisx2` Vulkan 1.3 ICD (`-mcpu=cortex-a53`)** 可直接对标 P3 Vulkan 1.3 路线并解锁 PS2（`armsx2-sdl`）与 3DS（`azahar_libretro.so`）。

---

## 3. 关机前 Pocket AIS 只读健康检查

在 2026-12-31 关机前对机台进行的只读核验结果：
- **运行时间**：`uptime 3:01`
- **电池状态**：`100% Full`
- **内置 eMMC 安全红线**：`/sys/block/mmcblk0/stat` 第 5–8 列写计数严格 **`0 0 0 0`**（全程零写入）。
