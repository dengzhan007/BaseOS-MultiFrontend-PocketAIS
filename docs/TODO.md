# Pocket AIS FluxOS & FluxUI 唯一待办清单 (`docs/TODO.md`)

> **硬性规定（Single Source of Truth）**：
> - **`dengzhan007/FluxOS/docs/TODO.md` 是 `FluxOS` 与 `FluxUI` 双仓唯一的待办清单**，所有待办的查看、新增、状态勾选与归档**只看且只改本文件**。
> - **禁止在 `dengzhan007/FluxUI/docs/BACKLOG.md` 或其它文档中另起/维护待办**（`FluxUI/docs/BACKLOG.md` 仅保留指向本文件的重定向声明，规则同 `docs/HANDOFF.md`）。
> - 所有更新待办的改动均需在 `dengzhan007/FluxOS` 仓库通过分支与 PR 合入 `main`。

- **校对基线**：2026-12-30 · RK3562 Linux `5.10.226` + `dengzhan007/FluxOS`（Run #510 实机归档 `429b0b6c` + Run #511 交接单）+ `dengzhan007/FluxUI`（PR #169 `16edc777` 全按键防误触 + 60 FPS 三槽纹理环/单遍合成/异步封面/VSync 自适应节拍）
- **战略原则**：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写；保持 **`FluxOS` + `FluxUI` 双仓协同构建**（不做物理合单仓），按 ROI 推进底层打磨与体验补全。
- **明确不做（Out of Scope）**：在线刮削器（Scraper）、成就系统（全局 / 单游戏 / RetroAchievements）、Web 端浏览器游玩、物理合并单仓。

## 下一轮真机待复核（代码已合入 `main`）

- [ ] **Run #511 实机验收（FluxUI PR #169 `16edc777` 全按键防误触 + 60 FPS 管线优化）**：
  - OTA `A → B` 切槽、二次冷启（对照 `1269ms`）、eMMC `0 0 0 0`、`fluxui-raster-1..3` / `fluxui-cover` 线程与 `dynamic_bg_composite_v1.bin` 缓存核验；
  - `waves`（`wallpaper_dim=0.30`，`perf_profile="auto"`）满 60 FPS 回归（静态待机、`md`/`GBA`/`ps1/ss/dc` `DOWN/UP`、Phase B `RIGHT/LEFT`、手工快滚对照 Run #510）；
  - 全按键组合与松手防误触（`SELECT`/`HOME`/`POWER`/`Y`/肩键与功能键）+ 实体十字键/左摇杆长按连发 + 异步封面观感（详见 `docs/HANDOFF.md`）。
- [x] **Run #510 实机验收（FluxUI PR #168 `72b36fc0` 4 核并行光栅 + 交互节拍）**（`FluxOS` PR #180 `429b0b6c` / slot A `72950777`，eMMC `0 0 0 0`，二次冷启 `1269ms`）：`waves` 待机 `59.14 FPS`、`md` `59.28 FPS`、`GBA` `57.79 FPS`、光盘 `55.6–55.7 FPS`、Phase B `55.96 FPS`、手工快滚 `56.91 FPS`；定位到 `SELECT + D-Pad` 松手误触发收藏及 VSync+sleep 双重节流/纹理阻塞瓶颈，已由 `FluxUI` PR #169 收口。
- [ ] **FluxUI PR #166 + FluxOS `/run/fluxui-bench-fps` 实机复核（Run #497 遗留 2 项收口）**：
  - **`waves` 动态背景快速翻页流畅度 & `MenuAnim→Performance`（不锁 GPU 900 MHz）**：已将动态背景 `wallpaper_dim` 迁至 GPU 片元着色器（`u_color_a.a` / `dynamic_bg_v3.bin`），CPU 画布保持纯 `0x0000_0000`（`da == 0`），彻底消除全屏 `da=76` 触发的 3×`div_by_u8` Porter-Duff 慢路径；并在 `Canvas::darken_span` 增加纯黑阴影叠层零除法快路径，同时将 `MenuAnim` 从 `Max` 回落至 `Performance`（GPU 保持 `simple_ondemand` `300–600 MHz`）。待实机用 `/run/fluxui-bench-fps` 复测快速翻页 `render_ms` 与真实墙钟 FPS；
  - **全平台进/出游戏过渡帧零提亮/零色偏**：掌机平台（`HandheldLcd`）进/出游戏过渡改为直走实时 GLES2 游戏管线（`present_game_frame_with_bg` 缩放 `u_color_tint`），与游戏画面 100% 像素一致；CRT 平台延迟并柔化收束辉光增亮（`t1 > 0.25`、峰值 `150→85`）；游戏内切换 `blue_light` 同步刷新 `sdl.ui_color`。待实机复核 GB/GBA 及家用机进出过渡无提亮与暖色跳变；
  - **`/run/fluxui-bench-fps` 零 wrapper 实时帧率开关**：已在 `overlay/usr/sbin/frontend-session` 接入 `[ -e /run/fluxui-bench-fps ] && export FLUXUI_BENCH_FPS=1`，待实机一键验证。
