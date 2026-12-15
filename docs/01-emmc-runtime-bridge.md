# 01. eMMC 官方系统只读复用桥接设计（eMMC Runtime Bridge）

## 目标

在不破坏 BaseOS 极简体积和极速冷启的前提下，按需以**只读（`ro`）**方式复用内置 eMMC 中的官方 Rocknix 系用户态环境，完整支持：
- **PortMaster（PORTS）** 生态；
- 官方内置 **RetroArch 核心** 与重型独立模拟器；
- 使用 `gamely-code/retrohandle_toolchain` 编译的原生 ARM64/ARM32 软件。

## 支持白名单与降级策略

- **白名单（同属 Rocknix 血统）**：`AISOS`、`AisRock`、`AURKNIX`、以及 `AISOS + AisRock` 二合一系统。
- **自动降级**：若探测到 eMMC 为 `Batocera`、`Android (GammaOS)` 或空盘，桥接层安全跳过挂载并记录状态为 `unsupported_os`，BaseOS 正常启动 TF 卡自身前端与核心。

## 挂载与隔离映射

1. **开机零开销**：首帧亮屏前绝不挂载 eMMC；首帧 2 秒后后台探测状态，或首次启动 PORTS/借用核心时懒加载。
2. **只读挂载**：`/dev/mmcblk0p1`（`ro`）→ 定位 `SYSTEM`（squashfs）→ `mount -t squashfs -o loop,ro` 到 `/run/emmc-sys`。
3. **可写目录重定向到 TF 卡**：
   - `/run/emmc-sys/storage/roms/ports` ← bind `/mnt/sdcard/Games/Ports`
   - `/run/emmc-sys/storage/.config` ← bind 当前前端 Profile 隔离目录
4. **图形与音频环境变量**：默认注入 `SDL_VIDEODRIVER=kmsdrm` 与 `SDL_AUDIODRIVER=alsa`，避免因原厂系统缺少 Wayland compositor 或 PulseAudio/PipeWire 守护进程而黑屏/无声。

## 上线前必须实机核验项

- 确认 TF 卡 BaseOS 内核（dArkOS 5.10.226 或 AisOS 同源内核）与 eMMC `SYSTEM` 内的 Mesa/Panfrost 驱动 ABI 一致。
- 确认 PortMaster 脚本内 `gptokeyb`（`/dev/uinput`）与 `bash` 在 chroot 中权限正常。

## 反向双系统共用 TF 卡游戏库（按住 Back 键进 eMMC 原系统）

当用户开机按住 **Back 键（`GPIO2_A0`）** 切回 eMMC 内的 ROCKNIX 系系统（`AISOS`、`AisRock`、`AURKNIX`、`ROCKNIX`、`JELOS` 通用）时：
- BaseOS 的游戏区位于 TF 卡第 4 分区（`mmcblk1p4`，卷标 `BASEOS-AIS`），第 1 分区为 128 MiB `BASEOS_BOOT`。
- 将 `tools/emmc-rocknix-autostart.sh` 复制为原系统的 `/storage/.config/autostart.sh`（或从现有 `autostart.sh` 中调用），即可在 EmulationStation 启动前自动卸载误挂到 `/storage/roms` 的 `mmcblk1p1`，并将 `LABEL=BASEOS-AIS` 下的 `Roms/` 与 `BIOS/` 绑定挂载到 `/storage/roms` 与 `/storage/roms/bios`。
- 该方式不修改原系统只读 `SYSTEM` 分区，拔卡或删除脚本即可恢复原状。

- 首次初始化检测到 ROCKNIX 系 eMMC 时，控制中心会弹窗说明安装/不安装的区别并由用户确认；之后也可随时在 **BaseOS 诊断页** 一键安装或卸载（`baseos-emmc-roms-hook install|uninstall|status`）。
