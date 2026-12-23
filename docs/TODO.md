# Pocket AIS BaseOS 高 ROI 待办清单

基线：RK3562 Linux `5.10.226` + `BaseOS-MultiFrontend-PocketAIS`（已合并至 PR #29，当前稳态冷启 `2.09–2.19s` = `U-Boot 1.22s` + `Linux → FluxUI 0.89–0.90s`，`rcS` 仅 `81ms`）+ `FluxUI`（已合并至 PR #66）。

战略原则：留在稳定成熟的 `5.10.226` BaseOS 与 eMMC 只读桥接路线，不做全量 6.12 重写，按 ROI 推进底层打磨与体验补全。

## P0 · Bootlogo 与独占 USB 大容量存储模式（进行中）

- [x] `tools/gen_bootlogo.py`：生成 FluxUI Editorial Dark 风格的 `logo.bmp`（`520×220` 24-bit）与 `usb_storage.bmp`（`560×340` 24-bit）
- [x] `uboot/patches/0004-pocket-ais-fast-charge-detect.patch`：放行 `p1 (BASEOS_BOOT)` 的 `logo.bmp` / `logo_kernel.bmp` 读取
- [x] `src/fbsplash.c` + `overlay/usr/bin/baseos-splash`：支持 `--bmp <path>` 居中渲染 24/32-bit BMP，再由底部状态胶囊叠加提示
- [x] `overlay/usr/sbin/baseos-usb-storage`：补充 DWC3 UDC 异步探测等待循环（最多 5s）、绑定 fail-closed 校验与安全停止顺序
- [x] `docs/02-bootlogo-and-usb-storage.md`：沉淀用户自定义 `bootlogo` 格式要求与 UMS 使用规范
- [ ] 真机验收：开机 `logo.bmp` 显示效果与冷启动耗时对照（有/无 `logo.bmp`）
- [ ] 真机验收：单 USB-C 下 `HOME` 键冷启直进 UMS、开机后 `HOME`+热插拔自动重启进 UMS、Windows/macOS 盘符读写、以及拔线 / 长按 `BACK` 2s 退出重启

## P1 · 底层硬件与冷启动专项

- [ ] **霍尔线性扳机（Hall L2/R2）实机探测**：采样 `L2`/`R2` 模拟轴范围、中心值、死区与抖动，确认在模拟器（如 DC/N64/PS1 竞速油门）与 FluxUI 中的用途（含“转数字扳机”开关评估）
- [ ] **BaseOS 开机提速专项（目标总冷启 `< 1.5s`）**：重点压榨 U-Boot `1.22s`（排查残余延迟、评估可选 eMMC SPL Falcon Mode），并复核 `initcall_blacklist` 与 `rcupdate.rcu_expedited=1` 对 Linux `0.89s` 段的进一步压缩
- [ ] **S3 深度休眠待机功耗实测**：拔掉 USB-C 实测 2h+ 或过夜待机掉电率，确认唤醒后 Wi-Fi（`aic8800_fdrv`）、音频（RK817）、UART1 摇杆灯与手柄状态完整恢复

## P2 · RK3562 实时刷新率控制（50 Hz PAL / 59.73 Hz GBA / 60.10 Hz NTSC）

参考 `pvaibhav/BaseOS` v1.7.1 `docs/14-panel-refresh-rate.md`，基于前期实机探测（`FluxUI/docs/rk3562_vrr_report.txt`：`pll_vpll` `610 MHz` 独占供给 `dclk_vop` `61 MHz`，4-lane MIPI-DSI `408 × 4 Mbps`，出厂 `1024×768` `HT=1274 / VT=800 / VFP=16`，实测标称 **`59.85 Hz`**）：

- [ ] 查阅 5.10.226 内核 `vop2` / `dw-mipi-dsi-rockchip` 驱动，评估 **VOP2 VBlank 拉长 VFP（如 `VT=800 → 958` 达 `49.98 Hz`，零 PLL 重锁）** 与 **DRM 多模式表（50 / 59.73 / 60.00 / 60.10 Hz）** 两种实现路径
- [ ] 复用标准化 `/sys/kernel/baseos_panel/` 毫赫兹（`mHz`）sysfs ABI：`refresh_mhz`、`stock_mhz`、`safe_min_mhz`、`safe_max_mhz`、`allow_unsafe`、`revert_ms`、`reset`、`info`
- [ ] 实现内核态 **`revert_ms` 死人自动回退定时器（默认 7s）**，并在 `PM_SUSPEND_PREPARE` 及前端退出时自动还原出厂 `59.85 Hz` 时序
- [ ] 配套 `baseos-refresh` CLI 与交互式二分极限校准工具 `baseos-refresh-calibrate`，实机验证 4.5" 1024×768 屏在 50 Hz（PAL）、59.727 Hz（GB/GBA）、60.098 Hz（FC/SFC）及高刷上限下的画面稳定性（无水波纹/失步）

## P3 · 中远期加分项

- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，并沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略

## 关联 FluxUI / 模拟器 / FluxWeb 待办（跨仓索引）

- **FluxUI 前端**：分平台进/出游戏动画（家用机 CRT 开关机、掌机背光过渡）；分平台 BGM 与按键音效；摇杆灯呼吸频率档位说明/设置
- **模拟器与核心**：排查修复 SS（`yabasanshiro` / libretro）无法启动；补齐直启核心（`pce`/`pcecd`、`cps1`/`cps2`/`neogeo`、`mame`）与高效率核心（`gba`、`sfc`、`md`/`segacd`、`n64`、`ps1`、`gb`/`gbc`）
- **媒体规范与 FluxWeb**：明确封面/简介等媒体资源规范；Web 页面支持天马 G（Pegasus-G）整合包导入
