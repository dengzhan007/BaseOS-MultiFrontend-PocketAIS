# Pocket AIS FluxOS & FluxUI 唯一待办清单 (`docs/TODO.md`)

> **硬性规定（Single Source of Truth）**：
> - **`dengzhan007/FluxOS/docs/TODO.md` 是 `FluxOS` 与 `FluxUI` 双仓唯一的待办清单**，所有待办的查看、新增、状态勾选与归档**只看且只改本文件**。
> - **禁止在 `dengzhan007/FluxUI/docs/BACKLOG.md` 或其它文档中另起/维护待办**（`FluxUI/docs/BACKLOG.md` 仅保留指向本文件的重定向声明，规则同 `docs/HANDOFF.md`）。
> - 所有更新待办的改动均需在 `dengzhan007/FluxOS` 仓库通过分支与 PR 合入 `main`。

- **校对基线**：2026-12-31 · RK3562 Linux `5.10.226` + `dengzhan007/FluxOS` `main @ 461c740f`（PR #194–#195 已合入，待统一构建实机验收）+ `dengzhan007/FluxUI` `main @ c592afc5`（PR #171–#186 全部合入，无待合 PR）
- **汇总报告与交接**：详见 [`docs/HANDOFF.md`](HANDOFF.md)（Run #534 自动化验收结果）、[`docs/COMPLETION_REPORT_2026-12-31.md`](COMPLETION_REPORT_2026-12-31.md)、[`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md) 与 [`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md)。
- **战略原则**：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写；保持 **`FluxOS` + `FluxUI` 双仓协同构建**（不做物理合单仓），按 ROI 推进底层打磨与体验补全。
- **明确不做（Out of Scope）**：在线刮削器（Scraper）、成就系统（全局 / 单游戏 / RetroAchievements）、Web 端浏览器游玩、物理合并单仓。

---

## 🟡 已做但未验收（已合入 `main`，待下轮统一构建并实机验证）

### 已合入新代码（尚未打进 `.aisupd` 实机验证）
- [ ] **高价值功能补全 P0（4/4 已合入）**（`FluxUI` PR #182 `a0eeadce` + `FluxOS` PR #194 `5126fbd6`）：
  - `P0-1` 低电量自动保存 `.resume.state` 并安全关机（`10%` 警告、`5%` 连续采样保护）；
  - `P0-2` S3 休眠 RTC 超时唤醒自动安全关机（可配 30m/1h/2h/4h）；
  - `P0-3` TF FAT32 Dirty Bit 构建期与关机/卸载前清理；
  - `P0-4` RK817 `current_now` 充电状态迟滞防抖。
- [ ] **高价值功能补全 P1（7/7 已合入）**（`FluxUI` PR #183 `00894175`、PR #184 `15c50b2d`、PR #185 `13dec725` + `FluxOS` PR #195 `461c740f`）：
  - `P1-1` `R2` 游戏快切器（Game Switcher 卡片轮播，`.resume.state.png` 缩略图 + `● 可秒续` 徽章，`A` 秒续/`Y` 移出）；
  - `P1-2` 游戏内多盘热换碟（libretro `SET_DISK_CONTROL[_EXT]_INTERFACE`）；
  - `P1-3` 即时存档撤销（`.undo` 备份 + `<=32 MiB` 读档前缓存）与自动递增槽位（默认关闭）；
  - `P1-4` 摇杆死区（`0%–25%`，默认 `8%`）与四轴中心校准（合并入「摇杆与扳机校准」）；
  - `P1-5` 耳机 / 蓝牙音频自动切换与分通道记忆音量（首次插耳机上限 `<= 40%`）；
  - `P1-6` 手动 USB OTG 模式切换（`充电与 ADB` / `独占 UMS` / `OTG 主机`，重启恢复 ADB，含 `FluxUI`、`FluxWeb` `/api/system/usb-mode` 与 `/usr/sbin/baseos-usb-role`）；
  - `P1-7` `START` 快捷菜单列表排序/筛选（`A-Z / 最近游玩 / 游玩最久 / 仅未玩 / 仅收藏`）、随机游玩一款、游玩统计总览。
- [ ] **高价值功能补全 P2（已选 3/3 已合入；P2-1/P2-4/P2-6 暂不做）**（`FluxOS` PR #194 `5126fbd6` + `FluxUI` PR #186 `c592afc5`）：
  - `P2-2` 游戏内无损 PNG 截图（`/mnt/sdcard/Screenshots/<platform>/<stem>_<ts>.png`，保留现有 `关闭/逆时针 90°` 竖屏旋转）、简易截图相册与掌机/Web `:8080` 全快捷键自定义（含截图热键，默认 `修饰键 + Down`）；
  - `P2-3` Web `:8080` 配置与存档一键 `.zip` 备份/恢复（默认 `Config/` + 电池存档，勾选包含即时存档，含路径穿越防护与热重载）；
  - `P2-5` TF FAT `authorized_keys` 开机自动导入 Dropbear + PortMaster 手感与音量对齐。
