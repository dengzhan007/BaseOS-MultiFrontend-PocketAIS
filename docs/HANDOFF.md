# Pocket AIS FluxOS Run #469 + FluxUI PR #160 / FluxOS PR #162 实机复核交接单

- **Current Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #469 真机刷入与全部 4 项专项验收并回填报告，交回审阅）
- **Active Build**:
  - `dengzhan007/FluxOS` Actions **Run #469**（`main @ 2822317279729bbdb6b3f55b721b1609d76bd990`，[Actions Run #469](https://github.com/dengzhan007/FluxOS/actions/runs/52622114125)，已全绿）
  - 内含 `dengzhan007/FluxOS` [PR #162](https://github.com/dengzhan007/FluxOS/pull/162)（`overlay/usr/sbin/frontend-session` 彻底移除诊断页面兜底，改为自动重拉 + 连续崩溃重启）
  - 内含 `dengzhan007/FluxUI` [PR #160](https://github.com/dengzhan007/FluxUI/pull/160)（`main @ 85acea5fe649196722ad03b5d0a7c2c18512965d`，CI [Run #718](https://github.com/dengzhan007/FluxUI/actions/runs/52557963478) 全绿）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)
- **交接日期**：`2026-12-29`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程**零本地编译、零源码修改**（本交接单仅做固件刷入、真机验收与报告回填；任何代码修复均交回 `Gemini-Web` 在云端完成并过 CI）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 本次重点验收

### 1. 刷入 Run #469 整合固件、清理 override 与 eMMC 零写入核验
1. 下载 `FluxOS` **Run #469** 产物（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`），通过 A/B OTA 刷入 Pocket AIS 并重启切槽。
2. 确认无任何 override 残留并核验实际运行二进制与新槽位 `BASEOS_BUILD`：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync; cat /etc/baseos-release 2>/dev/null || true; cat /sys/block/mmcblk0/stat; ps | grep fluxui'
   ```
3. 记录 `BASEOS_BUILD`、切槽前后槽位状态、冷启耗时与 eMMC 零写入证据。

### 2. 动态壁纸 `highp float` + 60 FPS 长期流畅度复核（FluxUI PR #160）
- **改动说明**：
  - `dynamic_bg.rs` 片段着色器升为 `highp float`（带 `#ifdef GL_FRAGMENT_PRECISION_HIGH` 保护），着色器缓存名升级为 `dynamic_bg_v2.bin`（避免命中旧 fp16 缓存）。
  - `layout.rs` 默认 `effective_shader_fps()` 从 `30` 提至 `60`；`state.rs` 在 `fps >= 60` 时改用 `Duration::ZERO` 对齐每次 VSync，且 `time_secs` 改用 `f64` 按 `3600.0s` 取模回绕。
- **验收步骤**：
  1. 确认缓存目录生成新文件 `dynamic_bg_v2.bin`：
     ```powershell
     adb shell 'ls -la /mnt/sdcard/.fluxui/shader-cache/'
     ```
  2. 开启 `FLUXUI_BENCH_FPS=1`（或实测目视 + 日志），在 `Aurora`、`Grid`、`Crt` 预设下复核实际帧率已从 `30.0 FPS` 提升至接近/稳定 **`60 FPS`**，且无倒置或偏色。
  3. **长期稳定性复核**：保持主界面动态壁纸运行 **5 分钟以上**（超过旧版 fp16 步长崩塌的 `256s–300s` 区间），目视确认不再出现“掉到几帧”的顿挫现象。

### 3. 软休眠最大亮度平滑慢呼吸（`bri 4`）+ 手动休眠 USB 软休眠对齐（FluxUI PR #160）
- **改动说明**：
  - `crates/flux-led/src/lib.rs`：`set_soft_sleep_indicator` 改为 `bri 4` + `mode breath_w`（利用 Pocket AIS 硬件 MCU 在 `bri 4` 下原生 ~5.7s 无级平滑慢呼吸周期）。
  - `crates/flux-app/src/ui/mod.rs`：`InputAction::PowerButton`（短按电源键）与 `PowerAction::Sleep`（电源菜单休眠）补齐 `!hwctrl::is_external_power_or_charging()` 判断，与自动息屏行为一致。
- **验收步骤**：
  1. **插着 USB-C**，分别测试以下 3 种场景：
     - 场景 A：摇杆灯开启状态下，**短按电源键**进入休眠；
     - 场景 B：摇杆灯开启状态下，通过**电源菜单 → 休眠**进入休眠；
     - 场景 C：**摇杆灯关闭（`led_enabled = false`）**状态下，短按电源键进入休眠。
  2. 核验上述 3 种场景均满足：
     - 屏幕熄灭、ADB 保持连通、`/tmp/fluxui.log` 命中 `FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected`；
     - 摇杆灯切换为**最大亮度白灯平滑慢呼吸**（目视/秒表确认呼吸平滑无阶跃，单周期约 ~5–6 秒）；
     - 唤醒后摇杆灯完整恢复为休眠前的灯效/颜色/亮度/开关状态（场景 C 唤醒后保持关闭）。
  3. **拔掉 USB-C** 短按电源键，确认进入真 S3 深度休眠（摇杆灯完全熄灭），短按电源键正常唤醒。
  4. 留存日志片段：
     ```powershell
     adb shell 'grep -iE "sleep|wake|soft sleep|led" /tmp/fluxui.log | tail -n 30'
     ```

### 4. 彻底移除诊断页面兜底 + 自动重拉 / 连续崩溃重启（FluxOS PR #162）
- **改动说明**：`overlay/usr/sbin/frontend-session` 已删除两处 `baseos-control-center --diagnostics` 调用；FluxUI 单次退出自动重拉，30 秒内退出 `>= 3` 次（基于 `/proc/uptime` 记录在 `/run/fluxui-crash-times`）或 `/opt/fluxui/launch.sh` 缺失时触发 `baseos-reboot`。
- **验收步骤**：
  1. 静态核验设备内脚本已无 `diagnostics` 兜底：
     ```powershell
     adb shell 'grep -nE "diagnostics|fluxui-crash-times|baseos-reboot" /usr/sbin/frontend-session'
     ```
  2. **单次退出自动重拉**：执行一次 `adb shell 'killall fluxui'`，确认**不出现诊断页面**，且 FluxUI 自动重启恢复主界面。
  3. **连续崩溃重启**：在 30 秒内连续执行 3 次 `killall -9 fluxui`（间隔 ~3–4 秒），确认第 3 次退出后**不进入诊断页面**，而是自动触发整机 `baseos-reboot` 重启并回到 FluxUI 主界面。

## 顺手回归项（源自 `docs/TODO.md`，可按时间选测）

- **局内存档 CRC32 哈希保护**（`FluxUI` PR #135）：外部修改 `.srm` 后启动游戏确认跳过旧 `.resume.state` 并弹 3 秒 Toast。
- **`baseos_panel` 单次 VPLL 锁频**（`FluxOS` PR #135/#137）：目视复核 59.727 / 60.098 Hz 无水波纹。
- **`rk817` `dsoc`/`rsoc` 自动对齐** & **S3 深度休眠过夜功耗** & **`ruffle-leafos`（`Games/flash`）**。

## Execution Report & Open Questions（由 Antigravity 回填）

- **验收日期**：`2026-12-30`
- **结论总览**：**4 项专项核心验收全部通过**；发现 1 个低优先级 LED 切换闪色体验问题（场景 C `led_enabled = false` 入软休眠时亮白灯前闪一瞬平台强调色绿灯）与 1 个拔线瞬间按键时序现象，均已如实记录，零本地改代码。

### 1. Run #469 刷入 / 切槽 / override 清理 / eMMC `0/0/0/0`：**PASS**
- 下载 `FluxOS` Actions Run #469（`52622114125`）产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`122,859,520` 字节），推送至 `/mnt/sdcard/` 并通过 `baseos-reboot` 触发 A/B OTA 刷入与切槽。
- 刷入前状态：Slot A（active LBA `294912`），`BASEOS_BUILD=a59350de0064afc1e72ec1953f92c829c9ee5f24`。
- 刷入后状态：
  - `BASEOS_BUILD=2822317279729bbdb6b3f55b721b1609d76bd990`
  - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`
  - `trial: none (committed)`、`payload: none on the card`
  - `/data/fluxui-override/` 为空；实际运行进程为 `/opt/fluxui/bin/fluxui --platforms /opt/fluxui/config/platforms.toml --games /mnt/sdcard/Roms`。
- OTA 与冷启关键日志（`/mnt/sdcard/baseos-boot.log`）：
  ```text
  1.25 update: installing 0.1.0-rk3562-alpha (2822317279729bbdb6b3f55b721b1609d76bd990) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
  38.32 update: staged and verified uImage.lz4 (7634140 bytes)
  39.82 update: committed new uImage.lz4 on /dev/mmcblk1p1
  41.70 update: 0.1.0-rk3562-alpha written and checked; restarting into it
  0.97 update: update to 0.1.0-rk3562-alpha confirmed
  4.72 Startup: 1.07 s before Linux, 1.21 s Linux to menu, 2.28 s total (FluxOS)
  ```
- `/tmp/fluxui.log` 冷启 `boot_timing`：`uptime_start=1260ms uptime_ui=2510ms total=1255ms`，`lazy DynamicBgShader loaded in 424ms (cache=miss)`。
- `/sys/block/mmcblk0/stat` 第 5–8 列核查（全程零写入）：
  - 刷机前：`3825 108 10234 559 0 0 0 0 0 707 559 0 0 0 0 0 0`
  - 刷机后冷启：`3866 144 12514 599 0 0 0 0 0 720 599 0 0 0 0 0 0`
  - 长挂 5m53s 后：`4384 414 71524 994 0 0 0 0 0 1434 994 0 0 0 0 0 0`
  - 连续崩溃重启后：`4168 164 57728 818 0 0 0 0 0 1240 818 0 0 0 0 0 0`

### 2. 动态壁纸 `dynamic_bg_v2.bin` / 60 FPS 实测 / >5 分钟长期流畅度：**PASS**
- 新着色器缓存生成确认：`/mnt/sdcard/.fluxui/shader-cache/dynamic_bg_v2.bin`（**`10,932` 字节**，Dec 30 00:20），后续重启命中 `FluxUI GPU: lazy DynamicBgShader loaded in 1ms (cache=hit)`。
- 三预设 `FLUXUI_BENCH_FPS=1` 实测（每窗口 20 帧，真实壁钟 FPS = `20000 / wall_ms`；测试期间临时暂停 `frontend-session` 并将 `sleep_timeout_secs` 调至 `600`，完成后已恢复原始 `user.toml`）：
  - **`Aurora`**：`wall=334–344ms` / 20f（约 **59.2 FPS**），`render=0.00ms present=5.97–9.60ms`
  - **`Grid`**：`wall=333–347ms` / 20f（约 **58.8 FPS**），`render=0.00ms present=7.82–10.51ms`
  - **`Crt`**：`wall=334–346ms` / 20f（约 **58.8 FPS**），`render=0.00ms present=7.90–10.70ms`
  - 目视确认画面正常、无倒置或偏色。
- **`Crt` >5 分钟长期挂机复核（`353.0s` / `5m53s`）**：
  ```text
  samples=1037 (total_frames=20740, est_secs=353.0)
  wall_ms: min=332 avg=340.4 max=525 (FPS: avg=58.76 min=38.10 max=60.24)
  present_ms: min=7.14 avg=8.97 max=14.67
  slow_windows_gt_400ms=6
  ```
  - 全部 6 个 `>400ms` 窗口均匀出现在第 `26, 232, 409, 586, 763, 939` 窗口（间隔约 177 窗口 ≈ 60.2s），且 `render=2.59–4.42ms`，均为顶栏整分时钟变化触发的 UI 全量重绘；其余窗口稳定 ~58.8–60.2 FPS。
  - `353s` 末尾 15 个窗口持续保持 `wall=336–343ms`（`~58.8 FPS`），彻底不再出现旧版 fp16 在 `256–300s` 精度崩塌“掉到几帧”的现象。

### 3. USB 软休眠（`bri 4` 慢呼吸 + 手动休眠对齐）+ 拔线真 S3：**PASS（附 1 个闪绿体验问题 & 1 个拔线瞬间时序现象）**
- **场景 A（插 USB-C、摇杆灯开启、短按电源键）**：PASS
  - 屏幕熄灭（`/sys/class/backlight/*/brightness = 0`）、ADB 保持在线；
  - 目视摇杆灯变为最大亮度白灯平滑慢呼吸，周期约 **~5 秒**；
  - 日志命中：`FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected`；唤醒后摇杆灯恢复正常。
- **场景 B（插 USB-C、摇杆灯开启、电源菜单 → 休眠）**：PASS
  - 屏幕熄灭（`brightness = 0`）、ADB 在线、第 2 次命中 `soft sleep`；
  - 摇杆灯最大亮度白灯平滑慢呼吸（~5s 周期）；唤醒后恢复正常。
- **场景 C（插 USB-C、`led_enabled = false`、短按电源键）**：PASS（存在瞬时闪绿体验问题）
  - `user.toml` 确认 `led_enabled = false`、`led_brightness = 1`；
  - 屏幕熄灭（`brightness = 0`）、ADB 在线、第 3 次命中 `soft sleep`，切为白灯慢呼吸；
  - **观察到的问题**：白灯呼吸亮起前**闪了一下绿色（平台强调色）**。
  - 根因线索（未改代码）：`crates/flux-led/src/lib.rs` 中 `set_soft_sleep_indicator()` 发送顺序为先 `bri 4` 后 `mode breath_w`；在关灯（`bri 0` 但 `baseos-ledd` 仍保持上一次绿色模式）状态下，先提亮到 `bri 4` 会把旧绿色瞬间按最大亮度点亮，随后才切换为 `breath_w`。建议上游评估改为先发 `mode breath_w` 再发 `bri 4`。
- **拔掉 USB-C 真 S3 复核**：PASS（附瞬间时序现象）
  - 拔掉 USB-C 后**立即**按电源键时，先出现白灯呼吸一下随后屏幕自动重新点亮；再次按电源键后正常进入真 S3 深度休眠、摇杆灯完全熄灭，短按正常唤醒。
  - 日志印证：
    ```text
    FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected
    FluxUI sleep: external power unplugged during soft sleep, waking screen
    [ 1437.529931] PM: suspend entry (deep)
    [    0.188113] PM: pm_system_irq_wakeup: 69 triggered rk817
    [    0.725805] PM: suspend exit
    ```
  - 第一次按键时 `rk817` `power_supply` 尚未完成 offline 状态切换，因此短暂走了 soft sleep 随后被拔线检测自动唤醒；第二次按键顺利进入真 S3。

### 4. `frontend-session` 无诊断页 / 单次重拉 / 30s 内 3 次崩溃触发重启：**PASS**
- **静态核验**（`grep -nE "diagnostics|fluxui-crash-times|baseos-reboot" /usr/sbin/frontend-session`）：
  - 仅第 37 行注释提及 `diagnostics`，已无任何 `baseos-control-center --diagnostics` 调用；
  - 第 308–330 行维护 `/run/fluxui-crash-times` 并在 30s 内 `>= 3` 次时 `exec /usr/sbin/baseos-reboot`；第 346 行缺失 `launch.sh` 时 `exec /usr/sbin/baseos-reboot`。
- **单次退出自动重拉**：执行 `killall fluxui`（旧 PID `6717`），无 `baseos-control-center`/`diagnostics` 进程，自动拉起新 PID `18716`，`/run/fluxui-crash-times` 记录 `1494`。
- **30 秒内连续 3 次 `killall -9 fluxui` 触发整机重启**（自然等待 30s 窗口清零后执行）：
  - Crash 1：PID `18716` @ uptime `1541.64s`
  - Crash 2：PID `19413` @ uptime `1552.42s`（`/run/fluxui-crash-times`: `1542`）
  - Crash 3：PID `19667` @ uptime `1565.17s`（`/run/fluxui-crash-times`: `1542`, `1552`，跨度 23s）
  - `/mnt/sdcard/baseos-boot.log` 完整证据链：
    ```text
    1542.00 FluxUI exited with status 137 (1/3 in 30s); respawning
    1552.79 FluxUI exited with status 137 (2/3 in 30s); respawning
    1565.50 FluxUI exited with status 137 (3 times in 30s); rebooting
    5.32 Startup: 1.08 s before Linux, 1.81 s Linux to menu, 2.89 s total (FluxOS)
    ```
  - 重启后确认 `uptime=21.05s`、`/run/fluxui-crash-times` 已清除、无诊断页、`fluxui`（PID `211`）正常回到主界面，`user.toml` 已恢复原始状态（`dynamic_bg_shader = "waves"`, `led_enabled = true`, `led_brightness = 3`, `sleep_timeout_secs = 180`）。

### 5. 顺手回归项 & Open Questions（交 `Gemini-Web` 拍板）
- 未额外展开 `docs/TODO.md` 中顺手回归项（`.srm` 哈希保护、`baseos_panel` 单次 VPLL、过夜 S3、`ruffle-leafos`）。
- **Open Question 1（体验优化，低优先级）**：场景 C `led_enabled = false` 入软休眠前闪一下旧绿色，是否将 `set_soft_sleep_indicator()` 改为先 `mode breath_w` 再 `bri 4`（并评估是否在 `ledd` 侧或下发前先切模式避免旧色高亮度闪帧）？
- **Open Question 2（可选确认）**：拔掉 USB-C 瞬间立刻按电源键时，因 `rk817` `power_supply` 状态刷新延迟短暂进入 soft sleep 再被拔线检测自动唤醒；如需要，可记录为已知边界行为或后续查 `is_external_power_or_charging()` 去抖/直接读实时状态。
