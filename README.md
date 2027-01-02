# FluxOS

专为 **Pocket AIS（Rockchip RK3562 / 4× Cortex-A53 / 2GB RAM / Mali-G52 / 4.5" 1024×768 4:3）** 打造的极速、轻量化、不可变 TF 卡掌机操作系统。

> **生态三仓联动**
> - **系统底座**（本仓）：[`dengzhan007/FluxOS`](https://github.com/dengzhan007/FluxOS) — 自编译 U-Boot、裁剪版 Linux 5.10.226 内核、静态 C init/守护进程、5 分区裸 `boot_fit` A/B OTA 与 eMMC 零写入保护
> - **掌机前端与 Web 管理台**：[`dengzhan007/FluxUI`](https://github.com/dengzhan007/FluxUI) — Rust KMSDRM/GLES2 60 FPS 前端、内置 `flux-libretro` 运行器与 `:8080` Web 管理台
> - **按需核心与扩展商店**：[`dengzhan007/FluxOS-Extensions`](https://github.com/dengzhan007/FluxOS-Extensions) — 46 个 aarch64 `.fxp` 模拟核心 + SaveDeck / GBAStation 存档同步扩展

---

## 核心特性

- **1.82s 冷启动直达菜单**：自编译 U-Boot 裸读 `p5 boot_fit` + 透传 SD 调谐相位（`fluxos.sd_phase`）+ 裁剪版 Linux 5.10.226 内核 + 静态 C `baseos-init` + 延迟 SDIO Wi-Fi 上电，冷启动进入主界面仅需 **1.82s**（热重启最佳 **1.79s**）。
- **板载 eMMC 绝对零写入**：只读挂载板载 eMMC 桥接游戏核心与固件（严格 `ro,noload`），所有工具（`gptgrow` / `gptslot` / `fluxos-update`）在代码级硬拒绝写入 `/dev/mmcblk0*`，全程保持 `/sys/block/mmcblk0/stat` 写计数为 **`0 0 0 0`**，绝不破坏原厂系统。
- **单卡双系统无损切换**：默认从 TF 卡进入 FluxOS；开机时按住 **Back 键**（或拔出 TF 卡）即可直接进入板载 eMMC 原厂系统，并支持安装 TF 卡游戏库/遮罩兼容挂钩实现双系统共用 ROM。
- **5 分区裸 `boot_fit` + A/B 原子 OTA（`.aisupd`）**：升级过程完全不写入 FAT32 启动分区（零 FAT32 损坏风险），支持 A/B 槽位自动校验、首次启动健康提交与失败自动回滚，并配合 RK3562 `dw_wdt` 硬件看门狗防止重启卡死。
- **深度硬件调优与低功耗休眠**：
  - **S3 深度休眠**：离电 4 小时+ 待机耗电仅 `0–2%`，电源键瞬时唤醒且 Wi-Fi 自动重连。
  - **零爆音双通道音频（`fluxos-rk817-audio`）**：外放与 3.5mm 耳机独立记忆音量，`<5ms` DAC 快路径消除插拔爆音与切换断音。
  - **精细化显示与灯效**：`fluxos_panel` VPLL 实时刷新率控制（`55–60.5 Hz` 安全区间）、`fluxos-ledd` 摇杆 RGB 硬件呼吸灯与电量指示、DMC `798 MHz` 锁频防菜单抖动。
  - **多模式 USB-C**：支持 ADB 调试与独占式 USB 大容量存储（UMS）模式（开机按住 HOME 键或菜单一键切换）。

---

## 5 分区 GPT 布局

| 分区 | 标签 (`PARTLABEL`) | 文件系统 | 大小 | 用途 |
| --- | --- | --- | --- | --- |
| `p1` | `FLUXOS_BOOT` | FAT32（静态只读） | 64 MiB | 启动资源、开机 Logo、充电图标与应急 `extlinux` 回退 |
| `p2` | `FLUXOS_ROOTA` | SquashFS (LZ4) | 256 MiB | A 槽只读根文件系统（含 `/opt/fluxui` 与 `usr-lib.sqfs`） |
| `p3` | `FLUXOS_ROOTB` | SquashFS (LZ4) | 256 MiB | B 槽只读根文件系统（A/B OTA 镜像槽） |
| `p4` | `FLUXOS_DATA` | FAT32（首次自动扩容） | 剩余全部空间 | 用户数据：`Roms/`、`Saves/`、`Bios/`、`Bezels/`、`Themes/`、`Extensions/`、`FluxOS/` |
| `p5` | `FLUXOS_BOOTFIT` | Raw FIT（A/B 双槽） | 64 MiB（32 MiB × 2） | 裸内核 + DTB FIT 镜像，U-Boot `blk_dread` 直读，OTA 零 FAT32 写入 |

---

## 快速开始

### 1. 首次刷机（全量镜像）
1. 在 GitHub Actions（`Build Pocket AIS (RK3562)`）或 Releases 下载最新 `fluxos-pocket-ais-*.img.zip` 并解压得到 `.img`。
2. 使用 **balenaEtcher**、**Rufus** 或 `dd` 将镜像写入一张独立的 TF 卡（不会触碰掌机内置 eMMC）。
3. 插入 Pocket AIS 开机，首次启动会自动将 `p4 (FLUXOS_DATA)` 扩容至 TF 卡全部剩余空间并直接进入 FluxUI。

### 2. 无损在线升级（`.aisupd` OTA）
- **Web 管理台（推荐）**：连接 Wi-Fi 后在电脑/手机浏览器打开 `http://<掌机IP>:8080`，进入「系统维护 → 固件升级」上传 `.aisupd` 包，一键自动写入非活动槽并重启切换。
- **ADB 命令行**：
  ```sh
  adb push fluxos-pocket-ais-*.aisupd /tmp/update.aisupd
  adb shell fluxos-update apply /tmp/update.aisupd
  ```

---

## CI 产物说明

每次 `Build Pocket AIS (RK3562)` 工作流成功构建后产出三组构件：

| 产物名称 | 核心内容 | 适用场景 |
| --- | --- | --- |
| `fluxos-pocket-ais-image-*` | 全量 TF 卡镜像 `fluxos-pocket-ais-*.img.zip` + `SHA256SUMS` | 新卡首次烧录 |
| `fluxos-pocket-ais-update-*` | 增量/全槽 OTA 包 `fluxos-pocket-ais-*.aisupd` + `SHA256SUMS` | 日常无损 A/B 升级 |
| `fluxos-pocket-ais-uboot-boot-*` | `rk3562-uboot-16m.bin`、独立 4 MiB `uboot.img`、`boot.fit`、内核、DTB 与 `.ko` 模块 | U-Boot 单刷与底层调试 |

---

## 仓库目录结构

```text
FluxOS/
├── boot/           # extlinux 配置与 FIT 描述模板
├── kernel/         # Linux 5.10.226 裁剪配置、设备树与内核补丁
├── uboot/          # RK3562 U-Boot 补丁集（裸 boot_fit、SD 相位透传、Back 键双系统、UMS）
├── overlay/        # 根文件系统覆盖层（/etc/init.d、fluxos-* 工具、音频/网络/电源脚本）
├── src/            # 静态 C 核心组件（baseos-init、fluxos-ledd、adbd 补丁等）
├── tools/          # 离线打包与安全工具（mkgpt.py、gptslot.c、gptgrow.c、mkupdate.py）
├── docs/           # 架构、验收交接单与唯一待办清单（SSOT）
└── build-all.sh    # 一键构建全量镜像与 .aisupd 升级包
```

---

## 项目文档与协作规范

- **唯一待办清单（SSOT）**：[`docs/TODO.md`](docs/TODO.md)（`FluxOS` 与 `FluxUI` 双仓所有任务与验收状态的唯一事实源）
- **最新实机验收交接**：[`docs/HANDOFF.md`](docs/HANDOFF.md)
- **功能演进与复盘**：[`docs/COMPLETION_REPORT_2026-12-31.md`](docs/COMPLETION_REPORT_2026-12-31.md)

## 致谢

- 架构灵感与底座参考：[pvaibhav/BaseOS](https://github.com/pvaibhav/BaseOS)
- RK3562 U-Boot 与内核源码上游：[lcdyk0517/rk-u-boot](https://github.com/lcdyk0517/rk-u-boot)
