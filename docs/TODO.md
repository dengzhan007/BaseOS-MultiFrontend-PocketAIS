# Pocket AIS FluxOS & FluxUI 唯一待办清单 (`docs/TODO.md`)

> **硬性规定（Single Source of Truth）**：
> - **`dengzhan007/FluxOS/docs/TODO.md` 是 `FluxOS` 与 `FluxUI` 双仓唯一的待办清单**，所有待办的查看、新增、状态勾选与归档**只看且只改本文件**。
> - **禁止在 `dengzhan007/FluxUI/docs/BACKLOG.md` 或其它文档中另起/维护待办**（`FluxUI/docs/BACKLOG.md` 仅保留指向本文件的重定向声明，规则同 `docs/HANDOFF.md`）。
> - 所有更新待办的改动均需在 `dengzhan007/FluxOS` 仓库通过分支与 PR 合入 `main`。

- **校对基线**：2026-12-29 · RK3562 Linux `5.10.226` + `dengzhan007/FluxOS`（Run #454 / `main @ 0870ee46`）+ `dengzhan007/FluxUI`（`main @ PR #150 / 153a146`）
- **战略原则**：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写；保持 **`FluxOS` + `FluxUI` 双仓协同构建**（不做物理合单仓），按 ROI 推进底层打磨与体验补全。
- **明确不做（Out of Scope）**：在线刮削器（Scraper）、成就系统（全局 / 单游戏 / RetroAchievements）、Web 端浏览器游玩、物理合并单仓。

## 下一轮真机待复核 / 待修复

- [ ] **【Bug · PR #150 复测】修复 TF 卡外置主题发现路径并复测全要素主题一期**：Run #454 实机验证 `/mnt/sdcard/Mods/acceptance-motion/` 未被 `/api/themes` 发现，需修复：① `launch.sh` 导出 `FLUXUI_MODS_DIR=/mnt/sdcard/Mods`；② `flux-app/src/ui/state.rs:1027,3161` 与 `flux-web/src/lib.rs:2320` 遍历全部 `mods_roots`（而非仅 `mods_roots[0]`）；③ 更新 `FluxUI/docs/THEME_LAYOUT.md`（补充 `mod.toml` 说明或支持裸 `scheme.toml`）。修复后直接用机内已建测试主题复测 `[motion]`、`enter`/`focus`/`idle`、`[overlay]`/`[osd]`/`[dialog]`。
- [ ] **【Minor】Web `/api/status` 中 `lan_ip` 返回 `127.0.0.1`**：实机 `wlan0` 已获 `192.168.10.154`，待排查 `lan_ip` 探测逻辑。
- [ ] **`ruffle-leafos`（Flash 平台 `Games/flash`）实机运行复核**：`overlay/usr/sbin/baseos-launch-flash` 与 `platforms.toml` 已配置，但 Run #454 固件、`/run/emmc-sys/usr/bin/` 与 TF 卡均未预装 `ruffle_desktop` / `ruffle-leafos`，也无 `Games/flash` 或 `Roms/flash`，待补齐二进制与测试 `.swf` 后复核。

## P1 · 核心扩展包与老旧默认核心替换

- [ ] **核心扩展包（Core Pack / `.fxp`）与替换老旧默认核心**：目前 `FluxUI` 的 Core Mod / `.fxp` 加载框架已就绪，但 `.github/workflows/build-cores.yml` 仅编译 6 个核心（`fbneo` / `mupen64plus_next` / `mupen64plus_next_gles2` / `parallel_n64` / `yabasanshiro` / `ppsspp`），多数平台仍沿用 eMMC 预装的老旧默认核心（如 GBA 仍为 `mgba_libretro.so`、SFC 为 `snes9x2010_libretro.so`、MAME 为 `fbalpha2012_libretro.so` 等）。待基于 `build-cores.yml`（`aarch64` / `GLIBC ≤ 2.39`）构建核心扩展包，按需新增高效率核心或替换老旧默认核心：
  - GBA 新增/评估 **`arqgba`** 等高效率核心（作为扩展包可选或替换默认）；
  - 梳理并更新/补齐 `sfc`、`md`/`segacd`、`ps1`、`gb`/`gbc`、`mame` 等平台的高效率或新版 libretro 核心，并打成可直接导入的 `.fxp` / Core Mod 扩展包。

## P1 · 底层硬件与续航专项

- [ ] **原厂 AISOS 系统无法识别 FluxOS TF 卡（无法共用游戏和存档）**：排查原厂 eMMC AISOS 挂载 TF 卡的分区表/文件系统/卷标或挂载规则要求（对比原厂识别条件与当前 FluxOS TF 卡分区布局），修复后实现原厂 AISOS 与 FluxOS 共用 TF 卡游戏与存档。
- [ ] **S3 深度休眠长待机功耗实测**：短休眠唤醒恢复已通过 Run #454 验证（`IRQ 69 rk817` 唤醒，`wlan0`、`mmc1` SDR104、`ledd`/音频/FluxUI 全恢复）；待拔掉 USB-C 实测 2h+ 或过夜待机掉电率。

## P1 · FluxUI 视觉重构与全要素主题路线

