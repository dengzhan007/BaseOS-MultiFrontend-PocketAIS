# HANDOFF · Pocket AIS 实机验收交接（U-Boot 方案 C 压缩 + FluxUI #83 + BaseOS #36）

- **Active Owner**: `Antigravity`（完成本轮实机测试并回填第 4 节结果后，提 PR 交回 `Gemini-Web`）
- **基线版本**：
  - `FluxUI` `main` @ `9913137f`（已合入 #83：P1 游戏内长按电源菜单 0% 透明卡死修复 + P2 TATE 右摇杆方向键 / ABXY 逆时针 90° 旋转 / 暂停菜单直达入口）
  - `BaseOS-MultiFrontend-PocketAIS` `main` @ `6f5be234`（已合入 #35 Run #188 报告、#36 `baseos-init` PID-1/PPID-1 手动执行防呆、#37 U-Boot 方案 C 冷启压缩）
- **目标 CI 产物**：
  - `Build Pocket AIS (RK3562)` **Run #196**（`51598603752`，`main` @ `6f5be234`）
  - `Build RK3562 U-Boot & SPL (Standard + Falcon)` **Run #86**（`51598603883`，`main` @ `6f5be234`，含 `rk3562-uboot-16m.bin`）
- **Safety Boundary**：**严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作；禁止直推 `main`；未经用户明确确认禁止合并 PR。**

## 1. 部署方式（务必同时更新 U-Boot！）

> **重要提醒**：`.aisupd` A/B 升级包只更新 `boot` 与 `rootfs` 分区，**不会**改写 TF 卡前端的 U-Boot（`LBA 64..32767`）。验证本轮 U-Boot 压缩必须采用以下两种方式之一（仅操作 TF 卡 `/dev/mmcblk1`）：

- **方式 A（推荐，一步到位）**：下载 Run #196 的全量 TF 卡镜像并刷写到 TF 卡（`/dev/mmcblk1`）。
- **方式 B（保留现有数据分区）**：
  1. 先用 Run #196 的 `.aisupd` 完成 A/B 槽位升级（更新 FluxUI #83 与 `baseos-init` #36）。
  2. 从 Run #86（或 Run #196 boot bundle）取出 `rk3562-uboot-16m.bin`，校验 SHA256 后推送到 `/tmp/rk3562-uboot-16m.bin`，**确认目标设备严格为 `/dev/mmcblk1`（绝不是 `mmcblk0`）**后写入：
     ```sh
     adb shell 'test -b /dev/mmcblk1 && dd if=/tmp/rk3562-uboot-16m.bin of=/dev/mmcblk1 bs=512 seek=64 conv=fsync && sync'
     ```
- **基础版本确认**：
  ```sh
  adb shell 'cat /etc/baseos-release; tr " " "\n" < /proc/cmdline | grep ^baseos\.uboot'
  ```

## 2. 核心验收清单（必测）

### 2.1 U-Boot 方案 C 冷启压缩与回归验证（BaseOS #37）
- [ ] **采集 3 次纯净冷启 `baseos.uboot_ts` 与整机耗时**（对比旧基线：`uboot_ts=0,51,84,168,816,1196,1206,1255,1294`，`before Linux = 1.89 s`，`Linux to menu = 0.93 s`，总计 `2.82 s`）：
  ```sh
  adb shell 'tr " " "\n" < /proc/cmdline | grep ^baseos\.uboot; echo "---"; cat /run/boot-clock-handoff'
  ```
  - 重点核对：
    - `chg → logo` 差值接近 **`0 ms`**（原 `648 ms`）
    - `kern → fdt` 差值接近 **`0 ms`**（直连 `fatload + bootm` 复用 `${fdt_addr_r}`，原 `10 ms` + `extlinux.conf` 挂载开销）
    - U-Boot Proper 总耗时预期降至 **`~610–630 ms`**，整机冷启预期降至 **`~2.15 s`**
