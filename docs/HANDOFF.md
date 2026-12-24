# HANDOFF · Pocket AIS 实机综合验收交接（单系统镜像 + 静态 C init + TATE + BIOS 开机动画 + 电源菜单 UMS）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 Run #188 / `ccb5161e` 实机验收并回填结果，交回上游决策与修复派单）
- **基线版本**：
  - `FluxUI` `main` @ `f9fa8340`（已合入 #80 TATE 竖屏、#81 BIOS 管理与开机动画、#82 电源菜单 USB 存储模式）
  - `BaseOS-MultiFrontend-PocketAIS` `main` @ `ccb5161e`（已合入 #31 单系统 `/opt/fluxui` 合包、#32 静态 C `/usr/sbin/baseos-init`、#33 移除开机态 `--watch` UMS 轮询）
- **Safety Boundary**：**严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作；禁止直推 `main`；未经用户明确确认禁止合并 PR。**

## 1. 部署方式（从最新 `main` CI 产物获取）

1. 在 `BaseOS-MultiFrontend-PocketAIS` 最新 `main` 分支 CI（对应提交 `ccb5161e`）的 Artifacts 中下载单系统刷机镜像（或 `.aisupd` 升级包），刷入 TF 卡（`/dev/mmcblk1`）。
2. 如需单独热更新调试 `fluxui` 二进制，可通过 `adb push fluxui /data/fluxui-override/fluxui && adb shell chmod +x /data/fluxui-override/fluxui` 验证覆盖通道（测试完删除即可回落 `/opt/fluxui/bin/fluxui`）。
3. 基础环境确认：
   ```sh
   adb shell 'cat /etc/baseos-release; ls -lh /usr/sbin/baseos-init /opt/fluxui/bin/fluxui'
   ```
   - 确认包含 `BASEOS_UNIFIED_FLUXUI=1`
   - 确认 `/usr/sbin/baseos-init` 为静态链接 ELF 二进制（非 Shell 脚本）

## 2. 核心验收清单（必测）

### 2.1 静态 C `baseos-init` 启动耗时与挂载验证（BaseOS #31 / #32）
- [x] **空 `Frontends/` 冷启直进**：确保 TF 卡无需 `Frontends/fluxui` 即可开箱直接进入 `/opt/fluxui`。
- [x] **记录冷启各阶段耗时**（连续冷启 2~3 次取中位数）：
  ```sh
  adb shell 'cat /run/boot-clock-handoff; echo "---"; tail -n 30 /mnt/sdcard/baseos-boot.log'
  ```
  - 重点对比：内核到 `baseos-init` 完成挂载进入 `frontend-session` 的耗时（验证零 `dd`/`blkid`/`sed` fork 收益），以及 U-Boot 耗时基线。
- [x] **分区与文件系统自动识别**：确认 `FAT32` / `exFAT` / `ext4` 数据分区正常挂载，`dmesg` 无异常报错，`/usr/sbin/baseos-init --self-test` 返回 `baseos-init self-test OK`。

### 2.2 电源菜单 USB 存储模式（UMS）端到端验证（FluxUI #82 + BaseOS #33）
- [x] **开机态无后台轮询进程**：
  ```sh
  adb shell 'ps | grep -i usb-storage | grep -v grep'
  ```
  - 确认输出为空（`baseos-usb-storage --watch` 已不再随开机启动）。
  - 开机进主界面后，按住 `HOME` 插拔 USB-C，确认**不会**误触发 UMS。
- [x] **主界面电源菜单进入 UMS**：
  - 长按电源键（0.9s）唤出电源菜单，确认弹窗居中、完整显示 4 项：`重启` / `关机`（默认高亮红条）/ `休眠` / `USB 存储模式`，底部提示无裁切。
  - 选择 `USB 存储模式` 按 `A` 确认：确认系统自动重启并直接进入 BaseOS UMS 独占界面；接电脑可正常读写 TF 卡 ROM/存档分区；安全弹出并退出 UMS 后正常重启回到 FluxUI，且 `/data/usb-storage-next-boot` 已被自动清理（不会循环进 UMS）。
