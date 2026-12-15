# RK3562 开源 U-Boot 与 SPL 极速模式说明

上游参考源码：`lcdyk0517/rk-u-boot`（`rk3562` 分支）与 `llj503/dArkOS4RK3562/uboot/rk3562-uboot-16m.bin`。

## 1. 标准版 U-Boot 改造项（纯 TF 卡）

- **Back 键双系统切换**：检测 `GPIO2_A0`（`/play_joystick/sw7`，低电平有效）；按住时将启动目标切换为 `mmc 0`（eMMC 原版系统），否则直启 `mmc 1`（TF 卡 BaseOS）。
- **去噪与提速**：关闭 `CONFIG_DEBUG_UART`、移除多余 `distro_bootcmd` 扫描（PXE/DHCP/USB）、裁剪未用外设驱动。
- **保留能力**：保留 `CONFIG_DM_CHARGE_DISPLAY=y`（关机充电显示）与 A/B 槽位引导能力。

## 2. 极速扩展包改造项（可选 eMMC SPL）

- 开启 `CONFIG_SPL_KERNEL_BOOT=y`、`CONFIG_SPL_AB=y`、`CONFIG_SPL_GZIP=y`。
- 在 `arch/arm/mach-rockchip/spl.c` 中加入 `GPIO2_A0` 与充电状态判断：按住 Back 键或关机充电时回退 U-Boot Proper，其余正常冷启直接加载 FIT 内核跳过 U-Boot Proper。
- **安全与救砖**：写入 eMMC 前自动备份原厂 sector 64..16383 至 TF 卡；如遇异常可通过新版 **RKDevTool（v2.9x/v3.x）** 进 MaskROM 刷回原厂 `update.img` 或备份的 `ExportImage`。
