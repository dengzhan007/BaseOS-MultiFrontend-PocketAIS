# Pocket AIS FluxOS Run #446 全量实机复核交接单

- **Current Owner**: `Antigravity`（本地 `adb` 实机部署与回归验证）
- **Active Build**: `dengzhan007/FluxOS` Actions **Run #446**（`main @ 111f0cb4`，含 `FluxOS` PR #147–#151 + `FluxUI` PR #140–#149）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)（全部 6 项真机待复核任务）
- **历史基线参考**：Wave 1–4 冷启动优化已收官归档（`FluxUI total 1334–1338ms`，`uptime_ui ~2520ms`，eMMC 写计数 `0/0/0/0`，见 git 历史提交 `111f0cb4` 之前的 `docs/HANDOFF.md`）。
- **交接日期**：`2026-12-28`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程零本地编译、零源码修改（本交接单仅做固件刷入与真机复核）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 实机复核任务清单（共 6 项）

### 1. 刷入 Run #446 整合固件、清理 override 与新特性验收
1. 下载 `FluxOS` Run #446 产物并通过 Web OTA 或 TF 卡刷入 Pocket AIS。
2. 删除机内历史 override 二进制及旧备份，随后冷启一次：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync'
   ```
3. 冷启后核验 eMMC 零写入与版本运行状态：
   ```powershell
   adb shell 'cat /sys/block/mmcblk0/stat; ls -la /data/fluxui-override/ 2>/dev/null || true; cat /run/boot-first-frame 2>/dev/null || true'
   ```
4. 实机目视与按键复核：
   - **冷启过渡**：`160ms` crossfade 淡入无黑闪。
   - **摇杆灯与呼吸节奏**：默认开机呼吸周期 `2500ms`；切平台在熄灭波谷处换色（不在亮灯中途突兀跳色）；唤醒 / 音频超时后保持当前灯效模式。
   - **7 色强调色与 Ports 冰白 + 彩虹灯**：检查平台列表相邻平台无同色；Ports 平台为冰白强调色 + 默认彩虹摇杆灯；在端内设置与 Web 管理台测试任意平台自定义摇杆灯（含彩虹）。
   - **全局 `HOME + 音量键` 调亮度**：分别在**主界面**、**直启核心**（如 GBA）、**外置模拟器**（如 PPSSPP / SS）中按 `HOME + Vol+/-`，确认亮度条弹出且亮度生效、不误触 `HOME` 菜单；打开帮助页核对热键说明已更新。
   - **SD 卡关机掉电放电（`FluxOS` PR #150）**：执行 2 次关机再开机，确认无卡死、无掉卡、无 FAT 报错。

### 2. 局内存档 CRC32 哈希保护（`FluxUI` PR #135）
1. 启动任一直启游戏（如 GBA）并正常退出，生成 `.resume.state` 与 `.guard.json`。
2. 通过 `adb` 或 Web/SMB 改动该游戏对应的 `.srm`（至少改 1 字节，或先备份再写入测试字节，测完还原）：
   ```powershell
   adb shell 'ls -la /mnt/sdcard/Saves/*/*.guard.json 2>/dev/null | head -n 10'
   ```
3. 重新进入该游戏，确认跳过旧 `.resume.state`（从局内存档正常启动）并弹出 3 秒 Toast：**「检测到局内存档已更新，已跳过旧自动存档」**。

### 3. `baseos_panel` 实时刷新率单次 VPLL 锁频复核（`FluxOS` PR #135 / #137）
1. 核对面板刷新率 sysfs 参数（确认 `safe_min_mhz=55000`）：
   ```powershell
   adb shell 'cat /sys/kernel/baseos_panel/info /sys/kernel/baseos_panel/safe_min_mhz /sys/kernel/baseos_panel/refresh_mhz 2>/dev/null'
   ```
2. 实机测试切至 **59.727 Hz（GBA）** 与 **60.098 Hz（FC/SFC NTSC）**，目视确认无画面偏移、无水波纹/失步，退出游戏后恢复出厂 `59.85 Hz`。

### 4. `rk817` 电量 `dsoc`/`rsoc` 冷启自动对齐（`FluxOS` PR #135 `0010` 补丁）
1. 冷启后抓取 `rk817` 电量日志与当前节点值：
   ```powershell
   adb shell 'dmesg | grep -iE "rk817|dsoc|rsoc|battery"; cat /sys/class/power_supply/battery/capacity /sys/class/power_supply/battery/voltage_now 2>/dev/null'
   ```
2. 确认若存在 `dsoc` 与健康 `rsoc` 偏差 ≥ 25%，已触发一次性自动对齐；若当前本来已一致，记录当前 `capacity` / `voltage_now` 实测值。

### 5. S3 深度休眠待机功耗实测
1. 拔掉 USB-C，记录休眠前电量百分比与时间，进入 S3 深度休眠静置 **2 小时以上（或过夜）**。
2. 唤醒后记录剩余电量、计算每小时掉电率，并验证唤醒后 **Wi-Fi（`aic8800_fdrv`）**、**音频（RK817）**、**UART1 摇杆灯** 与 **手柄按键** 均完整恢复：
   ```powershell
   adb shell 'dmesg | grep -iE "suspend|resume|aic8800|rk817|uart|joystick" | tail -n 40'
   ```

### 6. `ruffle-leafos`（Flash 平台 `Games/flash`）实机复核
1. 放入至少 1 个测试 `.swf` 到 `/mnt/sdcard/Games/flash/`，在 FluxUI 中启动 `flash` 平台游戏。
2. 验证运行流畅度及 `HOME` / `BACK` 按键退出回 FluxUI 是否正常。

## Execution Report & Open Questions（由 Antigravity 回填）

> 验证完成后请在此处按 1–6 项回填 **PASS / FAIL**、关键日志片段与 eMMC 写计数（`0/0/0/0`），将顶部 `Current Owner` 改回 `Gemini-Web`，并在 `dengzhan007/FluxOS` 提 PR 到 `main`（同时同步勾选 `docs/TODO.md` 中已通过项）。