- [ ] **游戏内电源菜单进入 UMS**：
  - 在任意游戏运行中（并分别测试暂停菜单态），长按电源键选择 `USB 存储模式`：确认自动保存退出即时存档（如已开启）和 SRAM 后重启进入 UMS，再次进游戏存档无丢失。
- [x] **关机态应急入口保留**：
  - 彻底关机后，按住 `HOME` 插入 USB-C（触发 `baseos.usb_storage=1`），确认仍可正常进入 UMS 模式。
- [ ] **快捷键一览文案**：进入系统设置 → 快捷键一览，确认电源菜单说明已更新为 `重启/关机/休眠/USB 存储`。

### 2.3 TATE / 竖屏游戏支持（FluxUI #80）
- [ ] 启动至少 2 款经典竖屏街机游戏（如 `FBNeo` / `MAME` 下的怒首领蜂、1941、斑鸠等）：
  - 确认 TATE 竖屏旋转切换正常，画面比例与边框（Bezel）在 `1024×768` 屏幕下无撕裂、无错位。
  - 确认开启 TATE 后方向键 / 左摇杆方向自动跟随旋转（上下左右手感符合竖持握持）。
  - 确认在 TATE 模式下唤出游戏内暂停菜单、即时存档相册、长按电源菜单均可正常浏览与操作，退出游戏后主界面方向正常恢复。

### 2.4 BIOS 管理与开机动画（FluxUI #81）
- [x] **BIOS 状态与缺失提醒**：
  - 打开系统设置 → BIOS 管理，确认已放置/缺失 BIOS 文件的检测状态与校验结果准确。
  - 尝试启动缺少必备 BIOS 的平台（可临时改名某个 BIOS 测试），确认缺失提示弹窗正常弹出且操作流畅，恢复 BIOS 后正常启动。
- [x] **主机开机动画**：
  - 在设置中切换开机动画开关，启动支持开机动画的平台（如 PS1 / GBA / DC / SS），确认动画播放帧率流畅、音画同步、无黑屏卡死，且能无缝过渡到游戏画面。

## 3. 可选顺手探测项（如本轮有余力）

以下为后续优化项，本轮实机测试时如方便可顺带采集数据：
1. **RK817 PMIC 短按直接开机评估**：记录当前短按 vs 长按开机触发时长，并 dump `i2cget` 相关 `PWRON_KEY` 寄存器值。
2. **霍尔扳机（L2/R2）实机探测**：`evtest` 记录 `rk3562-joystick` 扳机轴范围与死区。
3. **S3 休眠待机功耗**：短按电源键休眠 30 分钟以上记录电量变化。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **测试镜像 / Commit**：`BaseOS-MultiFrontend-PocketAIS` `main` @ `ccb5161e0ec8d5331e5ea762097d00caee667a60`（CI Run #188 / `51587395174` `.aisupd` A/B 槽位升级至 **Slot B**，已确认提交 `trial: none (committed)`）+ 内置 `FluxUI` `main` @ `f9fa8340`；`/dev/mmcblk0` 零写入；`/mnt/sdcard/Frontends/` 已清空（原目录备份在 `/mnt/sdcard/_bak_frontends_verify/fluxui`）。
- **冷启耗时实测**（U-Boot / Kernel / `baseos-init` / `fluxui` 首帧）：
  - 旧版基线 `f4cc8953`（Shell `rcS`，近 10 次启动）：`before Linux` 中位 `1.89 s`、`Linux to menu` 中位 `0.90 s`（`0.84–1.01 s`）、总计 `2.78 s`（`2.74–2.97 s`）。
  - Run #188 `ccb5161e`（静态 C `baseos-init` + 空 `Frontends/` 直启 `/opt/fluxui`）：
    - Boot 1（OTA 确认启动）：`1.89 s` + `1.00 s` = `2.89 s`（`dmesg`：`baseos-init` `2.540071s -> 2.783454s = 243 ms`）
    - Boot 2（空 `Frontends/`）：`1.89 s` + `0.93 s` = `2.82 s`
    - Boot 3（空 `Frontends/`）：`1.89 s` + `0.91 s` = `2.80 s`（`dmesg`：`baseos-init` `2.543612s -> 2.744646s = 201 ms`）
    - Boot 4（空 `Frontends/`）：`1.90 s` + `0.94 s` = `2.84 s`（`dmesg`：`baseos-init` `2.546181s -> 2.782079s = 236 ms`）
    - 后续 UMS 复测启动：`1.89 s + 0.94 s = 2.83 s`、`1.90 s + 0.91 s = 2.81 s`、`1.89 s + 0.89 s = 2.78 s`
    - `/run/boot-clock-handoff` 样例：`0.90 1.891 0.909 2.800`、`0.94 1.895 0.944 2.839`
    - **3 次纯净空 `Frontends/` 启动中位数**：`before Linux` **`1.89 s`** / `Linux to menu` **`0.93 s`** / 总计 **`2.82 s`**。