- [ ] **Web 管理台兼容 ES-DE 整合包导入**：对齐现有天马 G（`metadata.pegasus.txt`）导入流程，支持 ES-DE 目录结构、`gamelist.xml` 与媒体目录映射的预演及一键导入。
- [ ] **用 unslop 重构 FluxUI 界面**：使用 unslop 对 FluxUI 界面进行重构与视觉打磨。
- [~] **全要素主题一期（动效与弹窗主题化）**：代码已合入 `FluxUI` PR #150（`153a146`），Run #454 实机验证内置主题零回归，但 TF 卡外置主题发现路径存在 Bug（见「下一轮真机待复核 / 待修复」）。
- [ ] **全要素主题二期（图标 / 音效 / 九宫格覆写）**：支持主题包 `assets/icons/` 与 `assets/keys/` 素材覆写、`sfx/` 主题音效覆写，以及九宫格（9-slice）边框贴图。
- [ ] **全要素主题三期（动态背景）**：支持轻量 GLES 动态背景 Shader 预设（`aurora` / `grid` / `starfield` / `waves` / `crt`）与低帧率 GIF / APNG 序列帧动态背景。

## P2 · 仓库清理与可选优化

- [ ] **清理旧多前端打包外壳 `packaging/baseos/`**：当前 `FluxOS/.github/workflows/build-pocket-ais.yml`（L253）仍拷贝 `packaging/baseos/launch.sh`；待解耦并确认不再依赖 `baseos-frontend.conf` / `profiles/pocket-ais.conf` / `launch.sh` 后，从 `FluxUI` 退役或精简为单系统打包目录。
- [ ] *（可选优化）* **Sega CD 开机动画 `max_present_ms` 细化**：Run #314 实测 `segacd` 冷启动 `recv_ms` 已压至 `13–14 ms`、`59.8–59.9 FPS`，仅偶发 2–3 帧 `max_present_ms=23–28 ms`；后续有空可排查 `306×216` 宽度纹理上传对齐余量。

## P3 · 中远期加分项

- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，并沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略。
- [ ] **切换 `boot_fit` 独立分区与可选 SPL Falcon Mode（系统调试定型后）**：先完成分区号去硬编码（统一改用 `PARTLABEL=`/`LABEL=`），待底层与功能稳定后再切为 `uboot` / `boot(FIT)` / `rootfs` 独立分区并适配 Web OTA 刷写；SPL Falcon Mode 单独评估（核对开源 SPL `CONFIG_SPL_OS_BOOT`/`CONFIG_SPL_ATF`/`CONFIG_SPL_LOAD_FIT`、SRAM 余量，以及权衡跳过 U-Boot Proper 导致失去早期 Bootlogo 与按键回退的代价）。
- [ ] **冷启动 U-Boot / 内核段极限深挖（可选）**：Wave 1–4 已将 FluxUI 压至 `1334–1338ms`（逼近 KMSDRM + 完整动画下限）；若后续还需压榨 U-Boot/内核段，可跟进 U-Boot `0010` 透传 `rcupdate.rcu_expedited=1 mitigations=off`、排查偶发 `mmc1`/`mmcblk1p2` `+0.85s` 挂载抖动与 TF `p4` 脏卷标记。

## 已完成归档

### 近期已完成（2026-12-29 Run #454 实机验收归档）

- [x] **Run #454 整包刷机、override 清理与 eMMC 零写入复核**（`0870ee46`）：`slot A → B` OTA 成功，删除 `fluxui.run351.bak`，全程 `mmcblk0*` 写计数 `0/0/0/0`。
- [x] **TF 卡 `PARTLABEL=` 去硬编码与 UMS 复核**（`FluxOS` PR #153）：`baseos-partdev` 解析 `userdata/BASEOS-AIS/boot` 与拒绝 `mmcblk0*` 均 PASS，`baseos-config-save` 与 UMS 进退正常（`/run/baseos-config-target` 正常挂载时为 `/mnt/sdcard/baseos.conf`，见 `docs/HANDOFF.md`）。
- [x] **冷启动、160ms crossfade 与 SD 卡关机放电实机通过**（`FluxOS` PR #150）：连续 3 次关机重开 `2.06 s` / `2.03 s` / `2.01 s`，无掉卡无黑闪。
- [x] **局内存档 CRC32 哈希保护实机通过**（`FluxUI` PR #135）：`S 桑塔.srm` 尾字节篡改后精准拦截 `bf008b48 -> 920264c5`，跳过旧 `.resume.state` 且未覆盖新 `.srm`。
- [x] **`baseos_panel` 单次 VPLL 锁频实机通过**（`FluxOS` PR #135 / #137）：`safe_min_mhz=55000`，`gba/ntsc` 精确锁 `59727`/`60098 mHz`，开 `auto_refresh_rate` 实测 `GBC/GBA/FC` 画面稳定无波纹/撕裂。
- [x] **`rk817` 电量 `dsoc`/`rsoc` 冷启自动对齐核验通过**（`FluxOS` PR #135 `0010`）：无 ≥25% 偏差重对齐告警，读数平稳（`100%` / `4233–4269 mV`）。
- [x] **S3 深度休眠短休眠唤醒实机通过**：经 `IRQ 69 (rk817)` 唤醒后 Wi-Fi、`mmc1` SDR104、`ledd`、音频、FluxUI 完整恢复。
- [x] **呼吸灯节奏、7 色平台配色、`ports` 彩虹灯与 `HOME + 音量键` 实机通过**（`FluxOS` PR #147–#149 + `FluxUI` PR #140–#148）：Web API 彩虹热更新、波谷换色、三端调亮度与帮助页均 PASS。

### 近期已完成（2026-12-28 校对归档）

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
