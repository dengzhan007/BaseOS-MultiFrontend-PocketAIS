# HANDOFF · Pocket AIS 实机综合验收交接（单系统镜像 + 静态 C init + TATE + BIOS 开机动画 + 电源菜单 UMS）

- **Active Owner**: `Antigravity`（执行 Pocket AIS 真机刷写/热更新验收并回填实测数据，完成后交回 `Gemini-Web`）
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
- [ ] **空 `Frontends/` 冷启直进**：确保 TF 卡无需 `Frontends/fluxui` 即可开箱直接进入 `/opt/fluxui`。
- [ ] **记录冷启各阶段耗时**（连续冷启 2~3 次取中位数）：
  ```sh
  adb shell 'cat /run/boot-clock-handoff; echo "---"; tail -n 30 /mnt/sdcard/baseos-boot.log'
  ```
  - 重点对比：内核到 `baseos-init` 完成挂载进入 `frontend-session` 的耗时（验证零 `dd`/`blkid`/`sed` fork 收益），以及 U-Boot 耗时基线。
- [ ] **分区与文件系统自动识别**：确认 `FAT32` / `exFAT` / `ext4` 数据分区正常挂载，`dmesg` 无异常报错，`/usr/sbin/baseos-init --self-test` 返回 `baseos-init self-test OK`。

### 2.2 电源菜单 USB 存储模式（UMS）端到端验证（FluxUI #82 + BaseOS #33）
- [ ] **开机态无后台轮询进程**：
  ```sh
  adb shell 'ps | grep -i usb-storage | grep -v grep'
  ```
  - 确认输出为空（`baseos-usb-storage --watch` 已不再随开机启动）。
  - 开机进主界面后，按住 `HOME` 插拔 USB-C，确认**不会**误触发 UMS。
- [ ] **主界面电源菜单进入 UMS**：
  - 长按电源键（0.9s）唤出电源菜单，确认弹窗居中、完整显示 4 项：`重启` / `关机`（默认高亮红条）/ `休眠` / `USB 存储模式`，底部提示无裁切。
  - 选择 `USB 存储模式` 按 `A` 确认：确认系统自动重启并直接进入 BaseOS UMS 独占界面；接电脑可正常读写 TF 卡 ROM/存档分区；安全弹出并退出 UMS 后正常重启回到 FluxUI，且 `/data/usb-storage-next-boot` 已被自动清理（不会循环进 UMS）。
- [ ] **游戏内电源菜单进入 UMS**：
  - 在任意游戏运行中（并分别测试暂停菜单态），长按电源键选择 `USB 存储模式`：确认自动保存退出即时存档（如已开启）和 SRAM 后重启进入 UMS，再次进游戏存档无丢失。
- [ ] **关机态应急入口保留**：
  - 彻底关机后，按住 `HOME` 插入 USB-C（触发 `baseos.usb_storage=1`），确认仍可正常进入 UMS 模式。
- [ ] **快捷键一览文案**：进入系统设置 → 快捷键一览，确认电源菜单说明已更新为 `重启/关机/休眠/USB 存储`。

### 2.3 TATE / 竖屏游戏支持（FluxUI #80）
- [ ] 启动至少 2 款经典竖屏街机游戏（如 `FBNeo` / `MAME` 下的怒首领蜂、1941、斑鸠等）：
  - 确认 TATE 竖屏旋转切换正常，画面比例与边框（Bezel）在 `1024×768` 屏幕下无撕裂、无错位。
  - 确认开启 TATE 后方向键 / 左摇杆方向自动跟随旋转（上下左右手感符合竖持握持）。
  - 确认在 TATE 模式下唤出游戏内暂停菜单、即时存档相册、长按电源菜单均可正常浏览与操作，退出游戏后主界面方向正常恢复。

### 2.4 BIOS 管理与开机动画（FluxUI #81）
- [ ] **BIOS 状态与缺失提醒**：
  - 打开系统设置 → BIOS 管理，确认已放置/缺失 BIOS 文件的检测状态与校验结果准确。
  - 尝试启动缺少必备 BIOS 的平台（可临时改名某个 BIOS 测试），确认缺失提示弹窗正常弹出且操作流畅，恢复 BIOS 后正常启动。
- [ ] **主机开机动画**：
  - 在设置中切换开机动画开关，启动支持开机动画的平台（如 PS1 / GBA / DC / SS），确认动画播放帧率流畅、音画同步、无黑屏卡死，且能无缝过渡到游戏画面。

## 3. 可选顺手探测项（如本轮有余力）

以下为后续优化项，本轮实机测试时如方便可顺带采集数据：
1. **RK817 PMIC 短按直接开机评估**：记录当前短按 vs 长按开机触发时长，并 dump `i2cget` 相关 `PWRON_KEY` 寄存器值。
2. **霍尔扳机（L2/R2）实机探测**：`evtest` 记录 `rk3562-joystick` 扳机轴范围与死区。
3. **S3 休眠待机功耗**：短按电源键休眠 30 分钟以上记录电量变化。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **测试镜像 / Commit**：
- **冷启耗时实测**（U-Boot / Kernel / `baseos-init` / `fluxui` 首帧）：
- **2.1 静态 C `baseos-init`**：[ ] PASS / [ ] FAIL（备注：）
- **2.2 电源菜单 UMS（主界面 + 游戏内 + 关机态应急）**：[ ] PASS / [ ] FAIL（备注：）
- **2.3 TATE 竖屏游戏**：[ ] PASS / [ ] FAIL（备注：）
- **2.4 BIOS 管理与开机动画**：[ ] PASS / [ ] FAIL（备注：）
- **发现的问题 / 日志摘要**：