- [x] **Run #497 联合验收（FluxUI PR #165 + FluxOS PR #173 `.seeded-community-v5`）**（`BASEOS_BUILD=0817d938` / `FluxUI bb9c84ea`，OTA `A→B`，eMMC 全程 `0/0/0/0`，二次冷启 `1229ms`）：项 1（`.seeded-community-v5` 清理 6 张 `rocknix.png` / 152 张 PNG）、项 2（缩放模式隔离 & GBA `mugwomp_gba`/`mugwomp_gba_sp` 原生 `1024×768` 比例）、项 5（统一「背景壁纸」单入口 & 动态/静态共享暗化）均 **PASS**；项 3/4 部分通过并已定位上述两项待修根因（详见 `docs/HANDOFF.md`）。
- [x] **Run #491 联合验收（FluxUI PR #163 防闪帧 + PR #164 社区遮罩合集 `.seeded-community-v4`）**（`FluxOS` PR #172 `6652488b`：OTA `B→A` 切槽、eMMC `0/0/0/0`、冷启 `1245ms`、退出游戏防闪帧 PASS、158 张遮罩零差异释放 PASS；遗留 4 项细节已由 PR #165 收口）。
- [x] **FluxUI PR #162 + FluxOS `frontend-session` 双套遮罩与交互修复实机验收**（Run #484 `52669135123` 真机 6/6 PASS、eMMC `0/0/0/0`，详见 `docs/HANDOFF.md`）。
- [ ] **双仓最新整合固件刷机、override 清理与新特性复核**：Run #465 已完成刷入、override 清理与 `eMMC 0/0/0/0` 核验；其余新特性待逐项实机复核：
  - `160ms` crossfade 冷启过渡无黑闪；
  - `2500ms` 默认开机呼吸灯节奏、切平台波谷换色与唤醒/音频超时保持当前模式；
  - 7 组预设强调色（相邻平台无同色）、Ports 冰白强调色 + 默认彩虹摇杆灯、设置页任意平台自定义摇杆灯（含彩虹）；
  - 全局 `HOME + 音量键` 调亮度（主界面 / 直启核心 / 外置模拟器）与帮助页热键提示；
  - SD 卡关机掉电放电（`FluxOS` PR #150 `vcc_sd` 150ms 放电）。
- [ ] **FluxUI PR #135 局内存档哈希保护**：真机更新某款游戏的 `.srm` 后重启游戏，确认跳过旧 `.resume.state` 并弹出 3 秒 Toast「检测到局内存档已更新，已跳过旧自动存档」。
- [ ] **P2 · `baseos_panel` 实时刷新率单次锁频复核**：`FluxOS` PR #135（`0004` 单次 VPLL 锁频）与 PR #137（`safe_min_mhz` 收紧至 `55000 mHz`）已合入 `main`，待实机复核 59.727 Hz（GBA）/ 60.098 Hz（NTSC）切换无画面偏移与水波纹。
- [ ] **`rk817` 电量 `dsoc`/`rsoc` 自动对齐**：`FluxOS` PR #135 已合入更新后的 `0010` 补丁，待真机冷启确认 `dsoc` 与健康库仑计 `rsoc`（偏差 ≥ 25%）自动一次性对齐。
- [ ] **`ruffle-leafos`（Flash 平台 `Games/flash`）实机运行复核**：`overlay/usr/sbin/baseos-launch-flash` 与 `platforms.toml` 已配置，待实机验证 `ruffle-leafos` 流畅度及 `HOME`/`BACK` 按键适配（收口自 `docs/PORTING-CHECKLIST.md`）。

## P1 · 核心扩展包与老旧默认核心替换

