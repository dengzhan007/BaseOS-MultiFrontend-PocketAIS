# Pocket AIS 实机验收与协作交接单（2026-12-31 汇总交接）

- **Current Owner**: **`User / Gemini-Web`**
- **Base Baseline**: `FluxOS main @ 8451321`（Run #518 / slot `A` `committed`）+ `FluxUI main @ d2914e4e`（PR #170）
- **最新报告**：
  - 界面重构与差距分析完成报告：[`docs/COMPLETION_REPORT_2026-12-31.md`](COMPLETION_REPORT_2026-12-31.md)
  - 掌机系统与 `dArkOS-PokectAis` 功能差距分析：**[`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md)**（**待人工审阅与拍板**）
  - 夜间批处理总报告：[`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md)
- **Hardware Safety Red Line**: 全程零写入内置 eMMC（`/dev/mmcblk0*`），关机前只读终检 `uptime 3:01`、Battery `100% Full`、`/sys/block/mmcblk0/stat` 第 5–8 列严格 **`0 0 0 0`**；机台运行 `/opt/fluxui/bin/fluxui`（`PID=15760`），`/data/fluxui-override/` 为空。

---

## 1. 需要用户审阅与拍板的事项

### 1.1 双仓 PR 审阅与推荐合并顺序（当前全部未合并，CI 全绿）

> **合并冲突与依赖提示**：
> - **`FluxUI` #176** 与 #171/#174/#175 同触及 `crates/flux-app/src/ui/`，建议按 `#171 → #174 → #175 → #176` 顺序合并。
> - **`FluxUI` #177** 重构了 `crates/flux-web/src/assets/index.html`：建议合并 #177 后，将 **`FluxUI` #173**（ES-DE `gamelist.xml` 导入器卡片）顺畅挂载到新的 `游戏库 → 合集导入导出`（`sub-lib-col`）子标签页。
> - **`FluxOS` #185** 与本交接 PR（[#189](https://github.com/dengzhan007/FluxOS/pull/189)）均修改了 `docs/TODO.md`，本 PR 已涵盖最新状态，可直接合并 #189 后关闭/rebase #185。

