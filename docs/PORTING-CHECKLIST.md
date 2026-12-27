# BaseOS-MultiFrontend → Pocket AIS (RK3562) 完整移植清单与待办路线图

上游基线：`dengzhan007/BaseOS-MultiFrontend`（v1.6.0.2）
参考仓库：`llj503/dArkOS4RK3562`、`lcdyk0517/rk-u-boot`、`lcdyk0517/distribution_aurknix`、`gamely-code/retrohandle_toolchain`

> 状态核对日期：2026-12-26（已对照 `BaseOS-MultiFrontend-PocketAIS` `main@7571cd8f` 与 `FluxUI` `main@5dbeb510` 实机验收记录逐项核对）。

## 一、`BaseOS-MultiFrontend` 文件级处置清单

### A. 保留 / 轻改（直接复用核心资产）
- [x] `overlay/usr/sbin/baseos-frontend-discovery` — 去除 TF2 双卡判断，锁定单 TF 卡 `BASEOS-AIS`（`/dev/mmcblk1p4`）
- [x] `overlay/usr/sbin/baseos-frontend-manager` — 保留多前端与多 Profile 管理
- [x] `overlay/usr/sbin/baseos-frontend-paths` — 保留共享 `Games/`、`Saves/`、`Bios/` 映射，新增 `Games/Ports` 与 eMMC 桥接钩子
- [x] `overlay/usr/sbin/baseos-frontend-compat` — 增补 EmulationStation / PortMaster / linkSlot-RK3562 兼容入口
- [x] `overlay/usr/sbin/frontend-session` — 适配单卡 `BASEOS-AIS`（`p4`）挂载与 RK3562 DRM 释放检查
- [x] `overlay/usr/sbin/baseos-config`、`baseos-config-save`、`baseos-mdns`、`baseos-ntp`、`baseos-ntp-notify`、`baseos-poweroff`、`baseos-reboot`
- [x] `tools/gpt.h`、`tools/gptgrow.c`、`tools/gptslot.c`、`tools/mkupdate.py`、`overlay/usr/sbin/expand-storage`、`baseos-update` — **全部改为锁定 `/dev/mmcblk1`，加防误触 `/dev/mmcblk0` 断言**
- [x] `src/fbsplash.c`、`src/baseos-boot-anim.c`、`src/boot-clock.c`、`src/baseos-control-center.c` — 适配 **1024×768** 画布、新输入头文件与首次初始化/诊断页 eMMC 钩子开关

### B. 必须删除（H700 / Allwinner 专属）
- [x] `src/axp-off.c`、`src/native-health.c`、`src/native-attempt.h`、`src/baseos-regs.c`（已核对仓库均已移除）
- [x] `src/h700-late-usb/`、`src/h700-speaker-amp/`（已移除）
- [x] `overlay/usr/sbin/baseos-boot-migrate`、`overlay/usr/sbin/h700-speaker-amp-load`（已移除）
- [x] `prepare-stock.sh`、`build-stockmod.sh`、`build-audio-module.sh`、`experiments/`（已移除）
- [x] `tools/prepare_stock.py`、`tools/kernel_gzip.py`、`tools/audio_module.py`、`tools/strip_gpu_module.py`（已移除）

### C. 必须重写 / 替换（RK3562 适配）
- [x] `devices.json` — 已按 M1 实机采集对齐（`pocket-ais`，1024×768，`mmcblk1`/`mmcblk0`，`aic8800` 优先 + `rk915` 兼容，`libmali-bifrost`，`vendor_dtb=rk3562-ro520c-lp3x-v10-linux.dtb`，`vendor_ddr=ddr-v1.10`，`emmc_system_squashfs=lzo`，`led_uart=/dev/ttyS1`）
- [x] `overlay/etc/inittab`、`overlay/etc/fstab` — 已适配（`ttyFIQ0` 1500000，锁定 `mmcblk1`）
- [x] `overlay/etc/init.d/rcS`、`overlay/etc/init.d/rcK` — 已升级为静态 C `src/baseos-init.c`（RK817 音频/断电、ZRAM、风扇、首帧后延迟 Wi-Fi/eMMC 探测、HOME+USB 存储模式）
- [x] `src/baseos-control-center-input.h` — 已适配（按 `rk3562-ais.dtb` 与 M1 `play_joystick` 键值 + 霍尔线性扳机支持）
- [x] `build-image.sh`、`build-rootfs.sh`、`tools/mkgpt.py`、`uboot/build-uboot.sh` — 已完成 RK3562 16MiB U-Boot（`rkbin` 打包）+ `extlinux` + 4 分区 A/B GPT（`BASEOS-AIS`）布局
- [x] `build-usr-lib.sh` / `usr-lib.sqfs` — 已实现 ARM64 共享运行库与 `libmali-bifrost-g52` 打包（替代原 `build-vulkan.sh`，内核 `MALI_BIFROST=y`）
- [x] `src/baseos-ledd.c` — 已完成原生静态 UART1 (`/dev/ttyS1`) 摇杆 RGB LED 守护进程（替代原 `baseos-led.c`）
- [x] `overlay/usr/sbin/baseos-usb-storage` & `uboot/patches/0003-pocket-ais-home-key-usb-storage.patch` — 已完成单 USB-C OTG 独占存储模式（按住 HOME 插线触发，硬拒绝导出 `/dev/mmcblk0*`）

