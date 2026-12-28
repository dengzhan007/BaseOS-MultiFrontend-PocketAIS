# Pocket AIS FluxOS 高 ROI 待办清单

基线：RK3562 Linux `5.10.226` + `dengzhan007/FluxOS`（已合并至 PR #145 / `ddba9ea2`）+ `dengzhan007/FluxUI`（已合并至 PR #138 / `977ab47b`）。

战略原则：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写，按 ROI 推进底层打磨与体验补全。

## 下一轮真机待复核（已合入 `main`）

- [ ] **FluxUI PR #135 局内存档哈希保护**：真机更新某款游戏的 `.srm` 后重启游戏，确认跳过旧 `.resume.state` 并弹出 3 秒 Toast「检测到局内存档已更新，已跳过旧自动存档」。
- [ ] **Wave 4 固件固化与 override 清理**：OTA 刷入 `FluxOS` Run #428（内置 `FluxUI main @ 977ab47b`）后删除 `/data/fluxui-override/fluxui`，核验 eMMC 写计数 `0/0/0/0`，并实机目视复核 `160ms` crossfade 过渡无黑闪。
- [ ] **P2 · `baseos_panel` 实时刷新率单次锁频复核**：PR #135（`0004` 单次 VPLL 锁频）与 PR #137（`safe_min_mhz` 收紧至 `55000 mHz`）已合入 `main`，待实机复核 59.727 Hz（GBA）/ 60.098 Hz（NTSC）切换无画面偏移与水波纹。
- [ ] **`rk817` 电量 `dsoc`/`rsoc` 自动对齐**：PR #135 已合入更新后的 `0010` 补丁，待真机冷启确认 `dsoc` 与健康库仑计 `rsoc`（偏差 ≥ 25%）自动一次性对齐。

## P1 · 底层硬件与冷启动专项

- [ ] **S3 深度休眠待机功耗实测**：拔掉 USB-C 实测 2h+ 或过夜待机掉电率，确认唤醒后 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态完整恢复。

## P1 · 摇杆灯效与视觉打磨

- [ ] **呼吸灯节奏与切平台波谷换色**：优化呼吸灯整体节奏；切换平台时不在亮灯中途突兀变色，而是按当前呼吸周期等到熄灭后的下一次点亮（波谷）再切换为新平台颜色；连续快速切换平台时，以实际点亮瞬间所处的平台颜色为准。
- [ ] **默认开机时呼吸灯频率调整**：调整系统默认开机阶段的摇杆呼吸灯频率，优化冷启动等待过程的灯光节奏观感。
- [ ] **摇杆灯与主题色匹配校色**：针对 Pocket AIS 实体 RGB 摇杆灯珠的显色偏差（色温/通道增益/亮度）进行实机校色，使各主题色对应的摇杆灯观感与屏幕 UI 主题色调一致。
- [ ] **用 unslop 重构界面**：使用 unslop 对 FluxUI 界面进行重构与视觉打磨。

## P2 · RK3562 实时刷新率控制（稳定性收尾）

框架已完成（`/sys/kernel/baseos_panel/` `mHz` ABI、内核 `7s` 死人自动回退定时器、`baseos-refresh` / `baseos-refresh-calibrate`、`FluxUI` PR #123 `hwctrl.rs` 联动）。剩余项：

- [ ] **真机验证切刷新率稳定性**：PR #135 已在 `0004` 补丁改为单次直传目标 `dclk_hz`（消除双重 PLL 重锁），PR #137 已将 `safe_min_mhz` 收紧至 `55000 mHz`；待真机验证 59.727 / 60.098 Hz 稳定性（无偏移、无水波纹/失步）。

## P3 · 中远期加分项

- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，并沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略。
- [ ] **冷启动 U-Boot / 内核段极限深挖（可选）**：Wave 1–4 已将 FluxUI 压至 `1334–1338ms`（逼近 KMSDRM + 完整动画下限）；若后续还需压榨 U-Boot/内核段，可跟进 U-Boot `0010` 透传 `rcupdate.rcu_expedited=1 mitigations=off`、排查偶发 `mmc1`/`mmcblk1p2` `+0.85s` 挂载抖动与 TF `p4` 脏卷标记，以及评估可选 eMMC SPL Falcon Mode。

## 已完成归档

