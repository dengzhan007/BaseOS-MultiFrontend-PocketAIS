# BaseOS-MultiFrontend → Pocket AIS (RK3562) 完整移植清单

上游基线：`dengzhan007/BaseOS-MultiFrontend`（v1.6.0.2）
参考仓库：`llj503/dArkOS4RK3562`、`llj503/GammaOSNext-PokectAis`、`gamely-code/retrohandle_toolchain`

## 一、`BaseOS-MultiFrontend` 文件级处置清单

### A. 保留 / 轻改（直接复用核心资产）
- [x] `overlay/usr/sbin/baseos-frontend-discovery` — 去除 TF2 双卡判断，锁定 `/mnt/sdcard`（`/dev/mmcblk1p5`）
- [x] `overlay/usr/sbin/baseos-frontend-manager` — 保留多前端与多 Profile 管理
- [x] `overlay/usr/sbin/baseos-frontend-paths` — 保留共享 `Games/`、`Saves/`、`Bios/` 映射，新增 `Games/Ports` 与 eMMC 桥接钩子
- [x] `overlay/usr/sbin/baseos-frontend-compat` — 增补 EmulationStation / PortMaster / linkSlot-RK3562 兼容入口
- [x] `overlay/usr/sbin/frontend-session` — 适配单卡挂载与 RK3562 DRM 释放检查
- [x] `overlay/usr/sbin/baseos-config`、`baseos-config-save`、`baseos-mdns`、`baseos-ntp`、`baseos-ntp-notify`、`baseos-poweroff`、`baseos-reboot`
- [x] `tools/gpt.h`、`tools/gptgrow.c`、`tools/gptslot.c`、`tools/mkupdate.py`、`overlay/usr/sbin/expand-storage`、`baseos-update` — **全部改为锁定 `/dev/mmcblk1`，加防误触 `/dev/mmcblk0` 断言**
- [x] `src/fbsplash.c`、`src/baseos-boot-anim.c`、`src/boot-clock.c`、`src/baseos-control-center.c` — 适配 **1024×768** 画布与新输入头文件

### B. 必须删除（H700 / Allwinner 专属）
- [ ] `src/axp-off.c`、`src/native-health.c`、`src/native-attempt.h`、`src/baseos-regs.c`
- [ ] `src/h700-late-usb/`、`src/h700-speaker-amp/`
- [ ] `overlay/usr/sbin/baseos-boot-migrate`、`overlay/usr/sbin/h700-speaker-amp-load`
- [ ] `prepare-stock.sh`、`build-stockmod.sh`、`build-audio-module.sh`、`experiments/`
- [ ] `tools/prepare_stock.py`、`tools/kernel_gzip.py`、`tools/audio_module.py`、`tools/strip_gpu_module.py`

### C. 必须重写 / 替换（RK3562 适配）
- [x] `devices.json` — 已建骨架（锁定 `pocket-ais`，1024×768，`mmcblk1`/`mmcblk0`）
- [x] `overlay/etc/inittab`、`overlay/etc/fstab` — 已建骨架（`ttyFIQ0` 1500000，锁定 `mmcblk1`）
- [x] `overlay/etc/init.d/rcS`、`overlay/etc/init.d/rcK` — 已建骨架（RK817 音频/断电、ZRAM、风扇、首帧后延迟 Wi-Fi/eMMC 探测）
- [x] `src/baseos-control-center-input.h` — 已建骨架（按 `rk3562-ais.dtb` 修正键值 + 霍尔线性扳机支持）
- [ ] `build-image.sh`、`build-rootfs.sh`、`tools/mkgpt.py`、`tools/boot_payload.py` — 改为 RK3562 16MiB U-Boot + `extlinux` + A/B GPT 布局
- [ ] `build-vulkan.sh` — 替换为 RK3562 Mali-G52（Mesa Panfrost/PanVK）
- [ ] `src/baseos-led.c` — 去除 AXP2202 橙灯逻辑；待真机确认 `/power-leds` 与摇杆 RGB（UART1 `mcu_led` / SPI `ws2812`）后重写
- [ ] `overlay/usr/sbin/usb-gadget-adb`、`usb-storage-mode` — 适配 RK3562 单 USB-C（OTG+DC 合一）UDC 节点

