# Pocket AIS (RK3562) 真机验收交接单 — BaseOS Run #322（单系统直启 + 首帧前零冗余提速）

> **角色分工**：本交接单由 `Gemini-Web` 生成，交付 `Antigravity` 在 **Pocket AIS (RK3562)** 实机上执行 **BaseOS Run #322** 的 A/B OTA 升级与真机验收，并在验收完成后将实测数据与原始日志回填至本文件（或回报 `Gemini-Web`）。

---

## 0. 本次构建与安全红线

| 项目 | 详情 |
|---|---|
| **交接日期** | `2026-12-26` |
| **目标设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562） |
| **BaseOS CI Run** | [BaseOS `main` Run #322](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/52044507999)（Run ID `52044507999`，`completed / success`） |
| **BaseOS Commit** | `main@c4d0c1adee0f6d731901d82d134259b64f0dcfc9`（[BaseOS PR #97](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/97)） |
| **内置 FluxUI Commit** | `main@812182315cf2eddf235b9250ccb8e7f100366040`（[FluxUI PR #117](https://github.com/dengzhan007/FluxUI/pull/117)） |
| **参考基线** | Run #314（`7571cd8f` + FluxUI `5dbeb510`）；历史冷启动 `uptime_start` 约 `1200–1280ms` |
| **eMMC 安全红线** | **严禁写入内置 eMMC `/dev/mmcblk0`**；全程仅操作 TF 卡 `/dev/mmcblk1` 与标准 A/B OTA 流程，升级前后采集 `/proc/diskstats` 中全部 `mmcblk0*` 节点证明 writes completed = `0`、sectors written = `0` |
| **构建纪律** | **禁止在本地修改源码或重新编译 FluxUI / BaseOS**，直接下载 Run #322 的 `.aisupd` OTA 产物进行真机测试 |

---

## 1. 本次核心改动摘要（验收关注点）

1. **单系统直启架构（参考 PaperPlaneOS）**：
   - `overlay/usr/sbin/frontend-session` 重写精简为单系统直启（36 KB → ~6 KB），彻底移除多前端发现/选择器/兼容层启动链。
   - `build-rootfs.sh` 已从 rootfs 中剔除 5 个已退役多前端脚本：
     - `/usr/sbin/baseos-frontend-discovery`
     - `/usr/sbin/baseos-frontend-manager`
     - `/usr/sbin/baseos-frontend-compat`
     - `/usr/sbin/baseos-frontend-paths`
     - `/usr/sbin/boot-selector-held`
2. **冷启动首帧前零冗余优化**：
   - `frontend-session` 冷启动直接拉起 `$FLUXUI_BIN`（优先 `/data/fluxui-override/fluxui`，默认 `/opt/fluxui/fluxui`），消除第二层 `/bin/sh /opt/fluxui/launch.sh` 解释器开销；冷启动跳过 `pidof` 扫描；`select_boot_log` 与 `Startup:` 日志写入移至 `/run/boot-first-frame` 后执行，**首帧前零 FAT32 写入**。
   - `src/baseos-init.c` 的 `spawn_hw_prep()` 首帧前仅保留 `baseos-rk817-audio apply`（保证 BIOS 开机动画音频立刻就绪且不被阻塞）；`baseos-rk817-poweroff-prep --clear-only` 与 `baseos-fan apply` 已移入 `spawn_deferred_services()`，在 `/run/boot-first-frame` 后异步执行。
   - `FluxUI` 侧 `packaging/baseos/launch.sh`（作为兼容/手动入口保留）已消除冷启动无条件 `killall` / `sleep 0.2`，加入 `/mnt/sdcard/Bezels/.seeded` 标记并改用 `exec "$BIN"`。
3. **保留能力（不得回归）**：
   - A/B OTA `baseos-update confirm`、`Back` 键切 eMMC、电源菜单 USB 存储模式、ADB、SSH、`/data/fluxui-override/fluxui` 热覆盖、TF 卡数据目录布局（`Games` / `Roms` / `Saves` / `Bios` / `.baseos/instances/fluxui--pocket-ais`）。

---

## 2. 实机验收清单（5 项）

### 测试 1：Run #322 A/B OTA 升级、槽位提交与 eMMC 零写入
- [ ] 记录升级前 `/proc/diskstats` 中全部 `mmcblk0*` 行。
- [ ] 从 Run #322 下载 `.aisupd` OTA 包，校验本地与推送至 `/mnt/sdcard/` 后的 SHA-256 一致，重启触发 A/B OTA 升级。
- [ ] 开机进入 FluxUI 后，检查 `baseos-update status`：
  - `version` 包含 build `c4d0c1adee0f6d731901d82d134259b64f0dcfc9`；
  - `trial: none (committed)`、`payload: none on the card`；
  - 记录槽位切换方向（如 `B -> A` 或 `A -> B`）。
- [ ] 核对 `/proc/diskstats` 中所有 `mmcblk0*` 节点第 7 列（writes completed）与第 10 列（sectors written）仍严格为 **`0`**。

### 测试 2：连续 2 次干净冷启动耗时采集
- [ ] 连续执行 2 次纯冷启动（断电/重启后不触碰按键，正常进入 FluxUI）。
- [ ] 每次采集并记录：
  - `/run/boot-first-frame`、`/run/boot-frontend-exec`、`/proc/uptime`；
  - `dmesg` 中 `baseos: rk3562 baseos-init start`、`baseos-init done` 与首帧相关时间戳；
  - FluxUI 启动日志中的 `FluxUI boot_timing:` 与 `FluxUI boot_timing_detail:`（重点对比 `uptime_start`、`uptime_ui`、`total` 与上版差异）；
  - 确认开机日志在首帧后已正常落盘且无报错。

### 测试 3：单系统直启进程树与 rootfs 精简核验
- [ ] 执行 `ps` / `ps -ef` 核对进程树：确认 `frontend-session` 直接拉起 `/opt/fluxui/fluxui`（或 `/data/fluxui-override/fluxui`），**不存在** `/bin/sh /opt/fluxui/launch.sh` 中间壳进程。
- [ ] 确认以下 5 个已退役脚本在 `/usr/sbin/` 中均不存在：
  - `baseos-frontend-discovery`
  - `baseos-frontend-manager`
  - `baseos-frontend-compat`
  - `baseos-frontend-paths`
  - `boot-selector-held`

### 测试 4：首帧前音频 & 首帧后延后服务核验
- [ ] 确认 BIOS 开机动画音频正常输出（无爆音、无缺失或明显延迟）。
- [ ] 确认首帧后延后服务均已正常就绪：
  - ZRAM：`cat /proc/swaps` 可见 `/dev/zram0`（512 MiB）；
  - `/data` 已 remount 为 `rw`（`grep ' /data ' /proc/mounts`）；
  - 风扇策略、Wi-Fi、ADB、SSH 均正常在线；
  - `dmesg` / `frontend-session` 日志中无 `baseos-rk817-poweroff-prep`、`baseos-fan` 或 `baseos-rk817-audio` 报错。

### 测试 5：基础交互与保留功能回归
- [ ] 游戏列表正常加载，快速进退 1 个游戏无异常。
- [ ] 电源菜单中 USB 存储模式入口正常可见。
- [ ] 如有条件，顺带确认 `Back` 键切 eMMC 功能未受影响。
- [ ] 全部测试结束后再次采集 `/proc/diskstats` 确认 `mmcblk0*` 全程 0 写入。

---

## 3. 验收回传模板

请 `Antigravity` 完成后按以下结构回报结果：
1. **总表**：测试 1–5 的 `PASS / FAIL` 与核心指标。
2. **冷启动对比数据**：2 次干净冷启动的 `baseos-init start/done`、`uptime_start`、`uptime_ui`、`boot-first-frame` 原始日志行。
3. **进程树与精简文件核验输出**：`ps` 片段与 `ls /usr/sbin/baseos-frontend-* /usr/sbin/boot-selector-held` 输出。
4. **eMMC 零写入证明**：升级前、OTA 后、测试结束后的 `/proc/diskstats` `mmcblk0*` 片段。
5. **异常日志**（如有）：`dmesg` 或 `frontend-session` 关键错误行。