- [ ] **Web `:8080` 回退 PR #177（恢复原配色与布局）**（`FluxUI` PR #180 `72e6f988`）：已回退暖色 Unslop Web 改版（掌机端可选主题 `unslop` PR #174 保留）；待下轮镜像实机核验 `:8080` 页面渲染与 29/29 API。
- [ ] **设置分组标题 18px、去掉 50Hz 无效文案、后台 `fluxui-sysinfo` 与 `>=250ms` 卡顿日志**（`FluxUI` PR #179 `4d45a656`）：
  - 核验 Level-2 设置分组标题字号与 7 行间距（无重叠/截断）；
  - 核验 Pocket AIS（`safe_min_mhz=55000`）开启自动切换刷新率显示 `◀  开启 (59.7/60.1 Hz)  ▶`；
  - 核验 `/proc/*/task/*/comm` 出现 `fluxui-sysinfo` 线程，且日常浏览无偶发卡住；若再复现，收集 `FluxUI stall:` 阶段耗时日志。
- [ ] **Web 管理台 ES-DE `gamelist.xml` 整合包导入器**（`FluxUI` PR #173 `ea82ee68`）：已无冲突合入，待浏览器/实机端到端导入抽检（含媒体映射）。
- [ ] **8 个现代 `aarch64` 核心与 `.fxp` Core Mod 打包器**（`FluxUI` PR #172 `d74a7ee0`，CI 18/18 PASS）：已合入，待实机导入 `.fxp` 验证 `arq_gba`、`gpsp`、`mgba`、`snes9x`、`genesis_plus_gx`、`pcsx_rearmed`、`gambatte`、`mame2003_plus`。

### 已有基础验证、待实机补验项
- [ ] **S3 深度休眠待机功耗实测**：拔掉 USB-C 实测 2h+ 或过夜待机掉电率，确认唤醒后 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态完整恢复。
- [ ] **Ruffle Flash `HOME` 键实机退出核验**（Run #534 观察 3）：`evdev` 注入 `HOME` / `HOME+START` / `HOME+BACK` 未退出 `ruffle`（`physical_menu_observer=false`），需实机按物理键确认是否可退，不可退则补退出映射。
- [ ] **核对独立 `fluxui-cover` 线程命名**（Run #534 观察 1）：Run #534 在 `/proc/*/task/*/comm` 未见 `fluxui-cover`（仅 5–6 个 `fluxui`），待核对封面解码线程命名或按需懒启动行为。
- [ ] **Atelier Unslop 掌机主题（PR #174）主观视觉评估**：Run #534 已自动化验证 `first_render=10ms` / `60.4–61.1 FPS`，待人工实机对比决定是否继续打磨或扩展。

---

## ⬜ 未做（待开发 / 待拍板）


### P1 · 底层硬件与核心体验
- [ ] **系统界面偶发卡顿后续根治**：待 PR #179 上机并收集 `FluxUI stall:` 日志；若确认非 `sysinfo` 阶段仍有阻塞（重点怀疑 `flux-audio` 1.2s 空闲 `SDL_QuitSubSystem(SDL_INIT_AUDIO)`/重开 ALSA、TF 卡同步写 `user.toml` 或 `eglSwapBuffers`），再做针对性异步化修复。
- [ ] **原厂 AISOS 系统无法识别 FluxOS TF 卡（无法共用游戏和存档）**：*已完成只读根因定位*（`FluxOS` PR #187 `docs/03-aisos-tf-compatibility.md`）：主因为原厂 `system.gamesdevice=/dev/mmcblk1p1` 误挂 `BASEOS_BOOT`，且 `00-baseos-roms.sh` 缺 `Saves/`/`savestates/` 映射、`expand-storage` 与 `build-image.sh` 目录名漂移（`Games/` vs `Roms/`）。待拍板后按推荐 **方案 A** 开代码 PR 修复（不破坏 4 分区 GPT）。
- [ ] **Ruffle Flash 物理按键退出修复**（视上述实机补验结果决定是否需要改代码）。
- [ ] **评估替换老旧默认核心**：待 PR #172 现代核心 `.fxp` 实机验证后，决定是否替换默认核心（如 GBA `mgba` → `arq_gba`/`gpsp`、SFC `snes9x2010` → `snes9x` 等）。

