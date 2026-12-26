# Antigravity 实机验收交接单 — BaseOS Run #308（FluxUI PR #113 + PS1 BIOS 开机动画）

> **交接目标**：在 Pocket AIS (RK3562) 实机上验证 **BaseOS Run #308**（集成 FluxUI `b5794d2e` / PR #113）的高熵 RLE 60 FPS 零掉帧优化，并端到端测试 **PS1 BIOS 开机动画**录制与播放。
> **硬性红线**：
> 1. **严禁写入内部 eMMC `/dev/mmcblk0`**（所有操作与存储仅限 TF 卡 `/dev/mmcblk1`）。
> 2. **严禁本地重新编译 BaseOS 或 FluxUI**，必须直接刷入/验证 CI 产物。
> 3. **严禁直推 `main` 或未经确认合并 PR**；验收结果请提交到新分支并开 PR 回写本文件。

---

## 一、待验 CI 产物与基线信息

| 项目 | 数值 / 链接 |
|---|---|
| **BaseOS CI Run** | Run #308 (`51964283455`) — `completed / success`<br>https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51964283455 |
| **OTA 产物名称** | `baseos-pocket-ais-update-308` |
| **BaseOS 源码提交** | `main` @ `7571cd8fd5f2527917d41be219cb3fe51cba8e1b`（PR #89 已合并） |
| **集成 FluxUI 提交** | `b5794d2eebe1ed51c31877bc74612f0eda36a892`（[FluxUI PR #113](https://github.com/dengzhan007/FluxUI/pull/113)，CI Run #588 `51964261364` 全绿） |
| **上次基线（Run #304）** | Slot B 活跃，`BASEOS_BUILD=018e86a1231dac5c2518a8fe62f657ce6c027994`<br>`/opt/fluxui/bin/fluxui` SHA-256：`bb9dc4cc0cc9df1488a602e3b82d5e54bd93a5df3098f076d3ed91254763b12f` |

### 本次 FluxUI PR #113 核心改动
1. `crates/flux-web/src/bios_pack.rs`：
   - `BootAnimBinReader` 改用 `BufReader::with_capacity(512 * 1024, file)`，消除高熵 RLE 解码时的海量小粒度系统调用。
   - `decode_rgb565_frame_to_argb` 改为 slice 批量填充/拷贝，消除逐像素 `Vec::push`。
   - `encode_rgb565_frame` 新增 25% RLE 压缩收益阈值，收益不足时自动回退无压缩 RAW 帧编码。
2. `crates/flux-app/src/ui/boot_fx.rs`：
   - 预解码队列扩容至 `sync_channel(12)`，配合非阻塞 `recycle_tx`/`recycle_rx` 实现帧缓冲零分配复用。

---

## 二、实机验收项（4 项）

### Test 1：Run #308 A/B OTA 升级与二进制校验
1. 从 BaseOS Run #308 下载产物 `baseos-pocket-ais-update-308`。
2. 记录升级前 `/sys/block/mmcblk0/stat` 写入计数基线。
3. 执行 Pocket AIS A/B OTA 升级并重启进入新槽位（预期从 Slot B 切至 Slot A）。
4. 记录并核验：
   - 当前活跃槽位与 `/etc/baseos-release` 中的 `BASEOS_BUILD`；
   - `sha256sum /opt/fluxui/bin/fluxui`（必须与 Run #304 基线 `bb9dc4cc0cc9df1488a602e3b82d5e54bd93a5df3098f076d3ed91254763b12f` 不同）。

### Test 2：高熵 `320×224` `FXBA0001` RLE (`segacd_1798292574`) 60 FPS 回归
> **注意**：**不要重新录制** `segacd_1798292574`，直接使用 TF 卡上现有动画文件，验证纯解码/播放路径优化效果。
1. 将开机动画切换为 `segacd_1798292574` 并触发开机播放。
2. 采集 `fluxui` 日志中的播放统计行（`frames=... trimmed=... dropped=... elapsed=... actual_fps=...` 及 crossfade 时间戳）。
3. **验收标准**：相比 Run #304 基线（`dropped=70`，`51.3 FPS`，`trimmed=0`），实现 `dropped=0`（或极接近 0）且 `actual_fps ≈ 60.0`，无肉眼可见卡顿。

### Test 3：PS1 BIOS 开机动画端到端录制与播放测试
1. **前置文件核验**（对照 `FluxUI/crates/flux-core/src/bios.rs`）：
   - BIOS 目录：`/mnt/sdcard/Bios/`（大小写不敏感，`/mnt/sdcard/BIOS/` 亦可）。
   - 支持文件名（按优先级，大小写不敏感）：
     1. `scph5501.bin`（美版，推荐）
     2. `scph5500.bin`（日版）
     3. `scph5502.bin`（欧版）
     4. `scph1001.bin`
     5. `PSXONPSP660.bin`
     - 以及任意文件名含 `scph` / `psx` / `ps1` 且大小完全匹配的 BIOS 文件。
   - 精确文件大小：`524,288` 字节（`512 KiB`）。
   - ROM 前置条件：PS1 ROM 目录至少存在 1 个 PS1 ROM（`pcsx_rearmed` 启动必需）。
   - 若实机缺少 BIOS 或 ROM，请先暂停该项并向用户确认放入后再执行录制。
2. **触发录制**：
   - 通过 Pocket AIS Web UI / API 触发 PS1 BIOS 开机动画录制（FluxUI 自动启用 `pcsx_rearmed_show_bios_bootlogo = enabled`，最长录制 `16.0s`，PS1 开机序列通常约 12–15s）。
   - 记录录制耗时、生成文件 ID、文件体积、分辨率、总帧数、末尾黑帧裁切数（`trimmed`）及 API 返回状态。
3. **实机播放验收**：
   - 启用新录制的 PS1 开机动画并重启/播放，采集 `fluxui` 播放日志（`frames` / `trimmed` / `dropped` / `elapsed` / `actual_fps` / `crossfade`）。
   - 核验 PS1 经典开机音效/BGM 是否同步、无爆音、420ms Smoothstep 过渡自然，并记录用户主观观感反馈。

### Test 4：`gba_1798286847` 回归 + `/dev/mmcblk0*` 0 写入核验 + 配置恢复
1. 切回 `gba_1798286847` 播放一次，确认无退化（Run #304 基线：`frames=247/270 trimmed=23 dropped=0`，`elapsed=4107ms`，`actual_fps=60.1`，`crossfade - elapsed ≈ 542ms`）。
2. 对比 `/sys/block/mmcblk0/stat` 与所有 `/sys/block/mmcblk0*/stat`，确认内部 eMMC 写入增量为严格 **`0`**。
3. 按用户偏好恢复最终开机动画配置。

---

## 三、回传格式要求

请在新分支（如 `handoff/verify-baseos-run308-results`）更新本文件底部附加实测结果并提交 PR，包含：
- 4 项测试逐项 `PASS / FAIL` 结论；
- 关键原始日志摘要（`BASEOS_BUILD`、`fluxui` SHA-256、`segacd_1798292574` / PS1 / `gba_1798286847` 的完整播放统计行、`/sys/block/mmcblk0/stat` 前后对比）；
- 用户对 PS1 与 Sega CD 开机动画实机观感/音效的主观确认。
