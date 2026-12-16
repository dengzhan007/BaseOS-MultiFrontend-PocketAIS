# BaseOS-MultiFrontend → Pocket AIS (RK3562) 完整移植清单

上游基线：`dengzhan007/BaseOS-MultiFrontend`（v1.6.0.2）
参考仓库：`llj503/dArkOS4RK3562`、`lcdyk0517/rk-u-boot`、`lcdyk0517/distribution_aurknix`、`gamely-code/retrohandle_toolchain`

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
- [ ] `src/axp-off.c`、`src/native-health.c`、`src/native-attempt.h`、`src/baseos-regs.c`
- [ ] `src/h700-late-usb/`、`src/h700-speaker-amp/`
- [ ] `overlay/usr/sbin/baseos-boot-migrate`、`overlay/usr/sbin/h700-speaker-amp-load`
- [ ] `prepare-stock.sh`、`build-stockmod.sh`、`build-audio-module.sh`、`experiments/`
- [ ] `tools/prepare_stock.py`、`tools/kernel_gzip.py`、`tools/audio_module.py`、`tools/strip_gpu_module.py`

### C. 必须重写 / 替换（RK3562 适配）
- [x] `devices.json` — 已按 M1 实机采集对齐（`pocket-ais`，1024×768，`mmcblk1`/`mmcblk0`，`aic8800` 优先 + `rk915` 兼容，`libmali-bifrost`，`vendor_dtb=rk3562-ro520c-lp3x-v10-linux.dtb`，`vendor_ddr=ddr-v1.10`，`emmc_system_squashfs=lzo`，`led_uart=/dev/ttyS1`）
- [x] `overlay/etc/inittab`、`overlay/etc/fstab` — 已适配（`ttyFIQ0` 1500000，锁定 `mmcblk1`）
- [x] `overlay/etc/init.d/rcS`、`overlay/etc/init.d/rcK` — 已适配（RK817 音频/断电、ZRAM、风扇、首帧后延迟 Wi-Fi/eMMC 探测、HOME+USB 存储模式）
- [x] `src/baseos-control-center-input.h` — 已适配（按 `rk3562-ais.dtb` 与 M1 `play_joystick` 键值 + 霍尔线性扳机支持）
- [x] `build-image.sh`、`build-rootfs.sh`、`tools/mkgpt.py`、`uboot/build-uboot.sh` — 已完成 RK3562 16MiB U-Boot（`rkbin` 打包）+ `extlinux` + 4 分区 A/B GPT（`BASEOS-AIS`）布局
- [ ] `build-vulkan.sh` / `usr-lib.sqfs` — **沿用 `libmali-bifrost-g52` + `libmali-hook` + `panfrost` Vulkan userspace，内核开 `MALI_BIFROST=y`（M1 实机确认原厂未开 `DRM_PANFROST`，且带完整 `/usr/lib32`）**
- [ ] `src/baseos-led.c` — M1 实机确认无普通 RGB GPIO，机身/摇杆灯走 **UART1 (`/dev/ttyS1`) + `/sys/kernel/debug/regulator/vcc-led/enable` + `mcu_led` 协议**（`init 12 6`、`bri <0-255> 6`、`chgmode <n> 6`）
- [x] `overlay/usr/sbin/baseos-usb-storage` & `uboot/patches/0003-pocket-ais-home-key-usb-storage.patch` — 已完成单 USB-C OTG 独占存储模式（按住 HOME 插线触发，硬拒绝导出 `/dev/mmcblk0*`）

### D. Pocket AIS 新增能力
- [x] `overlay/usr/sbin/baseos-fan` — 已建骨架（M1 实机确认 `/sys/devices/platform/pwm-fan/hwmon/hwmon5` 与 `thermal_zone0/1`）
- [x] `overlay/usr/sbin/baseos-rk817-audio` — 已建骨架（M1 实机确认 `ALSA card0 = rockchip-rk817`，`event3 SW=14` 耳机插孔检测）
- [x] `overlay/usr/sbin/baseos-rk817-poweroff-prep` — 已建骨架（清 `POWER_EN_SAVE` + `DEV_OFF` 防关机重启）
- [x] `overlay/usr/sbin/baseos-wifi-load` — 已建骨架（M1 实机确认 `aic8800_bsp`/`aic8800_fdrv`/`aic8800_btlpm`，保留 `rk915` 兼容；两套固件已由 `fetch-rk3562-firmware.sh` 打包进 `/lib/firmware`）
- [x] `overlay/usr/sbin/baseos-emmc-bridge` & `baseos-emmc-roms-hook` — 已完成（M1 实机确认原厂 AisOS 为 `p3=AISROCK` + `p4=STORAGE` + `SYSTEM` LZO squashfs，双系统双向兼容）
- [ ] 控制中心新增：风扇模式开关、霍尔线性扳机轴值测试与“转数字扳机”开关、eMMC 运行时桥接状态显示

