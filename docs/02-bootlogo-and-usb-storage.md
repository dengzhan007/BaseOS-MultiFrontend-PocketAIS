# 02. Bootlogo 规范与独占式 USB 大容量存储模式

## 1. Bootlogo 实现与格式要求

Pocket AIS（`1024×768` 4:3 IPS）沿用“零闪屏、零用户态额外开销”的静态开机画面策略：

- **正常冷启链路**：U-Boot 通过 `CONFIG_ROCKCHIP_DISTRO_LOGO=y` 从 `p1`（`BASEOS_BOOT` FAT32 分区）读取 `/logo.bmp` 并居中显示在 `#000000` 画布上；Linux 正常启动过程中不运行 `fbsplash`，直到 FluxUI 绘制首帧完成接管。
- **内置默认画面**：由 `tools/gen_bootlogo.py` 在构建阶段自动生成，风格与 `tools/gen_charge_bmp.py`（FluxUI Editorial Dark）完全统一：
  - `logo.bmp`：`520×220` 24-bit 无压缩 BMP（约 `335 KiB`，纯 `#000000` 衬底），比全屏 `1024×768` BMP（`2.25 MiB`）小约 7 倍，U-Boot 从 FAT32 读取更快且视觉无接缝。
  - `usb_storage.bmp`：`560×340` 24-bit 无压缩 BMP（约 `558 KiB`），打包进根文件系统 `/usr/share/baseos/usb_storage.bmp`，用于独占式 USB 存储模式主视觉。

### 用户自定义 Bootlogo 要求

| 项目 | 要求 |
|---|---|
| 文件路径 | TF 卡 `p1`（`BASEOS_BOOT`）根目录 `/logo.bmp`（如需覆盖 USB 存储模式画面，可放到 `/data/usb_storage.bmp`） |
| 图片格式 | 标准 Windows **24-bit 无压缩 BMP**（`BI_RGB`，支持 bottom-up 或 top-down；不支持 RLE 压缩、PNG 或 JPEG） |
| 分辨率 | 最大 `1024×768`（推荐 `1024×768` 全屏，或纯 `#000000` 背景的居中局部图以缩短 U-Boot 读取耗时） |
| 文件体积 | 建议 `<= 2.5 MiB`（`1024×768×3 + 54 ≈ 2.25 MiB`） |
| 禁用开关 | 删除 `p1` 上的 `/logo.bmp` 即可静默跳过 U-Boot 开机图，不影响正常启动 |

## 2. 异常状态与 USB 存储模式画面（`fbsplash`）

`fbsplash` / `baseos-splash` 仅在维护或异常状态绘制，不参与普通冷启：

```sh
baseos-splash --bmp /usr/share/baseos/usb_storage.bmp          # 清屏为 #000000 并居中绘制 BMP
baseos-splash --important -1 "STARTING USB STORAGE"            # 在底部叠加状态胶囊（保留上方画面）
baseos-splash --important 45 "EXPANDING STORAGE"               # 带进度条的底部状态胶囊
```

- `--bmp <path>` 渲染完成后会清除 `/run/baseos-splash-under` 缓存；随后连续调用 `--important` 胶囊提示时，新胶囊会自动无痕还原旧胶囊覆盖的区域，避免短文案叠在长文案上产生残影。

## 3. 独占式 USB 大容量存储模式（UMS）

为避免 Linux 与 PC 同时写入 TF 卡数据分区导致 FAT32/exFAT 损坏，Pocket AIS 的 USB 存储模式采用**独占维护启动**：

### 触发方式（二选一）
1. **关机冷启触发**：先插好连接电脑的 USB-C 数据线，再按住 **`HOME` 键** 开机。U-Boot（`0003-pocket-ais-home-key-usb-storage.patch`）采样 `GPIO1_D4` 跳过关机充电动画，向内核注入 `baseos.usb_storage=1`。
2. **开机热插拔触发**：正常运行时按住 **`HOME` 键** 插入 USB-C 数据线，`baseos-usb-storage --watch` 写入 `/data/usb-storage-next-boot` 并自动重启进入 UMS。

### 运行与安全机制
- **单功能 Gadget，禁用 ADB**：进入 UMS 后，`rcS` 跳过挂载 `/mnt/sdcard`（`/dev/mmcblk1p4`），`usb-gadget-adb` 检测到 `/run/usb-storage-device` 后不启动 `ewdbd`、不抢占 DWC3 UDC；`baseos-usb-storage` 仅向 configfs 暴露单一 `mass_storage.usb0`（VID/PID `0x2207:0x0010`），避免 Windows 复合设备枚举异常。
- **严格锁定 TF 卡**：`refuse_emmc()` 硬拒绝 `/dev/mmcblk0*`，任何情况下不会暴露内置 eMMC。
- **Fail-closed 校验**：导出前确认目标分区未挂载、等待 DWC3 UDC 就绪（最多 5s）并在写入 `UDC` 后校验绑定生效，失败即置 `/run/usb-storage-failed`。
- **退出流程**：先在电脑端**安全弹出**磁盘，随后**拔掉 USB-C 线**或**长按 `BACK` 键 2 秒**，`frontend-session` 自动卸载 LUN、同步缓存并重启恢复正常模式。