- [x] **P1 · 冷启动优化专项（Wave 1–4 实机收官）**（`FluxOS` PR #141 / #144 / #145 + `FluxUI` PR #136 / #137 / #138，eMMC 写计数全程 `0/0/0/0`）：通过 LZ4-HC `usr-lib.sqfs` + 冷启排序与 24 MiB 预读、handoff `fb0` 预上传（`upload_ms` `291ms → 2ms`）、`160ms` crossfade、`state_thread` 提前并行与 `scanner.rs` 单遍目录/封面索引，将 `FluxUI total` 由 `2016ms` 压至 **`1334–1338ms`（`-33.8%`）**，常态 `uptime_ui` 由 `3120ms` 降至 **`2520ms`**（通电→UI 约 `3.57s`），`state` 主线程等待降至 **`2ms`**（详见 `docs/HANDOFF.md`）。
- [x] **P2 · `baseos_panel` 单次 VPLL 锁频与 `safe_min_mhz=55000` 保护 & `rk817` `dsoc` 自动对齐代码落地**（`FluxOS` PR #135 / #137，已合入 `main`，待真机复核）。
- [x] **P1 · 局内存档哈希保护**（`FluxUI` PR #135 / `48e06bf3`，CI Run #636 PASS）：零新增依赖内置 IEEE 802.3 CRC32（64 KiB 分块流式计算），旁路 `.guard.json` 先比文件数/路径/字节大小再比 CRC32，完全不依赖 `mtime`；修复退出路径先刷 SRAM 再写 `.resume.state` 与 `.guard.json`，覆盖直驱预热/非预热与 RetroArch 回退路径。
- [x] **电源灯 `led-3562` 绑定 `battery`**（`FluxOS` PR #133 补丁 `0011`，Run #407 首启与冷启均绿灯常亮 PASS）。
- [x] **冷启动 Bootlogo 交接与平滑淡入**（`FluxUI` PR #121 / #131–#134 + `FluxOS` PR #123 / #125 / #127，Run #401 真机 `FLUX_DRM_HANDOFF_MODE=skip1` `3/3 PASS`）。
- [x] **P2 · `baseos_panel` 实时刷新率基础框架与工具链**（`FluxOS` 补丁 `0004` + `overlay/usr/sbin/baseos-refresh` & `baseos-refresh-calibrate` + `FluxUI` PR #123 `hwctrl.rs` 联动）。
- [x] **P0 · Bootlogo 与独占 USB 大容量存储模式**（Run #335 验收 PASS）：极简纯色 `FluxOS` `logo.bmp`（Linux 早期 `fb0` 与 TF `p4` 挂载并行绘制，不损失 U-Boot 极速冷启）、`usb_storage.bmp`、ConfigFS `product=FluxOS`、`HOME` 键/热插拔 UMS 与安全退出重启。
- [x] **P1 · 霍尔线性扳机（Hall L2/R2）实机探测与 UI 闭环**（Run #330 验收 PASS，FluxOS PR #101 + FluxUI PR #119）：支持实时轴值测试与「转数字扳机」开关（`trigger_digital`）。
- [x] **单一系统架构与品牌统一**（FluxOS PR #97 / #101 / #103 / #105 + FluxUI PR #119 / #120 / #121）：剔除多前端启动链，仓库正式更名为 `FluxOS` + `FluxUI`，统一品牌文案与 README。
- [x] **FluxUI / 模拟器 / FluxWeb 关联项（已全部落地 `FluxUI` `main`）**：
  - 分平台进/出游戏转场动画（`LaunchTransitionStyle::Crt` / `HandheldLcd` 及 `launch_fx.rs` 按介质启动动画）
  - 分平台 BGM 与按键音效（M10）、摇杆灯呼吸频率档位说明与设置（`~1.3s` / `~2.5s` / `~4.3s` / `~5.7s`）
  - SS（独立 Wayland `/usr/bin/yabasanshiro` + `rk3562-joystick` 映射 + libretro 备选）、直启核心（`pce`/`pcecd`、`cps1`/`cps2`/`neogeo`、`mame`）与高效率核心（`gba`、`sfc`、`md`/`segacd`、`n64`、`ps1`、`gb`/`gbc`）
  - 媒体资源规范（`FluxUI/docs/MEDIA_SPEC.md`）与 Web 端天马 G（`metadata.pegasus.txt`）整合包预演/一键导入（`/api/pegasus/preview` & `/api/pegasus/import`）
