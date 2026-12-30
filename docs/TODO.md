# Pocket AIS FluxOS & FluxUI 唯一待办清单 (`docs/TODO.md`)

> **硬性规定（Single Source of Truth）**：
> - **`dengzhan007/FluxOS/docs/TODO.md` 是 `FluxOS` 与 `FluxUI` 双仓唯一的待办清单**，所有待办的查看、新增、状态勾选与归档**只看且只改本文件**。
> - **禁止在 `dengzhan007/FluxUI/docs/BACKLOG.md` 或其它文档中另起/维护待办**（`FluxUI/docs/BACKLOG.md` 仅保留指向本文件的重定向声明，规则同 `docs/HANDOFF.md`）。
> - 所有更新待办的改动均需在 `dengzhan007/FluxOS` 仓库通过分支与 PR 合入 `main`。

- **校对基线**：2026-12-31 · RK3562 Linux `5.10.226` + `dengzhan007/FluxOS`（Run #518 `45220ae3` slot `A` `committed` + 待合 PR #185–#189）+ `dengzhan007/FluxUI`（PR #170 `d2914e4e` + 待合 PR #171–#177）
- **汇总报告与交接**：详见 [`docs/COMPLETION_REPORT_2026-12-31.md`](COMPLETION_REPORT_2026-12-31.md)、[`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md)、[`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md) 与 [`docs/HANDOFF.md`](HANDOFF.md)。
- **战略原则**：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写；保持 **`FluxOS` + `FluxUI` 双仓协同构建**（不做物理合单仓），按 ROI 推进底层打磨与体验补全。
- **明确不做（Out of Scope）**：在线刮削器（Scraper）、成就系统（全局 / 单游戏 / RetroAchievements）、Web 端浏览器游玩、物理合并单仓。

## 待合并 PR（CI 全绿，待用户审阅合并）

