# Pocket AIS (RK3562) 实机验收交接单 — BaseOS Run #330（FluxOS 品牌统一、极简纯色 Bootlogo、霍尔扳机测试与数字模式）

> **角色分工**：本交接单由 `Gemini-Web` 生成，面向 `Antigravity` 在 **Pocket AIS (RK3562)** 真机上执行 **BaseOS `main` Run #330** 的 A/B OTA 升级与实机验收。所有编译与 CI 均已由 `Gemini-Web` 在 GitHub Actions 完成并通过，**请勿在本地修改源码或重新编译 FluxUI / BaseOS**。验收完成后请将实测数据与结论填回本文件底部 **§4** 并提交到本分支。

---

## 0. 本次合流构建与基线信息

| 项目 | 详情 |
|---|---|
| **日期** | `2026-12-27` |
| **目标设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562，`1024×768` 4:3 IPS） |
| **BaseOS CI Run** | [BaseOS `main` Run #330](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/52073769743)（Run ID `52073769743`） |
| **BaseOS Commit** | `472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a`（[BaseOS PR #101](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/101) squash 合并） |
| **内置 FluxOS (FluxUI)** | `135a44d5869427716418b415d3d54b9d6a8f8ed5`（[FluxUI PR #119](https://github.com/dengzhan007/FluxUI/pull/119) squash 合并，[CI Run #605](https://github.com/dengzhan007/FluxUI/actions/runs/52073245029) 全绿） |
| **主要变更范围** | 1. 新版极简纯色 `FluxOS` 开机 logo（`520×220`，纯黑底 `#000000` + 白 `Flux` `#EEF3F9` + 天蓝 `OS` `#38BDF8`，无渐变、无左侧 F 图标、无分割线与 `POCKET AIS` 副标题）与 `usb_storage.bmp`（`560×340`）<br>2. 全链路用户可见 `FluxUI` / `BaseOS` 文案统一为 `FluxOS`（保留兼容路径 `/mnt/sdcard/.fluxui/`、`/opt/fluxui/bin/fluxui`、`BASEOS_*` 机器可读字段、`.aisupd` OTA）<br>3. 清理 `baseos-config` 与 `baseos-init` 遗留的多前端 `frontend_id` / `selector_key` 输出（对旧卡配置静默兼容）<br>4. FluxOS 设置 UI & Web UI 新增霍尔线性扳机实时测试弹窗（`ABS_Z` / `ABS_RZ`）与数字扳机速发模式开关（`trigger_digital`，25%/15% vs 线性 55%/35%），以及 `EmmcRomsHook` 弹窗内的 `/run/emmc-sys/usr` 只读桥接状态显示<br>5. 包含前序 PR #118（首帧后写入 `/run/boot-first-frame`）与 PR #100（`baseos-init` 延后服务兜底对齐） |

---

## 1. 安全红线（必须严格遵守）

1. **严禁写入内部 eMMC `/dev/mmcblk0`**：所有操作仅限 TF 卡 `/dev/mmcblk1`。升级前后及重启后必须采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat`，确认全部 `mmcblk0*` 节点写入次数（第 5 列）与写入扇区（第 7 列）严格为 **`0`**。
2. **禁止本地编译或改源码**：仅下载 GitHub Actions Run #330 产物进行实机部署与验证。
3. **保留用户既有 TF 卡数据与配置**：不要清除 `/mnt/sdcard/.fluxui/`、`/mnt/sdcard/Roms`、`/data/wifi-disabled` 等用户配置。

---

## 2. 验收步骤与清单（共 5 项）

### 验收项 1：A/B OTA 升级、槽位确认与 eMMC 零写入
- 等待 [BaseOS `main` Run #330](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/52073769743) 完成后，下载 `.aisupd` OTA 产物（`baseos-pocket-ais-update-330`）。
- 升级前记录 `baseos-update status` 与 `/sys/block/mmcblk0/stat`。
- 通过 `adb push` 推送 `.aisupd` 并执行 A/B 升级（预期 Slot `B` → Slot `A`），重启后确认：
  - `baseos-update status` 显示 `472c75ede3859b7a7b4e3cb2bfa6be6e5d477b1a` 且 `trial: none (committed)`。
  - `/etc/baseos-release` 包含 `PRETTY_NAME="FluxOS 0.1.0-rk3562-alpha (Pocket AIS)"` 且保留原有 `BASEOS_*` 键值。
  - `/sys/block/mmcblk0/stat` 与 `/proc/diskstats` 中 `mmcblk0*` 写入增量严格为 `0`。

### 验收项 2：新版极简纯色 `FluxOS` Bootlogo & USB Mass Storage 画面
- 检查 `p1`（`BASEOS_BOOT`）上的 `logo.bmp` 是否已更新为新版（注：若 `.aisupd` 仅更新 rootfs 槽位 A/B 未覆盖 `p1` 上的 `logo.bmp`，请记录该行为，并可从 Run #330 镜像/产物中核对 `logo.bmp` SHA-256 或按需同步到 `p1` 以便实机目视确认）。
- 冷启动时由用户目视确认开机 Logo：纯黑底居中放大纯色 `FluxOS`（白 `Flux` + 天蓝 `OS`，无渐变、无左侧图标/分割线/机型副标题）。
- 进入电源菜单 → **USB 存储模式**：
  - 确认屏幕显示 `FluxOS` 顶部标识与 `FLUXOS · TF CARD` 副标题；
  - 确认连接 PC 后 USB Mass Storage 设备厂商/产品字符串为 `Pocket AIS FluxOS` / `FluxOS-PocketAIS`。

### 验收项 3：霍尔线性扳机实时测试 & 数字扳机模式（掌机 UI + Web UI）
- 在掌机 **设置 → 控制（Controls）** 中：
  - 打开 **扳机测试（Trigger Test）** 弹窗，分别轻按/重按/松开 L2 与 R2 霍尔线性扳机，确认实时轴数值与进度条平滑响应并回弹归零。
  - 切换 **扳机模式（Trigger Mode）**（线性模拟 vs 数字速发），重启一次确认持久化生效。
- 浏览器或 `curl` 访问 Web UI（`http://<device-ip>:8080/api/system/hardware`）：
  - 确认 `GET /api/system/hardware` 返回 `trigger_digital` 字段，且 `POST` 切换后与掌机端设置同步。

### 验收项 4：eMMC 只读桥接状态、遗留配置清理与首帧启动对齐
- 在掌机打开 **eMMC ROMs Hook** 弹窗，确认显示 `/run/emmc-sys/usr` 只读桥接状态行。
- 执行 `baseos-config`（只读查询），确认不再输出已退役的 `frontend_id` / `selector_key`，且旧卡配置文件无报错。
- 采集至少 1 次稳态冷启动日志，检查 `/run/boot-first-frame` 是否已正常生成（对比 Run #322 的 `MISSING`），以及 `/mnt/sdcard/baseos-boot.log` 中 `Startup:` 时间戳是否不再等满 6 秒超时。

### 验收项 5：全链路 `FluxOS` 品牌统一与基础回归
- 抽查掌机设置菜单、Web UI（首页 / 主题色 / 开机动画页）、FTP 欢迎语等用户可见文案，确认统一显示 `FluxOS`（无残留 `FluxUI` / `BaseOS` 用户文案）。
- 确认原有 TF 卡游戏列表、快速进退游戏、ADB、SSH、Web 8080、`Back` 键切 eMMC 均正常无回归。

---

## 3. 验收汇报要求

请 `Antigravity` 完成上述 5 项验收后，直接在下方 **§4** 填入：
1. 实测总表（每项 `PASS` / `FAIL` + 关键实测数值）
2. 原始日志摘录（`baseos-update status`、`mmcblk0` 零写入证明、`/etc/baseos-release`、`/run/boot-first-frame` 与冷启动 `boot_timing`、`/api/system/hardware` 响应）
3. 用户实机目视与手感确认结论（bootlogo、USB 存储画面、霍尔扳机测试/数字模式、品牌文案）
4. 如发现任何问题或非阻塞跟进项，明确列出复现信息，推送到分支 `handoff/verify-baseos-run330`（本 PR）供 `Gemini-Web` 审阅。

---

## 4. Antigravity 实机验收结果（待填写）

> _Antigravity 请在此处填写实测总表、原始日志摘录与最终结论。_
