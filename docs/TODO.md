# Pocket AIS FluxOS 高 ROI 待办清单

基线：RK3562 Linux `5.10.226` + `dengzhan007/FluxOS`（已合并至 PR #105 / `2ab0baf1`，当前稳态冷启 `1.94–2.05s`，`/run/boot-first-frame ~2.70s`）+ `dengzhan007/FluxUI`（已合并至 PR #121 / `bf5d9c71`）。

战略原则：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写，按 ROI 推进底层打磨与体验补全。

## 下一轮真机待复核（已合入 `main`）

- [ ] **FluxUI PR #121 冷启动 Bootlogo 提前交接与平滑淡入**：实机目视复核 `SdlVideo::open_with_post_dlopen_hook_and_handoff`（GLES 初始化后立即翻页）是否消除 Run #335 的 `1 帧黑屏 → 1 帧 bootlogo` 闪烁，以及 `200ms`（Fast）/ `320ms`（Full）`smoothstep` 淡入主界面观感与 Web UI `FluxOS/Saves` 默认回退值。

## P1 · 底层硬件与冷启动专项

- [ ] **S3 深度休眠待机功耗实测**：拔掉 USB-C 实测 2h+ 或过夜待机掉电率，确认唤醒后 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态完整恢复。
- [ ] **冷启动进一步压榨（目标总冷启 `< 1.5s`）**：当前稳态 `1.94–2.05s`（已完成 U-Boot 50MHz/SDR104、GPT 缓存、LZ4 bootm、跳过 U-Boot logo、异步 DRM 与快速摇杆探测）；待排查 U-Boot 残余延迟、评估可选 eMMC SPL Falcon Mode（脚手架已就绪），并复核 `initcall_blacklist` 与 `rcupdate.rcu_expedited=1` 对 Linux 段的压缩效果。

## P1 · 摇杆灯效与视觉打磨

- [ ] **摇杆灯与主题色匹配校色**：针对 Pocket AIS 实体 RGB 摇杆灯珠的显色偏差（色温/通道增益/亮度）进行实机校色，使各主题色对应的摇杆灯观感与屏幕 UI 主题色调一致。
- [ ] **默认开机时呼吸灯频率调整**：调整系统默认开机阶段的摇杆呼吸灯频率，优化冷启动等待过程的灯光节奏观感。
- [ ] **呼吸灯节奏与切平台换色时机优化**：优化呼吸灯整体节奏；切换平台时不在亮灯中途突兀变色，而是按当前呼吸周期等到熄灭后的下一次点亮（波谷）再切换为新平台颜色；连续快速切换平台时，以实际点亮瞬间所处的平台颜色为准。
- [ ] **用 unslop 重构界面**：使用 unslop 对 FluxUI 界面进行重构与视觉打磨。
- [ ] **局内存档哈希保护（防旧自动即时存档覆盖新进度）**：退出游戏生成自动 `.state` 时，在旁路元数据记录当前局内存档（`.srm`/`.sav`/`.mcr`）的文件大小与 CRC32/xxHash；下次自动恢复 `.state` 前先比大小、再比哈希，若已变更（如 LinkSave 同步或拷卡更新）则跳过自动读旧 `.state`，完全不依赖设备时钟 `mtime`。

## P2 · RK3562 实时刷新率控制（50 Hz PAL / 59.73 Hz GBA / 60.10 Hz NTSC）

参考 `pvaibhav/BaseOS` v1.7.1 `docs/14-panel-refresh-rate.md`，基于前期实机探测（`FluxUI/docs/rk3562_vrr_report.txt`：`pll_vpll` `610 MHz` 独占供给 `dclk_vop` `61 MHz`，4-lane MIPI-DSI `408 × 4 Mbps`，出厂 `1024×768` `HT=1274 / VT=800 / VFP=16`，实测标称 **`59.85 Hz`**）：

- [ ] 查阅 5.10.226 内核 `vop2` / `dw-mipi-dsi-rockchip` 驱动，评估 **VOP2 VBlank 拉长 VFP（如 `VT=800 → 958` 达 `49.98 Hz`，零 PLL 重锁）** 与 **DRM 多模式表（50 / 59.73 / 60.00 / 60.10 Hz）** 两种实现路径
- [ ] 复用标准化 `/sys/kernel/baseos_panel/` 毫赫兹（`mHz`）sysfs ABI：`refresh_mhz`、`stock_mhz`、`safe_min_mhz`、`safe_max_mhz`、`allow_unsafe`、`revert_ms`、`reset`、`info`
- [ ] 实现内核态 **`revert_ms` 死人自动回退定时器（默认 7s）**，并在 `PM_SUSPEND_PREPARE` 及前端退出时自动还原出厂 `59.85 Hz` 时序
- [ ] 配套 `baseos-refresh` CLI 与交互式二分极限校准工具 `baseos-refresh-calibrate`，实机验证 4.5" 1024×768 屏在 50 Hz（PAL）、59.727 Hz（GB/GBA）、60.098 Hz（FC/SFC）及高刷上限下的画面稳定性（无水波纹/失步）

## P3 · 中远期加分项

- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，并沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略

## 已完成归档

- [x] **P0 · Bootlogo 与独占 USB 大容量存储模式**（Run #335 验收 PASS）：极简纯色 `FluxOS` `logo.bmp`（Linux 早期 `fb0` 与 TF `p4` 挂载并行绘制，不损失 U-Boot 极速冷启）、`usb_storage.bmp`、ConfigFS `product=FluxOS`、`HOME` 键/热插拔 UMS 与安全退出重启。
- [x] **P1 · 霍尔线性扳机（Hall L2/R2）实机探测与 UI 闭环**（Run #330 验收 PASS，FluxOS PR #101 + FluxUI PR #119）：支持实时轴值测试与「转数字扳机」开关（`trigger_digital`）。
- [x] **单一系统架构与品牌统一**（FluxOS PR #97 / #101 / #103 / #105 + FluxUI PR #119 / #120 / #121）：剔除多前端启动链，仓库正式更名为 `FluxOS` + `FluxUI`，统一品牌文案与 README。
- [x] **FluxUI / 模拟器 / FluxWeb 关联项（已全部落地 `FluxUI` `main`）**：
  - 分平台进/出游戏转场动画（`LaunchTransitionStyle::Crt` / `HandheldLcd` 及 `launch_fx.rs` 按介质启动动画）
  - 分平台 BGM 与按键音效（M10）、摇杆灯呼吸频率档位说明与设置（`~1.3s` / `~2.5s` / `~4.3s` / `~5.7s`）
  - SS（独立 Wayland `/usr/bin/yabasanshiro` + `rk3562-joystick` 映射 + libretro 备选）、直启核心（`pce`/`pcecd`、`cps1`/`cps2`/`neogeo`、`mame`）与高效率核心（`gba`、`sfc`、`md`/`segacd`、`n64`、`ps1`、`gb`/`gbc`）
  - 媒体资源规范（`FluxUI/docs/MEDIA_SPEC.md`）与 Web 端天马 G（`metadata.pegasus.txt`）整合包预演/一键导入（`/api/pegasus/preview` & `/api/pegasus/import`）