### D. Pocket AIS 新增能力
- [x] `overlay/usr/sbin/baseos-fan` — 已完成并对接 FluxUI 4 档温控闭环
- [x] `overlay/usr/sbin/baseos-rk817-audio` — 已完成（`ALSA card0 = rockchip-rk817`，`event3 SW=14` 耳机插孔检测）
- [x] `overlay/usr/sbin/baseos-rk817-poweroff-prep` — 已完成（清 `POWER_EN_SAVE` + `DEV_OFF` 防关机重启）
- [x] `overlay/usr/sbin/baseos-wifi-load` — 已完成（`aic8800_bsp`/`aic8800_fdrv`/`aic8800_btlpm`，保留 `rk915` 兼容）
- [x] `overlay/usr/sbin/baseos-emmc-bridge` & `baseos-emmc-roms-hook` — 已完成，且 PR #78 增加 `-o ro,noload` 实现 `/dev/mmcblk0` 严格 0 扇区写入
- [ ] 系统设置 / 控制中心补齐：霍尔线性扳机轴值测试与「转数字扳机」开关、eMMC 运行时桥接状态显示（注：风扇模式已在 FluxUI 接入；其余项计划随下方「三、单系统架构重构」直接并入统一系统设置，不再重复堆入 C 控制中心）

## 二、测试阶段四里程碑

### M1：最小可点亮底座（纯 TF 卡）
- [x] 在真机原版 AisOS 跑 `tools/collect-device-info.sh` 与 M1 补采，确认 eMMC 5 分区、`SYSTEM` LZO squashfs、`MALI_BIFROST`、`AIC8800`、UART1 `mcu_led`、原厂 DTB/DDR
- [x] 用 Alpine 3.20 `linux/arm64` 静态工具链编通 BusyBox、`e2fsck`、控制中心、开机动画、`gptgrow`/`gptslot`、`dropbearmulti`、`sftp-server`、`curl`、`ewdbd`（替代 `adbd`）、`avahi-daemon`
- [x] 合成 TF 卡镜像并实机点亮 1024×768 画面，验证按键、音频（外放+耳机）、风扇、AIC8800 Wi-Fi、安全关机（不自动重启）与 A/B `.aisupd` 无损升级
- [ ] 复核单 USB-C 下 `HOME` 键直进 UMS / ADB 切换与深度休眠唤醒（含 SDIO Wi-Fi 与 UART1 MCU LED 恢复）

### M2：Back 键切 eMMC + eMMC 官方环境只读复用
- [x] 编译带 `GPIO2_A0`（Back 键）检测与 `GPIO1_D4`（HOME 键）检测的开源 U-Boot（Standard + Falcon 双模式 `rkbin` 打包 CI 已通过）
- [x] 实机跑通 `baseos-emmc-bridge`：在 FluxUI 内只读挂载原厂 eMMC 运行核心与 PortMaster
- [x] 验证全程不向 `/dev/mmcblk0` 写入任何字节（PR #78 + Run #286–#314 连续多次实机验证 `/sys/block/mmcblk0/stat` 严格为 0 写入）
- [ ] 验证 `ruffle-leafos`（基于 Ruffle 重编 + 适配 Home/Back 键与 `Games/flash`）运行流畅度

### M3：双轨极速启动优化
- [x] **轨道 A（标准版通用）**：完成 Linux 5.10.226 裁剪内核（`kernel/build-kernel.sh`）+ 静态 C `baseos-init` + FluxUI 冷启优化，实机冷启 `uptime_ui` 稳在 **`2.92–2.94 s`**（远超原 `4.5–5.5 s` 目标）
- [ ] **轨道 B（极速扩展包，可选）**：基于 RKDevTool eMMC 备份，实测 `CONFIG_SPL_KERNEL_BOOT=y` + SPL 级 `GPIO2_A0`/充电回退 U-Boot

### M4：发布分层打包
- [x] `build-all.sh` 与 CI `build-pocket-ais.yml` 输出标准版产物：`baseos-pocket-ais-<ver>.img.zip` + `.aisupd`（已内置统一 FluxUI `/opt/fluxui`）
- [ ] 独立输出进阶加速产物：`BaseOS-PocketAIS-FastBoot-SPL-<ver>.zip`（含自动备份、刷写、一键还原脚本与 RKDevTool 救砖说明，依赖 M3 轨道 B）

## 三、下一阶段架构演进：不再区分底座与前端，重构为单一系统（FluxOS）

> 当前状态：`build-pocket-ais.yml` 与 `build-rootfs.sh` 已将 FluxUI 打包进统一 rootfs（`/opt/fluxui`）并输出单一 `.img.zip` / `.aisupd`；但底层脚本、控制中心与代码仓库仍保留“多前端底座 + 外挂前端”的拆分架构。

- [ ] **1. 启动链去多前端化（瘦身）**：
  - 移除 `baseos-frontend-discovery`、`baseos-frontend-manager`、`baseos-frontend-compat`、`Frontends/` 扫描、`L1/R1` 开机前端选择器与多前端 Profile 切换逻辑；
  - `baseos-init` / `frontend-session` 直接拉起单一系统主界面（保留开机 `Back` 键切回原厂 eMMC 与 `HOME+USB` 存储模式），固化 `/mnt/sdcard/Games`、`Saves`、`Bios` 共享目录。
- [ ] **2. 收口双套设置入口（淘汰重复的 C 控制中心）**：
  - 将底座 `baseos-control-center` 残留能力（首次初始化、霍尔线性扳机校准/转数字、eMMC 桥接状态、系统诊断）统一并入主界面系统设置 / Web 管理台，精简或移除重复的 C 帧缓冲控制中心（保留底层救援/ADB 能力）。
- [ ] **3. 单仓单 CI 与品牌命名统一**：
  - 合并底层系统与 UI 为单一仓库（如 `FluxOS`），去掉 `FluxUI/packaging/baseos/` 外部前端壳与跨仓 checkout；
  - 统一产物命名、版本号、`/etc/os-release` 与 `docs/` 文档入口。