### P2 · 仓库清理与可选优化
- [ ] **清理 `FluxUI` 侧旧多前端打包外壳 `packaging/baseos/`**：`FluxOS` 侧已在 PR #186 完成解耦，待在 `FluxUI` 侧退役或精简 `packaging/baseos/`。
- [ ] **双仓代码审查低优先级跟进项**：按需跟进 `FluxUI` PR #175 与 `FluxOS` PR #188 中列出的 deferred 项目（`Mp4PreviewPlayer::drop` 顺序、`ftp.rs` 并发上限、`baseos-ledd.c` socket 权限、`build-tools.sh` SHA-256 锁定等）。
- [ ] *（可选优化）* **Sega CD 开机动画 `max_present_ms` 细化**：Run #314 实测 `segacd` 冷启动 `recv_ms` 已压至 `13–14 ms`、`59.8–59.9 FPS`，仅偶发 2–3 帧 `max_present_ms=23–28 ms`；后续有空可排查 `306×216` 宽度纹理上传对齐余量。

### P3 · 中远期加分项
- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略。
- [ ] **切换 `boot_fit` 独立分区与可选 SPL Falcon Mode（系统调试定型后）**：`PARTLABEL=` 去硬编码已在 Run #454 实机验证；待底层定型后再切为 `uboot` / `boot(FIT)` / `rootfs` 独立分区并适配 Web OTA，评估联动 AISOS 方案 C 与 SPL Falcon Mode。
- [ ] **冷启动 U-Boot / 内核段极限深挖（可选）**：当前冷启 `1239–1245ms` / `3.25–3.28s`（Run #454 断电重开 `2.01–2.06s`）；若后续还需压榨，可排查偶发 `mmc1`/`mmcblk1p2` `+0.85s` 挂载抖动与 TF `p4` 脏卷标记。

---

## ✅ 已做且已实机验收（已完成归档）

### Run #534 自动化验收批次（2026-12-31，5/5 PASS，eMMC `0 0 0 0`）
- [x] **Run #534 整机 OTA (`A → B`) 与 60 FPS 全场景回归**（`FluxOS` PR #190/#191 `5abdeeaa` + `FluxUI` PR #178 `b4d6f447`）：slot `B` `committed`，eMMC 8 个检查点严格 `0 0 0 0`，二次冷启 `1245ms` / `3.28s`，`dynamic_bg_composite_v1.bin` 缓存命中 `26ms`，`waves` 9 阶段稳定 `59.72–59.89 FPS`（`0` 重帧）。
- [x] **异步封面防闪现与邻项预取**（`FluxUI` PR #171 `83f29937`）：冷态 40× `DOWN` 跨 36 张未缓存 PNG `57.8–62.6 FPS`、暖态 `60.2–61.0 FPS`，零卡壳闪现。
- [x] **内置 Atelier Unslop 掌机主题 `id="unslop"`**（`FluxUI` PR #174 `e3e4d6bf`）：Run #534 验证 `first_render=10ms`、`60.4–61.1 FPS`、0 报错。
- [x] **掌机设置菜单 6 分类 IA 重构、`L1/R1` 切换、三级摇杆灯效、`风扇模式` & `时光回溯`、`START` 快捷弹窗**（`FluxUI` PR #176 `a983698c` + PR #178 `b4d6f447`）：`BACK -> sys_menu` `40.54ms`，交互 `60.2–61.1 FPS`。
- [x] **Phase 2 代码审查、安全加固、0 Rust 警告、eMMC 防护加固与 Ruffle `0.8.6` 原生 KMSDRM 整合**（`FluxUI` PR #175 `058eee50` + `FluxOS` PR #188 `e1f2b33f`）：`baseos-launch-flash --dry-run` `MODE=tf-native`，`Bloxorz` 原生 KMSDRM + ALSA 与 `SELECT+DPAD` / `HOME+Vol` 防误触 PASS。
- [x] **`FluxOS` 解耦旧 `packaging/baseos/` 外壳**（`FluxOS` PR #186 `0a7a50ee`）与 **原厂 AISOS TF 兼容只读根因文档**（`FluxOS` PR #187 `4c2c132d`）及 **2026-12-31 汇总报告归档**（`FluxOS` PR #189 `11e52fb7`）。
- [x] *（已回退记录）* `FluxUI` PR #177（Web `:8080` warm Unslop 改版）因实机配色偏暖，已于 `FluxUI` PR #180（`72e6f988`）完整回退。

