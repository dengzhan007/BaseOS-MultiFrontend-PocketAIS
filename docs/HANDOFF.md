# Pocket AIS 实机验收交接单 — BaseOS Run #314 (FluxUI PR #115 / `5dbeb510`)

## 1. 目标与硬性红线
- **目标**：在 Pocket AIS (RK3562, `1024×768` 4:3 屏) 实机上验收 [FluxUI PR #115](https://github.com/dengzhan007/FluxUI/pull/115)（commit `5dbeb510`）打包后的 BaseOS OTA 产物，验证 4 项修复：
  1. **两级解耦预读流水线 + `effective_frame_count` + 40% RLE 阈值**（消除冷启动 `recv_ms` 阻塞掉帧）；
  2. **GBA 原生 `3:2` 比例 + 同色边带无缝填充**（保持 `3:2` 不拉伸，上下留白自动匹配动画大面积白底并同步应用 BCSH 色温）；
  3. **PS1 录制期自动裁除公共纯黑过扫（overscan）**（裁掉 `pcsx_rearmed` `256×240` 上下 ~49px 固定黑边）；
  4. **Sega CD 录制时长上限 24s / 默认 20.0s**（完整录制 Sonic 开场动画不截断）。
- **硬性红线**：
  - **严禁写入内部 eMMC `/dev/mmcblk0`**，所有操作仅限 TF 卡 `/dev/mmcblk1`。
  - **严禁在本地重新编译 FluxUI 或 BaseOS**，必须原样下载并使用下方指定 CI 产物。
  - 仅做实机 OTA 升级、录制、冷启动压测、日志/画面采样与结果回传，不修改代码。

---

## 2. 精确 CI 产物信息
- **BaseOS Workflow Run**：[Run #314 (`51975881836`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51975881836)
- **OTA 产物名**：`baseos-pocket-ais-update-314`（Artifact ID: `17922523488`，约 114.5 MB，内含 `.aisupd`）
- **内置 FluxUI Commit**：`5dbeb510a743c0e3d898b24007436ebbbcbc8bd2`（[FluxUI CI Run #593](https://github.com/dengzhan007/FluxUI/actions/runs/51975823114)）

---

## 3. 实机验收步骤

### 步骤 1：OTA 升级与 eMMC 零写入验证
1. 从 BaseOS Run #314 下载 `baseos-pocket-ais-update-314`，解压获取 `.aisupd`。
2. 升级前记录 `/sys/block/mmcblk0/stat` 第 7 列（写入扇区数）与当前 A/B 槽位。
3. 通过系统 OTA 流程刷入 `.aisupd` 并重启切换到新槽位。
4. 升级后核对：
   - A/B 槽位已切换成功；
   - `fluxui` 二进制时间戳/版本已更新为 Run #314 产物；
   - `/sys/block/mmcblk0/stat` 写入计数与升级前完全一致（0 写入）。

### 步骤 2：重新录制 `gba`、`psx`、`segacd` 开机动画
> 必须使用新版 FluxUI 重新录制，以生成含 `effective_frame_count`、PS1 过扫裁切、新 RLE 阈值及 Sega CD 20s 默认时长的新 `FXBA0001` 资产。

1. 通过 Web UI（BIOS 开机动画录制面板）或对应 HTTP API 依次重新录制 `gba`、`psx`、`segacd`：
   - **GBA (`gba`)**：确认 `manifest.json` 保持原生 `240×160`（未误裁）且包含 `effective_frame_count`。
   - **PS1 (`psx`)**：确认 `manifest.json` 包含 `effective_frame_count`，且高度已由 `240` 自动裁切（预期约 `256×191`，上下 49px 公共纯黑边已去除）。
   - **Sega CD (`segacd`)**：确认 Web UI 默认推荐时长为 `20.0s`、滑块/输入上限为 `24s`，按默认 `20.0s` 录制并确认 `manifest.json` 包含 `effective_frame_count` 且整段 Sonic 开场动画完整未截断。
2. 导出三个系统的 `manifest.json` 原文及 `frames.bin` 文件大小。

### 步骤 3：冷启动零掉帧遥测（对比 Run #311 基线）
与 Run #311 同口径，对 `psx`、`segacd`、`gba` 各做至少 **2 次冷启动**（真实重启，或按相同冷缓存条件清理页缓存后启动），收集每次播放的 FluxUI 日志指标：`dropped`、`recv_ms`、`max_present_ms`、`frames`、`duration_ms`。

| 系统 | Run #311 基线 (`42db7d3a`) | Run #314 目标 (`5dbeb510`) |
| --- | --- | --- |
| `psx` | `dropped=9–22`, `recv_ms=157–406`, `max_present_ms=16–17` | `dropped=0`（或 `≤1`），`recv_ms≈0`，`max_present_ms≤17` |
| `segacd` | `dropped=42–70`, `recv_ms=738–1175`, `max_present_ms=16–17` | `dropped=0`（或 `≤1`），`recv_ms≈0`，`max_present_ms≤17` |
| `gba` | `dropped=0`, `recv_ms=3`, `max_present_ms=16–17` | 保持 `dropped=0`，`recv_ms≈0` |

### 步骤 4：实机画面比例与同色边带填充核验
1. **GBA (`gba`)**：
   - 画面保持原生 `3:2` 比例，GAME BOY / Nintendo 标志无纵向拉长变形；
   - 白色背景阶段上下留白区域自动填充为与画面白底一致的同色（肉眼视觉填满整屏，无黑色上下黑边）；
   - 最后一帧 crossfade 切入主界面过程无黑边闪烁或色差跳变（如有开启护眼/BCSH，确认边带与画面色温一致）。
2. **PS1 (`psx`)**：
   - `4:3` 满屏显示，原 `pcsx_rearmed` 上下黑边已消除。
3. **Sega CD (`segacd`)**：
   - `4:3` 满屏显示，20.0s 完整播完 Sonic 开场动画且全程流畅无掉帧卡顿。

---

## 4. 结果回传格式
请将验收结果写入新分支（例如 `handoff/verify-baseos-run314-results`）并向 `dengzhan007/BaseOS-MultiFrontend-PocketAIS` 提交 PR，包含：
- OTA 槽位切换与 `/sys/block/mmcblk0/stat` 前后对比；
- `gba` / `psx` / `segacd` 各自新录制的 `manifest.json` 原文与 `frames.bin` 大小；
- 每次冷启动的原始遥测表（`system`, `boot_idx`, `frames`, `dropped`, `recv_ms`, `max_present_ms`, `duration_ms`）；
- GBA 同色边带、PS1 过扫裁切、Sega CD 20s 完整度的实机画面核验结论（如有异常附对应日志或截图采样像素值）。
