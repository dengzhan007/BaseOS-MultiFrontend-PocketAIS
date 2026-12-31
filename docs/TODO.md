# Pocket AIS FluxOS & FluxUI 唯一待办清单 (`docs/TODO.md`)

> **硬性规定（Single Source of Truth）**：
> - **`dengzhan007/FluxOS/docs/TODO.md` 是 `FluxOS` 与 `FluxUI` 双仓唯一的待办清单**，所有待办的查看、新增、状态勾选与归档**只看且只改本文件**。
> - **禁止在 `dengzhan007/FluxUI/docs/BACKLOG.md` 或其它文档中另起/维护待办**（`FluxUI/docs/BACKLOG.md` 仅保留指向本文件的重定向声明，规则同 `docs/HANDOFF.md`）。
> - 所有更新待办的改动均需在 `dengzhan007/FluxOS` 仓库通过分支与 PR 合入 `main`。

- **校对基线**：2026-12-31 · RK3562 Linux `5.10.226` + `dengzhan007/FluxOS` `main @ 31fd16e1`（Run #581 已上机 slot **`A`** `committed`，3/3 验收 PASS，eMMC `0 0 0 0`）+ `dengzhan007/FluxUI` `main @ 7f255a34`（Run #816 已对齐 `/opt/fluxui/bin/fluxui`）
- **汇总报告与交接**：详见 [`docs/HANDOFF.md`](HANDOFF.md)（含第 9 节 Run #581 + Run #816 实机验收交接单）、[`docs/COMPLETION_REPORT_2026-12-31.md`](COMPLETION_REPORT_2026-12-31.md)、[`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md) 与 [`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md)。
- **战略原则**：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写；保持 **`FluxOS` + `FluxUI` 双仓协同构建**（不做物理合单仓），按 ROI 推进底层打磨与体验补全。
- **明确不做（Out of Scope）**：在线刮削器（Scraper）、成就系统（全局 / 单游戏 / RetroAchievements）、Web 端浏览器游玩、物理合并单仓。

---

## 🟡 已做但未验收（已合入 `main`，待人工或专项资源实机补测）

- [ ] **原厂 AISOS + AisRock 双系统 TF 卡共用脚本与遮罩自动 `.cfg` 真机复核（人工）**：`FluxOS` PR #206、PR #210 与 PR #214 的隔离全生命周期与遮罩 `.cfg` 自动生成干跑均已在 Run #581 通过自动化验收（零污染源目录、手工 `.cfg` 保留软链、eMMC `0 0 0 0`）；仍待人工在真机执行 `baseos-emmc-roms-hook install` 后切回 AisRock / AISOS 复核游戏识别与遮罩加载。
- [ ] **S3 深度休眠待机功耗实测（人工）**：拔掉 USB-C 实测 2h+ 或过夜待机掉电率，确认唤醒后 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态完整恢复。
- [ ] **3.5mm 耳机物理插拔 + 蓝牙实机听感（人工）**：`P1-5` 接口/节点与分输出音量配置已通过自动化检查，待人工实测物理插拔切换、首次 `<= 40%` 限幅体感与双通道音量记忆。
- [ ] **Ruffle Flash `HOME` 键实机退出核验（人工）**（Run #534 观察 3，Run #546 `evdev` 长按 `BACK` 亦未退出 `ruffle`）：待实机按物理键确认是否可退，不可退则补退出映射。
- [ ] **Atelier Unslop 掌机主题（PR #174）与 Level-2 设置 18px 标题主观视觉评估（人工）**：自动化性能与零重叠/零卡顿已通过，待人工目视评估。
- [ ] **`.fxp` 现代核心实机导入抽检（PR #172）& `.m3u` 多盘热换碟实盘测试（`P1-2`）**：`/api/fxp/installed`、`/api/cores` 与 `SET_DISK_CONTROL[_EXT]_INTERFACE` 已验证，因测试 TF 卡暂无 `.fxp` / `.m3u` 文件，待有资源时补测实盘加载/换碟。

---

## ⬜ 未做（待修代码 / 待开发 / 待拍板）