- [ ] **冷启视觉与绿灯反馈**：按下电源键约 `~0.6s` 绿色电源灯亮起，屏幕保持黑屏直进 FluxUI 首帧（不再闪现静态 U-Boot Logo），Linux 异步 DRM 面板点亮无花屏、无黑屏卡死。
- [ ] **关机插电充电动画未受影响**：彻底关机后插入 USB-C 电源，确认仍能正常显示电池充电动画与红/绿充电灯（验证 `charge_display()` + `CONFIG_DRM_ROCKCHIP=y` + `rk3562_charge_dtb_fixup()` 完好）。
- [ ] **`Back` 键原生 eMMC 双启动**：关机后按住 `Back` 键开机，确认仍可正常进入内置 eMMC 原生系统；重启松开 `Back` 键正常回到 BaseOS。
- [ ] **`HOME` 键关机态应急 UMS**：彻底关机后按住 `HOME` 键插入 USB-C，确认仍可正常触发 `baseos.usb_storage=1` 进入 UMS 模式。

### 2.2 FluxUI #83 实机复测（P1 电源菜单 + P2 TATE 竖屏）
- [ ] **P1 · 游戏内长按电源菜单（0% 透明卡死修复）**：
  - 在任意游戏运行中直接长按电源键（0.9s），确认电源菜单完整居中可见、入场动画流畅无透明卡死，取消后正常恢复游戏。
  - 在游戏**暂停菜单态**长按电源键（0.9s），确认电源菜单同样正常可见（不再覆盖暂停菜单后消失卡死）；选择 `USB 存储模式` 确认自动保存退出存档并重启进 UMS，安全弹出退出 UMS 后回到 FluxUI 且游戏存档无丢失。
  - 顺带确认暂停菜单打开时的入场动画完整流畅无截断。
- [ ] **P2 · TATE 竖屏入口与键位映射**：
  - 启动竖屏街机游戏（如 `MAME ddonpach.zip`），打开游戏内暂停菜单，确认可直接在暂停菜单看到并切换 **TATE 竖屏开关**（无需深翻实时预览面板）。
  - 开启 TATE 后实机试玩确认：
    - **右摇杆**按数字方向映射为方向键，且方向随屏幕**逆时针旋转 90°**（竖持握持下上下左右直觉一致）。
    - **ABXY 按键**同样随屏幕**逆时针旋转 90°**。
    - TATE 状态下暂停菜单、长按电源菜单均可正常操作，退出游戏后主界面方向正常恢复。

### 2.3 BaseOS #36 `baseos-init` PID-1 手动执行防呆（P3）
- [ ] **非 PID-1 手动调用拒绝**：
  ```sh
  adb shell '/usr/sbin/baseos-init; echo "RC=$?"'
  ```
  - 确认返回非 0 退出码并打印拒绝提示；确认 `/data` 挂载未被 `tmpfs` 覆盖，`/mnt/sdcard/Frontends/` 未被种出 `BaseOS-SelfTest`。
- [ ] **`--self-test` 保持正常**：
  ```sh
  adb shell '/usr/sbin/baseos-init --self-test; echo "RC=$?"'
  ```
  - 确认返回 `baseos-init self-test OK`（`RC=0`）。

## 3. 历史基线参考（Run #188 / `ccb5161e`）
- `baseos.uboot_ts=0,51,84,168,816,1196,1206,1255,1294`、`baseos.uboot_abs_bi=449`、`baseos.uboot_kdtb_ts=39,12`
- 3 次纯净空 `Frontends/` 冷启中位数：`before Linux` **`1.89 s`** / `Linux to menu` **`0.93 s`** / 总计 **`2.82 s`**（静态 C `baseos-init` `201–243 ms`）。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **测试镜像 / Commit / 部署方式**：
- **U-Boot `baseos.uboot_ts` 与 3 次冷启耗时实测**：
  - Boot 1：
  - Boot 2：
  - Boot 3：
  - 中位数对比（旧 `1.89s + 0.93s = 2.82s` vs 新）：
- **2.1 U-Boot 方案 C 压缩与回归（冷启 / 关机充电 / `Back` / `HOME`）**：[ ] PASS / [ ] FAIL（备注：）
- **2.2 FluxUI #83（P1 游戏内电源菜单 + P2 TATE 入口与右摇杆/ABXY 旋转）**：[ ] PASS / [ ] FAIL（备注：）
- **2.3 BaseOS #36（`baseos-init` PID-1 防呆 + `--self-test`）**：[ ] PASS / [ ] FAIL（备注：）
- **发现的问题 / 日志摘要**：