1. **先合并 `dengzhan007/FluxUI`（7 个 PR，CI 全部 PASS）**：
   - [#171](https://github.com/dengzhan007/FluxUI/pull/171)（异步封面防闪现，已真机实测 PASS）
   - [#172](https://github.com/dengzhan007/FluxUI/pull/172)（8 个现代 `aarch64` 核心 + `.fxp` Core Mod 打包器）
   - [#174](https://github.com/dengzhan007/FluxUI/pull/174)（内置 **Atelier Unslop** 主题 `id="unslop"`，基于 `heydamir/unslop` CC BY 4.0）
   - [#175](https://github.com/dengzhan007/FluxUI/pull/175)（Phase 2 代码审查/安全加固/清零全部 Rust 警告/`[flash]` 接线）
   - [#176](https://github.com/dengzhan007/FluxUI/pull/176)（**新增** · 掌机端设置菜单 IA 重构：6 分类 / `L1·R1` / Level-3 摇杆灯效 / `风扇模式` & `时光回溯` / `START` 快捷弹窗滚动重构，CI [52793650601](https://github.com/dengzhan007/FluxUI/actions/runs/52793650601) PASS）
   - [#177](https://github.com/dengzhan007/FluxUI/pull/177)（**新增** · Web `:8080` **Atelier Unslop** 重绘 + 3×7 IA 重构 / 统一保存 / 折叠高级项 / `is-dirty`，CI [52793704880](https://github.com/dengzhan007/FluxUI/actions/runs/52793704880) PASS）
   - [#173](https://github.com/dengzhan007/FluxUI/pull/173)（Web 管理台 ES-DE `gamelist.xml` 导入器；建议协调挂入 #177 的 `sub-lib-col`）
2. **再合并 `dengzhan007/FluxOS`（4 个 PR，CI 全绿 5/5 jobs）**：
   - [#186](https://github.com/dengzhan007/FluxOS/pull/186)（解耦旧多前端 `packaging/baseos/` 外壳）
   - [#187](https://github.com/dengzhan007/FluxOS/pull/187)（`docs/03-aisos-tf-compatibility.md` 原厂 AISOS 根因与方案文档）
   - [#188](https://github.com/dengzhan007/FluxOS/pull/188)（Phase 2 代码审查加固 + Ruffle `0.8.6` 原生 KMSDRM `baseos-launch-flash`）
   - [#189](https://github.com/dengzhan007/FluxOS/pull/189)（本汇总交接 PR：`FEATURE_GAP_ANALYSIS_2026-12-31.md`、`COMPLETION_REPORT_2026-12-31.md`、`OVERNIGHT_REPORT_2026-12-30.md`、`HANDOFF.md`、`TODO.md`；合入后可关闭 [#185](https://github.com/dengzhan007/FluxOS/pull/185)）
3. **合并后重编整机 OTA**：等 `FluxUI` 全部合并后触发一次 `FluxOS` `Build Pocket AIS (RK3562)`，打包生成新 `.aisupd` 并做 `A → B` 切槽验证。

### 1.2 【重点】功能差距分析审阅与拍板（[`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md)）

已完成 **`llj503/dArkOS-PokectAis`** 与 **OnionOS / muOS / MinUI·NextUI / ROCKNIX / Knulli / CrossMix / Spruce / ES-DE** 横向对标，**以下 P0/P1/P2 候选项与 Anti-Goals 需人工审阅拍板后方可排期开发**：

- **P0（立竿见影 / 防丢存档与真机稳定性）**：
  - [ ] **低电量自动存盘并安全关机保护（P0-1）**：确认警告弹窗阈值（建议 `10%`）与强制安全关机阈值（建议 `4%` 或 `5%`）。
  - [ ] **S3 休眠超时自动转关机（P0-2）**：确认默认超时时长（建议 `60` 分钟；插电 USB 时自动禁用）。
  - [ ] **FAT32 Dirty Bit 预防性清除（P0-3）**：确认同意在 `build-image.sh` 中补齐主/备引导扇区偏移 `0x41` 清零（借鉴 `dArkOS-PokectAis`）。
  - [ ] **RK817 电池状态真机核验（P0-4）**：拔线读一次 `battery/status` 与 `battery/current_now`，确认是否存在假 `Charging` 误报；若有则在 Rust 端加滞回兜底。
- **P1（核心体验跃迁）**：
  - [ ] **轻量 Game Switcher 快切器（P1-1）**：确定唤起热键（避免与现有 `HOME` / `BACK` / `START` 手势冲突）。
  - [ ] **游戏内暂停换盘（P1-2）**：确认优先接通 `RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE`。
  - [ ] **撤销存/读档（Undo）+ 自动递增槽位（P1-3）**：确认自动递增默认关闭（Undo 默认开启）。
  - [ ] **摇杆死区与校准测试工具（P1-4）**：确认死区默认 `0%` 还是 `8%`。
  - [ ] **耳机/蓝牙自动切声道 & 独立记忆音量（P1-5）**：确认是否启用首次插耳机音量钳制（如 `40%`）。
  - [ ] **USB OTG 手动角色切换（P1-6）**：确认重启后默认回到 `充电与 ADB` 模式（不做后台 8s 轮询）。
  - [ ] **Random 随机游戏 / 筛选排序 / 游玩时长看板（P1-7）**：确定 Random 入口位置（搜索弹窗顶部或平台快捷操作）。
- **P2 / P3（生态拓展）与 Anti-Goals 确认**：
  - [ ] **Vulkan 1.3 路线拍板（P2-1）**：是否优先评估 `dArkOS-PokectAis` 已验证的 **`bmdhacks/malisx2` (`-mcpu=cortex-a53`)**（可同时解锁 PS2 `armsx2-sdl` 与 3DS `azahar_libretro.so`）？
  - [ ] **掌机端删除 ROM 权限（P2-4）**：仅允许「隐藏」（物理删除留给 Web），还是二次确认后允许物理删除？
  - [ ] **Web 一键备份包默认内容（P2-3）**：默认仅备份配置 + `.srm`（`savestates` 可选勾选）？
  - [ ] **外置模拟器轻量 Wayland OSD（P2-6）**：是否排期，还是保持 DraStic/PPSSPP/Flycast 原生菜单？
  - [ ] **Anti-Goals 边界确认**：维持拒绝在线刮削器、RetroAchievements、Web 端游玩、物理合单仓、ES/Qt/Electron/systemd、Syncthing 常驻后台、多进程真挂起、8s USB 轮询。

### 1.3 实机体验与对比确认
- **掌机端新菜单 IA（PR #176）+ Atelier Unslop 主题（PR #174）对比**：刷入合并后构建，实测 6 分类 `L1/R1` 切换、三级摇杆灯效、`START` 弹窗风扇/遮罩/BIOS 覆写，并并排对比 `Atelier Unslop`（`id = "unslop"`）与默认主题。
- **Web `:8080` Atelier Unslop 新版 IA（PR #177）联调**：浏览器实测深色/Archival Light 切换、统一保存按钮、`is-dirty` 提示与折叠高级面板。
- **S3 深度休眠过夜掉电测试**（需物理拔除 USB-C 线）：拔线后静置 2h+ 或过夜，记录唤醒后掉电率及 Wi-Fi/音频/摇杆灯/手柄恢复情况。
- **Ruffle Flash `HOME` 键退出组合**：合入 PR #175/#188 后实机确认 `HOME` 键 `evdev` 退出组合与按键映射。
- **现代核心 `.fxp` 扩展包实机试用**：测试 PR #172 构建的 8 个核心并评估默认核心替换。

### 1.4 架构与仓库清理拍板
- **原厂 AISOS TF 卡兼容策略（PR #187 [`docs/03-aisos-tf-compatibility.md`](03-aisos-tf-compatibility.md)）**：拍板按推荐 **方案 A** 还是方案 B / C。
- **P3 路线**：Vulkan 1.3（`malisx2` vs `mali-panvk`）、`boot_fit` + SPL Falcon Mode、可选冷启动极限深挖。
- **可选仓库清理**：`FluxOS` PR #186 合并解耦后，即可在 `FluxUI` 退役旧 `packaging/baseos/`；PR #175 / #188 body 中的低优先级跟进项按需排期。

---

## 2. 近期已完成实机基线摘要（Run #518 / PR #170）

- **版本**：`FluxOS 45220ae3d6bc870a2c9918bc1f0f978fbe09d8f9`（Run #518，slot **`A`** / **`committed`**）+ `FluxUI d2914e4e`（PR #170）。
- **冷启动**：`boot_timing = 1239 ms`、`boot-first-frame = 3.25 s`（vs Run #514 `1242 ms` / `3.29 s`）。
- **60 FPS 基线（`waves` + `wallpaper_dim=0.30`）**：待机 `59.79`、`md 59.88`、`GBA 59.88`、`pce/n64 59.90`、`ps1 59.89` / `ss 59.90` / `dc 59.90`、Phase B `59.88`（重帧 `24 → 0`）、手工快滚 ALL `59.87` / active `59.79 FPS`。
- **防误触与安全**：`SELECT`/`HOME` 组合键抽检全部 PASS；关机前终检 `uptime 3:01`、Battery `100% Full`、eMMC 全程 `0 0 0 0`。
- **夜间追加验证**：PR #171（`52767241269`）异步封面冷态 `57.8–62.6 FPS`（18/19 窗口 ≥ 59.8）、暖态 `60.2–61.0 FPS`；Ruffle `0.8.6` 原生 KMSDRM `24–25 FPS` / `35–37 FPS`；详见 [`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md)。
