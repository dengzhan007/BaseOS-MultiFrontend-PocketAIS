# HANDOFF · Pocket AIS 实机验收交接（FluxUI #84：电源菜单 / SDL_QUIT 退出修复）

- **Active Owner**: `Gemini-Web`（`FluxUI` #84 实机回归全部 PASS，已回填第 4 节并开 PR 交回验收；**未合并 PR**）
- **基线版本**：
  - `FluxUI` `main` @ `7bfe8ac8`（已合入 #84：`SDL_QUIT` 从 `InputAction::Exit` 解耦为独立 `InputAction::Quit`；新增 `InGameExit::Shutdown`，游戏内长按电源菜单触发关机 / 重启 / USB 存储模式时直接退出主循环，不再回退主界面）
  - `BaseOS-MultiFrontend-PocketAIS` `main` @ `c83788a5`（已合入 #37 U-Boot 方案 C 压缩、#36 `baseos-init` 非 PID-1 防呆、#38 上轮实机验收记录）
- **目标 CI 产物**：
  - `FluxUI` `main` CI **Run #526**（`51604223093`，`main` @ `7bfe8ac8`，含 `aarch64` 前端包）
  - `BaseOS-MultiFrontend-PocketAIS`：本交接 PR 合并后 `Build Pocket AIS (RK3562)` 将自动打包包含 `FluxUI` `7bfe8ac8` 的最新 `.aisupd`
- **Safety Boundary**：**严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作；禁止直推 `main`；未经用户明确确认禁止合并 PR。**

## 1. 部署方式（本次无需重刷 U-Boot）

> U-Boot 方案 C 已在上轮验收完成且无新改动，本次只需更新 `FluxUI`（二选一）：

- **方式 A（推荐，直接 A/B 升级）**：下载包含 `FluxUI` `7bfe8ac8` 的最新 `BaseOS` `.aisupd` 升级包，推送并完成 A/B 槽位切换。
- **方式 B（最快，单独验证 FluxUI）**：直接下载 `FluxUI` **Run #526**（`51604223093`）的 `aarch64` 构建产物，覆盖更新设备上的 `fluxui` 二进制后重启前端（验证完毕后建议仍以 `.aisupd` 保持 A/B 分区一致）。
- **基础版本确认**：
  ```sh
  adb shell 'cat /etc/baseos-release; ls -la $(which fluxui 2>/dev/null || echo /mnt/sdcard/Frontends/FluxUI/fluxui)'
  ```

## 2. 核心验收清单（必测 · FluxUI #84）

### 2.1 主界面电源菜单（`SDL_QUIT` 不再误触发 `START` 菜单）
- [x] **主界面 → USB 存储模式**：在 FluxUI 主界面长按电源键（`0.9 s`）呼出电源菜单，选择 **`USB 存储模式`**。确认进入 UMS 切换时**不再闪出 `START` 快捷菜单**；安全弹出退出 UMS 后正常回到 FluxUI 主界面。
- [x] **主界面 → 重启 / 关机**：在主界面长按电源菜单分别测试 **`重启`** 与 **`关机`**，确认退出过渡干净，**不再闪出 `START` 快捷菜单**。
- [x] **`START` 键功能无回归**：在主界面短按 `START` 键，确认仍正常打开和关闭 `START` 快捷菜单。

### 2.2 游戏内电源菜单（`InGameExit::Shutdown` 直接退出不闪回主界面）
- [x] **游戏运行中 → USB 存储模式**：启动任意游戏，在运行中长按电源键（`0.9 s`）呼出电源菜单，选择 **`USB 存储模式`**。确认自动保存退出存档后**直接进入 UMS**，不回退 FluxUI 主界面、也不闪出 `START` 菜单；退出 UMS 回到 FluxUI 后确认游戏存档完好。
- [x] **游戏暂停菜单态 → 重启 / 关机**：在游戏内打开暂停菜单，长按电源键呼出电源菜单，验证 **`重启`** 和/或 **`关机`**，确认自动保存存档后直接执行系统动作，**不再闪回主界面**。
- [x] **正常退出游戏无回归**：在游戏内通过暂停菜单选择正常 **`退出游戏`**，确认退出转场动画与返回 FluxUI 主界面行为正常（`InGameExit::Exited` 路径无回归）。

