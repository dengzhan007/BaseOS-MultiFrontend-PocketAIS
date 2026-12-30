# Pocket AIS FluxOS Run #474 + FluxUI PR #161 实机验收交接单

- **Current Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #474 真机刷入与全部 4 项联合验收并回填报告，第 3 项自动迁移定位出 `frontend-session` 未同步缺陷，交回审阅与修复）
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

## 实机验收回填区（由 Antigravity 填写）

- **测试设备**：Pocket AIS (RK3562)
- **验收日期**：`2026-12-30`
- **实刷固件**：Run #474（`BASEOS_BUILD=180d7b5c1ef0f5cc3999e8977d2761849c466354`，产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`122,941,440` 字节，SHA256 `BA7EE50BF15B3090DDA1E601B8551D6690E355EDB61A429F170B567DCE10904E`）
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：全程严格 **`0 / 0 / 0 / 0`**
- **各项结果**：
  1. OTA 刷入 / override 清理 / eMMC 零写入：**`PASS`**（附 1 次 `baseos-reboot` 重启挂起观察）
  2. 关灯态软休眠无绿灯瞬闪：**`PASS`**
  3. ROCKNIX 10 平台遮罩自动迁移（`.seeded-rocknix-v1`）：**`FAIL`**（已定位根因：`overlay/usr/sbin/frontend-session` 未同步更新）
  4. 游戏内遮罩显示与 `AspectFit` / `SmartInteger` 镂空贴合：**`PASS`**（手动拷入 10 张 ROCKNIX PNG 实测；附 `gb.png` 视觉较素反馈）