- **2.1 静态 C `baseos-init`**：[x] PASS（备注：`BASEOS_UNIFIED_FLUXUI=1`；`/usr/sbin/baseos-init` 为 `66.0K` 静态 ELF64 AArch64（无 `ld-linux`），`--self-test` 返回 `baseos-init self-test OK`（`RC=0`），单阶段耗时 `201–243 ms`；空 `Frontends/` 直接进入 `/opt/fluxui/bin/fluxui`；`/dev/mmcblk1p3`（`/data`, ext4）与 `/dev/mmcblk1p4`（`/mnt/sdcard`, vfat）正常挂载，`dmesg` 无异常报错（仅常见 FAT 脏位提示）。另确认 `/opt/fluxui/launch.sh` 与 `/usr/sbin/frontend-session` 已具备 `/data/fluxui-override/fluxui` 热更新覆盖逻辑。）
- **2.2 电源菜单 UMS（主界面 + 游戏内 + 关机态应急）**：[x] FAIL（备注：**仅游戏内 / 暂停菜单长按电源键失败**；开机态无 `baseos-usb-storage --watch` 进程、主界面长按电源菜单进入/退出 UMS 正常、`/data/usb-storage-next-boot` 退出后已自动清理、关机态 `HOME + USB-C` 应急入口及其他项目均经用户实机确认正常。失败根因已定位在 `FluxUI`，详见下方日志摘要。）
- **2.3 TATE 竖屏游戏**：[x] FAIL（备注：**`MAME ddonpach.zip` 画面逆时针旋转 90° 正常**，但存在两项问题：① 入口藏在 `HOME/SELECT + A` 的「实时画面预览」面板中不够直观（用户起初在暂停菜单没找到）；② 键位映射不符合用户诉求——当前仅旋转了十字键和左右摇杆各自坐标，用户要求**将右摇杆映射为方向键且随屏幕逆时针旋转 90°**，并让 **`ABXY` 也跟随逆时针旋转 90°**。注：卡上 `FBNEO` 目前仅有 `sfiii3.zip`，本轮实测 1 款竖屏街机 `ddonpach.zip`。）
- **2.4 BIOS 管理与开机动画**：[x] PASS（备注：用户实机确认 **BIOS 管理与开机动画均正常**。注：开关位于主界面系统设置 →「游戏」分类下；卡上 `user.toml` 已开启 `bios_boot_anim = true`。）
- **发现的问题 / 日志摘要**：
  1. **[P1 · FluxUI 游戏内电源菜单卡死透明]**（`origin/main:crates/flux-app/src/ui/ingame.rs:1286, 1347, 1577-1580, 1646`）
     - 实机现象：游戏中暂停菜单长按电源键后，暂停菜单消失、电源菜单也不可见，游戏保持暂停状态。
     - 逐帧根因：第 1 帧 `1347` 行打开 `power_menu`（`power_dirty = 2`），但 `power_popup_anim.trigger(now)` 位于循环顶部 `1286` 行尚未执行，故首帧以 `(1.0, 0, false)` 绘制裸游戏画面 + 电源菜单（**覆盖掉暂停菜单**），末尾 `1646` 行 `power_dirty` 减为 `1`；第 2 帧 `1286` 行才触发 `power_popup_anim.trigger(now)`，此时 `1577` 行返回 `pwr_a = 0.0`、`pwr_anim = true`，但 `1580` 行写 `power_dirty = power_dirty.max(1)`（仍为 `1`）且位于 `1646` 行 `power_dirty -= 1` 之前，以 **0% 透明度**画出一帧后 `power_dirty` 直接归 `0`，导致第 3 帧起永久卡死在不可见电源菜单上（游戏仍 `paused = true` 且 `power_menu.open = true`）。
     - 附带同款问题：`pause_dirty`（`ingame.rs:2376-2380`）同样使用 `max(1)` 在 `-= 1` 之前，导致入场动画提前截断。
     - 建议修复：在 `1347` 行打开 `power_menu` 时立刻 `power_popup_anim.trigger(now)`；将 `if pwr_anim` / `if pop_anim` 改为在 `-= 1` 后维持 `>= 1`（或 `max(2)`）；并确认 `paused == true` 打开电源菜单时的背景层表现。
  2. **[P2 · FluxUI TATE 竖屏键位与入口]**（`origin/main:crates/flux-app/src/ui/controls.rs:70-83`）
     - `rotate_joypad_ccw90()` 当前仅旋转 D-pad 与各自模拟轴（`lx/ly`、`rx/ry`），`..joy` 原样透传 `a/b/x/y`，未把右摇杆映射成方向键。
     - 建议按用户需求改造：TATE 模式下将**右摇杆**（按阈值数字方向）映射进方向键并随屏幕逆时针旋转 90°，同时将 **`ABXY`** 逆时针旋转 90°；并在暂停菜单或游戏详情增加更显眼的 TATE 入口。
  3. **[P3 · BaseOS `baseos-init` 非 PID-1 防呆]**
     - 排查期间一条 PowerShell `adb shell` 命令的管道意外直接调用了 `/usr/sbin/baseos-init`（已立即清理 `BaseOS-SelfTest` 并重启恢复），导致它在运行中系统再次执行并用 `tmpfs` 覆盖挂载 `/data`、在空 `Frontends/` 下种出 `BaseOS-SelfTest`（`dmesg` 中出现 `mmcblk0p4` 自动挂载探测，无主动写入）。建议后续为 `baseos-init` 增加 `getppid() != 1 && !--self-test` 防呆拒绝。
  4. **[性能观察 · 启动耗时结构]**
     - 静态 C `baseos-init` 本身已压至 `201–243 ms`，整体 `Linux to menu` 中位数 `0.93 s` 与旧版 `f4cc8953`（`0.90 s`）基本持平；当前剩余耗时主要在内核初始化（`1.82s -> 2.54s` 约 `0.72 s`）以及 `frontend-session` + `fluxui` 首帧路径。
  5. **[顺手硬件探测记录]**
     - **RK817 PMIC**：固件未内置 `i2cget`（`/dev/i2c-0` 存在）；`/usr/sbin/baseos-rk817-pmic --status` 输出 `save0=0x00 save1=0x00 sys_cfg3=0x18`。
     - **霍尔扳机**：`rk3562-joystick`（`event4`）`ABS=3f`（含 `ABS_X/Y/Z/RX/RY/RZ`，L2/R2 为模拟轴）；固件未内置 `evtest`。
     - **USB 睡眠**：插 USB 调试线时日志输出 `FluxUI sleep: charging/USB power detected, using soft sleep to keep ADB connected`（符合设计）。
