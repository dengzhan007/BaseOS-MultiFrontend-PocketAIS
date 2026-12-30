# Pocket AIS FluxOS + FluxUI 功能差距与架构对标分析报告

- **日期**：2026-12-31
- **对标对象**：
  1. [`llj503/dArkOS-PokectAis`](https://github.com/llj503/dArkOS-PokectAis)（Pocket AIS 同硬件社区移植，基线提交至 `2026-11-15`）
  2. 主流开源掌机 OS 与前端：**OnionOS**、**muOS**、**MinUI / NextUI**、**ROCKNIX**、**Knulli**、**CrossMix-OS**、**SpruceOS**、**ES-DE**
- **Flux 基线**：`FluxOS` Run #518（slot `A` `committed`）+ `FluxUI` PR #170 + 夜间待合 PR（`FluxUI` #171–#175、`FluxOS` #185–#189）+ 进行中的菜单/Web 重构（`feat/ui-menu-ia-redesign`、`feat/web-unslop-ia-redesign`）。
- **分析原则**：所有“已有 / 缺失”结论均已核对双仓源码与 `docs/TODO.md`；**绝不**将已实现或明确不做（Out of Scope）的功能误列为遗漏。

---

## 一、对比基线：FluxOS / FluxUI 当前核心优势与设计红线

### 1.1 我们已建立的领先护城河（无需重复造轮子）

在掌机开源生态中，FluxOS + FluxUI 的**工程底层完成度与响应速度**已显著领先传统 ES + RetroArch 发行版：

| 维度 | FluxOS / FluxUI 已具备能力（源码核实） |
| --- | --- |
| **冷启动与帧率** | 二次冷启 `1239 ms` / 整机 `3.25 s`（Run #518）；原生 Rust/GLES2 KMSDRM 双缓冲，全场景稳定 `59.8–60.0 FPS`；异步封面预解码（PR #171） |
| **游戏直启与运行生态** | 40+ 平台（`config/platforms.toml`）：GB/GBC/GBA/NDS(DraStic)/PSP(PPSSPP)/PS1/SS(YabaSanshiro)/DC(Flycast)/N64/PCE/MD/FC/SFC/FBNeo/MAME/NeoGeo/CPS1-3/NAOMI/3DO/MSX/DOS/ScummVM/PICO-8/PortMaster/Ruffle Flash `0.8.6`（PR #175/#188） |
| **即时游玩体验** | Fast-Resume（`fast_resume.toml` + `fast_resume.attempting` 崩溃熔断）、S3 深度休眠、自动读档/退出自动保存、局内存档 CRC32 哈希保护、异步 XOR+LZ4 回溯（Rewind）、快进倍率（FF） |
| **游戏内暂停菜单（7 项）** | `即时存档相册`（240×180 PNG 缩略图 + 体积 + 时间戳）、`金手指`（`.cht`）、`查看攻略`（TXT/EPUB 阅读器）、`联机`（LAN Netplay）、`快捷键一览`、`重新开始游戏`、`退出游戏`；另有 16 键改键 + 帧级连发 Turbo |
| **画质与遮罩** | `SmartInteger` / `LcdGrid` / `Scanline` / FourPass、掌机校色、GB 调色板、GPU 帧混合、护眼蓝光、动态反射边框、社区 `1024×768` 双套 Bezel |
| **库管理与检索** | 全局即时搜索（含拼音首字母）、收藏（`SELECT` 一键收藏）、最近游玩（`play_stats.toml` 含游玩次数/时长/最后游玩时间）、启动前 `.m3u` 选盘（`state.rs`）、Web 端 Pegasus G & ES-DE `gamelist.xml` 导入（PR #173） |
| **硬件控制** | 4 档 RK3562 CPU/GPU OPP + 分平台性能覆写、PWM 风扇自定义曲线（PR `feat/ui-menu-ia-redesign` 补齐掌机端全局+分平台模式）、RGB 摇杆灯（7 色/波谷换色/呼吸/随平台切换/Level-3 子菜单）、霍尔扳机检测、十字键防抖、`baseos_panel` 实时刷新率 |
| **运维与 LAN 管理** | `:8080` 内嵌 Web 管理台（Atelier Unslop 重构中）、SMB/FTP/SSH、在线文件管理、OTA `A/B` 双槽热更新、独占 USB 大容量存储（UMS）、WebDAV/LinkSave 多配置手动云同步与冲突解决、Lua 5.4 Mod 沙箱、`.fxp` 核心扩展包 |

### 1.2 设计红线（所有建议必须服从）

1. **零写内置 eMMC**：`/dev/mmcblk0*` 写计数严格保持 `0 0 0 0`。
2. **极简轻量底座**：原生 Rust/GLES2 60 FPS 前端，不引入 Qt / Electron / EmulationStation / systemd / ConnMan。
3. **拾起即玩 & Atelier Unslop 克制美学**：4:3 `1024×768` 屏上保持信息安静、高信噪比，重型管理操作优先下沉到 `:8080` LAN Web 管理台。
4. **尊重 `docs/TODO.md` 已拍板边界**：**不做**在线刮削器、成就系统（含 RetroAchievements）、Web 端浏览器游玩、双仓物理合并。

---

## 二、`llj503/dArkOS-PokectAis` 专项拆解对比

`dArkOS-PokectAis` 是目前社区针对 **完全相同硬件（Pocket AIS: RK3562 / 4×A53 / 2GB RAM / Mali-G52 / 1024×768 DSI / RK817 / AIC8800D80）** 打磨最深入的第三方系统。逐项拆解如下：

| 类别 | `dArkOS-PokectAis` 特性 / 脚本 | FluxOS + FluxUI 现状 | 差距判定 | 是否值得借鉴 |
| --- | --- | --- | --- | --- |
| **PS2 模拟** | `armsx2-sdl`（KMSDRM，`-march=armv8-a -moutline-atomics`，汉化 UI + CJK 字体 + `SELECT+L2` 暂停）+ `bmdhacks/malisx2` v0.4.0 Vulkan 1.3 ICD（`-mcpu=cortex-a53`） | 无 PS2 支持；`TODO.md` P3 规划 `mali-panvk` Vulkan 1.3 | **缺失** | **强烈值得借鉴（P2/P3）**：`malisx2` 已验证能在 Mali-G52/RK3562 Linux kbase 跑通，比单纯实验 PanVK 更有直接收益 |
| **3DS 模拟** | `azahar_libretro.so`（Azahar 2127.0-rc2，`-march=armv8-a`，Vulkan-only） | 无 3DS 支持 | **缺失** | **可借鉴（P2）**：强依赖 Vulkan ICD（`malisx2`/PanVK），前置条件打通后可作为可选 `.fxp` 扩展包 |
| **PS Vita 模拟** | `Vita3K-Plus`（Weston + `dma-buf` + 自定义 C/Wayland 轻量暂停 OSD `vita3k-osd-wl.c`） | 无 PSV 支持 | **缺失** | **谨慎借鉴（仅思路）**：2GB RAM 下 RSS 达 `760–960 MiB`，着色器编译掉至 `9–15 FPS`；但**轻量 `wl_shm` Wayland OSD** 思路可用于现有 DraStic/PPSSPP/Flycast 外置模拟器暂停菜单 |
| **电池假状态修正** | `pocketais-battery-shim`：实测 RK817 驱动会报假 `Charging` 与 `ac/online=1`，按 `current_now` 滞回（`> +50mA` / `< -20mA`）判断真实充放电 | `sysinfo.rs:106` 直接读 `battery/status` 字符串；无 `current_now` 兜底 | **潜在隐患** | **值得借鉴（P0 核验）**：若真机 FluxOS 内核未见误报则仅作防御兜底；若拔线偶发闪电图标，直接用 Rust 读 `current_now` 滞回判断（无需 bind-mount） |
| **USB OTG 角色切换** | `pocketais-usb-mode` + `pocketais-usb-role-watch`：在 `peripheral`（充电/ADB/UMS）与 `otg/host`（外接有线手柄/U 盘）间手动/自动切换（`ff740000.usb2-phy/otg_mode`） | 仅支持 `peripheral`（ADB + 独占 UMS）；无 `otg/host` 切换 | **缺失** | **值得借鉴（P1）**：提供掌机端/Web 端「USB 模式：充电与数据 / OTG 主机」轻量开关（避免后台 8s 轮询耗电，优先手动或插拔触发） |
| **RK817 扬声器路由** | `spktoggle.sh`：关机恢复 ALSA 后强制置位 `Playback Path=HP`、`Headphone=on`、`HP Output Gain=3`（Pocket AIS 扬声器走 HP + 外部功放 GPIO 115） | 已有 `baseos-rk817-audio` | **已有（可对标）** | **核验即可**：确认睡眠唤醒/耳机插拔后不会出现 `Headphone Switch` 被置关导致的静音 |
| **睡眠唤醒背光下限** | `fix_suspend_20261020.py`：唤醒时校验 `cur_bright.state`，若 `< 5` 或异常则强制回落至 `60` 防黑屏；GPU 路径锁定 `ff320000` | `hwctrl.rs` 按 `effective_brightness_pct()` 恢复（`clamp(5, 100)`），已免疫 `0` 值 | **已有** | 无需额外改动，FluxUI 架构已更干净 |
| **FAT32 Dirty Bit 清除** | `build_image_20261026.sh`：清除 p3 主/备引导扇区偏移 `0x41` 的 dirty 位，避免 Windows 插卡弹“扫描并修复” | `TODO.md` 仍记录存在“TF `p4` 脏卷标记”待排查 | **缺失** | **强烈值得借鉴（P0）**：在 `build-image.sh` 镜像生成及关机卸载路径补齐 dirty bit 清理与 `fsck` 预防，直接消除 Windows 弹框与启动抖动 |
| **p3 `authorized_keys` 免密** | 将 SSH 公钥放入 FAT 分区根目录，首次启动自动安装 | 当前依赖 Dropbear 默认配置 | **缺失** | **值得借鉴（P2）**：仅 10 行脚本，方便开发者/高级玩家免密 SSH 调试 |
| **分区挂载与自动扩容** | `LABEL=ROMS` 挂载 exFAT，换卡/重格不依赖 UUID | 已实现 `PARTLABEL=` 去硬编码（Run #454） | **已有** | 架构已等效甚至更规范 |
| **PortMaster 细节** | `SELECT+START` 退出、softvol 跟随系统音量、GUI 改为 `A` 确认 / `B` 返回 | 已集成 `baseos-launch-portmaster` 与 Web 配置页 | **部分已有** | **值得借鉴（P2）**：核对 FluxOS 侧 PortMaster GUI 按键方向（A 确认/B 返回）与系统音量跟随 |

> **关键洞察**：`dArkOS-PokectAis` 最具独创性的价值在 **硬件/底层兼容经验（`malisx2` Vulkan ICD、USB OTG 角色切换、FAT32 dirty bit 清理、RK817 `current_now` 滞回）**，而它的前端（EmulationStation + RetroArch + systemd）相比 FluxUI 反而沉重得多。

---

## 三、主流掌机系统横向对比矩阵

图例：`✅ 已有完整能力` · `◐ 部分实现 / 仅 Web 或启动前` · `❌ 缺失` · `🚫 刻意不做（Out of Scope）`

| 能力维度 | **FluxOS + FluxUI** | OnionOS | muOS | MinUI / NextUI | ROCKNIX | Knulli | CrossMix | Spruce | ES-DE |
| --- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **冷启动速度（< 5s）** | **✅ (~3.25s)** | ◐ (~8s) | ✅ (~5s) | **✅ (~3s)** | ❌ (~15s+) | ❌ (~18s+) | ◐ (~10s) | ◐ (~9s) | N/A |
| **多游戏快切器 (Game Switcher)** | ◐ (仅最近列表+单游戏挂起) | **✅ 标杆** | ◐ | **✅ (NextUI)** | ❌ | ❌ | ◐ | **✅** | ❌ |
| **关机自动存档 & 开机秒续 (Quick Resume)** | **✅ (Fast-Resume+熔断)** | ✅ | ✅ | **✅ 标杆** | ❌ | ✅ | ◐ | ✅ | ❌ |
| **即时存档缩略图相册** | **✅ (240×180)** | ✅ | ◐ | ✅ | ◐ | ✅ | ◐ | ✅ | ❌ |
| **存档槽位自动递增 / 撤销读·存档 (Undo)** | **❌** | ◐ | ❌ | ❌ | ◐ (RA) | ◐ (RA) | ◐ (RA) | ❌ | ❌ |
| **游戏内暂停换盘 (Multi-disc Swap)** | ◐ (仅启动前 `.m3u` 选盘) | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | N/A |
| **游戏内截图保存 & 截图相册** | **❌** | ◐ | ✅ | ❌ | ✅ | ✅ | ✅ | ◐ | ◐ |
| **竖屏街机/掌机 TATE 旋转模式** | ◐ (仅响应核心 `SET_ROTATION`) | ❌ | ◐ | ❌ | ✅ | ✅ | ◐ | ❌ | ❌ |
| **随机游玩 (“手气不错 / Surprise Me”)** | **❌** | ◐ | ✅ | ❌ | ✅ | ✅ | ◐ | ◐ | ✅ |
| **自定义合集 / 标签 & 按已玩·未玩筛选** | ◐ (收藏/最近/搜索+Web导入) | ◐ | ✅ | ◐ | ✅ | ✅ | ✅ | ◐ | **✅ 标杆** |
| **掌机端隐藏 / 删除 ROM（带防误删）** | **❌** (仅 Web 端删除) | ✅ | ✅ | ❌ | ✅ | ✅ | ✅ | ✅ | ✅ |
| **游玩时长统计看板 (Activity Tracker)** | ◐ (后台记录 `play_stats.toml`) | **✅ 标杆** | ◐ | ◐ (NextUI) | ❌ | ❌ | ◐ | ◐ | ❌ |
| **低电量自动存盘并安全关机** | **❌** | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ | N/A |
| **休眠超时自动关机 (Sleep → Poweroff)** | **❌** (仅有闲置息屏) | ◐ | ✅ | **✅** | ◐ | ◐ | ◐ | ✅ | N/A |
| **耳机/蓝牙自动切声道 & 独立记忆音量** | **❌** | ❌ | ✅ | ❌ | ✅ | ✅ | ◐ | ❌ | N/A |
| **USB 大容量/MTP 传输** | ✅ (独占 UMS) | ❌ | ◐ | ❌ | ◐ | ✅ (MTP) | ◐ | ❌ | N/A |
| **摇杆死区 / 校准测试工具** | ◐ (仅有霍尔扳机测试) | N/A | ✅ | ❌ | ✅ | ✅ | ✅ | ◐ | N/A |
| **配置与存档一键备份/恢复包** | ◐ (Web 文件管理) | ◐ | **✅** | ❌ | ✅ | ✅ | ◐ | ✅ | ❌ |
| **在线刮削器 (Scraper)** | 🚫 不做 | ◐ | ✅ | ◐ | ✅ | ✅ | ✅ | ◐ | **✅** |
| **RetroAchievements 成就** | 🚫 不做 | ✅ | ✅ | ✅ (NextUI) | ✅ | ✅ | ✅ | ✅ | ✅ |
| **Syncthing 常驻后台同步** | 🚫 不做(用 WebDAV/LinkSave) | ◐ | ✅ | ◐ | ✅ | ✅ | ✅ | ✅ | N/A |

---

## 四、高价值缺失功能清单（分级与轻量落地方案）

> **排序原则**：严格按 **Pocket AIS 用户每日感知强度 ÷ 实现成本 ÷ 架构侵入度** 排序；全部方案均符合零写 eMMC、无重型依赖、Atelier Unslop 极简美学。

### 🔴 P0 · 立竿见影（低成本高保障，防丢存档 / 修真机痛点）

#### P0-1. 低电量自动存盘并安全关机保护
- **痛点场景**：Pocket AIS 在 `4%–5%` 电量突然断电时，直接丢失 RPG 未存盘进度，且极易在 TF 卡 FAT32/exFAT 上留下脏卷标记。
- **借鉴来源**：MinUI / NextUI / OnionOS / muOS / ROCKNIX 标配。
- **贴合 FluxOS 的轻量实现**：
  - 在 `sysinfo.rs` 现有电量轮询基础上新增两级阈值：`< 10%` 弹一次非打断 Toast + 电源灯微红提示；`< 5%`（且非充电态，`current_now <= 0`）触发保护流程：直启核心立即写 SRAM + `resume.state` + `fast_resume.toml` → `sync` → 调用 `baseos-poweroff`。
  - *不新增后台守护进程*，零额外内存开销。
- **预估工作量**：小（`FluxUI` 约 120–180 行 Rust + 单测）。
- **待拍板点**：确认警告阈值（默认 `10%`）与强制保护关机阈值（默认 `4%` 或 `5%`）。

#### P0-2. 休眠超时自动转关机（Sleep → Safe Poweroff）
- **痛点场景**：玩家按一下电源键休眠放包里，忘记拿出来；虽然 RK3562 S3 省电，但过夜/跨天仍可能放光电池，且影响次日拿起就玩。
- **借鉴来源**：MinUI / NextUI / muOS / SpruceOS。
- **贴合 FluxOS 的轻量实现**：
  - 利用 RK817 RTC 闹钟（或系统 `rtcwake`/唤醒源）在进入 S3 前按 `user_prefs.sleep_to_poweroff_mins`（可选 `关闭 / 30m / 1h / 2h / 4h`，默认 `1h`）设置唤醒计时；若被 RTC 唤醒而非电源键唤醒，且仍处于息屏/未插电状态，自动写入 `fast_resume.toml` 并执行安全关机。
  - 下次开机经由现有 `Fast-Resume` 自动秒回游戏，体验等同“零掉电待机”。
- **预估工作量**：中（`FluxOS` RTC 唤醒源验证 + `FluxUI` 选项接线，需真机实测一次 RTC 唤醒原因判断）。
- **待拍板点**：默认超时时长（建议 `60` 分钟；插电 USB 时自动禁用）。

#### P0-3. 镜像构建与关机路径清除 TF 卡 FAT32 Dirty Bit
- **痛点场景**：`docs/TODO.md` 已记录 TF 卡脏卷标记抖动，且用户插卡到 Windows 拷 ROM 时易弹“扫描并修复驱动器”。
- **借鉴来源**：`llj503/dArkOS-PokectAis` `build_image_20261026.sh`（清除 FAT32 主/备引导扇区 `0x41` 字节）。
- **贴合 FluxOS 的轻量实现**：
  - 在 `FluxOS` 构建脚本收尾阶段对 `BASEOS_BOOT` 清除偏移 `0x41`（主 + 备 `6×512+65`）dirty 位并校验 `0 0`；
  - 配合 P0-1 低电安全关机与关机前 `umount`/remount-ro 顺序审计，从源头杜绝运行期脏卷。
- **预估工作量**：极小（Shell/Python 20 行 + 离线镜像单测）。
- **待拍板点**：无，纯正向稳定性修复。

#### P0-4. RK817 充放电真实状态核验（`current_now` 滞回兜底）
- **痛点场景**：`dArkOS-PokectAis` 实测 RK817 驱动在未插电时仍可能上报假 `status=Charging` / `ac/online=1`，导致闪电图标误显示及低电保护/休眠策略误判。
- **借鉴来源**：`llj503/dArkOS-PokectAis` `pocketais-battery-shim`。
- **贴合 FluxOS 的轻量实现**：
  - 先做一次真机只读验证（拔线读取 `battery/status` 与 `battery/current_now`）；
  - 若存在误报，直接在 `sysinfo.rs` 与 `hwctrl.rs` 内置 15 行 Rust 滞回判定（`> +50 mA` = Charging，`< -20 mA` = Discharging），**不需要**引入 `dArkOS` 的后台 `mount --bind` shell 守护进程。
- **预估工作量**：极小（`FluxUI` 约 30 行 Rust + 单测）。
- **待拍板点**：合并后做一次拔线读值核验。

---

### 🟡 P1 · 核心体验跃迁（显著拉升“拾起即玩”与掌机质感）

#### P1-1. 多游戏快切器（Game Switcher · 轻量化卡片轮播）
- **痛点场景**：目前 FluxUI 仅支持挂起 **1 款**正在运行的游戏（`SuspendedSession`）。想同时在“宝可梦”和“恶魔城”间切换时，仍需退出再找游戏启动。
- **借鉴来源**：OnionOS（行业标杆）、NextUI、SpruceOS。
- **贴合 FluxOS 的轻量实现**：
  - **不做**多进程常驻后台吃光 2GB RAM；而是利用我们已有的 **`resume.state` + `240×180` PNG 缩略图 + `play_stats.toml`**，实现“单按键唤起的极速切换卡片栏”（如短按或双击 `HOME`）：
  - 横向展示最近 5–8 款游戏的实时截图卡片 + 平台色条 + 已玩时长，按 `A` 直接启动并自动加载对应 `.resume.state`（零等待直达画面）。
  - 可选附带 `X` 移出快切列表、`START` 正常重启不读档。
- **预估工作量**：中（`FluxUI` 新建 `ui/switcher.rs`，复用现有异步纹理与状态存档路径，约 450–600 行）。
- **待拍板点**：唤起快捷键方案（推荐：`HOME` 短按打开快切器 / 或在游戏外按 `Y` / `R2` 触发，避免与现有 `HOME` 键习惯冲突）。

#### P1-2. 游戏内暂停换盘（Multi-disc Swap · 接通 libretro Disk Control）
- **痛点场景**：PS1 / Saturn / Sega CD / PC Engine CD 玩到“请插入 Disc 2”时，FluxUI 当前只在**启动前**支持选 `.m3u` 盘符，游戏内 `RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE` 是空桩，玩家必须退出重进。
- **借鉴来源**：OnionOS / muOS / MinUI / ROCKNIX / Knulli。
- **贴合 FluxOS 的轻量实现**：
  - 在 `crates/flux-libretro/src/core.rs` 保存核心传入的 `RetroDiskControlCallback`（含 EXT 版），暴露 `disk_count()` / `disk_index()` / `swap_disk(idx)`；
  - 仅当当前核心支持多盘（`disk_count() > 1`）时，在 `ingame.rs` 暂停菜单动态显示 `光盘切换 (1/3) ›`（不污染单盘游戏菜单！）。
- **预估工作量**：中（`flux-libretro` ~150 行 unsafe 回调封装 + `ingame.rs` 子菜单 ~80 行 + Mock 核心单测）。
- **待拍板点**：无，标准 libretro 协议补全。

#### P1-3. 存档槽位安全增强：撤销上次存/读档（Undo）+ 自动递增槽位
- **痛点场景**：玩动作/RPG 时手滑把“残血存档”覆盖了“满血槽位”，或不小心点错“读档”丢失半小时进度，是掌机头号血压时刻。
- **借鉴来源**：RetroArch / CrossMix / ROCKNIX（Undo Save/Load State）。
- **贴合 FluxOS 的轻量实现**：
  - 仅保留内存或 `/tmp`/`.undo` **各 1 份备份**：执行 `save_state` 前把原槽位文件原子重命名为 `<stem>.state<N>.undo`；执行 `load_state` 前把当前运行帧 `serialize()` 暂存到内存 `undo_load_buf`（上限 32 MiB 防爆内存）。
  - 在暂停菜单 `即时存档相册` 底部提供 `↩ 撤销上次存/读档` 按钮 + Toast 提示；同时支持开关「自动递增槽位」（0→9 循环，不反复覆盖同一个槽位）。
- **预估工作量**：小（`ingame.rs` ~120 行 + 单测）。
- **待拍板点**：自动递增槽位是否默认开启（建议默认**关闭**，保持当前槽位直觉）。

#### P1-4. 掌机端摇杆死区与校准测试工具
- **痛点场景**：目前 FluxUI 的 `按键与操控` 已内置霍尔扳机测试，但**缺少双摇杆居中偏移、最大量程与软件死区配置**；老化的 ALPS/霍尔摇杆容易微漂导致菜单/角色自动移动。
- **借鉴来源**：muOS / ROCKNIX / Knulli / CrossMix。
- **贴合 FluxOS 的轻量实现**：
  - 在现有 `TriggerTest` 旁边扩展（或合并为 **`摇杆与扳机校准`**）：实时绘制左右摇杆十字坐标圆环、原始 `abs` 值与 L2/R2 线性条，支持 `X` 键设当前中心偏移与死区档位（`0% / 5% / 10% / 15% / 20%`），写入 `user_prefs` 并在 `evdev.rs` 归一化前生效。
- **预估工作量**：小～中（`FluxUI` ~250 行 + `evdev.rs` 死区函数单测）。
- **待拍板点**：死区默认建议 `8%` 或 `10%`（或 `0%` 不干预，让用户按需开）。

#### P1-5. 耳机 / 蓝牙音频自动切换与独立记忆音量
- **痛点场景**：深夜戴耳机时音量调到 `35%`，第二天拔下耳机外放听不清；或者在宿舍插耳机前忘记先静音，社死瞬间。
- **借鉴来源**：muOS / ROCKNIX / Knulli。
- **贴合 FluxOS 的轻量实现**：
  - 在 `user_prefs` 中分别记录 `volume_speaker` 与 `volume_headphone`（及蓝牙音量，若蓝牙可用）；
  - 定期低频读取 `/dev/input` 耳机插拔事件或 ALSA jack 状态（Pocket AIS RK817），状态翻转时自动平滑切换目标输出并恢复对应记忆音量（首次插入耳机默认钳制 ≤ `40%` 防震耳）。
  - 同步在 `dArkOS` 经验基础上确认 `Headphone Switch` 与 `HP Output Gain=3` 外放路由不误关。
- **预估工作量**：中（需真机确认 Pocket AIS 耳机孔检测节点，约 150 行）。
- **待拍板点**：是否启用“首次插入耳机音量上限保护（如 40%）”。

#### P1-6. USB OTG 模式切换（充电与数据 ↔ OTG 主机模式）
- **痛点场景**：玩家有时想给 Pocket AIS 插有线手柄、USB 网卡或读卡器导游戏；但 `dArkOS` 证实 Pocket AIS 上需要主动把 `ff740000.usb2-phy/otg_mode` 切到 `otg` 才能供电并识别外设。
- **借鉴来源**：`llj503/dArkOS-PokectAis` `pocketais-usb-mode`。
- **贴合 FluxOS 的轻量实现**：
  - 在 `FluxOS` 新增轻量 `/usr/sbin/baseos-usb-role`（复用现有 `usb-gadget-adb` / `baseos-usb-storage` 互斥保护）；
  - 在 `FluxUI` 的 `硬件与系统` 与 Web `文件与维护` 增加 **USB 模式** 手动切换（`充电与 ADB` / `独占 UMS 读卡` / `OTG 外设主机`），**不做** `dArkOS` 那种每 8 秒探测的常驻后台脚本，保持极低待机功耗。
- **预估工作量**：小（`FluxOS` 脚本 40 行 + `FluxUI` UI 开关 ~80 行）。
- **待拍板点**：切到 `OTG` 后如何防止误失联 ADB（建议重启默认恢复 `充电与 ADB`）。

#### P1-7. 掌机端「手气不错 (Random)」+「筛选/排序」+「游玩时长看板」
- **痛点场景**：卡里有几百上千个 ROM，玩家经常“选游戏 10 分钟，玩游戏 2 分钟”；且 `play_stats.toml` 已经默默记录了每个游戏的游玩次数与总秒数，但掌机端**没有统一查看入口**。
- **借鉴来源**：OnionOS Activity Tracker、muOS、ES-DE Random Game。
- **贴合 FluxOS 的轻量实现**：
  - **随机选游**：在现有搜索弹窗顶部或平台内按组合键（或 `L2+R2` / 菜单项）提供「随机一款游戏」，立刻跳转到随机项（支持限定“当前平台”或“全库未玩过”）。
  - **排序/筛选**：列表视图增加轻量切换（`A-Z` / `最近游玩` / `游玩最久` / `仅未玩` / `仅收藏`）。
  - **游玩时长看板**：在 `硬件与系统 → 关于` 旁或 `最近` 页顶部新增极简 **游玩统计弹窗**（总时长、总启动次数、Top 10 游戏横向进度条，完全复刻 Atelier Unslop 排版，零额外数据采集）。
- **预估工作量**：中（`FluxUI` 全部复用现有 `PlayStatsStore`，约 300–400 行）。
- **待拍板点**：Random 按钮放进搜索页还是主列表快捷键。

---

### 🟢 P2 · 生态拓展与锦上添花（高上限，可按需排期）

#### P2-1. 接入 `malisx2` Vulkan 1.3 ICD → 解锁 PS2 (`armsx2-sdl`) & 3DS (`azahar`)
- **痛点场景**：目前 Pocket AIS 的 RK3562 + Mali-G52 上限停留在 DC/PSP/SS/N64，而 `dArkOS-PokectAis` 已真机验证 `bmdhacks/malisx2` v0.4.0 (`-mcpu=cortex-a53`) + `armsx2-sdl` (KMSDRM) 可跑 PS2，`azahar_libretro.so` 可跑 3DS。
- **借鉴来源**：`llj503/dArkOS-PokectAis`（`.github/workflows/build-malisx2.yml` / `build-armsx2.yml` / `build-azahar.yml`）。
- **贴合 FluxOS 的轻量实现**：
  - 与 `docs/TODO.md` P3「5.10 + `mali_kbase` Vulkan 1.3」直接合流：**优先在独立 CI workflow 评估构建 `libvulkan_malisx2.so` (`-mcpu=cortex-a53`)**，不破坏原厂 GLES blob；
  - 验证通过后以 **独立 `.fxp` / 可选扩展包** 形式分发，保持基础镜像小体积与秒启。
- **预估工作量**：大（独立交叉编译 CI + 真机兼容性验证 + 内存/散热调优）。
- **待拍板点**：先以 `malisx2` 替代/并行评估 `mali-panvk`，还是维持 `mali-panvk` 路线？

#### P2-2. 游戏内截图键 & 简易截图相册 + 竖屏 TATE 手动旋转
- **痛点场景**：玩家无法一键保存高光画面；竖屏街机（如怒首领蜂、雷电）若核心未主动报 `SET_ROTATION`，缺少手动旋转屏幕 90°/270° 选项。
- **借鉴来源**：muOS / ROCKNIX / Knulli。
- **贴合 FluxOS 的轻量实现**：
  - 截图：复用现有 `save_frame_thumbnail_png` PNG 编码器，热键触发保存原分辨率 PNG 到 `/mnt/sdcard/Screenshots/<platform>/<stem>_<ts>.png`，并在 `:8080` Web「文件与维护」或掌机简洁网格浏览。
  - TATE：在 `START` 快捷弹窗或游戏内显示面板增加 `画面旋转：自动 / 0° / 90° / 180° / 270°`（仅街机/竖屏支持平台显示）。
- **预估工作量**：小（合计 ~200 行）。
- **待拍板点**：截图默认热键绑定（避免占用现有高频热键）。

#### P2-3. Web 端一键配置与存档备份/恢复包（`.zip`）
- **痛点场景**：换新 TF 卡、重刷系统或大版本折腾前，用户需要手工去多个目录拷 `user.toml`、`play_stats.toml`、`Saves/`、主题与自定义按键映射。
- **借鉴来源**：muOS（Backup/Restore 工具）、ROCKNIX。
- **贴合 FluxOS 的轻量实现**：
  - 在 `:8080` Web「文件与维护 → 存储与时钟」新增 **「导出备份 (.zip)」** 与 **「恢复备份 (.zip)」**（复用 `flux-web` 已有 zip 安全解压与大小上限校验逻辑，排除大体积 ROM）。
  - 掌机界面保持干净，不放复杂备份 UI。
- **预估工作量**：小（`flux-web` ~200 行 + 安全单测）。
- **待拍板点**：备份默认是否包含 `savestates`（体积较大，建议设为可勾选，默认勾选配置 + 电池存档 `.srm`）。

#### P2-4. 掌机端隐藏/删除 ROM（防误删二次确认）+ 轻量自定义合集/标签
- **痛点场景**：整理整合包时发现废档/重复日版，想随手隐藏或删除，当前必须掏手机/电脑开 `:8080` Web。
- **借鉴来源**：OnionOS / muOS / ES-DE / CrossMix。
- **贴合 FluxOS 的轻量实现**：
  - 隐藏：在 `user_prefs` 或独立 `hidden_roms.toml` 维护隐藏清单（非破坏性，Web 端可随时恢复）；
  - 删除：在详情弹窗或菜单隐藏二级操作（需长按或二次确认，明确提示“删除 ROM 但保留存档”）；
  - 自定义合集：复用 Web 端合集导出/导入 JSON 格式，在掌机端作为平台 Tab 下的可选虚拟分组展示（如“午休 5 分钟”“RPG 必玩”）。
- **预估工作量**：中（`flux-core` + `flux-app` + `flux-web` 联动，约 350 行）。
- **待拍板点**：是否允许掌机端物理删除 ROM，还是仅支持“隐藏”并将物理删除留在 Web 端？

#### P2-5. FAT 启动分区 `authorized_keys` 自动导入 + PortMaster 手感对齐
- **痛点场景**：开发者重刷 TF 卡后首次 SSH 需重新配置密钥；PortMaster GUI 需确认是否遵循本机 `A` 确认 / `B` 返回 与系统音量跟随。
- **借鉴来源**：`llj503/dArkOS-PokectAis`。
- **贴合 FluxOS 的轻量实现**：
  - 首次启动脚本检测 `/boot/authorized_keys` 并原子追加到 Dropbear 信任列表后改名 `.installed`（严格不碰 eMMC）；
  - 复核 `baseos-launch-portmaster` 按键映射与 ALSA softvol。
- **预估工作量**：极小（Shell ~25 行）。
- **待拍板点**：无。

#### P2-6. 外置模拟器轻量 Wayland OSD 暂停菜单（借鉴 `vita3k-osd-wl.c`）
- **痛点场景**：直启 libretro 核心拥有极致的 7 项原生暂停菜单，但 `emmc_bridge` 下的 DraStic / PPSSPP / Flycast / YabaSanshiro 各自界面割裂，且无统一的音量/亮度/退出提示。
- **借鉴来源**：`llj503/dArkOS-PokectAis` `vita3k-osd-wl.c`（纯 C `wl_shm` Wayland overlay）。
- **贴合 FluxOS 的轻量实现**：
  - 仅在有明确需求时，评估为 `emmc_bridge` Wayland 会话提供一个极薄的 C 叠加层（显示时间/电量/亮度/音量条与统一退出键提示），**不**尝试接管模拟器内部存档菜单。
- **预估工作量**：中～大（需 Wayland 协议与焦点抢占实机联调）。
- **待拍板点**：是否值得投入维护，还是保持外置模拟器原生菜单即可？

---

## 五、明确不做的功能（Anti-Goals / 刻意克制清单）

以下功能在 Knulli / ROCKNIX / ES-DE / OnionOS / dArkOS 中很常见，但**违背 FluxOS + FluxUI 的设计哲学或 `docs/TODO.md` 边界**，建议明确拒绝引入：

| 拒绝项 | 其他系统常见做法 | 拒绝原因 |
| --- | --- | --- |
| **在线刮削器 (Scraper)** | 内置 ScreenScraper API 刮削封面/简介/视频 | `docs/TODO.md` 已明确 **Out of Scope**；重依赖网络账号、限流且违背“Web 导入整合包 / 本地即用”原则 |
| **成就系统 (RetroAchievements)** | 常驻联网校哈希、弹成就徽章 | `docs/TODO.md` 已明确 **Out of Scope**；增加网络状态机与核心耦合，违背离线安静游玩 |
| **Web 端浏览器游玩** | WASM / WebRTC 远程串流在浏览器打游戏 | `docs/TODO.md` 已明确 **Out of Scope**；无必要复杂度与带宽开销 |
| **物理合并 `FluxOS` + `FluxUI` 单仓** | Monorepo 塞一起 | `docs/TODO.md` 已明确 **Out of Scope**，保持双仓协同构建 |
| **重型前端 / 桌面运行时** | EmulationStation / Qt / Electron / 常驻 Webkit | 直接摧毁 `1239 ms` 冷启动与全场景 `60 FPS` 优势 |
| **systemd / NetworkManager / ConnMan** | 通用 Linux 发行版全套服务栈 | 拖慢启动至 10–18s，增加后台唤醒与 TF 卡写入风险 |
| **Syncthing 常驻后台进程** | 后台持续扫描文件系统与 P2P 同步 | 2GB RAM + 电池续航杀手，易制造 TF 脏卷；我们已有更轻的 **手动 WebDAV / LinkSave 多配置同步** |
| **后台每 8 秒轮询 USB 角色切换** | `dArkOS` `pocketais-usb-role-watch` 常驻探测 | 频繁触发 PHY 切换易耗电且可能抖动充电协议；优先采用手动切换 |
| **多款模拟器进程后台真挂起** | 同时保活 3–5 个游戏进程 | 2GB RAM 在运行 PSP/DC/SS/N64 时直接 OOM；用“截图卡片 + `.resume.state` 秒启”替代 |
| **强行在 Pocket AIS 2GB 上主打 PS Vita** | `Vita3K-Plus` 默认内置 | 实测 RSS `760–960 MiB` + 着色器编译掉帧至 `9–15 FPS`，体验未达 Atelier 成品标准；仅保留社区折腾可能性 |

---

## 六、待人工审阅与拍板事项汇总（可直接复制到 `docs/HANDOFF.md`）

- [ ] **低电量保护阈值（P0-1）**：确认警告弹窗阈值（建议 `10%`）与自动存盘安全关机阈值（建议 `4%` 或 `5%`）。
- [ ] **休眠超时自动关机（P0-2）**：确认默认超时时长（建议 `60` 分钟；插电 USB 时自动禁用）。
- [ ] **RK817 电池状态真机核验（P0-4）**：拔掉 USB-C 读一次 `battery/status` 与 `battery/current_now`，确认本机 `5.10` 内核是否存在 `dArkOS` 报告的假 `Charging` 现象；若有，则启用 Rust 滞回判定。
- [ ] **FAT32 Dirty Bit 清理（P0-3）**：确认同意在 `FluxOS` `build-image.sh` 中补齐主/备引导扇区 `0x41` 清零与校验。
- [ ] **多游戏快切器热键（P1-1）**：确定 Game Switcher 卡片栏的唤起按键（避免与 `HOME` / `BACK` / `START` 既有手势冲突）。
- [ ] **自动递增存档槽位默认值（P1-3）**：确认默认关闭还是开启（建议默认关闭，撤销存/读档默认开启）。
- [ ] **摇杆软件死区默认值（P1-4）**：确认死区默认 `0%`（按需调整）还是 `8%`（轻微防漂）。
- [ ] **耳机插入音量保护（P1-5）**：确认是否开启首次插耳机音量钳制（如 `40%`）及双输出独立记忆音量。
- [ ] **USB OTG 切换策略（P1-6）**：确认重启后是否默认回到 `充电与 ADB` 模式。
- [ ] **Random 随机游戏入口（P1-7）**：确定放在搜索弹窗顶部还是平台内快捷操作。
- [ ] **Vulkan 1.3 路线拍板（P2-1）**：P3 的 Vulkan 1.3 专项是否优先尝试 `dArkOS-PokectAis` 已验证的 **`bmdhacks/malisx2` (`-mcpu=cortex-a53`)**（可同时解锁 PS2 `armsx2-sdl` 与 3DS `azahar`）？
- [ ] **掌机端删除 ROM 权限（P2-4）**：仅允许掌机端「隐藏」（物理删除留在 Web 端），还是允许二次确认后物理删除？
- [ ] **Web 一键备份包默认内容（P2-3）**：是否默认仅备份配置 + `.srm` 电池存档（`savestates` 设为可选勾选）？
- [ ] **外置模拟器 Wayland OSD（P2-6）**：是否排期投入，还是保持 DraStic/PPSSPP/Flycast 原生菜单？
