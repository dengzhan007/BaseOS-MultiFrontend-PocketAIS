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