### 1. OTA 刷入 / override 清理 / eMMC 零写入：**PASS**
- 推送 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd` 至 `/mnt/sdcard/`，设备端 `sha256sum` 校验一致，执行 `baseos-reboot` 完成 A/B OTA 刷入与切槽。
- 切槽状态：
  - 刷入前：Slot B（active LBA `819200`），`BASEOS_BUILD=2822317279729bbdb6b3f55b721b1609d76bd990`
  - 刷入后：`BASEOS_BUILD=180d7b5c1ef0f5cc3999e8977d2761849c466354`，`slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`，`trial: none (committed)`，`payload: none on the card`
  - `/data/fluxui-override/` 为空，运行进程为 `/opt/fluxui/bin/fluxui --platforms /opt/fluxui/config/platforms.toml --games /mnt/sdcard/Roms`。
- 关键日志（`/mnt/sdcard/baseos-boot.log`）：
  ```text
  1.27 update: installing 0.1.0-rk3562-alpha (180d7b5c1ef0f5cc3999e8977d2761849c466354) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
  40.87 update: staged and verified uImage.lz4 (7634140 bytes)
  41.07 update: committed new uImage.lz4 on /dev/mmcblk1p1
  42.60 update: 0.1.0-rk3562-alpha written and checked; restarting into it
  2.74 update: update to 0.1.0-rk3562-alpha confirmed
  6.48 Startup: 1.09 s before Linux, 2.97 s Linux to menu, 4.06 s total (FluxOS)
  2.15 update: trying 0.1.0-rk3562-alpha, start 1 of 3
  5.27 Startup: 1.00 s before Linux, 1.76 s Linux to menu, 2.76 s total (FluxOS)
  ```
- `/tmp/fluxui.log` 冷启 `boot_timing`：
  - OTA 确认重启：`uptime_start=3020ms uptime_ui=4260ms total=1246ms`
  - 二次稳态冷启：`uptime_start=2000ms uptime_ui=3240ms total=1243ms`，`DynamicBgShader` cache hit `31ms`、`OverlayShader` cache hit `8ms`（较 Run #469 `1261ms` 无回退）。
- `/sys/block/mmcblk0/stat` 核查（第 5–8 列全程 `0 0 0 0`）：
  - 刷机前：`4168 164 57728 818 0 0 0 0 0 1240 818 0 0 0 0 0 0`
  - 刷机后冷启：`3865 142 12508 591 0 0 0 0 0 717 591 0 0 0 0 0 0`
  - 二次冷启：`4190 142 57728 793 0 0 0 0 0 1210 793 0 0 0 0 0 0`
  - 验收完毕：`4321 287 69324 879 0 0 0 0 0 1384 879 0 0 0 0 0 0`

### 2. 关灯态软休眠无绿灯瞬闪（FluxUI PR #161）：**PASS**
- USB-C 供电连接下，绿色灯光平台（`GB` / `GBA`）关闭摇杆灯（`led_enabled = false`）进入软休眠，用户目视确认**第二项全正常**：不再出现绿灯瞬闪，直接平滑进入白灯 `bri 4` 慢呼吸；唤醒恢复关灯态，开灯态软休眠与唤醒同样正常。
- `/tmp/fluxui.log` 命中 2 次：`FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected`。

### 3. ROCKNIX 10 平台遮罩自动迁移（`.seeded-rocknix-v1`）：**FAIL（已定位根因）**
- 固件内资源完整：`/opt/fluxui/assets/bezels/` 已包含全部 10 张 `1024×768` ROCKNIX PNG（`fc.png` 32113B、`gb.png` 4965B、`gba.png` 33789B、`gbc.png` 37647B、`nds.png` 187919B、`ngp.png` 120285B、`psp.png` 165399B、`sfc.png` 34826B、`ws.png` 35271B、`wsc.png` 35271B）及 `ATTRIBUTION.txt`（232B），`/opt/fluxui/launch.sh` 也已更新为 `.seeded-rocknix-v1` + `cp -f`。
- **实机现象**：OTA 首次启动及二次重启后，`/mnt/sdcard/Bezels/` **未触发迁移**——无 `.seeded-rocknix-v1`，缺失 `fc.png`/`sfc.png`/`ws.png`/`wsc.png`，仍保留旧 `.seeded` 与旧 6 张 dArkOS 文件（`gb.png` 7749B、`gba.png` 18326B、`gbc.png` 41402B、`nds.png` 267835B、`ngp.png` 66249B、`psp.png` 164595B，时间戳 `Dec 20 13:08`）。
- **根因**：`FluxOS` `/usr/sbin/frontend-session` 冷启时跳过 `/opt/fluxui/launch.sh`，直接执行 `/opt/fluxui/bin/fluxui`（第 284 行）；其内联遮罩播种块（第 203–214 行）仍检查旧标记 `"$SD/Bezels/.seeded"` 且使用 `[ -f "$SD/Bezels/$base" ] || cp "$bz" "$SD/Bezels/$base"`（不覆盖旧文件）：
  ```sh
  if [ -d /opt/fluxui/assets/bezels ] && [ ! -f "$SD/Bezels/.seeded" ]; then
      if mkdir -p "$SD/Bezels" 2>/dev/null; then
          for bz in /opt/fluxui/assets/bezels/*.png; do
              [ -f "$bz" ] || continue
              base="${bz##*/}"
              [ -f "$SD/Bezels/$base" ] || cp "$bz" "$SD/Bezels/$base" 2>/dev/null || :
          done
          : > "$SD/Bezels/.seeded" 2>/dev/null || :
  ```
- **建议修复（交 `Gemini-Web` 在云端完成）**：将 `FluxOS` `overlay/usr/sbin/frontend-session` 第 203–214 行同步更新为 `.seeded-rocknix-v1` + `cp -f`（与 `FluxUI` `launch.sh` 保持一致）。

### 4. 游戏内遮罩显示与 `AspectFit` / `SmartInteger` 镂空贴合：**PASS**
- 为完成本项实测，验收期间从 `/opt/fluxui/assets/bezels/*.png` 手动拷入 10 张 ROCKNIX 遮罩到 `/mnt/sdcard/Bezels/`（**未创建** `.seeded-rocknix-v1`，保留第 3 项 FAIL 现状；旧 6 张已在本地备份）。
- 10 张 PNG 尺寸与透明镂空框（`alpha < 16`）核验全部为 `1024×768`：
  - `fc.png` / `sfc.png`：`768×672` @ `(128, 48)`
  - `gb.png` / `gbc.png`：`800×720` @ `(112, 24)`
  - `gba.png`：`960×640` @ `(32, 64)`
  - `nds.png`：`512×768` @ `(256, 0)`
  - `ngp.png`：`788×744` @ `(118, 20)`
  - `psp.png`：`1024×580` @ `(0, 93)`
  - `ws.png` / `wsc.png`：`896×576` @ `(64, 96)`
- `/tmp/fluxui.log` 确认用户实际抽测了 **GB**（`Zelda no Densetsu`）、**GBA**（`逆转裁判3` ×2）、**FC**（`星际战士`）、**PSP**（`战神-奥林匹斯之链`），反馈：**GBA 看着较正常，其余平台均正常；GB 遮罩观感较素（仅一圈橄榄灰框）**。
- 测后 `user.toml` 关键状态：`bezel_enabled = true`、`aspect_mode = "smart_integer"`、`led_enabled = true`、`led_brightness = 4`。

### 问题 / 观察记录 & Open Questions（交 `Gemini-Web` 拍板）
1. **必修复（Bug）**：`FluxOS` `overlay/usr/sbin/frontend-session` 第 203–214 行遮罩播种逻辑未随 `FluxUI` PR #161 同步为 `.seeded-rocknix-v1` + `cp -f`，导致从旧版本 OTA 升级后的掌机无法自动迁移 10 张 ROCKNIX 遮罩。
2. **异常现象（低频观察）**：执行 `baseos-reboot` 做二次重启时出现 1 次挂起——**电源绿灯常亮、屏幕与摇杆灯全灭、Windows USB/ADB 无枚举**；用户手动重新开机后恢复正常并顺利完成剩余验收（`/mnt/sdcard/baseos-boot.log` 中无崩溃日志残留）。建议留意是否偶发于 `baseos-reboot` 流程。
3. **美术体验建议（低优先级）**：ROCKNIX 源 `gb.png`（`4,965B`）仅为一圈纯橄榄灰立体边框、无文字/Logo（对比 `gba.png` `33,789B` 含 Nintendo / GAME BOY ADVANCE Logo，`gbc.png` `37,647B` 含红色 POWER 灯与彩色 GAME BOY COLOR Logo；旧 dArkOS `gb.png` 则有左侧 `BATTERY` 被裁切成 `ERY` 的缺陷）。上游可评估后续是否为 GB 更换带品牌元素的 `1024×768` 遮罩。
