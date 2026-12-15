# 00. RK3562 启动链与 TF 卡 A/B 分区布局

## 1. 存储设备安全红线

- `/dev/mmcblk0`：**内置 4GB eMMC**（原厂 AISOS / AisRock / AURKNIX 所在位置）。
  - 标准版全程禁止对 `/dev/mmcblk0` 执行任何写操作或格式化。
  - 极速扩展包仅在用户显式确认并自动备份原厂 `idblock` 后，才写入 sector 64 起的开源 SPL。
- `/dev/mmcblk1`：**外部 TF 卡**（BaseOS-MultiFrontend 所在位置）。所有分区、扩容（`gptgrow`）、A/B 切换（`gptslot`）、升级（`baseos-update`）均严格锁定 `/dev/mmcblk1`。

## 2. TF 卡 GPT 分区表（`/dev/mmcblk1`）

| 区域 / 分区 | 名称 | 起点 / 大小 | 文件系统 | 用途 |
|---|---|---|---|---|
| gap | `rk3562-uboot` | sector 64–32767（16 MiB） | raw | `rk3562-uboot-16m.bin`（idblock @64 + U-Boot FIT @16384） |
| `p1` | `BASEOS_BOOT` | 128 MiB | FAT32 | `/Image`、`/rk3562-ais.dtb`、`/extlinux/extlinux.conf`、`logo.bmp` |
| `p2` | `rootfs` | 256 MiB（512 MiB 保留区内 A/B 滑动） | ext4 (`ro`) | 活动根分区（含 `/usr/share/baseos/usr-lib.sqfs`），`extlinux.conf` 恒定引导 `mmcblk1p2`，由 `gptslot` 在 A/B 两半区之间零状态翻转 |
| `p3` | `userdata` | 256 MiB | ext4 (`rw`) | 持久 `/data`（首帧前 `ro` 挂载，首帧后 `rw`） |
| `p4` | `BASEOS-AIS` | 剩余全部空间 | exFAT / FAT32 | 用户可见数据分区（`Frontends/`、`Games/`、`Saves/`、`Bios/`、`baseos.conf`），首启由 `gptgrow` 自动扩容 |

## 3. 双轨启动设计

### 轨道 A：标准版（纯 TF 卡，不动 eMMC）
1. U-Boot 启动初期检测 `GPIO2_A0`（Back 键，低电平有效）：
   - **按住 Back 键**：跳过 `mmc 1`，直接引导 `mmc 0`（eMMC 原版系统）。
   - **默认未按**：直启 `mmc 1` 的 `/extlinux/extlinux.conf`（不走冗余 PXE/USB 扫描）。
2. 关闭 U-Boot 串口调试输出与内核 `console=ttyFIQ0`，裁剪 5.10.226 无用驱动，目标冷启 **4.5–5.5 秒**。

### 轨道 B：极速扩展包（可选 eMMC 开源 SPL + `CONFIG_SPL_KERNEL_BOOT`）
1. 基于 `lcdyk0517/rk-u-boot`（`rk3562` 分支）开启 `CONFIG_SPL_KERNEL_BOOT=y` 与 `CONFIG_SPL_AB=y`。
2. 在 SPL 阶段先判断 `GPIO2_A0`（Back 键）与 RK817 充电状态：
   - 正常冷启 → 跳过 U-Boot Proper，直接加载 FIT 内核 + 静态 `rk3562-ais.dtb`；
   - 按住 Back 键 / 关机充电 / A/B 回滚 → 回退加载完整 U-Boot Proper。
3. 目标冷启 **3.5–4.5 秒**，发布时作为独立可选加速包提供，并附原厂 loader 备份与 RKDevTool 救砖指引。
