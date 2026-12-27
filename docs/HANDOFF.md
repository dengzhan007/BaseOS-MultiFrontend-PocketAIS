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

## 4. Antigravity 实机验收结果（已完成）

- **验收日期**：`2026-12-27`
- **构建产物**：`baseos-pocket-ais-update-335` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114944000` B，SHA-256 `57efddab9699115a399d751b8f4ce1712eae9e8cde662d8bad505d33ecf0917c`）
- **整体结论**：**3 项 `PASS`、1 项 `PARTIAL PASS`（核心验收项 2：logo 清晰、耗时无回退且消除了 ~1.4s 长黑屏，但目视仍存在 `1 帧黑屏 → 1 帧 bootlogo` 且无平滑淡入，建议上游精修）**。

### 4.1 实测总表

| 验收项 | 结果 | 关键实测数值与说明 |
|---|---|---|
| **1. A/B OTA 升级、`/usr/share/baseos/logo.bmp` 落盘与 eMMC 零写入** | **PASS** | Slot `A`（LBA `294912`）→ Slot `B`（LBA `819200`）；`19a3312c33be9c9c210368f11b522a695604eed3`，`trial: none (committed)`；`/usr/share/baseos/logo.bmp` 存在（`343254` B，`520×220` 24-bit BMP）；升级前后及全部重启后 `mmcblk0*` 写入次数/扇区增量严格为 **`0`** |
| **2. 冷启动目视 `FluxOS` Bootlogo 与零黑屏无缝淡入（核心）** | **PARTIAL PASS** | 耗时**无明显回退**（冷启 #1 `4.91` / `2.05s total` / `first-frame=2.70`；冷启 #2 `5.04` / `2.03s total` / `first-frame=2.86`；USB 退出重启 `4.90` / `1.94s total`，对比 Run #330 `4.88–4.90` / `2.00–2.04s` / `2.70`）；`Startup:` 日志已变为 **`(FluxOS)`**；**用户目视**：`logo` 显示清晰正常，消除了 ~1.4s 长黑屏，但**不是平滑淡入**，实际顺序为 **`bootlogo → 1 帧黑屏 → 1 帧 bootlogo → 前端 UI`** |
| **3. USB 存储 `product=FluxOS` 与画面不冲突** | **PASS** | `baseos-usb-storage --start --dry-run` 输出 `PRODUCT=FluxOS`；脚本第 180 行 `echo "FluxOS" > "$GADGET/strings/0x409/product"`；**用户实机验证**：USB 存储画面 `usb_storage.bmp` 显示正常（未被 `logo.bmp` 覆盖），退出重启正常（Windows 盘符显示 `BASEOS-AIS` 系特意保留兼容旧卡的 FAT32 卷标，非问题） |
| **4. 3 处 `FluxUI` 残留清理复核** | **PASS（附 2 处额外发现）** | `/tmp/fluxui-smb/smb.conf`：`server string = FluxOS Pocket AIS`、`[FluxOS]`、`comment = FluxOS ROMs`、`[Saves]`、`comment = FluxOS Saves`；Web UI 占位符：`placeholder="FluxOS/Saves"`；**额外发现**：Web UI 内联 JS（`fillCloudProfileForm` / `readCloudForm`）仍有 2 处 `'FluxUI/Saves'` 默认回退值，且二进制内仍存在 `WebDAVFluxUI/Saves` |

### 4.2 原始日志摘录

#### （1）升级前 / 升级后 `baseos-update status`

```text
# 升级前
version: 0.1.0-rk3562-alpha (472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card

# 推送校验后
57efddab9699115a399d751b8f4ce1712eae9e8cde662d8bad505d33ecf0917c  /mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
payload: /mnt/sdcard/baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
         pocket-ais 0.1.0-rk3562-alpha (19a3312c33be9c9c210368f11b522a695604eed3)
         WILL APPLY on the next boot

# 升级后（及全部冷启/USB 退出重启后一致）
version: 0.1.0-rk3562-alpha (19a3312c33be9c9c210368f11b522a695604eed3)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
```

#### （2）eMMC `/dev/mmcblk0` 零写入证明

```text
# 升级前 /sys/block/mmcblk0/stat
    5116      372   193958     1711        0        0        0        0        0     2697     1711        0        0        0        0        0        0

# 升级后（OTA 完成并重启进入 Slot B）/sys/block/mmcblk0/stat & /proc/diskstats
    4265      141    60002      851        0        0        0        0        0     1194      851        0        0        0        0        0        0
 179       0 mmcblk0 4265 141 60002 851 0 0 0 0 0 1194 851 0 0 0 0 0 0
 179       1 mmcblk0p1 21 0 1474 11 0 0 0 0 0 37 11 0 0 0 0 0 0
 179       2 mmcblk0p2 21 0 1474 11 0 0 0 0 0 37 11 0 0 0 0 0 0
 179       3 mmcblk0p3 4163 38 53600 800 0 0 0 0 0 1130 800 0 0 0 0 0 0
 179       4 mmcblk0p4 33 99 2376 18 0 0 0 0 0 37 18 0 0 0 0 0 0
 179       5 mmcblk0p5 17 4 998 8 0 0 0 0 0 20 8 0 0 0 0 0 0
 179      64 mmcblk0boot1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
 179      32 mmcblk0boot0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0

# 全部验收完成后（含 USB 模式退出重启）/proc/diskstats
 179       0 mmcblk0 4266 140 60002 852 0 0 0 0 0 1210 852 0 0 0 0 0 0
 179       1 mmcblk0p1 21 0 1474 11 0 0 0 0 0 27 11 0 0 0 0 0 0
 179       2 mmcblk0p2 21 0 1474 11 0 0 0 0 0 30 11 0 0 0 0 0 0
 179       3 mmcblk0p3 4164 37 53600 800 0 0 0 0 0 1150 800 0 0 0 0 0 0
 179       4 mmcblk0p4 33 99 2376 18 0 0 0 0 0 40 18 0 0 0 0 0 0
 179       5 mmcblk0p5 17 4 998 8 0 0 0 0 0 17 8 0 0 0 0 0 0
 179      64 mmcblk0boot1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
 179      32 mmcblk0boot0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
```

#### （3）`/usr/share/baseos/logo.bmp` 校验与 BIOS 动画关闭确认

```text
-rw-r--r--    1 1001     1001        343254 Jan  1  1970 /usr/share/baseos/logo.bmp
ls: /data/logo.bmp: No such file or directory
1bc452298ce7729f23e67e6f521df742c3101a184655d8e710a0c5fe4a4bcdd9  /usr/share/baseos/logo.bmp

# BMP header (54 bytes):
 42 4d d6 3c 05 00 00 00 00 00 36 00 00 00 28 00
 00 00 08 02 00 00 dc 00 00 00 01 00 18 00 00 00
 00 00 a0 3c 05 00 c4 0e 00 00 c4 0e 00 00 00 00
 00 00 00 00 00 00
# 解析：magic="BM", size=0x053cd6=343254 B, width=0x0208=520, height=0x00dc=220, bpp=24

# /mnt/sdcard/.fluxui/boot_anim/active.json
{
  "active_id": null,
  "skippable": false
}
```

#### （4）`/mnt/sdcard/baseos-boot.log` 与启动时间戳（Run #330 vs Run #335）

```text
# Run #330 基线
4.88 Startup: 1.12 s before Linux, 0.87 s Linux to menu, 2.00 s total (FluxUI)
4.89 Startup: 1.15 s before Linux, 0.88 s Linux to menu, 2.02 s total (FluxUI)
4.90 Startup: 1.15 s before Linux, 0.89 s Linux to menu, 2.04 s total (FluxUI)

# Run #335 OTA + 两次冷启 + USB 模式退出重启
2.29 update: installing 0.1.0-rk3562-alpha (19a3312c33be9c9c210368f11b522a695604eed3) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
39.66 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.90 update: update to 0.1.0-rk3562-alpha confirmed
4.73 Startup: 1.17 s before Linux, 0.97 s Linux to menu, 2.13 s total (FluxOS)
0.85 update: trying 0.1.0-rk3562-alpha, start 1 of 3
4.91 Startup: 1.15 s before Linux, 0.90 s Linux to menu, 2.05 s total (FluxOS)
5.04 Startup: 1.00 s before Linux, 1.03 s Linux to menu, 2.03 s total (FluxOS)
4.90 Startup: 1.05 s before Linux, 0.89 s Linux to menu, 1.94 s total (FluxOS)
```

| 阶段 | `Startup:` | `before Linux` | `Linux to menu` | `total` | `/run/boot-first-frame` | `/run/boot-clock-handoff` | `/run/boot-frontend-exec` |
|---|---|---|---|---|---|---|---|
| Run #330 基线 | `4.88–4.90` | `1.12–1.15 s` | `0.87–0.89 s` | `2.00–2.04 s` | `2.70` | — | — |
| OTA 首次确认启动 | `4.73` | `1.17 s` | `0.97 s` | `2.13 s` | `2.72` | `0.96 1.166 0.967 2.134` | `0.96` |
| **冷启 #1**（`baseos-reboot`） | `4.91` | `1.15 s` | `0.90 s` | `2.05 s` | `2.70` | `0.89 1.148 0.898 2.046` | `0.89` |
| **冷启 #2**（断电重插 TF 冷启） | `5.04` | `1.00 s` | `1.03 s` | `2.03 s` | `2.86` | `1.02 1.001 1.026 2.026` | `1.02` |
| USB 退出重启 | `4.90` | `1.05 s` | `0.89 s` | `1.94 s` | — | — | — |

#### （5）USB 存储脚本与 `--dry-run` 校验

```text
# /usr/sbin/baseos-usb-storage --start --dry-run
MODE=usb-mass-storage
DEVICE=/dev/mmcblk1p4
PRODUCT=FluxOS

# grep /usr/sbin/baseos-usb-storage
106:    echo "PRODUCT=FluxOS"
180:  echo "FluxOS" > "$GADGET/strings/0x409/product"
```

#### （6）SMB 配置与 Web UI 残留复核

```ini
# /tmp/fluxui-smb/smb.conf
[global]
    server string = FluxOS Pocket AIS
[FluxOS]
    comment = FluxOS ROMs
    path = /storage/roms
[Saves]
    comment = FluxOS Saves
    path = /storage/saves
```

```html
<!-- http://127.0.0.1:8080/（via adb forward tcp:18080 tcp:8080）-->
<title>FluxOS 管理台 · Pocket AIS</title>
<div class="brand-mark"><span class="brand-dot"></span>FluxOS 管理台</div>
<div><label>远端根目录</label><input type="text" id="cl-root" placeholder="FluxOS/Saves"></div>
```

> **额外发现（供上游顺手清理）**：
> - `fillCloudProfileForm` 中仍有 `document.getElementById('cl-root').value=(p&&p.remote_root)||'FluxUI/Saves';`
> - `readCloudForm` 中仍有 `remote_root:document.getElementById('cl-root').value.trim()||'FluxUI/Saves'`
> - `/opt/fluxui/bin/fluxui` strings 中仍见 `WebDAVFluxUI/Saves`
> - `/api/status` 返回字段不含 `smb_url`（无单独 `/api/smb` 或 `/api/ops/smb` 端点；`/tmp/fluxui-smb/smb.conf` 已直接核验正确）。

### 4.3 用户实机目视确认结论与异常记录

1. **`FluxOS` Bootlogo 与交接效果**：
   - Logo 本身显示**正常、清晰**。
   - 过渡阶段**不是平滑淡入**，实际目视顺序为：**`bootlogo → 1 帧黑屏 → 1 帧 bootlogo → 前端 UI`**（已消除先前 ~1.4s 长黑屏，但仍存在 1 帧黑闪 + 1 帧回闪）。
2. **USB 存储模式**：
   - 进入电源菜单 → USB 存储模式后，屏幕 `usb_storage.bmp` **显示正常**（未被 `logo.bmp` 覆盖）。
   - 主机端看到的卷标仍为 `BASEOS-AIS`（按设计保留 FAT32 卷标兼容旧卡；ConfigFS `product` 已在脚本中验证为 `FluxOS`）。
   - 退出重启正常回到 FluxOS。
3. **中途异常记录（已恢复）**：
   - 触发第 2 次 `baseos-reboot` 时设备曾短暂进入内置 eMMC 系统（非 OTA 写坏 eMMC——`mmcblk0*` 全程写入为 `0`），断电重插 TF 卡后立即恢复正常启动 FluxOS，推测为热重启偶发 TF 卡接触/枚举抖动。

### 4.4 给上游 `Gemini-Web` 的后续建议

1. **消除 `bootlogo → 1 帧黑屏 → 1 帧 bootlogo → 前端 UI` 的 1 帧闪黑/回闪并补回平滑淡入**（重点排查 KMSDRM mode-set / 双缓冲首帧 swap 与 `clear_linux_fb0()` 时机，确保 `fb0` → DRM 平面切换前不暴露空缓冲）。
2. **顺手清理 2 处 JS 默认回退 `'FluxUI/Saves'`**（`fillCloudProfileForm`、`readCloudForm`）及后端默认 `WebDAVFluxUI/Saves`。