### P1 · 已知缺陷与核心体验
- [ ] **修复开机 SMB 竞态报 `eMMC smbd not found` 及 `lan_ip` 缓存为 `127.0.0.1`（Run #581 新发现）**：`FluxUI` 启动早期 `reconcile_smb` 调 `baseos-emmc-bridge mount` 竞态失败后无自动重试（`GET /api/system/services` 返回旧缓存错误，待开机后手动 `POST` 即可正常启动 `smbd 4.21.0`）；同时 `lan_ip` 缓存在 `127.0.0.1`（实际 `wlan0` 为 `192.168.10.110`）。需补 `baseos-emmc-bridge` 锁/就绪重试及 `lan_ip` 动态刷新。
- [ ] **系统界面偶发卡顿长期观察与根治（按需）**：`FluxUI` PR #179 已上机、PR #191 已异步化延迟初始化；Run #581 退出 `SFC` 时抓到 1 条 `FluxUI stall: 264ms (audio=220 prefs=0 perf=0 render=26 swap=16)`（音频切换阻塞，非渲染/壁纸路径），按需再异步化音频切换。
- [ ] **（可选）静音 `aic8800_bsp` BT 补丁加载期 5 条 `LOGDEBUG`**：`aic8800_fdrv` 已清零（`135 → 5`），仅剩 `aic8800_bsp` 5 条 BT 补丁解包日志。
- [ ] **Ruffle Flash 物理按键退出修复**（视上述实机补验结果决定是否需要改代码）。
- [ ] **评估替换老旧默认核心**：待 PR #172 现代核心 `.fxp` 实机验证后，决定是否替换默认核心（如 GBA `mgba` → `arq_gba`/`gpsp`、SFC `snes9x2010` → `snes9x` 等）。

### P3 · 中远期加分项
- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略。
- [ ] **切换 `boot_fit` 独立分区与可选 SPL Falcon Mode（系统调试定型后）**：`PARTLABEL=` 去硬编码已在 Run #454 实机验证；待底层定型后再切为 `uboot` / `boot(FIT)` / `rootfs` 独立分区并适配 Web OTA，评估联动 AISOS 方案 C 与 SPL Falcon Mode。
- [ ] **冷启动 U-Boot / 内核段极限深挖（可选）**：当前冷启 `1239–1245ms` / `3.25–3.28s`（Run #454 断电重开 `2.01–2.06s`）；若后续还需压榨，可排查偶发 `mmc1`/`mmcblk1p2` `+0.85s` 挂载抖动与 TF `p4` 脏卷标记。

---

## ✅ 已做且已实机验收（已完成归档）

### FluxOS Run #581 + FluxUI Run #816 合并实机验收批次（2026-12-31，3/3 PASS，eMMC `0 0 0 0`）
- [x] **T1 · OTA `B → A`、制品对齐与 `aic8800_fdrv` 静音核验**（`FluxOS` PR #213 `c65e5c2`，Run #581 slot `A` `committed`）：`/opt/fluxui/bin/fluxui` SHA-256 与 Run #816 一致（`0db67f0f...`）、`/data/fluxui-override/` 为空；`aicwf_dbg_level=1`、`aic8800_fdrv` 零 `AICWFDBG(LOGDEBUG)`（`dmesg` 从 `135` 降至 `5` 条 `aic8800_bsp` BT 补丁日志）；`wlan0` `192.168.10.110/24` `ping` 网关 `0%` 丢包。
- [x] **T2 · 动态壁纸全转场无缝衔接与热键诊断日志清理**（`FluxUI` PR #195 + PR #194 `7f255a34`，Run #816）：二次冷启 `total=1350ms` / `uptime_ui=2510ms` / `0.96s Linux to menu`，`DynamicBgShader` 在首帧淡入期间 `3ms (cache=hit)` 就绪且全程仅加载 `1` 次；实测 `GBC` 正常退出、`FBNEO`（`sfiii3`）`HOME` 挂起回 UI 与有效截图（`88,408 B`）、`SFC` 正常退出及 `sleep_timeout_secs=15` 软休眠唤醒均 PASS（零 `panic`/`fatal`/`GL error`）；`FluxUI hotkeys:` 临时诊断行清零（`0`），`FluxUI ingame: hotkeys` 单行汇总正常（`3`）。
- [x] **T3 · 原系统遮罩自动 `.cfg` 脚本隔离与干跑验证**（`FluxOS` PR #214 `31fd16e1`，Run #581）：`sh -n` 通过，隔离 `install` → `status` → `uninstall` 全生命周期通过（`autostart.sh` 完整还原）；干跑验证 `integer/gba/gba.png`、`fit/gb/gb.png`、`ps1/ps1.png` 自动生成合法 `.cfg` + 软链，`fit/sfc/custom.cfg` 保持软链未覆盖，源目录零污染，eMMC 全程 `0 0 0 0`（真机双系统实测仍留待人工）。