- [ ] **核心扩展包（Core Pack / `.fxp`）与替换老旧默认核心**：目前 `FluxUI` 的 Core Mod / `.fxp` 加载框架已就绪，但 `.github/workflows/build-cores.yml` 仅编译 6 个核心（`fbneo` / `mupen64plus_next` / `mupen64plus_next_gles2` / `parallel_n64` / `yabasanshiro` / `ppsspp`），多数平台仍沿用 eMMC 预装的老旧默认核心（如 GBA 仍为 `mgba_libretro.so`、SFC 为 `snes9x2010_libretro.so`、MAME 为 `fbalpha2012_libretro.so` 等）。待基于 `build-cores.yml`（`aarch64` / `GLIBC ≤ 2.39`）构建核心扩展包，按需新增高效率核心或替换老旧默认核心：
  - GBA 新增/评估 **`arqgba`** 等高效率核心（作为扩展包可选或替换默认）；
  - 梳理并更新/补齐 `sfc`、`md`/`segacd`、`ps1`、`gb`/`gbc`、`mame` 等平台的高效率或新版 libretro 核心，并打成可直接导入的 `.fxp` / Core Mod 扩展包。

## P1 · 底层硬件与续航专项

- [ ] **原厂 AISOS 系统无法识别 FluxOS TF 卡（无法共用游戏和存档）**：排查原厂 eMMC AISOS 挂载 TF 卡的分区表/文件系统/卷标或挂载规则要求（对比原厂识别条件与当前 FluxOS TF 卡分区布局），修复后实现原厂 AISOS 与 FluxOS 共用 TF 卡游戏与存档。
- [ ] **S3 深度休眠待机功耗实测**：拔掉 USB-C 实测 2h+ 或过夜待机掉电率，确认唤醒后 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态完整恢复。

## P1 · FluxUI 视觉重构与全要素主题路线

- [x] **替换/接入 `AveyondFly/distribution_rocknix` 游戏遮罩（Bezel）**（`FluxUI` PR #161 `d92ebea6` + PR #162）：切换至 `AveyondFly/bezels` 10 平台 `1024×768` 遮罩并升级为对称双目录自动匹配（整数缩放 `Bezels/integer/` + 保持比例 `Bezels/fit/`，含单游戏与多样式自动识别及 `.seeded-rocknix-v3` 迁移）。
- [x] **替换/精简 GB、GBA、PSP 游戏遮罩**（`FluxUI` PR #164 + PR #165）：已由 `SkyWalker541` / `mugwomp93` / `KrutzOtrem` / `KNULLI` 精选 1024×768 社区遮罩全面替代并移除旧 ROCKNIX `gb`/`gba`/`psp` 遮罩。
- [ ] **Web 管理台兼容 ES-DE 整合包导入**：对齐现有天马 G（`metadata.pegasus.txt`）导入流程，支持 ES-DE 目录结构、`gamelist.xml` 与媒体目录映射的预演及一键导入。
- [ ] **用 unslop 重构 FluxUI 界面**：使用 unslop 对 FluxUI 界面进行重构与视觉打磨。
- [x] **全要素主题一期～三期（动效/弹窗、图标/音效/九宫格、60 FPS `highp` 动态背景）**（`FluxUI` PR #159 / #160，Run #465 & Run #469 真机验收 PASS）。

## P2 · 仓库清理与可选优化

- [ ] **清理旧多前端打包外壳 `packaging/baseos/`**：当前 `FluxOS/.github/workflows/build-pocket-ais.yml`（L253）仍拷贝 `packaging/baseos/launch.sh`；待解耦并确认不再依赖 `baseos-frontend.conf` / `profiles/pocket-ais.conf` / `launch.sh` 后，从 `FluxUI` 退役或精简为单系统打包目录。
- [ ] *（可选优化）* **Sega CD 开机动画 `max_present_ms` 细化**：Run #314 实测 `segacd` 冷启动 `recv_ms` 已压至 `13–14 ms`、`59.8–59.9 FPS`，仅偶发 2–3 帧 `max_present_ms=23–28 ms`；后续有空可排查 `306×216` 宽度纹理上传对齐余量。

## P3 · 中远期加分项

- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，并沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略。
- [ ] **切换 `boot_fit` 独立分区与可选 SPL Falcon Mode（系统调试定型后）**：先完成分区号去硬编码（统一改用 `PARTLABEL=`/`LABEL=`），待底层与功能稳定后再切为 `uboot` / `boot(FIT)` / `rootfs` 独立分区并适配 Web OTA 刷写；SPL Falcon Mode 单独评估（核对开源 SPL `CONFIG_SPL_OS_BOOT`/`CONFIG_SPL_ATF`/`CONFIG_SPL_LOAD_FIT`、SRAM 余量，以及权衡跳过 U-Boot Proper 导致失去早期 Bootlogo 与按键回退的代价）。
- [ ] **冷启动 U-Boot / 内核段极限深挖（可选）**：Wave 1–4 已将 FluxUI 压至 `1334–1338ms`（逼近 KMSDRM + 完整动画下限）；若后续还需压榨 U-Boot/内核段，可跟进 U-Boot `0010` 透传 `rcupdate.rcu_expedited=1 mitigations=off`、排查偶发 `mmc1`/`mmcblk1p2` `+0.85s` 挂载抖动与 TF `p4` 脏卷标记。

## 已完成归档

### 近期已完成（2026-12-28 ～ 2026-12-29 校对归档）

- [x] **动态壁纸 60 FPS `highp` 修复、USB 手动软休眠 `bri 4` 慢呼吸与诊断页移除**（`FluxUI` PR #160 `85acea5f` + `FluxOS` PR #162 `28223172`，Run #469 真机 4/4 PASS、eMMC `0/0/0/0`）：动态壁纸 `dynamic_bg_v2.bin` 稳定 ~59 FPS 且 5m53s 长期运行零 fp16 崩塌；USB 软休眠 `PowerButton`/电源菜单/`led_enabled=false` 全路径通过且拔线正常进真 S3；`frontend-session` 彻底移除诊断页兜底，单次崩溃自动重拉、30s 内连续 3 次崩溃触发 `baseos-reboot`。

- [x] **呼吸灯节奏与切平台波谷换色**（`FluxOS` PR #147 `33acbdc9` / PR #148 `f1c7648a` / PR #149 `0ab69a51` + `FluxUI` PR #141 `678ad195` / PR #142 `dca2654e` / PR #144 `22195fe0`）：实现 `ledd` 切平台波谷对齐换色、分档呼吸周期标定与漂移重同步、`test_switch` 预览锁、唤醒/音频超时保持当前灯效模式、`audio_bri` 单色律动及摇杆灯菜单重构。
- [x] **默认开机时呼吸灯频率调整**（`FluxOS` PR #147 `33acbdc9` + `FluxUI` PR #140 `dae1c8a5`）：将系统默认开机及进游戏过渡阶段呼吸灯周期统一对齐至 `2500ms`，并修复 Web UI 标签显示。
- [x] **摇杆灯与主题色匹配校色、7 色平台分配与 Ports 冰白 + 彩虹自定义**（`FluxUI` PR #143 `de012198` / PR #145 `af322b29` / PR #146 `40708501` / PR #147 `a5e248c4` / PR #148 `792c395c`）：实机标定 7 组摇杆灯预设十六进制色值并做护眼蓝光补偿；重构 Web/端内「外观」分平台配色管理；按 7 色重分配默认平台强调色确保相邻平台不同色；Ports 采用冰白强调色并默认彩虹摇杆灯，同时支持任意平台自定义摇杆灯颜色至彩虹。
- [x] **全局快捷键查漏补缺（`HOME + 音量键` 调亮度与帮助页纠偏）**（`FluxUI` PR #148 `792c395c`）：跨 `evdev` 设备支持 `HOME + Vol+/-` 调亮度，覆盖主界面、直启核心（`consume_home_combo`）与外置模拟器（`InGameVolumeWatcher`），并同步更新帮助页热键文案。
- [x] **SD 卡关机掉电放电修复**（`FluxOS` PR #150 `c21b41fa`）：内核关机阶段对 `vcc_sd` 执行 150ms 放电并确保 SD 电源可靠关断。

### 历史已完成（FluxOS 底座 & FluxUI M1–M19）

