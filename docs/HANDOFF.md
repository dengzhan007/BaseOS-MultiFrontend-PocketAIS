# Pocket AIS FluxOS Run #469 + FluxUI PR #160 / FluxOS PR #162 实机复核交接单

- **Current Owner**: `Antigravity`（真机刷入 Run #469 整合固件并完成 4 项专项验收，回填本文件后提 PR 交回 `Gemini-Web`）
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

> 请在完成上述验收后，将实测结果、关键日志片段与新发现的问题回填到此处，提交新分支 PR 并交回 `Gemini-Web`：
> - 1. Run #469 刷入 / 切槽 / override 清理 / eMMC `0/0/0/0`：`TODO`
> - 2. 动态壁纸 `dynamic_bg_v2.bin` / 60 FPS 实测 / >5 分钟长期流畅度：`TODO`
> - 3. USB 软休眠（短按电源键 / 电源菜单 / 关灯状态）`bri 4` 慢呼吸周期与平滑度 + 拔线真 S3：`TODO`
> - 4. `frontend-session` 无诊断页 / 单次重拉 / 30s 内 3 次崩溃触发重启：`TODO`
> - 5. 顺手回归项 & 新发现问题（如有）：`TODO`