### FluxOS Run #573 + FluxUI Run #812 合并验收与 T3 根因定位批次（2026-12-31，4/4 PASS，eMMC `0 0 0 0`）
- [x] **T1 · 崩溃现场留存（`pstore` / `panic` sysctl）与 `aic8800_fdrv` 调试参数核验**（`FluxOS` PR #208 `62f14677`，Run #573 slot `B` `committed`）：`/sys/fs/pstore` 自动挂载，`/etc/init.d/dev` 转存逻辑就位，`kernel.panic_on_oops=1`、`kernel.panic_on_rcu_stall=1`、`kernel.panic=5` 全部生效；查明 `/sys/module/aic8800_fdrv/parameters/aicwf_dbg_level` 默认 `1039`（`0x40f`）可运行时静音。
- [x] **T2 · AISOS `RGBox` TF 卡兼容挂钩隔离验证**（`FluxOS` PR #210 `2ea1e101`，Run #573）：`baseos-emmc-roms-hook` 语法与 `/storage/roms` `size=64M` + `/tmp/.roms_exist` 隔离全生命周期（`install` → `status` → `uninstall`）通过，eMMC 全程 `0 0 0 0`（真机双系统实测留待人工）。
- [x] **T3 · `P2-2` 方向键热键不触发根因定位与结案（非 FluxUI Bug）**（`FluxUI` PR #193 `8a02620a` + `FluxOS` PR #212 `1b6e1ea0`）：原始 `event4` 抓包证实内核 `rk3562-joystick`（16 ms GPIO 轮询）在 `0–8.6 ms` 内将软件向 `/dev/input/event4` 注入的 `BTN_DPAD_DOWN`/`LEFT`/`RIGHT` 重置回 `0`；持续维持 `BTN_DPAD_DOWN=1` 时 FluxUI `5/5` 稳定触发 `cmds=[Screenshot]` 并写出有效 PNG（`384×224`、`88,381 B`）。后续自动化测试改用 `/dev/uinput`，临时诊断日志已清理。
- [x] **T4 · `sleep_timeout_secs = 180` 静置入睡与 `FluxUI idle: timer reset` 诊断验证**（`FluxUI` PR #192 `9af449e6`，Run #812）：实测 `186 s` 准时进入 soft sleep（背光 `0`、ADB 在线），空闲窗口 `0` 次计时器重置，308–318s 延迟未复现。