- [ ] **合并 `FluxUI` PR #171–#177 & `FluxOS` PR #186–#189（详见 `docs/HANDOFF.md` 推荐合并顺序）**：
  - `FluxUI` [#171](https://github.com/dengzhan007/FluxUI/pull/171)（异步封面防闪现，**已真机实测 PASS**，PR 待合入）
  - `FluxUI` [#172](https://github.com/dengzhan007/FluxUI/pull/172)（8 个现代 `aarch64` 核心 + `.fxp` 打包器，CI 18/18 PASS，PR 待合入）
  - `FluxUI` [#173](https://github.com/dengzhan007/FluxUI/pull/173)（Web ES-DE `gamelist.xml` 导入器，CI 2/2 PASS，PR 待合入；合并 #177 后挂载至 `sub-lib-col`）
  - `FluxUI` [#174](https://github.com/dengzhan007/FluxUI/pull/174)（内置 **Atelier Unslop** 主题 `id="unslop"`，CI 2/2 PASS，PR 待合入）
  - `FluxUI` [#175](https://github.com/dengzhan007/FluxUI/pull/175)（Phase 2 代码审查、安全加固、0 Rust 警告、`[flash]` 接线，CI 2/2 PASS，PR 待合入）
  - `FluxUI` [#176](https://github.com/dengzhan007/FluxUI/pull/176)（**掌机端设置菜单 IA 重构**：6 分类、`L1/R1`、三级摇杆灯效、`风扇模式` & `时光回溯`、`START` 快捷弹窗滚动重构，CI [52793650601](https://github.com/dengzhan007/FluxUI/actions/runs/52793650601) 2/2 PASS，PR 待合入）
  - `FluxUI` [#177](https://github.com/dengzhan007/FluxUI/pull/177)（**Web `:8080` Atelier Unslop + 3×7 IA 重构**：暖中性主题 + Light 切换、统一保存、`is-dirty`、折叠高级设置，CI [52793704880](https://github.com/dengzhan007/FluxUI/actions/runs/52793704880) 2/2 PASS，PR 待合入）
  - `FluxOS` [#186](https://github.com/dengzhan007/FluxOS/pull/186)（解耦旧 `packaging/baseos/` 外壳，CI 5/5 PASS，PR 待合入）
  - `FluxOS` [#187](https://github.com/dengzhan007/FluxOS/pull/187)（`docs/03-aisos-tf-compatibility.md` 原厂 AISOS 根因与方案，CI 5/5 PASS，PR 待合入）
  - `FluxOS` [#188](https://github.com/dengzhan007/FluxOS/pull/188)（Phase 2 代码审查、eMMC 防护加固、`baseos-launch-flash` 原生 KMSDRM Ruffle `0.8.6`，CI 5/5 PASS，PR 待合入）
  - `FluxOS` [#189](https://github.com/dengzhan007/FluxOS/pull/189)（本汇总交接 PR，含 `FEATURE_GAP_ANALYSIS_2026-12-31.md` / `COMPLETION_REPORT_2026-12-31.md` / `OVERNIGHT_REPORT_2026-12-30.md` / `HANDOFF.md` / `TODO.md`；合入后可关闭 [#185](https://github.com/dengzhan007/FluxOS/pull/185)）
- [ ] **审阅功能差距分析并拍板 P0/P1/P2 路线**：见 [`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md)（对标 `llj503/dArkOS-PokectAis` 及 OnionOS / muOS / MinUI·NextUI / ROCKNIX / Knulli / CrossMix / Spruce / ES-DE，**待人工审阅确认**后排期）。
- [ ] **合并后整机 OTA 回归**：合入双仓 PR 后重编 `.aisupd` 并刷入验证 `A → B` 切槽、0 警告运行态与 eMMC `0 0 0 0`。

## 下一轮真机待复核

- [ ] **Atelier Unslop 主题实机对比**：合入 `FluxUI` PR #174 后，在设置中切换至 `Atelier Unslop`（`id = "unslop"`）与默认主题并排对比视觉与交互。
- [ ] **`ruffle-pocketais-0.8.6` 整合后复核**：*原生 KMSDRM 24/36 FPS 已真机验证通过*（见 `OVERNIGHT_REPORT_2026-12-30.md`）；合入 `FluxUI` PR #175 + `FluxOS` PR #188 后，复核从 UI 直启 `.swf`/`.zip` 及 **`HOME` 键 `evdev` 退出组合**（`physical_menu_observer=false`）。
- [ ] **现代核心 `.fxp` 扩展包实机验证**：合入 `FluxUI` PR #172 后，导入 `.fxp` 测试 `arq_gba`、`gpsp`、`mgba`、`snes9x`、`genesis_plus_gx`、`pcsx_rearmed`、`gambatte`、`mame2003_plus` 并评估默认核心替换。
- [ ] **S3 深度休眠待机功耗实测**：拔掉 USB-C 实测 2h+ 或过夜待机掉电率，确认唤醒后 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态完整恢复。

## P1 · 核心扩展包与老旧默认核心替换

- [ ] **核心扩展包（Core Pack / `.fxp`）与替换老旧默认核心**：`FluxUI` PR #172 已完成 8 个现代 `aarch64` 核心（`GLIBC ≤ 2.39`）构建与 `.fxp` 打包器（**PR 待合入**，CI 18/18 PASS）。合入后待真机实测并决定是否替换老旧默认核心（如 GBA `mgba` → `arq_gba`/`gpsp`、SFC `snes9x2010` → `snes9x` 等）。

## P1 · 底层硬件与续航专项

- [ ] **原厂 AISOS 系统无法识别 FluxOS TF 卡（无法共用游戏和存档）**：*已完成只读根因定位*（`FluxOS` PR #187 `docs/03-aisos-tf-compatibility.md`，**PR 待合入**）：主因为原厂 `system.gamesdevice=/dev/mmcblk1p1` 误挂 `BASEOS_BOOT`，且 `00-baseos-roms.sh` 缺少 `Saves/`/`savestates/` 映射、`expand-storage` 与 `build-image.sh` 目录名漂移（`Games/` vs `Roms/`）。待拍板后按推荐 **方案 A** 开代码 PR 修复（不破坏 4 分区 GPT）。

## P1 · FluxUI 视觉重构与全要素主题路线

- [ ] **Web 管理台兼容 ES-DE 整合包导入**：`FluxUI` PR #173 已实现 `gamelist.xml` 与媒体映射导入器（**PR 待合入**，CI 2/2 PASS），合并后待浏览器/真机端到端抽检。
- [ ] **用 unslop 重构 FluxUI 界面**：`FluxUI` PR #174 已新增内置 `Atelier Unslop` 主题（基于 `heydamir/unslop` CC BY 4.0，**PR 待合入**，CI 2/2 PASS），合并后待用户实机评估是否进一步扩展至全界面组件。
- [x] **替换/接入 `AveyondFly/distribution_rocknix` 游戏遮罩（Bezel）**（`FluxUI` PR #161 `d92ebea6` + PR #162）：双目录自动匹配（`Bezels/integer/` + `Bezels/fit/`）。
- [x] **替换/精简 GB、GBA、PSP 游戏遮罩**（`FluxUI` PR #164 + PR #165）：已由精选 `1024×768` 社区遮罩替代。
- [x] **全要素主题一期～三期（动效/弹窗、图标/音效/九宫格、60 FPS `highp` 动态背景）**（`FluxUI` PR #159 / #160，Run #465 & Run #469 真机验收 PASS）。

## P2 · 仓库清理与可选优化

- [ ] **清理旧多前端打包外壳 `packaging/baseos/`**：`FluxOS` PR #186 已完成解耦（**PR 待合入**，CI 5/5 PASS）；待 PR #186 合入后，在 `FluxUI` 侧退役或精简 `packaging/baseos/`。
- [ ] **双仓代码审查低优先级跟进项**：按需跟进 `FluxUI` PR #175 与 `FluxOS` PR #188 body 中列出的 deferred 项目（如 `Mp4PreviewPlayer::drop` 顺序、`ftp.rs` 并发上限、`baseos-ledd.c` socket 权限、`build-tools.sh` SHA-256 锁定等）。
- [ ] *（可选优化）* **Sega CD 开机动画 `max_present_ms` 细化**：Run #314 实测 `segacd` 冷启动 `recv_ms` 已压至 `13–14 ms`、`59.8–59.9 FPS`，仅偶发 2–3 帧 `max_present_ms=23–28 ms`；后续有空可排查 `306×216` 宽度纹理上传对齐余量。

## P3 · 中远期加分项

- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，并沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略。
- [ ] **切换 `boot_fit` 独立分区与可选 SPL Falcon Mode（系统调试定型后）**：`PARTLABEL=` 去硬编码已在 Run #454 实机验证；待底层定型后再切为 `uboot` / `boot(FIT)` / `rootfs` 独立分区并适配 Web OTA，并评估是否联动 AISOS 方案 C 与 SPL Falcon Mode。
- [ ] **冷启动 U-Boot / 内核段极限深挖（可选）**：Run #518 已达 `1239ms` / `3.25s`（Run #454 断电重开 `2.01–2.06s`）；若后续还需压榨，可排查偶发 `mmc1`/`mmcblk1p2` `+0.85s` 挂载抖动与 TF `p4` 脏卷标记。

## 已完成归档

### Run #518 & 夜间真机实测已完成（2026-12-30）

- [x] **Run #518 全场景 60 FPS 基线收官（`FluxUI` PR #170 `d2914e4e` + `FluxOS` PR #184 `45220ae3`）**：slot `A` `committed`，eMMC `0 0 0 0`，二次冷启 `1239ms` / `3.25s`；光盘平台 `ps1 59.89` / `ss 59.90` / `dc 59.90 FPS`、Phase B `59.88 FPS`（重帧 `24 → 0`）、手工快滚 ALL `59.87` / active `59.79 FPS`，视觉与防误触抽检 PASS。
- [x] **`FluxUI` PR #171 异步封面真机压测**（Run `52767241269`）：冷态 40× `DOWN` 跨 36 张未缓存 `600×800` PNG `57.8–62.6 FPS`（18/19 窗口 ≥ 59.8、`fluxui-cover` `+110u/+5s`），暖态 40× `UP` `60.2–61.0 FPS`（`+0u/+0s`），零崩溃（**PR #171 待合入**）。
- [x] **Ruffle Flash `0.8.6` 原生 KMSDRM 可行性实测**：`Leaf-GPU-Probe.zip` `24–25 FPS`、`Bloxorz-翻滚方块.swf` `35–37 FPS`，Mali-G52 GLES 3.2 + CPAL ALSA + `rk3562-joystick` 无需桥接（对接 PR #175/#188 **待合入**）。
- [x] **Run #514 全按键防误触与 60 FPS 管线重构**（`FluxUI` PR #169 `16edc777` + `FluxOS` PR #182 `eb013dd5`）：`SELECT` 20/20、`HOME` 12/12、`POWER + VOLDN` PASS；冷启 `1242ms` / `3.29s`。
- [x] **Run #510 4 核并行光栅化与零克隆浏览**（`FluxUI` PR #168 `72b36fc0` + `FluxOS` PR #180 `429b0b6c`）：二次冷启 `1269ms`，eMMC `0 0 0 0`。
- [x] **Run #497 / #502 动态背景 GPU 暗化、过渡帧一致、`/run/fluxui-bench-fps` 与 `.seeded-community-v5`**（`FluxUI` PR #165/#166 + `FluxOS` PR #173/#175/#176）。
- [x] **Run #484 / #491 双套遮罩与交互修复**（`FluxUI` PR #162–#164 + `FluxOS` PR #172）。
- [x] **Run #454 历史已实机通过项补归档（源自 PR #185）**：`PARTLABEL=` 去硬编码与 UMS（PR #153）、`160ms` crossfade 与 SD 卡 150ms 关机放电（PR #150，`2.06/2.03/2.01s`）、局内存档 CRC32 哈希保护（`FluxUI` PR #135）、`baseos_panel` 单次 VPLL 锁频（PR #135/#137，`safe_min_mhz=55000`）、`rk817` `dsoc`/`rsoc` 冷启核验、短休眠唤醒恢复（`IRQ 69 rk817`）、呼吸灯节奏/7 色强调色/`ports` 冰白彩虹灯及三端 `HOME + Vol+/-`。

### 历史已完成（2026-12-28 ～ 2026-12-29 & FluxUI M1–M18）

- [x] **动态壁纸 60 FPS `highp` 修复、USB 手动软休眠 `bri 4` 慢呼吸与诊断页移除**（`FluxUI` PR #160 + `FluxOS` PR #162，Run #469 4/4 PASS、eMMC `0/0/0/0`）。
- [x] **呼吸灯节奏、切平台波谷换色、默认 `2500ms` 开机呼吸灯、7 色校色与 `HOME + 音量键` 调亮度**（`FluxOS` PR #147–#149 + `FluxUI` PR #140–#148）。
- [x] **SD 卡关机掉电放电修复**（`FluxOS` PR #150 `c21b41fa`）。
- [x] **P1 · 冷启动优化专项（Wave 1–4 实机收官）**（`FluxOS` PR #141/#144/#145 + `FluxUI` PR #136–#138）：`FluxUI total` `2016ms → 1334–1338ms`（Run #518 进一步优化至 `1239ms`）。
- [x] **P1 · 局内存档哈希保护**（`FluxUI` PR #135）与 **电源灯 `led-3562` 绑定 `battery`**（`FluxOS` PR #133）。
- [x] **冷启动 Bootlogo 交接与平滑淡入**、**`baseos_panel` 实时刷新率基础框架**、**独占 USB 大容量存储模式**、**霍尔线性扳机探测与 UI 闭环**、**单一系统架构与品牌统一**。
- [x] **FluxUI M1–M18 全量里程碑**：GLES2 KMSDRM 异步双缓冲、`evdev` 全按键、直启 `flux-libretro`、`.zip` 解压、Core Mod/`.fxp`、Wayland 沙箱、PortMaster GUI、首批 6 个兼容核心、`SmartInteger`/`LcdGrid`/`Scanline`/FourPass/动态反射边框、CPU OPP/`devfreq`/PWM 风扇/护眼蓝光/色彩校正、Fast-Resume/搜索/改键连发/攻略阅读器/倒带快进/LAN Netplay/WebDAV/LinkSave/BGM/充电与 BIOS 动画、`:8080` Web 管理台/SMB/FTP/SSH/Web OTA/天马 G 导入/Lua 5.4 Mod 沙箱。