### Run #518 & 夜间真机实测已完成（2026-12-30）
- [x] **Run #518 全场景 60 FPS 基线收官（`FluxUI` PR #170 `d2914e4e` + `FluxOS` PR #184 `45220ae3`）**：slot `A` `committed`，eMMC `0 0 0 0`，二次冷启 `1239ms` / `3.25s`；光盘平台 `ps1 59.89` / `ss 59.90` / `dc 59.90 FPS`、Phase B `59.88 FPS`（重帧 `24 → 0`）、手工快滚 ALL `59.87` / active `59.79 FPS`，视觉与防误触抽检 PASS。
- [x] **Run #514 全按键防误触与 60 FPS 管线重构**（`FluxUI` PR #169 `16edc777` + `FluxOS` PR #182 `eb013dd5`）：`SELECT` 20/20、`HOME` 12/12、`POWER + VOLDN` PASS；冷启 `1242ms` / `3.29s`。
- [x] **Run #510 4 核并行光栅化与零克隆浏览**（`FluxUI` PR #168 `72b36fc0` + `FluxOS` PR #180 `429b0b6c`）：二次冷启 `1269ms`，eMMC `0 0 0 0`。
- [x] **Run #497 / #502 动态背景 GPU 暗化、过渡帧一致、`/run/fluxui-bench-fps` 与 `.seeded-community-v5`**（`FluxUI` PR #165/#166 + `FluxOS` PR #173/#175/#176）。
- [x] **Run #484 / #491 双套遮罩与交互修复**（`FluxUI` PR #161–#164 + `FluxOS` PR #172）：双目录自动匹配（`Bezels/integer/` + `Bezels/fit/`）与精选 `1024×768` 社区遮罩。
- [x] **Run #454 历史已实机通过项补归档（源自 PR #185）**：`PARTLABEL=` 去硬编码与 UMS（PR #153）、`160ms` crossfade 与 SD 卡 150ms 关机放电（PR #150，`2.06/2.03/2.01s`）、局内存档 CRC32 哈希保护（`FluxUI` PR #135）、`baseos_panel` 单次 VPLL 锁频（PR #135/#137，`safe_min_mhz=55000`）、`rk817` `dsoc`/`rsoc` 冷启核验、短休眠唤醒恢复（`IRQ 69 rk817`）、呼吸灯节奏/7 色强调色/`ports` 冰白彩虹灯及三端 `HOME + Vol+/-`。

### 历史已完成（2026-12-28 ～ 2026-12-29 & FluxUI M1–M18）
- [x] **全要素主题一期～三期（动效/弹窗、图标/音效/九宫格、60 FPS `highp` 动态背景）、USB 手动软休眠 `bri 4` 慢呼吸与诊断页移除**（`FluxUI` PR #159/#160 + `FluxOS` PR #162，Run #465 & Run #469 真机验收 PASS）。
- [x] **呼吸灯节奏、切平台波谷换色、默认 `2500ms` 开机呼吸灯、7 色校色与 `HOME + 音量键` 调亮度**（`FluxOS` PR #147–#149 + `FluxUI` PR #140–#148）。
- [x] **SD 卡关机掉电放电修复**（`FluxOS` PR #150 `c21b41fa`）。
- [x] **冷启动优化专项（Wave 1–4 实机收官）**（`FluxOS` PR #141/#144/#145 + `FluxUI` PR #136–#138）：`FluxUI total` `2016ms → 1334–1338ms`（Run #518 进一步优化至 `1239ms`）。
- [x] **局内存档哈希保护**（`FluxUI` PR #135）与 **电源灯 `led-3562` 绑定 `battery`**（`FluxOS` PR #133）。
- [x] **冷启动 Bootlogo 交接与平滑淡入**、**`baseos_panel` 实时刷新率基础框架**、**独占 USB 大容量存储模式**、**霍尔线性扳机探测与 UI 闭环**、**单一系统架构与品牌统一**。
- [x] **FluxUI M1–M18 全量里程碑**：GLES2 KMSDRM 异步双缓冲、`evdev` 全按键、直启 `flux-libretro`、`.zip` 解压、Core Mod/`.fxp`、Wayland 沙箱、PortMaster GUI、首批 6 个兼容核心、`SmartInteger`/`LcdGrid`/`Scanline`/FourPass/动态反射边框、CPU OPP/`devfreq`/PWM 风扇/护眼蓝光/色彩校正、Fast-Resume/搜索/改键连发/攻略阅读器/倒带快进/LAN Netplay/WebDAV/LinkSave/BGM/充电与 BIOS 动画、`:8080` Web 管理台/SMB/FTP/SSH/Web OTA/天马 G 导入/Lua 5.4 Mod 沙箱。