### FluxOS Run #565 + FluxUI Run #808 合并实机验收与 AISOS 取证批次（2026-12-31，5/6 PASS，eMMC `0 0 0 0`）
- [x] **T1 · OTA `B → A`、`baseos-ledd.sock` `0660`、`build-tools.sh` SHA-256 与 `baseos-emmc-roms-hook` 异步隔离验证**（`FluxOS` PR #205 `28d760c5` + PR #206 `b2699504`，Run #565 slot `A` `committed`）：`baseos-led.sock` 实测 `srw-rw----`（`660`）；`baseos-emmc-roms-hook` 隔离目录 `install` → 幂等二次 `install` → `status` → `uninstall` 全生命周期通过，eMMC 全程 `0 0 0 0`。
- [x] **T2 · 开机动态壁纸即刻呈现 + 后台延迟初始化防卡顿**（`FluxUI` PR #191 `e780438d`，Run #808）：二次冷启 `boot-first-frame = 3.45s` / `boot_timing = 1289ms`，`DynamicBgShader`（`3ms`）与 `OverlayShader`（`1ms`）在淡入前即命中缓存并就绪，零启动卡顿与零报错。
- [x] **T4 & T5 · Web UI `GET /` 零 400/404 噪声、路径穿越 `403`、GLES2 `GL_UNPACK_ALIGNMENT=4` 与 `packaging/baseos/` 退役**（`FluxUI` PR #190 `b54c2b44`，Run #808）：`/favicon.ico` `200 OK`，`?optional=1` 静音探活 `200/204`，`../../etc` 严格 `403`；无头 Chromium `FAILED_4XX_5XX: 0`、`CONSOLE_ERRORS: 0`；制品包已移除 `launch.sh`。
- [x] **T6 · AISOS（`RGBox`）“找不到 TF 卡”只读取证**（`FluxOS` PR #209 `1f93bbbb`，eMMC `0 0 0 0`）：反汇编 `/usr/bin/RGBox` 确认 `is_sd_card_exist()` 检查 `/tmp/.roms_exist` 或 `df '/storage/roms' > 8 MB`，直接定位到旧脚本 `tmpfs size=4M` 触发门槛。

### FluxUI PR #189（Run #804）定向实机复验批次（2026-12-31，4/4 PASS，eMMC `0 0 0 0`）
- [x] **Hotkey Studio 掌机双视图 WebP 花屏/乱色块修复**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：替换为校验通过的 `crates/flux-web/src/assets/pocket_ais_dual.b64`（`9524` base64 字符 / `7142 B` / `680×506`），无头 Chromium 实测渲染清晰无 VP8 宏块噪点，`18/18` 热区正常，Console 零报错。
- [x] **`POST /api/prefs/hotkeys/capture` 工作线程非阻塞与并发互斥**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：`2000ms` 录入窗口内连续 3 次 `GET /api/status` 耗时 `39.2 / 30.6 / 28.3 ms`（均 `< 50ms`）；并发第 2 次 `capture` `3.2 ms` 内返回 `status:"busy"`；超时后 RAII 守卫正常释放。
- [x] **满电连接 USB 禁入 S3 深度休眠回归修复**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：`is_external_power_or_charging_in()` 与充电图标滞回解耦；实机 `usb/online=1`、`Full/100%`、`current_now` 低至 `-79000 / -24000 µA` 静置 `111.09s`（`sleep_timeout_secs=60`）仅走软休眠，ADB 零断连、`dmesg` 零 `PM: suspend entry (deep)`。
- [x] **`#usb-mode-card` 降级提示路径校正**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：`GET /` 已更新为 `/usr/sbin/baseos-usb-role`（1 次），旧路径 `/usr/share/baseos/usb-mode.sh` 清零。