### D. Pocket AIS 新增能力
- [x] `overlay/usr/sbin/baseos-fan` — 已建骨架（`pwm-fan` 智能温控/手动/开关）
- [x] `overlay/usr/sbin/baseos-rk817-audio` — 已建骨架（`extcon` 耳机热插拔 `HP`/`SPK` 切换）
- [x] `overlay/usr/sbin/baseos-rk817-poweroff-prep` — 已建骨架（清 `POWER_EN_SAVE` + `DEV_OFF` 防关机重启）
- [x] `overlay/usr/sbin/baseos-wifi-load` — 已建骨架（SDIO 探测 `rk915` / `aic8800` + 缓存）
- [x] `overlay/usr/sbin/baseos-emmc-bridge` — 已建骨架（只读复用 eMMC AISOS/AisRock/AURKNIX `SYSTEM` 跑 PORTS/官方核心/Toolchain 应用）
- [ ] 控制中心新增：风扇模式开关、霍尔线性扳机轴值测试与“转数字扳机”开关、eMMC 运行时桥接状态显示

---

## 二、测试阶段四里程碑（双轨合并验证，发布分层打包）

### M1：最小可点亮底座（纯 TF 卡）
- [ ] 在真机原版系统跑 `tools/collect-device-info.sh`，确认 eMMC 分区表、原版内核/GPU 栈（Panfrost vs libmali）、`squashfs/lz4` 支持、实际 LED 与按键键值
- [ ] 用 `retrohandle_toolchain`（或 aarch64 静态工具链）编通 BusyBox、控制中心、开机动画与 `gptgrow`/`gptslot`
- [ ] 合成首版 TF 卡镜像并实机点亮 1024×768 画面，验证按键、音频（外放+耳机热插拔）、风扇、Wi-Fi、安全关机（不自动重启）
- [ ] 验证单 USB-C 下 MTP / UMS / ADB 切换与深度休眠唤醒（含 SDIO Wi-Fi 恢复）

### M2：Back 键切 eMMC + eMMC 官方环境只读复用
- [ ] 编译带 `GPIO2_A0`（Back 键）检测的开源 U-Boot：默认启 TF 卡 BaseOS，按住 Back 键直切 eMMC 原版系统
- [ ] 实机跑通 `baseos-emmc-bridge`：在 BaseOS 前端内启动 PortMaster 游戏、官方 RetroArch 核心与 `retrohandle_toolchain` 编译程序
- [ ] 验证全程不向 `/dev/mmcblk0` 写入任何字节，且 PORTS/游戏存档正确落在 TF 卡当前 Profile 目录
- [ ] 验证 `ruffle-leafos`（基于 Ruffle 重编 + 适配 Home/Back 键与 `Games/flash`）运行流畅度

### M3：双轨极速启动优化
- [ ] **轨道 A（标准版通用）**：用 `initcall_debug` 裁剪 5.10.226 内核（去掉 `rk628` HDMI、ISP、PCIe 等）+ 关闭 U-Boot/内核串口打印 + 精简 `bootcmd`，目标冷启 **4.5–5.5 秒**
- [ ] **轨道 B（极速扩展包）**：先用新版 RKDevTool `ExportImage` 完整备份测试机 eMMC，再实测 `CONFIG_SPL_KERNEL_BOOT=y` + SPL 级 `GPIO2_A0`/充电回退 U-Boot，目标冷启 **3.5–4.5 秒**

### M4：发布分层打包
- [ ] `build-all.sh` 输出标准版产物：`BaseOS-MultiFrontend-PocketAIS-<ver>.img.zip` + `.bosupd`
- [ ] 独立输出进阶加速产物：`BaseOS-PocketAIS-FastBoot-SPL-<ver>.zip`（含自动备份、刷写、一键还原脚本与 RKDevTool 救砖说明）
