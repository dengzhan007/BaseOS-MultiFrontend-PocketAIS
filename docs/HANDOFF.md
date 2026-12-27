# Pocket AIS (RK3562) 实机验收交接单 — FluxOS Run #335（Linux 早期 `fb0` 无缝 Bootlogo、UMS `product=FluxOS` & SMB/Web 品牌收尾）

> **仓库改名提示**：本仓库已由 `dengzhan007/BaseOS-MultiFrontend-PocketAIS` 正式更名为 **`dengzhan007/FluxOS`**。请 `Antigravity` 在本地工作区先执行 `git remote set-url origin https://github.com/dengzhan007/FluxOS.git` 后再拉取本分支。
>
> **角色分工**：所有编译与 CI 均已由 `Gemini-Web` 在 GitHub Actions 完成并通过，**请勿在本地修改源码或重新编译 FluxUI / FluxOS**。验收完成后请将实测数据与结论填回本文件底部 **§4** 并提交到本分支。

---

## 0. 本次合流构建与基线信息

| 项目 | 详情 |
|---|---|
| **日期** | `2026-12-27` |
| **目标设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562，`1024×768` 4:3 IPS） |
| **FluxOS CI Run** | [FluxOS `main` Run #335](https://github.com/dengzhan007/FluxOS/actions/runs/52080717096)（Run ID `52080717096`） |
| **FluxOS Commit** | `19a3312c33be9c9c210368f11b522a695604eed3`（[FluxOS PR #103](https://github.com/dengzhan007/FluxOS/pull/103) squash 合并） |
| **内置 FluxUI** | `8ffc2e96388c98509aa283baa0c217bcd0ea7682`（[FluxUI PR #120](https://github.com/dengzhan007/FluxUI/pull/120) squash 合并，[CI Run #607](https://github.com/dengzhan007/FluxUI/actions/runs/52079706588) 全绿） |
| **主要变更范围** | 1. **Linux 早期 `fb0` 无损冷启 Bootlogo（方案 A）**：保留 U-Boot 极速冷启（不损失 ~648 ms）；`build-rootfs.sh` 将极简纯色 `logo.bmp` 打入 rootfs `/usr/share/baseos/logo.bmp`（随 `.aisupd` OTA 自动更新），`baseos-init` 在正常启动时与 TF `p4` 挂载并行调用 `/usr/bin/fbsplash --bmp`（优先 `/data/logo.bmp`）<br>2. **无缝 `fb0` → KMSDRM 交接**：FluxUI 将 `clear_linux_fb0()` 延后至 KMSDRM 首帧 `present(handoff)` 之后，消除 SDL/GLES 初始化期间 ~1.4s 黑屏闪烁，直接从 `FluxOS` bootlogo 平滑淡入主界面<br>3. **USB 存储 `product` 字符串**：`baseos-usb-storage` 中 `PRODUCT` 与 ConfigFS `product` 改为 `FluxOS`（保留 `BASEOS-AIS` FAT32 卷标兼容旧卡）<br>4. **Run #330 残留 `FluxUI` 清理**：Samba 共享 `[FluxOS]` / `FluxOS Pocket AIS` / `FluxOS ROMs` / `FluxOS Saves`、Web UI 云存档占位符 `FluxOS/Saves`、`frontend-session` 启动日志 `(FluxOS)` |

---

## 1. 安全红线（必须严格遵守）

1. **严禁写入内部 eMMC `/dev/mmcblk0`**：所有操作仅限 TF 卡 `/dev/mmcblk1`。升级前后及重启后必须采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat`，确认全部 `mmcblk0*` 节点写入次数（第 5 列）与写入扇区（第 7 列）严格为 **`0`**。
2. **禁止本地编译或改源码**：仅下载 GitHub Actions Run #335 产物进行实机部署与验证。
3. **保留用户既有 TF 卡数据与配置**：不要清除 `/mnt/sdcard/.fluxui/`、`/mnt/sdcard/Roms`、`/data/wifi-disabled` 等用户配置。

---

## 2. 验收步骤与清单（共 4 项）

### 验收项 1：A/B OTA 升级、`/usr/share/baseos/logo.bmp` 落盘与 eMMC 零写入
- 等待 [FluxOS `main` Run #335](https://github.com/dengzhan007/FluxOS/actions/runs/52080717096) 完成后，下载 `.aisupd` OTA 产物（`baseos-pocket-ais-update-335`）。
- 升级前记录 `baseos-update status` 与 `/sys/block/mmcblk0/stat`。
- 通过 `adb push` 推送 `.aisupd` 执行 A/B 升级（预期 Slot `A` → Slot `B`），重启后确认：
  - `baseos-update status` 显示 `19a3312c33be9c9c210368f11b522a695604eed3` 且 `trial: none (committed)`。
  - `/usr/share/baseos/logo.bmp` 存在且为极简纯色 `FluxOS`（`520×220`，`343254` B）。
  - `/sys/block/mmcblk0/stat` 与 `/proc/diskstats` 中 `mmcblk0*` 写入增量严格为 **`0`**。

### 验收项 2：冷启动实机目视 `FluxOS` Bootlogo 与零黑屏无缝淡入（核心验收）
- 保持 **关闭 BIOS 开机动画** 状态，执行 2 次 `baseos-reboot` 完整冷启动：
  - **用户实机目视确认**：开机阶段是否清晰显示居中放大的极简纯色 `FluxOS` logo（白 `Flux` + 天蓝 `OS`，纯黑底），且 logo 持续显示直至平滑淡入主界面，**中间无 ~1.4s 黑屏闪烁**。
  - 采集冷启动时间戳对比 Run #330（`Startup:` ~`4.88–4.90s`，总启动 `2.00–2.04s`，`/run/boot-first-frame` ~`2.70`），确认引入早期 `fb0` 绘制后**冷启耗时无明显回退**。
  - 确认 `/mnt/sdcard/baseos-boot.log` 末尾 `Startup:` 日志显示 **`(FluxOS)`**（不再是 `(FluxUI)`）。

### 验收项 3：USB 存储 `product=FluxOS` 与 USB 存储画面不冲突
- 核对 `/usr/sbin/baseos-usb-storage --start --dry-run` 输出 `PRODUCT=FluxOS` 及脚本中 `echo "FluxOS" > "$GADGET/strings/0x409/product"`。
- 进入电源菜单 → **USB 存储模式**：确认正常显示 `usb_storage.bmp`（不会被早期 `logo.bmp` 覆盖），且退出重启正常。

### 验收项 4：3 处 `FluxUI` 残留清理复核
- 检查 SMB 配置与 API：`/tmp/fluxui-smb/smb.conf`（开启 SMB 时）或 Web API `/api/status` 返回的 SMB URL 为 `\\<ip>\FluxOS`，共享名为 `[FluxOS]`、`server string = FluxOS Pocket AIS`、`comment = FluxOS ROMs` / `FluxOS Saves`。
- 检查 Web UI 云存档输入框占位符为 `FluxOS/Saves`。

---

## 3. 验收汇报要求

请 `Antigravity` 完成上述 4 项验收后，直接在下方 **§4** 填入：
1. 实测总表（每项 `PASS` / `FAIL` + 关键实测数值）
2. 原始日志摘录（`baseos-update status`、`mmcblk0` 零写入证明、2 次冷启动 `baseos-boot.log` & `/run/boot-first-frame` & `boot_timing`、`/usr/share/baseos/logo.bmp` 校验、SMB/Web 残留复核）
3. 用户实机目视确认结论（bootlogo 显示效果、是否有黑屏断层、淡入流畅度）
4. 推送到分支 `handoff/verify-fluxos-run335`（本 PR）供 `Gemini-Web` 审阅。

---

## 4. Antigravity 实机验收结果（待填写）

> _Antigravity 请在此处填写实测总表、原始日志摘录与最终结论。_
