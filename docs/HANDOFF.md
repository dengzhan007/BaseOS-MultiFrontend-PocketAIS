# Pocket AIS FluxOS Run #463 + FluxUI PR #159 实机复核交接单

- **Current Owner**: `Antigravity`（本地 `adb` 实机部署与回归验证）
- **Active Build**:
  - `dengzhan007/FluxOS` Actions **Run #463**（`main @ 3f0c5731`，[Actions Run #463](https://github.com/dengzhan007/FluxOS/actions/runs/52547193866)）
  - 内含 `dengzhan007/FluxUI` Actions **Run #717**（`main @ 860e5e3b`，[PR #159](https://github.com/dengzhan007/FluxUI/pull/159)，CI 全绿）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)（已同步新增 `AveyondFly/distribution_rocknix` 遮罩待办，[FluxOS PR #159](https://github.com/dengzhan007/FluxOS/pull/159)）
- **交接日期**：`2026-12-29`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程零本地编译、零源码修改（本交接单仅做固件刷入与真机复核；编译与 CI 修复均由 `Gemini-Web` 负责）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 本次重点验收（FluxUI PR #159 专项）

### 1. 刷入 Run #463 整合固件、清理 override 与 eMMC 零写入核验
1. 待 `FluxOS` Run #463 绿灯完成后，下载产物并通过 Web OTA 或 TF 卡刷入 Pocket AIS。
2. 删除机内任何历史 override 二进制及旧备份，随后冷启一次：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync'
   ```
3. 冷启后核验 eMMC 零写入与实际运行二进制路径：
   ```powershell
   adb shell 'cat /sys/block/mmcblk0/stat; ls -la /data/fluxui-override/ 2>/dev/null || true; ps | grep fluxui'
   ```

### 2. 动态壁纸降分辨率 FBO + 系统菜单缓存 60 FPS 实测
- **改动说明**：
  - 动态壁纸改为离屏降分辨率 FBO 渲染（`Aurora`/`Starfield`/`Waves` @ `256×192`，`Grid`/`Crt` @ `512×384`）+ `GL_LINEAR` 极简 passthrough blit（缓存 `dynamic_bg_blit_v1.bin`），Mali-G52 片元负载降 4x–16x。
  - 系统菜单（`sys_menu`）静态背景与不透明顶栏（`0xFF0B_0E14`）增加哈希缓存；`bench_present_us` 统计移到 `debug_screenshot` 之前。
- **验收步骤**：
  1. 在主界面开启动态壁纸（分别测试 `Aurora` 与 `Grid` / `Crt`），目视确认**无画面上下倒置、无 R/B 偏色、动效丝滑接近/稳定 60 FPS**。
  2. 打开系统菜单上下快速滚动、切换设置项，确认顶栏不透明且菜单动效流畅。
  3. 抓取运行日志与 `bench` 帧率/耗时数据（如有开启 bench 或查看 `/tmp/fluxui.log`）：
     ```powershell
     adb shell 'tail -n 60 /tmp/fluxui.log; ls -la /mnt/sdcard/.fluxui/shader-cache/ 2>/dev/null || true'
     ```
     确认缓存目录下已生成 `dynamic_bg_v1.bin` 与 `dynamic_bg_blit_v1.bin`。

### 3. 软休眠最暗白灯慢呼吸指示 + 唤醒完整恢复
- **改动说明**：插着 USB-C / 充电时按休眠进入软休眠（保持 ADB 不断连），摇杆灯强制切为**最暗白灯慢呼吸**（`bri 1` + `mode breath_w`，绕过用户关闭灯效或预览锁），与真关机/死机明确区分；拔掉 USB-C 进真 S3 深度休眠时摇杆灯熄灭（`brightness(0)`）。
- **验收步骤**：
  1. **插着 USB-C**，分别在「摇杆灯开启（任意自定义色/彩虹）」与「摇杆灯关闭」两种状态下触发休眠：
     - 确认屏幕熄灭、`/tmp/fluxui.log` 出现 `FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected`；
     - 确认摇杆灯切换为**最暗白灯慢呼吸**，且 `adb shell` 仍可连通；
     - 按键/电源键唤醒后，确认摇杆灯完整恢复到休眠前的灯效、颜色、亮度与开关状态。
  2. **拔掉 USB-C** 触发休眠，确认进入真 S3（摇杆灯完全熄灭），短按电源键可正常唤醒并恢复用户灯效。
  3. 留存日志片段：
     ```powershell
     adb shell 'grep -iE "sleep|wake|soft sleep|led" /tmp/fluxui.log | tail -n 30'
     ```

## 顺手回归项（源自 `docs/TODO.md`，可按时间选测）

- **全量冷启与基础特性**：`160ms` crossfade 无黑闪、`2500ms` 呼吸灯与切平台波谷换色、7 色平台强调色 + Ports 冰白/彩虹灯、三端 `HOME + Vol+/-` 调亮度、SD 卡关机放电（`vcc_sd 150ms`）。
- **局内存档 CRC32 哈希保护**（`FluxUI` PR #135）：改动 `.srm` 后重启游戏确认跳过旧 `.resume.state` 并弹 3 秒 Toast。
- **`baseos_panel` 单次 VPLL 锁频**（`FluxOS` PR #135/#137）：核查 `safe_min_mhz=55000` 及 59.727 / 60.098 Hz 无水波纹。
- **`rk817` `dsoc`/`rsoc` 自动对齐** & **S3 深度休眠过夜功耗** & **`ruffle-leafos`（`Games/flash`）**。

## Execution Report & Open Questions（由 Antigravity 回填）

> 验证完成后请在此处按上述 1–3 项（及顺手回归项）回填 **PASS / FAIL**、关键帧率/日志片段与 eMMC 写计数（`0/0/0/0`），将顶部 `Current Owner` 改回 `Gemini-Web`，并在 `dengzhan007/FluxOS` 提 PR 到 `main`（同时同步勾选 `docs/TODO.md` 中已通过项）。
