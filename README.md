# FluxOS

面向 **AISLPC Pocket AIS（Rockchip RK3562 / 4.5" 1024×768 / 2GB RAM）** 的一体化掌机操作系统，内置自研 Rust 前端 [**FluxUI**](https://github.com/dengzhan007/FluxUI)（演进自原 [dengzhan007/BaseOS-MultiFrontend](https://github.com/dengzhan007/BaseOS-MultiFrontend) 项目）。

## 核心定位与发布分层

开发测试阶段同时验证标准版与极速模式，正式发布拆分为两档产物：

1. **标准版（纯 TF 卡镜像 `.img.zip` + 无损 A/B 升级包 `.aisupd`）**
   - 不改动内置 4GB eMMC，刷入 TF 卡即用；为兼容旧版镜像与升级链路，保留 `BASEOS_BOOT` / `BASEOS-AIS` 分区卷标及 `/etc/baseos-release` 中的 `BASEOS_*` 兼容字段。
   - **默认直接进入 TF 卡 FluxOS（内置 FluxUI）**；开机按住 **Back 键（`GPIO2_A0`）** 直接切换启动 eMMC 内的原版系统。
   - **eMMC Runtime Bridge**：首帧后按需以**只读（`ro`）**方式挂载 eMMC 中的原版 AISOS / AisRock / AURKNIX `SYSTEM` 镜像，通过轻量 `chroot` 无缝运行 **PortMaster（PORTS）**、官方核心与 `retrohandle_toolchain` 原生软件，存档与配置全部重定向到 TF 卡当前 Profile 隔离目录。
2. **极速扩展包（可选 eMMC 开源 SPL 加速包）**
   - 启用 Rockchip `CONFIG_SPL_KERNEL_BOOT`（Falcon Mode）跳过 U-Boot Proper，逼近 H700 4 秒级冷启；按住 Back 键或关机充电时由 SPL 自动回退 U-Boot。
   - 配套原厂 eMMC loader 自动备份、一键还原与 RKDevTool 救砖说明。

## 目录结构

```text
boot/                  extlinux 启动配置模板与 DTB/Kernel 放置规范
docs/                  移植清单、RK3562 分区与启动链文档、eMMC 桥接设计
overlay/               BusyBox 根文件系统覆盖层（rcS / rcK / baseos-* 工具）
src/                   C 语言原生组件（控制中心、开机动画、输入适配头文件）
tools/                 镜像构建、GPT A/B 工具与真机信息采集脚本
uboot/                 RK3562 开源 U-Boot（双系统按键切 eMMC + 可选 SPL 极速模式）说明
```

## 文档入口

- [移植清单与里程碑（PORTING-CHECKLIST.md）](docs/PORTING-CHECKLIST.md)
- [RK3562 启动链与单卡 A/B 分区布局](docs/00-rk3562-boot-and-partitions.md)
- [eMMC 官方系统只读复用桥接设计（PORTS / 核心 / Toolchain）](docs/01-emmc-runtime-bridge.md)
- [U-Boot 双系统按键与 SPL 极速模式说明](uboot/README.md)