### Run #552 + FluxUI #802 合并端到端验收批次（2026-12-31，eMMC `0 0 0 0`）
- [x] **`P0-3` `power-quiesce.sh` 动态读取 FAT32 `BPB_BkBootSec`（`0x32`）**（`FluxOS` PR #199 `067afc72`，Run #552 slot `B` `committed`）：实机 TF 只读 `mmcblk1p1=6` / `mmcblk1p4=3`，隔离镜像 `real.img`（`BkBootSec=3`）、`bk6`、`bk3`/`bk9`（`sentinel_sec6=0x5a` 未误动）与 `bk0`（回退 `6`）全数 PASS。
- [x] **游戏内热键免重启热重载 + 概览页截图项 + Web USB-C 模式卡片**（`FluxUI` PR #187 `2be20600`）：`Snes9x 2010` 运行态 `PUT /api/prefs` 实测 `seq=9/10` 热重载且 PID `921` 未变；概览 14 行含 `游戏内截图`；Web `#usb-mode-card` 与 `/api/system/usb-mode`（`mode:"adb", supported:true`、非法 `POST` 返回 `400`）PASS。
- [x] **Web 热键工作室 & `POST /api/prefs/hotkeys/capture` 实机 `evdev` 录入**（`FluxUI` PR #188 `8ee718e8`，Run #802）：双视图 WebP 合图、`18/18` `data-btn` 热区、动态 `#hks-screen-hud` 悬停刷新、编辑器 `long_press`/`double_tap` 滑块、冲突一键互换/覆盖提示均浏览器 0 JS error 通过；`600ms` 自动超时返回 `status:"timeout"`；人工补测成功捕获 `SELECT + L2` 霍尔扳机组合键（`ok:true, suggested_kind:"modifier_combo"`）。（后续非阻塞并发与 WebP 修复已在 PR #189 / Run #804 闭环。）
### Run #546 自动化验收批次（2026-12-31，eMMC 全程 `0 0 0 0`）
- [x] **Run #546 整机 OTA (`B → A`) 与二次冷启 / 60 FPS 回归**（`FluxOS` `4d70575b` + `FluxUI` `c592afc5`）：slot `A` `committed`，eMMC 6 个检查点严格 `0 0 0 0`，二次冷启 `1261ms` / `3.00s`，着色器缓存全命中（`ui_shader=6ms`、`DynamicBgShader=13ms`、`OverlayShader=6ms`）；`waves` 199 稳态窗待机均 `59.89 FPS`、活跃均 `59.45 FPS`（零 `panic`/`error`/`stall:`）。
- [x] **高价值功能补全 P0（4/4 自动化通过）**（`FluxUI` PR #182 + `FluxOS` PR #194）：`P0-1` 低电保护逻辑就位；`P0-2` `sleep_to_poweroff_mins` 持久化与 `/sys/class/rtc/rtc0/wakealarm` 读写清零 PASS；`P0-3` FAT32 Dirty Bit 清理脚本与 `mmcblk1p1` `0x00` 核验 PASS；`P0-4` 15s RK817 `current_now` 采样零抖动 PASS。
- [x] **高价值功能补全 P1（7/7 自动化通过）**（`FluxUI` PR #183–#185 + `FluxOS` PR #195）：`P1-1` `R2` 游戏快切器秒续 `FCEUmm` PASS；`P1-2` 多盘换碟接口源码接线验证 PASS（无实盘 `.m3u`）；`P1-3` 双次快存生成 `.state0.undo`/`.state0.png.undo` 与 `auto_increment_save_slot=false` PASS；`P1-4` `stick_deadzone_pct=8` 读写与校准 UI PASS；`P1-5` RK817 音频节点与分输出音量字段 PASS；`P1-6` `baseos-usb-role` 只读与 `/api/system/usb-mode` `200`/`400` PASS；`P1-7` `START` 快捷菜单排序/筛选交互 PASS。
- [x] **高价值功能补全 P2（`P2-3` / `P2-5` 自动化通过）**（`FluxOS` PR #194 + `FluxUI` PR #186）：`P2-3` Web `:8080` `.zip` 导出（`include_states=0/1` `testzip()=None`）、路径穿越 `400` 拦截与恢复 `200` 热重载 PASS；`P2-5` `/etc/init.d/dev` TF FAT `authorized_keys` 导入 Dropbear（`0600`）与 `baseos-launch-portmaster` 音量/手柄对齐 PASS。
- [x] **PR #180 / PR #179 / PR #173 / PR #172 自动化核验**：Web `:8080` 回退原配色无暖色残留、**24/24 GET API `200 OK`**；`fluxui-sysinfo` 线程与 `(59.7/60.1 Hz)` 文案就位、零 `FluxUI stall:`；ES-DE `/api/esde/{preview,import}` 参数校验 `400`；`/api/fxp/installed` & `/api/cores` `200 OK`。
- [x] **核对独立 `fluxui-cover` 线程命名**（Run #534 观察 1 结案）：已确认 `crates/flux-app/src/ui/state.rs:4596` 按需懒启动 `fluxui-cover`（仅在需要解码封面图像时创建）。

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
