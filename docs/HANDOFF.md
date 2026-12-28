# FluxOS / FluxUI Handoff

- **Active Owner**: `Antigravity`
- **Date**: `2026-12-28`
- **Topic**: Pocket AIS (RK3562) 冷启动优化 Wave 1 + Wave 2 实机冷启验收
- **Target Goal**: 将通电 → FluxUI 首帧（`after_crossfade_or_present`）从基线 `3.942s`（正常）/ `4.818s`（I/O 争抢）向 PaperPlaneOS `1.5–1.6s` 推进，同时确保首帧过渡无黑闪、机身内置 eMMC 零写入。

---

## 1. 本轮待验收合入内容

| 仓库 | PR | 已合并 `main` Commit | 核心改动 |
| --- | --- | --- | --- |
| `dengzhan007/FluxOS` | [#141](https://github.com/dengzhan007/FluxOS/pull/141) | `dbd740b377e147583f9183b42c963d0b6ec56c5a` | Wave 1：`usr-lib.sqfs` 切换 LZ4-HC 压缩；新增首帧前延迟 I/O 栅栏（将 `zram0` / `mmcblk0p4` / `aicbsp_init` 等后台重任务推迟至首帧信号后） |
| `dengzhan007/FluxUI` | [#136](https://github.com/dengzhan007/FluxUI/pull/136) | `b1bcb4d35762ec4cfd5ce8f916d45418b341993f` | Wave 2：`gles2.rs` 用 `glTexImage2D` 替换 PBO 纹理上传；`ui/mod.rs` 将 `Canvas` 初始化与 `sdl_init + win_ctx` 并行重叠；`boot_fx.rs` crossfade 时长收紧至 `Full 160ms / Fast 100ms` |

---

## 2. 固件 Artifact 选择（必读）

> **注意时间差**：`FluxOS` `main` 上的 Run #421（`https://github.com/dengzhan007/FluxOS/actions/runs/52282380506`）触发于 `2026-12-28T11:09:21Z`，早于 `FluxUI` `b1bcb4d` 推送至 `main`（`11:10:25Z`）64 秒，因此 Run #421 大概率仍打包旧版 `FluxUI`（`48e06bf`）。

- **请勿使用 Run #421**。
- **必须下载本交接 PR 合并到 `dengzhan007/FluxOS` `main` 之后新触发的 `Build Pocket AIS (RK3562)` artifact**（该次构建同时拉取 `FluxOS dbd740b` 与 `FluxUI b1bcb4d`）。

---

## 3. 硬性边界与红线

1. **禁止触碰内置 eMMC `/dev/mmcblk0*`**：仅刷写外置 TF 卡镜像；每次冷启后必须检查 `/sys/block/mmcblk0/stat`，确认第 5–8 列写入统计严格为 `0 / 0 / 0 / 0`。
2. **零本地编译、零源码修改**：Antigravity 仅负责刷卡、实机观察与 adb 采集；不得在本地编译镜像/二进制或修改仓库源码。
3. **仅测默认配置**：保持 `AnimationSpeed=Full`（即 `160ms` crossfade），勿额外改动启动参数。

---

## 4. 实机验收步骤（连续 3 次真冷启）

将新构建的 Pocket AIS 固件刷入外置 TF 卡后，执行 **3 次连续真冷启**（记为 `run1`、`run2`、`run3`）：

1. **每次冷启前**：完整断电并静置 **`>= 10 秒`**，再重新通电开机。
2. **肉眼视觉核查（每次必看）**：
   - 紧盯 `fb0` bootlogo → FluxUI 主界面的 `160ms` crossfade 过渡。
   - 记录是否存在 **黑闪、白闪、撕裂、花屏或明显卡顿跳帧**。
3. **每次进入 FluxUI 主界面后，立即通过 `adb shell` 采集以下全部数据**：

```sh
echo "=== CMDLINE ==="
cat /proc/cmdline

echo "=== BOOT CLOCK & FIRST FRAME ==="
cat /run/boot-clock-handoff 2>/dev/null || true
cat /run/boot-first-frame 2>/dev/null || true

echo "=== EMMC ZERO-WRITE CHECK (cols 5-8 MUST be 0 0 0 0) ==="
cat /sys/block/mmcblk0/stat

echo "=== FLUXUI BOOT TIMING & DISP TRACE ==="
grep -E "boot_timing:|boot_timing_detail:|disp_trace|before_crossfade_first_swap|after_crossfade_first_swap|after_crossfade_or_present" /var/log/fluxui.log /tmp/fluxui*.log /run/fluxui*.log 2>/dev/null || true

echo "=== DMESG KEY ANCHORS (verify zram0 / mmcblk0p4 / aicbsp_init AFTER first frame) ==="
dmesg | grep -E "baseos-init|frontend-session|boot-first-frame|zram0|mmcblk0p4|aicbsp_init|squashfs|usr-lib" || true
```

*(如 FluxUI 日志路径与上述不同，请用实际日志路径采集完整 `boot_timing:`、`boot_timing_detail:` 与 `disp_trace` 行，并在回传报告中注明实际路径。)*

---

## 5. 基线（`1cb0cd34`）vs Wave 1 + Wave 2 预期对比表

| 指标 | 基线正常 (`coldboot2`) | 基线争抢 (`coldboot1`) | Wave 1+2 预期 | 实测 `run1` | 实测 `run2` | 实测 `run3` |
| --- | --- | --- | --- | --- | --- | --- |
| 通电 → `frontend-session` (`boot-clock`) | `1.783–1.807s` | `1.783–1.807s` | `~1.75–1.81s` | | | |
| 通电 → FluxUI 首帧 (`after_crossfade_or_present`) | `3.942s` | `4.818s` | **`~2.6–2.9s`** | | | |
| `FluxUI boot_timing total` | `2023ms` | `2888ms` | `~850–1150ms` | | | |
| `dlopen` | `743–746ms` | `743–746ms` | 显著下降（LZ4-HC） | | | |
| `sdl_init` | `128–133ms` | `128–133ms` | `~130ms` | | | |
| `win_ctx` | `95–101ms` | `95–101ms` | `~100ms` | | | |
| `canvas`（主线程阻塞） | `210–214ms` | `210–214ms` | **`~0ms`**（并行掩盖） | | | |
| `state` | `72–85ms` | `72–85ms` | `~75–85ms` | | | |
| `first_render` | `50–52ms` | `50–52ms` | `~50ms` | | | |
| `upload_ms` (`before_crossfade_first_swap`) | `264–288ms` | `1152ms` | **`< 30ms`** | | | |
| `crossfade` 总耗时 | `608–637ms` | `1497ms` | **`~180–210ms`** | | | |
| 延迟 I/O 栅栏（`zram0`/`mmcblk0p4`/`aicbsp_init`） | 首帧前抢占 | 首帧前严重抢占 | **全部严格在首帧之后** | | | |
| Crossfade 视觉表现（`Full 160ms`） | 正常 | 正常 | **无黑闪 / 无撕裂** | | | |
| `/sys/block/mmcblk0/stat` cols 5–8 | `0 / 0 / 0 / 0` | `0 / 0 / 0 / 0` | **`0 / 0 / 0 / 0`** | | | |

---

## 6. 回传要求

实机 3 次冷启验收完成后，请按以下方式交接回 `Gemini-Web`：

1. 在本文件（`docs/HANDOFF.md`）中补齐第 5 节的 `run1 / run2 / run3` 实测列，并在文末新增 `## 7. 实机验收结果（Antigravity）`，附上：
   - 实际刷写的 `Build Pocket AIS (RK3562)` Run 号与 artifact 名称；
   - 3 次冷启的视觉观察结论（有无黑闪/异常）；
   - 3 次冷启的关键原始输出（`/run/boot-clock-handoff`、`/run/boot-first-frame`、`boot_timing:`、`boot_timing_detail:`、`disp_trace`、`dmesg` 延迟服务时间锚点、`/sys/block/mmcblk0/stat`）。
2. 将文件顶部 `- **Active Owner**:` 改回 `` `Gemini-Web` ``。
3. 在新分支提交并向 `dengzhan007/FluxOS` `main` 发起 PR，交由 `Gemini-Web` 分析 Wave 3 优化方向。
