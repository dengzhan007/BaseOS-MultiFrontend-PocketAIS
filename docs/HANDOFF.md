# Pocket AIS 实机验收与协作交接单（2026-12-30 夜间批处理收官）

- **Current Owner**: **`User / Gemini-Web`**
- **Base Baseline**: `FluxOS main @ 8451321`（Run #518 / slot `A` `committed`）+ `FluxUI main @ d2914e4e`（PR #170）
- **Overnight Report**: [`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md)
- **Hardware Safety Red Line**: 全程零写入内置 eMMC（`/dev/mmcblk0*`），Phase 3 终检 `/sys/block/mmcblk0/stat` 第 5–8 列严格 **`0 0 0 0`**，机台已恢复 `/opt/fluxui/bin/fluxui`（`PID=15760`），`/data/fluxui-override/` 为空。

---

## 1. 需要用户拍板与参与的事项

### 1.1 双仓 PR 审阅与推荐合并顺序（当前全部未合并）

> **注意**：`FluxOS` PR [#185](https://github.com/dengzhan007/FluxOS/pull/185) 与本交接 PR（`docs/overnight-report-and-handoff-2026-12-30`）均修改了 `docs/TODO.md`，合并时请二选一保留最新内容（建议先合并 PR #185，或直接用本 PR 的 `docs/TODO.md` 覆盖合并后再关闭/rebase #185）。

1. **先合并 `dengzhan007/FluxUI`（CI 全绿，PR #175 起 0 警告）**：
   - [#171](https://github.com/dengzhan007/FluxUI/pull/171)（异步封面防闪现，已真机实测 PASS）
   - [#172](https://github.com/dengzhan007/FluxUI/pull/172)（8 个现代 `aarch64` 核心 + `.fxp` Core Mod 打包器）
   - [#173](https://github.com/dengzhan007/FluxUI/pull/173)（Web 管理台 ES-DE `gamelist.xml` 导入器）
   - [#174](https://github.com/dengzhan007/FluxUI/pull/174)（内置 **Atelier Unslop** 主题，基于 `heydamir/unslop` CC BY 4.0）
   - [#175](https://github.com/dengzhan007/FluxUI/pull/175)（Phase 2 代码审查/安全加固/清零全部 Rust 警告/`[flash]` 接线）
2. **再合并 `dengzhan007/FluxOS`（CI 全绿，5/5 jobs）**：
   - [#186](https://github.com/dengzhan007/FluxOS/pull/186)（解耦旧多前端 `packaging/baseos/` 外壳）
   - [#187](https://github.com/dengzhan007/FluxOS/pull/187)（`docs/03-aisos-tf-compatibility.md` 原厂 AISOS 根因与方案文档）
   - [#188](https://github.com/dengzhan007/FluxOS/pull/188)（Phase 2 代码审查加固 + Ruffle `0.8.6` 原生 KMSDRM `baseos-launch-flash`）
   - [#185](https://github.com/dengzhan007/FluxOS/pull/185) 与本交接 PR（同步 `docs/TODO.md`、`docs/HANDOFF.md`、`docs/OVERNIGHT_REPORT_2026-12-30.md`）
3. **合并后重编整机 OTA**：等 `FluxUI` 全部合并后触发一次 `FluxOS` `Build Pocket AIS (RK3562)`，打包生成包含全部改进与零警告 `fluxui` 的新 `.aisupd` 并做 `A → B` 切槽验证。

### 1.2 实机体验与对比确认
- **Atelier Unslop 主题对比**：刷入含 PR #174 的构建后，在端内「设置」中切换至 **`Atelier Unslop`（`id = "unslop"`）**，与现有默认主题并排对比视觉观感（暖中性色阶、4px 栅格、无动态背景着色器）。
- **S3 深度休眠过夜掉电测试**（需物理拔除 USB-C 线）：拔线后静置 2h+ 或过夜，记录唤醒后掉电率及 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态恢复情况。
- **Ruffle Flash `HOME` 键退出组合**：实机测试已确认 Ruffle `0.8.6` 原生 KMSDRM 跑满 `24/36 FPS`，但 `leaf-shortcuts physical_menu_observer=false`，合入 PR #175/#188 后需实机确认 `HOME` 键 `evdev` 退出组合与按键映射。
- **现代核心 `.fxp` 扩展包实机试用**：测试导入 PR #172 构建的 `.fxp` 包（`arq_gba`、`gpsp`、`mgba`、`snes9x`、`genesis_plus_gx`、`pcsx_rearmed`、`gambatte`、`mame2003_plus`），评估是否将部分平台默认核心切换为新核心。

### 1.3 架构与路线图拍板
- **原厂 AISOS TF 卡兼容策略（PR #187 [`docs/03-aisos-tf-compatibility.md`](03-aisos-tf-compatibility.md)）**：请拍板是否按推荐的 **方案 A**（保持 4 分区 GPT，统一 `expand-storage` 与 `build-image.sh` 的 `Roms/` 目录，并在 `00-baseos-roms.sh` / `baseos-emmc-roms-hook` 中补充 `Games/` 兼容与 `Saves/`/`savestates/` 映射）推进后续 PR，还是联动 P3 的方案 C（重分区 `p1 = BASEOS-AIS`）或方案 B（修改原厂 `system.cfg`）。
- **P3 中远期方向确认**：
  - 5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK / `OursCodeur/mali-panvk`）；
  - 切换 `boot_fit` 独立分区与可选 SPL Falcon Mode 评估；
  - 是否继续深挖 U-Boot / 内核冷启动耗时（当前 Run #518 已达 `1239ms` / `3.25s`）。
- **可选仓库清理**：`FluxOS` PR #186 合并解耦后，即可在 `FluxUI` 中安全退役旧 `packaging/baseos/` 目录；另外 `PR #175` / `PR #188` body 中记录了若干低优先级跟进项，可按需排期。

---

## 2. 近期已完成实机基线摘要（Run #518 / PR #170）

- **版本**：`FluxOS 45220ae3d6bc870a2c9918bc1f0f978fbe09d8f9`（Run #518，slot **`A`** / **`committed`**）+ `FluxUI d2914e4e`（PR #170）。
- **冷启动**：`boot_timing = 1239 ms`、`boot-first-frame = 3.25 s`（vs Run #514 `1242 ms` / `3.29 s`）。
- **60 FPS 基线（`waves` + `wallpaper_dim=0.30`）**：待机 `59.79`、`md 59.88`、`GBA 59.88`、`pce/n64 59.90`、`ps1 59.89` / `ss 59.90` / `dc 59.90`、Phase B `59.88`（重帧 `24 → 0`）、手工快滚 ALL `59.87` / active `59.79 FPS`。
- **防误触与安全**：`SELECT`/`HOME` 组合键抽检全部 PASS，eMMC 全程 `0 0 0 0`。
- **夜间追加验证**：PR #171（`52767241269`）异步封面冷态 `57.8–62.6 FPS`（18/19 窗口 ≥ 59.8）、暖态 `60.2–61.0 FPS`；Ruffle `0.8.6` 原生 KMSDRM `24–25 FPS` / `35–37 FPS`；详细数据见 [`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md)。
