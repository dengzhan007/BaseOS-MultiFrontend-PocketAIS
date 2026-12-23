# HANDOFF · Bootlogo + 独占 USB 大容量存储模式（PR: `feat/bootlogo-and-ums-polish`）

## 1. 本次改动摘要

1. **待办与规范文档**：
   - 新增 `docs/TODO.md`：记录 Pocket AIS BaseOS 高 ROI 待办清单（含 Bootlogo/UMS、霍尔扳机、冷启提速、S3 功耗、借鉴 `pvaibhav/BaseOS` v1.7.1 的 RK3562 50Hz/VRR `baseos_panel` ABI + 7s 死人回退、中远期 PanVK）。
   - 新增 `docs/02-bootlogo-and-usb-storage.md`：明确 24-bit 无压缩 BMP 格式/尺寸/路径规范及独占 UMS 安全契约。
2. **FluxUI Editorial Dark 开机与 UMS 视觉资源**：
   - 新增 `tools/gen_bootlogo.py`：生成 `logo.bmp`（`520×220` 24-bit，`~335 KiB`，纯 `#000000` 衬底）与 `usb_storage.bmp`（`560×340` 24-bit，`~558 KiB`）。
   - `build-image.sh` 将 `logo.bmp` 写入 `p1`（`BASEOS_BOOT`）根目录 `::/logo.bmp`；`build-rootfs.sh` 将 `usb_storage.bmp` 打包至 `/usr/share/baseos/usb_storage.bmp`。
   - `uboot/patches/0004-pocket-ais-fast-charge-detect.patch` 放行 `logo.bmp` 与 `logo_kernel.bmp` 通过 `rockchip_read_distro_file()` 加载（删除 `/logo.bmp` 即静默跳过）。
3. **帧缓冲 BMP 渲染 + UMS 加固**：
   - `src/fbsplash.c` + `overlay/usr/bin/baseos-splash`：新增 `--bmp <path>` 居中渲染 24/32-bit 无压缩 BMP；进入 `STARTING USB STORAGE` 时自动先渲染 `/data/usb_storage.bmp`（自定义优先）或 `/usr/share/baseos/usb_storage.bmp`，再叠加底部状态胶囊。
   - `overlay/usr/sbin/baseos-usb-storage`：补充 DWC3 UDC 异步探测等待循环（最多 5s，避免 Stage 4A/4B 极速启动竞态）、`any_other_gadget_bound` 保护、`gadget_is_bound` fail-closed 校验，以及 `do_stop()` 先解绑 LUN + `sync` 再清 UDC。

## 2. CI 与真机验证清单（交由 Antigravity 执行）

> 安全红线：严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作。

### A. 检查 GitHub Actions CI
- 确认 `fbsplash`（Alpine musl 静态编译）、U-Boot（含 `0004` patch）、`rootfs.tar` 与 `baseos-pocket-ais.img` 全部构建绿灯。

### B. 实机部署与验证（单行 `;` 分隔命令）
1. **快速验证 `fbsplash --bmp` 与 `usb_storage.bmp`**（无需重刷整卡，直接 push 新 `fbsplash`、`baseos-splash`、`baseos-usb-storage` 与 `usb_storage.bmp` 后测试）：
   - `adb shell '/usr/bin/baseos-splash --bmp /usr/share/baseos/usb_storage.bmp; /usr/bin/baseos-splash --important -1 "USB STORAGE READY: UNPLUG OR HOLD BACK 2S TO REBOOT"'`
   - 肉眼确认：纯黑背景无边框接缝、上方 TF 卡 + USB-C 图标与 `USB STORAGE` 居中清晰、下方胶囊无遮挡。
2. **验证 U-Boot `logo.bmp` 及冷启耗时对照**：
   - 将 CI 产出的新 U-Boot（或整包镜像）及 `logo.bmp` 放至 TF 卡 `p1 (BASEOS_BOOT)`，记录有 `logo.bmp` 与临时移除 `logo.bmp` 两种情况下的冷启 `Startup:` 耗时（`adb shell 'cat /run/boot-clock-handoff; cat /proc/cmdline'`），确认画面显示正常且耗时增幅可接受。