## 二、测试阶段四里程碑（双轨合并验证，发布分层打包）

### M1：最小可点亮底座（纯 TF 卡）
- [x] 在真机原版 AisOS 跑 `tools/collect-device-info.sh` 与 M1 补采，确认：eMMC 5 分区（`p1 uboot`/`p2 trust`/`p3 aisos`/`p4 STORAGE`/`p5 rnroms`）、`SYSTEM` 为 LZO 512 KiB squashfs、GPU 为 `MALI_BIFROST` + `libmali-bifrost-g52`、无线为 `AIC8800`、灯控为 UART1 `mcu_led`、原厂 DTB 为 `rk3562-ro520c-lp3x-v10-linux.dtb`、原厂 DDR 为 `ddr-v1.10`（BL31 `v1.21` / BL32 `v1.07`），且内核 cmdline 中 `root=/dev/mmcblk0p6` 为陈旧无效项不可照抄
- [x] 用 Alpine 3.20 `linux/arm64` 静态工具链编通 BusyBox、`e2fsck`、控制中心、开机动画、`gptgrow`/`gptslot`、`dropbearmulti`、`sftp-server`、`curl`、`adbd`、`avahi-daemon`
- [ ] 合成首版 TF 卡镜像并实机点亮 1024×768 画面（若 DDR v1.07 或 `rk3562-ais.dtb` 存在偏差，切换原厂 `ddr-v1.10` / `rk3562-ro520c-lp3x-v10-linux.dtb` 对照），验证按键、音频（外放+耳机热插拔）、风扇、AIC8800 Wi-Fi、安全关机（不自动重启）
- [ ] 验证单 USB-C 下 HOME 键直进 UMS / ADB 切换与深度休眠唤醒（含 SDIO Wi-Fi 与 UART1 MCU LED 恢复）

### M2：Back 键切 eMMC + eMMC 官方环境只读复用
- [x] 编译带 `GPIO2_A0`（Back 键）检测与 `GPIO1_D4`（HOME 键）检测的开源 U-Boot（Standard + Falcon 双模式 `rkbin` 打包 CI 已通过）
- [ ] 实机跑通 `baseos-emmc-bridge`：在 BaseOS 前端内启动 PortMaster 游戏、官方 RetroArch 核心与 `retrohandle_toolchain` 编译程序（要求 BaseOS 内核开启 `CONFIG_SQUASHFS_LZO=y`）
- [ ] 验证全程不向 `/dev/mmcblk0` 写入任何字节（除用户主动确认的 `baseos-emmc-roms-hook`），且 PORTS/游戏存档正确落在 TF 卡当前 Profile 目录
- [ ] 验证 `ruffle-leafos`（基于 Ruffle 重编 + 适配 Home/Back 键与 `Games/flash`）运行流畅度

### M3：双轨极速启动优化
- [ ] **轨道 A（标准版通用）**：用 `initcall_debug` 裁剪 5.10.226 内核（去掉 `rk628` HDMI、ISP、PCIe 等，保留 `CONFIG_SQUASHFS_LZO=y` 与 `MALI_BIFROST=y`）+ 关闭 U-Boot/内核串口打印 + 精简 `bootcmd`，目标冷启 **4.5–5.5 秒**
- [ ] **轨道 B（极速扩展包）**：基于已完成的 RKDevTool eMMC 备份，实测 `CONFIG_SPL_KERNEL_BOOT=y` + SPL 级 `GPIO2_A0`/充电回退 U-Boot，目标冷启 **3.5–4.5 秒**

### M4：发布分层打包
- [ ] `build-all.sh` 输出标准版产物：`BaseOS-MultiFrontend-PocketAIS-<ver>.img.zip` + `.aisupd`
- [ ] 独立输出进阶加速产物：`BaseOS-PocketAIS-FastBoot-SPL-<ver>.zip`（含自动备份、刷写、一键还原脚本与 RKDevTool 救砖说明）
