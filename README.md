# FluxOS

专为 **Pocket AIS（Rockchip RK3562 / 4.5" 1024×768 4:3）** 打造的极速、轻量、不可变 TF 卡掌机操作系统——插卡即玩，绝不改写原厂内置系统。

> **适用范围说明**：本系统目前**仅在内置 eMMC 为原厂 AISOS / AisRock 双系统的前提下**，完成过 eMMC 核心直连以及 TF 卡 ROM、存档、遮罩等共享功能的实机测试；若内置 eMMC 已刷入其他第三方系统，相关桥接与共享功能不保证兼容。
>
> **快速入口**
> - 📖 **完整使用手册**：[`docs/USER_MANUAL.md`](docs/USER_MANUAL.md)（刷机、按键热键、传游戏、扩展中心、Web 管理台与排错一站式指南）
> - 🧩 **三仓生态**：
>   - **系统底座（本仓）**：[`dengzhan007/FluxOS`](https://github.com/dengzhan007/FluxOS) — 极速引导、裁剪内核、A/B 无损升级与硬件底层调优
>   - **掌机界面与 Web 管理台**：[`dengzhan007/FluxUI`](https://github.com/dengzhan007/FluxUI) — 60 FPS 原生前端、内置模拟器运行器与 `:8080` 无线管理台
>   - **核心与扩展商店**：[`dengzhan007/FluxOS-Extensions`](https://github.com/dengzhan007/FluxOS-Extensions) — 46 个 64 位模拟核心 + SaveDeck / GBAStation 存档同步插件

---

## 为什么选择 FluxOS？

- **1.82 秒秒开即玩**：深度裁剪的系统底座与极速引导管线，从按下开机键到进入游戏列表仅需 **1.82 秒**（热重启低至 **1.79 秒**），配合开机秒续（Fast-Resume）随时拿起随时接着玩。
- **零风险单卡双系统**：系统完全运行在独立 TF 卡上，代码级硬禁止写入掌机内置 eMMC，绝不破坏原厂系统。默认开机进 FluxOS，**开机按住 Back 键**（或直接拔出 TF 卡）即可无缝回到原厂系统，还支持在设置中一键开启双系统共用 TF 卡游戏库与遮罩。
- **超长待机的深度休眠**：支持真正的 S3 深度休眠，离电待机 4 小时以上掉电仅 `0–2%`，短按电源键瞬时唤醒且 Wi-Fi 自动重连。
- **不怕变砖的 A/B 原子升级**：升级包（`.aisupd`）写入独立备用槽位，不触碰启动分区、零 FAT32 损坏风险；更新后自动健康校验，异常时自动回退上一正常版本，并配备硬件看门狗防止重启卡死。
- **贴手顺滑的硬件体验**：
  - **外放与耳机零爆音**：外放与 3.5mm 耳机独立记忆音量，拔插耳机瞬间平滑切换，彻底消除爆音与断音。
  - **细腻的显示与灯效**：支持屏幕刷新率微调（`55–60.5 Hz`）、内存高频锁频防菜单掉帧，以及摇杆 RGB 硬件呼吸灯与电量提示。
  - **多模式 USB-C**：支持开机按住 **HOME 键**一键进入 USB 大容量存储（插线当读卡器传游戏），也可在系统内切换 ADB 调试或 OTG 外接手柄/键鼠。

---

## 三步快速上手

### 1. 烧录 TF 卡（首次使用）
1. 前往 GitHub Actions（`Build Pocket AIS (RK3562)`）或 Releases 下载最新 `fluxos-pocket-ais-*.img.zip` 并解压得到 `.img`。
2. 使用 **balenaEtcher**、**Rufus** 或 `dd` 将镜像烧录到一张独立 TF 卡。
3. 插入 Pocket AIS 开机，首次启动会自动将用户数据分区（`FLUXOS`）扩展至 TF 卡全部剩余空间并进入主界面。

### 2. 无线传游戏与管理
- 在掌机「设置」连接 Wi-Fi 后，用电脑或手机浏览器打开 **`http://<掌机IP>:8080`**，无需拔卡即可上传 ROM / 整合包、在线安装 46 个核心、配置热键、体检 BIOS 与开启云存档。
- 也可以在开机时按住 **HOME 键**进入读卡器模式，插上 USB-C 线直接向 `FLUXOS` 盘符拷贝游戏。

### 3. 一键无损升级（`.aisupd`）
- **浏览器升级（推荐）**：下载最新 `.aisupd` 升级包，在 `:8080` Web 管理台「文件与维护 → OTA 与日志」上传即可自动完成 A/B 槽切换升级。
- **ADB 升级**：
  ```sh
  adb push fluxos-pocket-ais-*.aisupd /tmp/update.aisupd
  adb shell fluxos-update apply /tmp/update.aisupd
  ```

---

## TF 卡 5 分区一览

| 分区 | `PARTLABEL` / 卷标 | 文件系统 | 大小 | 说明 |
| --- | --- | --- | --- | --- |
| `p1` | `boot` / `FLUXOS_BOOT` | FAT32（只读） | 64 MiB | 启动资源、开机 Logo 与充电图标 |
| `p2` | `rootfs` | ext4（只读，A/B 双槽） | 256 MiB（另预留 256 MiB 备用槽） | 系统只读根分区，OTA 原子切槽 |
| `p3` | `userdata` | ext4 | 256 MiB | 系统内部数据分区（`/data`） |
| `p4` | `FLUXOS` / `FLUXOS` | FAT32（首次自动扩容） | 剩余全部空间 | **桌面唯一可见盘符**：游戏、存档、BIOS、遮罩、主题与扩展都在这里 |
| `p5` | `boot_fit` | Raw FIT（A/B 双槽） | 32 MiB（另预留 32 MiB 备用槽） | 内核与设备树裸引导区，OTA 零 FAT32 写入 |

---

## 构建产物说明

每次 `Build Pocket AIS (RK3562)` 工作流产出三组文件：

| 产物名称 | 内容 | 适用场景 |
| --- | --- | --- |
| `fluxos-pocket-ais-image-*` | 全量镜像 `fluxos-pocket-ais-*.img.zip` + `SHA256SUMS` | 新卡首次烧录 |
| `fluxos-pocket-ais-update-*` | 升级包 `fluxos-pocket-ais-*.aisupd` + `SHA256SUMS` | 日常无损 OTA 升级 |
| `fluxos-pocket-ais-uboot-boot-*` | `rk3562-uboot-16m.bin`、独立 4 MiB `uboot.img`、`boot.fit` 与内核模块 | 进阶用户单刷 U-Boot 与调试 |

---

## 相关文档

- **完整使用手册**：[`docs/USER_MANUAL.md`](docs/USER_MANUAL.md)
- **唯一待办清单（SSOT）**：[`docs/TODO.md`](docs/TODO.md)
- **最新验收交接记录**：[`docs/HANDOFF.md`](docs/HANDOFF.md)