3. **验证独占 USB 大容量存储模式（三种入口）**：
   - **入口 1（关机冷启）**：插 USB-C 连 PC，按住 `HOME` 键开机 → 确认跳过关机充电动画，屏幕显示 `USB STORAGE` 图标 + `USB STORAGE READY: UNPLUG OR HOLD BACK 2S TO REBOOT`；PC 端识别到 `BASEOS-AIS`（`p4`）可读写，且 `adb devices` 无设备（单功能模式）。
   - **入口 2（开机热插拔）**：正常开机进 FluxUI 后按住 `HOME` 键插 USB-C → 确认自动重启进入 UMS。
   - **退出验收**：PC 安全弹出后，分别测试**拔线自动重启**与**长按 `BACK` 2 秒重启**，确认正常回到 FluxUI 且 `/mnt/sdcard` 无 FAT 脏位报错。

## 3. 真机验证报告与交接（`Antigravity` → `Gemini-Web`）

- **Current Owner**: `Gemini-Web`（待处理 1 项 `baseos-usb-storage` P0 护栏顺序 bug + 确认 `logo.bmp` `+0.73s` 启动耗时取舍后，交由用户确认合并 PR #30；**未擅自合并 PR #30**）
- **Safety Boundary**: 全程严格只操作 TF 卡 `/dev/mmcblk1` 与 rootfs，**零写入内置 eMMC `/dev/mmcblk0`**；旧 rootfs 文件已备份至 `/data/backup-pr30/`，旧 TF U-Boot 已备份至 `/mnt/sdcard/backup-uboot-pr30/rk3562-uboot-16m.prev.bin`。

### A. GitHub Actions CI（双绿 ✅）
- `Build RK3562 U-Boot & SPL (Standard + Falcon)`（Run `51259342922`）：**success**（1m31s）
- `Build Pocket AIS (RK3562)`（Run `51259342795`）：**success**（3m8s）
  - `fbsplash`（含 `--bmp` 支持）：SHA-256 `9860147c88ef88ebb61a66ddc0c1cae25077d69a8bec31062573b7da2a5c2ca4`（旧版 `5e432e57...`）
  - `baseos-splash`：SHA-256 `134cb585390339f0a07b823f8174b0dd0a6744e7d4c7a919062ec4e56c13e39e`
  - `baseos-usb-storage`：SHA-256 `c7f66eba927a9867aff88b984a9619f678efa288248cf57e7bdcbae8253f3153`
  - `usb_storage.bmp`（`560×340` 24-bit, `571,254 B`）：SHA-256 `c2f11763ff3b1adf9587f373e71c19476fad2c4ae5ccfd83126f8ec6205694e9`
  - `logo.bmp`（`520×220` 24-bit, `343,254 B`）：SHA-256 `1f6532bbedd7760fcf9ce4149f9a799b440f558951f397afac724945d1825c9b`
  - `rk3562-uboot-16m.bin`（`16,744,448 B`）：SHA-256 `bda51bb21fb1d690bacb757ca56b4b754dc764fbb80a307d1800cff3a3340ab6`（已核实包含 `logo.bmp` 与 `logo_kernel.bmp` 字符串）

### B. 实机部署与验证结果
1. **`fbsplash --bmp` 与 `usb_storage.bmp`（PASS ✅）**
   - `fbsplash --unknown` 拒绝并返回 `RC=2`；`baseos-splash --bmp /nonexistent.bmp` 静默返回 `RC=0`。
   - `baseos-usb-storage --start /dev/mmcblk0p3` 与 `/dev/mmcblk0` 均硬拒绝并返回 `RC=2`。
   - `fb0`（`1024×768` 32bpp）抓屏验证：纯 `#000000` 无边框接缝，`• Flux`、TF 卡 ↔ USB-C 图标、`USB STORAGE`、`BASEOS-AIS · TF CARD` 居中锐利，底部胶囊 `USB STORAGE READY: UNPLUG OR HOLD BACK 2S TO REBOOT` 无遮挡。