- [x] **P1 · 冷启动优化专项（Wave 1–4 实机收官）**（`FluxOS` PR #141 / #144 / #145 + `FluxUI` PR #136 / #137 / #138，eMMC 写计数全程 `0/0/0/0`）：通过 LZ4-HC `usr-lib.sqfs` + 冷启排序与 24 MiB 预读、handoff `fb0` 预上传（`upload_ms` `291ms → 2ms`）、`160ms` crossfade、`state_thread` 提前并行与 `scanner.rs` 单遍目录/封面索引，将 `FluxUI total` 由 `2016ms` 压至 **`1334–1338ms`（`-33.8%`）**，常态 `uptime_ui` 由 `3120ms` 降至 **`2520ms`**（通电→UI 约 `3.57s`），`state` 主线程等待降至 **`2ms`**（详见 `docs/HANDOFF.md`）。
- [x] **P2 · `baseos_panel` 单次 VPLL 锁频与 `safe_min_mhz=55000` 保护 & `rk817` `dsoc` 自动对齐代码落地**（`FluxOS` PR #135 / #137，已合入 `main`，待真机复核）。
- [x] **P1 · 局内存档哈希保护**（`FluxUI` PR #135 / `48e06bf3`，CI Run #636 PASS）：内置 IEEE 802.3 CRC32（64 KiB 分块流式计算）与旁路 `.guard.json`，完全不依赖 `mtime`，覆盖直驱与 RetroArch 回退路径。
- [x] **电源灯 `led-3562` 绑定 `battery`**（`FluxOS` PR #133 补丁 `0011`，Run #407 首启与冷启均绿灯常亮 PASS）。
- [x] **冷启动 Bootlogo 交接与平滑淡入**（`FluxUI` PR #121 / #131–#134 + `FluxOS` PR #123 / #125 / #127，Run #401 真机 `FLUX_DRM_HANDOFF_MODE=skip1` `3/3 PASS`）。
- [x] **P2 · `baseos_panel` 实时刷新率基础框架与工具链**（`FluxOS` 补丁 `0004` + `overlay/usr/sbin/baseos-refresh` & `baseos-refresh-calibrate` + `FluxUI` PR #123 `hwctrl.rs` 联动）。
- [x] **P0 · Bootlogo 与独占 USB 大容量存储模式**（Run #335 验收 PASS）：极简纯色 `FluxOS` `logo.bmp`、`usb_storage.bmp`、ConfigFS `product=FluxOS`、`HOME` 键/热插拔 UMS 与安全退出重启。
- [x] **P1 · 霍尔线性扳机（Hall L2/R2）实机探测与 UI 闭环**（Run #330 验收 PASS，`FluxOS` PR #101 + `FluxUI` PR #119）：实时轴值测试与「转数字扳机」开关（`trigger_digital`）。
- [x] **单一系统架构与品牌统一（保持双仓协同）**（`FluxOS` PR #97 / #101 / #103 / #105 + `FluxUI` PR #119 / #120 / #121）：剔除多前端启动链，仓库正式更名为 `FluxOS` + `FluxUI`，保持双仓协同构建并统一品牌文案与 README。
- [x] **FluxUI M1–M18 全量里程碑（已合入 `FluxUI` `main`）**：
  - 核心渲染与架构：Mali-G52 GLES2 KMSDRM 异步双缓冲渲染、`evdev` 全按键、进程内直启 `flux-libretro`、`.zip` ROM 自动解压、Core Mod / `.fxp` 加载框架、Wayland 沙箱（含 SS 独立 `yabasanshiro`）、PortMaster GUI 适配，以及 `build-cores.yml` 首批 6 个兼容核心构建（`fbneo` / `mupen64plus_next` / `parallel_n64` / `yabasanshiro` / `ppsspp`）。
  - 画质与性能：智能点对点（`SmartInteger`）缩放持久化、`LcdGrid`/`Scanline` 着色器修复、FourPass + 动态环境光反射边框 + 着色器磁盘缓存、CPU OPP 甜点定频/保底频、Mali-G52 GPU `devfreq` 联动、PWM 风扇温控、护眼蓝光过滤、GB/GBC/GBA 色彩校正、Web 端色温/BCSH 调节。
  - 游戏体验与多媒体：Fast-Resume 续玩与崩溃熔断、全库拼音/首字母搜索与文件夹浏览、单键改键/连发、详情页（TXT+MP4）、游戏内 TXT/EPUB 攻略阅读器、倒带/快进、局域网联机（LAN Netplay）、多云 WebDAV/LinkSave、分平台 BGM/转场动画、自定义关机充电动画与 60 FPS BIOS 开机动画。
  - Web 与扩展生态：嵌入式 `:8080` Web 管理台、SMB/FTP/SSH 服务、Web OTA 升级与在线文件管理、天马 G（`metadata.pegasus.txt`）一键导入、合集 ZIP 导入导出、`.fxp` 扩展包与 Lua 5.4 Mod 沙箱、字体热重载（`FluxUI/docs/MEDIA_SPEC.md`、`docs/THEME_AND_MOD_GUIDE.md`）。