### 2.3 软休眠态回归（可选）
- [x] 在主界面进入软休眠后，验证正常唤醒及唤醒后电源菜单操作无异常卡死。

## 3. 上轮实机验收基线（BaseOS #37 / #38，已全项 PASS）
- `baseos.uboot_ts=0,51,84,167,167,545,545,592,600`（`chg→logo = 0 ms`，`kern→fdt = 0 ms`，U-Boot Proper **`600 ms`**，原 `1294 ms`）
- 3 次纯净重启中位数：`1.185 s` before Linux + `0.933 s` Linux to menu = **`2.118 s`**（较 Run #188 基线 `2.82 s` 缩短 **`0.702 s` / `-24.9%`**）
- 关机充电动画、`Back` 键 eMMC 双启动、`HOME` 键应急 UMS、`FluxUI` #83（游戏内电源菜单 + MAME TATE）、`BaseOS` #36（`baseos-init` PID-1 防呆）均已 PASS。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署方式 & 测试包 / Commit**：
  - 方式 A（`.aisupd` A/B 升级）：`BaseOS` Run #201（`51604920385`）`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（SHA256 `7c583857275c6bd26f7f365f18737e309f542081d270f0cf00fdab6fc45cac13`），未重刷 U-Boot，零写入 `/dev/mmcblk0`。
  - 槽位与版本：`slot A` → **`slot B`**（`active LBA 819200, inactive LBA 294912, 524288 sectors`），`trial: none (committed)`，`BASEOS_BUILD=d91afa04fd49c1fea25e74bc62ba7255e6bf0e2f`。
  - 内置前端：Run #201 日志核对检出 `FluxUI` **`7bfe8ac8d4d9f0dc1e16df1a248c6f2258eff3a0`**（PR #84），`/opt/fluxui/bin/fluxui` SHA256 `d870232523c31339edc7b2dce5afc307062c91981e79356ca2c2dbd4a0201cb8`（`10460784` bytes）。
  - 升级耗时：`1.00 update: installing` → `35.85 update: written and checked; restarting into it` → `0.93 update: confirmed`。
- **2.1 主界面电源菜单（UMS / 重启 / 关机无 `START` 闪现 + `START` 键正常）**：[x] PASS / [ ] FAIL（备注：用户实机确认 UMS / 重启 / 关机切换干净无 `START` 菜单闪现，退出 UMS 后正常回主界面，短按 `START` 键开关快捷菜单正常。）
- **2.2 游戏内电源菜单（运行中 & 暂停态 UMS / 重启 / 关机直接退出 + 正常退出游戏）**：[x] PASS / [ ] FAIL（备注：用户实机确认运行中 UMS 与暂停态重启/关机均直接退出不闪回主界面，正常退出游戏无回归；GB 存档 `Zelda no Densetsu - Yume o Miru Shima (Japan) (Rev 1).resume.state` 时间戳由 `14:09` 更新至 `14:40` UTC，尺寸 `35050` bytes 完好。）
- **2.3 软休眠态回归（可选）**：[x] PASS / [ ] SKIP / [ ] FAIL（备注：用户实机确认软休眠唤醒及唤醒后电源菜单操作正常无卡死。）
- **发现的问题 / 日志摘要**：
  - 未发现异常。
  - `/tmp/baseos-boot.log` 升级后连续 6 次启动：`2.11 s` / `2.09 s` / `2.14 s` / `2.07 s` / `2.09 s` / `2.09 s`（中位数 **`2.09 s`**，`1.17 s` before Linux + `0.92 s` Linux to menu）；`baseos.uboot_ts=0,51,84,167,167,535,535,582,589`（U-Boot Proper `589 ms`）。
  - `/tmp/fluxui.log` 确认无异常退出或崩溃：`auto-loaded resume.state (35050 bytes) in 1ms (prewarmed)`、`auto-saved resume.state on exit (35050 bytes)`、`saved SRAM (8192 bytes)`。