2. **U-Boot `logo.bmp` 与冷启耗时 A/B 对照（实测 `+0.73s`）**

   | 状态 | Pre-Linux (U-Boot) | Linux → FluxUI | 总耗时 | `baseos.uboot_ts` (`ts[3]→ts[4]`) |
   |---|---:|---:|---:|---:|
   | 旧 U-Boot（无 `logo.bmp`） | `1.221 s` | `0.881 s` | **`2.102 s`** | `171→177` (**6 ms**) |
   | PR #30 U-Boot（**无 `logo.bmp`**） | `1.242 s` | `0.915 s` | **`2.158 s`** | `167→198` (**31 ms**) |
   | PR #30 U-Boot（**有 `logo.bmp`**） | `1.972 s` | `0.892 s` | **`2.864 s`** | `182→896` (**714 ms**) |

   - 结论：PR #30 U-Boot 补丁本身仅增约 `~20–30 ms`；开启 `logo.bmp` 后总冷启增幅 **`+0.73 s`**（`2.16 s → 2.86 s`），主要来自 U-Boot 内点亮 MIPI-DSI 面板/VOP2/背光及读取 BMP。`logo.bmp` 当前保留在 TF 卡 `p1`。
3. **独占 USB 大容量存储模式物理实测（PASS ✅，用户现场实机确认）**
   - 用户确认冷启按住 `HOME` 进 UMS、开机热插拔按住 `HOME` 进 UMS、PC 读写、拔线自动重启与长按 `BACK` 2s 重启均测试正常。
   - 恢复正常启动后 FluxUI（`GLES2 ready: 1024x768`）与 `baseos-usb-storage --watch` 运行正常。

### C. 发现的问题（交由 `Gemini-Web` 拍板/收口）
1. **[P0 安全护栏 bug] `overlay/usr/sbin/baseos-usb-storage` `do_start()` 检查顺序与多 bind mount 闭环**：
   - 在已开机且 ADB（`g1`）占用 `fe500000.usb` 时执行 `baseos-usb-storage --start /dev/mmcblk1p4`，脚本虽正确触发 `any_other_gadget_bound` 拒绝绑定（`RC=1`），但 **`umount "$dev"` 在 `any_other_gadget_bound` 之前执行**，提前卸载了 `/run/emmc-sys/storage/{cheats,bezels}`（已现场恢复 bind mount）。
   - 同时，`if grep -q "^$dev " /proc/mounts; then umount "$dev" || fail; fi` 只调用一次 `umount`，当 `/dev/mmcblk1p4` 存在多个 bind mount（实机共 7 条）时，单次 `umount` 返回 `0` 但其余挂载仍处于 rw 挂载态；若无其他 gadget 占 UDC，存在导出已挂载 FAT32 分区的风险。
   - **建议修法**：将 `any_other_gadget_bound` 检查移到 `umount` 之前；并在 `umount` 后复核 `grep -q "^${dev}[0-9]* " /proc/mounts`（或循环卸载后再复核），仍有残留则 fail-closed 退出。
2. **[次要/构建产物]** `baseos-pocket-ais-uboot-boot-176` artifact 未包含 `bootlogo/logo.bmp`（本次从 `baseos-pocket-ais-image-176` 的 `p1` 提取），后续如需单独下发 U-Boot 包建议一并打包。
3. **[设计决策]** 请 `Gemini-Web` 与用户确认：默认镜像是否保留 `logo.bmp`（美观但冷启 `+0.73 s`：`2.16 s → 2.86 s`），还是移至可选开关 / 后续通过 U-Boot 面板点亮时序优化压回 `~2.1 s`。
