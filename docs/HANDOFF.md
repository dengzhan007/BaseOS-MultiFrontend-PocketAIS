# Pocket AIS FluxOS Run #474 + FluxUI PR #161 实机验收交接单

- **Current Owner**: `Antigravity`（等待实机刷入 Run #474、完成联合验收并回填报告交回 `Gemini-Web`）
- **Active Build**:
  - `dengzhan007/FluxOS` Actions **Run #474**（`main @ 180d7b5c1ef0f5cc3999e8977d2761849c466354`，[Actions Run #474](https://github.com/dengzhan007/FluxOS/actions/runs/52652121241)）
  - 内含 `dengzhan007/FluxUI` [PR #161](https://github.com/dengzhan007/FluxUI/pull/161)（`main @ d92ebea6a904c451cd663d009c4cc8fb383c2ecc`，CI [Run #720](https://github.com/dengzhan007/FluxUI/actions/runs/52650356097) 全绿）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)
- **交接日期**：`2026-12-29`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程**零本地编译、零源码修改**（本交接单仅做固件刷入、真机验收与报告回填；任何代码修复均交回 `Gemini-Web` 在云端完成并过 CI）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 本次联合验收项

### 1. 刷入 Run #474 整合固件、清理 override 与 eMMC 零写入核验
1. 下载 `FluxOS` **Run #474** 产物（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`），通过 A/B OTA 刷入 Pocket AIS 并重启切槽。
2. 确认无任何 override 残留、核验新槽位 `BASEOS_BUILD` 与 eMMC 零写入：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync; cat /etc/baseos-release 2>/dev/null || true; cat /sys/block/mmcblk0/stat; ps | grep fluxui'
   ```
3. 记录 `BASEOS_BUILD`、切槽状态、冷启耗时与 eMMC 写计数（必须为 `0/0/0/0`）。

### 2. 软休眠关灯态不闪绿灯复核（FluxUI PR #161）
- **改动说明**：`crates/flux-led/src/lib.rs` 中 `set_soft_sleep_indicator()` 改为先发 `mode breath_w` 再发 `bri 4`，避免 `led_enabled = false`（`bri 0`）状态下进入软休眠时 `baseos-ledd` 先以旧平台颜色点亮一帧导致瞬闪绿灯。
- **验收步骤**：
  1. 保持 USB-C 供电连接；在主界面切换到绿色灯光平台（如 GB/GBA），然后在设置中关闭摇杆灯（`led_enabled = false`，确认灯熄灭）。
  2. 短按电源键（或通过电源菜单）进入软休眠，**目视确认熄灭→进入白灯慢呼吸的瞬间不再出现绿灯瞬闪**，而是直接平滑亮起白灯 `bri 4` 慢呼吸。
  3. 唤醒后确认摇杆灯恢复关闭状态（`bri 0`），再测试开灯状态下进入软休眠与唤醒同样正常。

### 3. ROCKNIX（`AveyondFly/bezels`）10 平台遮罩自动迁移核验（FluxUI PR #161）
- **改动说明**：`tools/fetch_bundled_assets.py` 切换至 `AveyondFly/distribution_rocknix` 使用的 `AveyondFly/bezels` 源，内置 10 张 `1024×768` 遮罩（`gb`/`gbc`/`gba`/`ngp`/`nds`/`fc`/`sfc`/`wsc`/`ws`/`psp`）；`launch.sh` 升级为 `/mnt/sdcard/Bezels/.seeded-rocknix-v1`，OTA 首次启动自动替换旧 dArkOS 遮罩，不触碰 `Bezels/<platform>/` 下用户自定义遮罩。
- **验收步骤**：
  1. 检查 `/mnt/sdcard/Bezels/` 标记文件与 10 张新遮罩是否已自动到位：
     ```powershell
     adb shell 'ls -la /mnt/sdcard/Bezels/.seeded* /mnt/sdcard/Bezels/*.png'
     ```
  2. 确认 10 个文件（`gb.png`、`gbc.png`、`gba.png`、`ngp.png`、`nds.png`、`fc.png`、`sfc.png`、`wsc.png`、`ws.png`、`psp.png`）全部存在且时间戳/大小与新包一致（如 `gb.png` ~5KB、`gba.png` ~33KB、`gbc.png` ~38KB、`fc.png` ~32KB、`sfc.png` ~35KB、`psp.png` ~165KB）。
  3. 二次重启后确认启动耗时未回退（`.seeded-rocknix-v1` 存在时单次 stat 快速跳过）。

### 4. 游戏内遮罩显示与 `AspectFit` / `SmartInteger` 镂空贴合复核（FluxUI PR #161）
- **改动说明**：`crates/flux-libretro/src/video.rs` 中 `compute_dest_rect_with_align()` 在 `ViewportAlign::Auto` 且存在匹配画布的 `BezelHole` 时，`AspectMode::AspectFit` 按镂空矩形 `(hole.w, hole.h)` 等比缩放并偏移至 `(hole.x, hole.y)`，避免 ROCKNIX 整数倍镂空遮罩在默认「保持比例」模式下裁切游戏边缘。
- **验收步骤**：
  1. 开启全局「遮罩叠加」，分别启动 **GBA**、**GB 或 GBC**、**FC 或 SFC** 游戏各 1 款：
     - 在默认 **「保持比例（AspectFit）」** 与 **「智能点对点（SmartInteger）」** 两种模式下目视检查：画面四周精准贴合遮罩镂空框，**无 HUD/文字被遮罩裁切**，无错位或黑边畸变。
     - 切换 **「满屏（Full）」** 或关闭遮罩后，画面恢复全屏/正常比例。
  2. 若卡内有 **PSP**（或 **NDS** / **WSC**）游戏，抽测 1 款确认 PSP 遮罩自动缩放贴合 `1024×580` 镂空且无拉伸变形。

---

## 实机验收回填区（供 Antigravity 填写）

- **测试设备**：Pocket AIS (RK3562)
- **实刷固件**：Run #474（`BASEOS_BUILD` = `TBD`）
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：`TBD`
- **各项结果**：
  1. OTA 刷入 / override 清理 / eMMC 零写入：`[PENDING]`
  2. 关灯态软休眠无绿灯瞬闪：`[PENDING]`
  3. ROCKNIX 10 平台遮罩自动迁移（`.seeded-rocknix-v1`）：`[PENDING]`
  4. 游戏内遮罩显示与 `AspectFit` / `SmartInteger` 镂空贴合：`[PENDING]`
- **问题 / 观察记录**：
  - （待填写）
