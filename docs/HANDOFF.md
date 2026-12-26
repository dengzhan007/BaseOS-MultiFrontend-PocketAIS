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

---

## 四、Pocket AIS (RK3562) 实测验收结果（2026-12-26）

### 4.1 逐项结论总表

| 编号 | 验收项 | 结论 | 关键实测数值与说明 |
|---|---|---|---|
| **Test 1** | **Run #308 A/B OTA 升级与二进制校验** | **PASS** | • OTA 产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,944,000` B），本地与设备端 SHA-256 均为 `b6e0bf5461d1efd326c3675a155039737e134263391e7c1b0836e77478ceda8d`；解压 `rootfs.img.gz` SHA-256 为 `2e7b842e4c092cf671eda180a2c5fd5f58a6898784c4e9228523dc2c309b69ce`（与 `manifest` 完全一致）。<br>• Slot **`B`** → Slot **`A`**（`active LBA 294912, inactive LBA 819200, 524288 sectors`，`trial: none (committed)`，`payload: none on the card`），写入校验耗时 `39.63s`。<br>• `BASEOS_BUILD`：`018e86a1231dac5c2518a8fe62f657ce6c027994` → **`7571cd8fd5f2527917d41be219cb3fe51cba8e1b`**。<br>• `/opt/fluxui/bin/fluxui`（`10,788,592` B）SHA-256：`bb9dc4cc...` → **`b200a115ffd3632974d4dea320ada461b2dfca572c61ec7b3fb17100e78f00d8`**。 |
| **Test 2** | **`segacd_1798292574` 60 FPS 回归（未重录）** | **FAIL（部分改善）** | • 3 次干净冷启动实测：`dropped=59 / 52.7 FPS`、`dropped=53 / 53.4 FPS`、`dropped=59 / 52.7 FPS`。<br>• 相比 Run #304 基线（`dropped=70 / 51.3 FPS`）仅改善 `11–17` 帧（`+1.4–2.1 FPS`），未达成 `dropped=0 / ≈60.0 FPS` 目标。<br>• **用户听感反馈**：「Sega CD 声音明显没有播放完」——经核查 WAV 头，`segacd_1798292574/audio.wav` 数据体仅 `1,413,020` B（44.1kHz/16bit/2ch = **`8.010s`**），与 `manifest.duration_ms=8000` 及播放耗时 `elapsed=7989ms` 吻合，系 Run #301 录制时 8s 时长上限截断了 Sega CD BIOS 音效。 |
| **Test 3** | **PS1 BIOS 开机动画端到端录制与播放** | **PASS（附 2 项优化建议）** | • 前置文件就绪：`/mnt/sdcard/Bios/SCPH1001.bin`（`524,288` B，MD5 `924e392ed05558ffdb115408c263dccf`，SHA-256 `71af94d1e47a68c11e8fdb9f8368040601514a42a5a399cda48c7d3bff1e99d3`）被 `/api/bios` 正确识别；`/mnt/sdcard/Roms/PS/` 含 `Bloody Roar II.bin/.cue`，`pcsx_rearmed_libretro.so` `core_found=true`。<br>• 录制成功：`POST /api/bios/boot-anim/record`（`duration_secs=16.0, fps=60`）耗时 **`35,507 ms`**，生成 **`ps1_1798298036`**（`256×240`, `960` 帧, `16000 ms`, `has_audio=true`；`frames.bin` = `8,871,276` B `FXBA0001`、`audio.wav` = `2,822,444` B）。<br>• 播放实测：`frames=805/960 trimmed=130 dropped=25 elapsed=13847ms actual_fps=58.1 fmt=bin skipped=false`（`crossfade=14523ms`，黑帧裁切精准）。<br>• **用户反馈**：「画面正常显示，但不是全屏，声音正常。」<br>• 待上游优化项：① `boot_fx.rs` 按像素比 `sw/sh`（PS1 `256/240 ≈ 1.07`）传给渲染器而非 `4:3`，导致 1024×768 屏幕左右留黑边；② `ps1` 仍有 `dropped=25`（`58.1 FPS`）。 |
| **Test 4** | **`gba_1798286847` 回归 + eMMC 零写入 + 配置恢复** | **PASS** | • `gba_1798286847` 回归：`frames=247/270 trimmed=23 dropped=0 elapsed=4115ms actual_fps=60.0 fmt=bin skipped=false`（`crossfade=4669ms`，`crossfade - elapsed = 554ms`；OTA 首启亦为 `dropped=0 elapsed=4113ms actual_fps=60.1`），无退化。<br>• 全程 `/proc/diskstats` 与 `/sys/block/mmcblk0*/stat` 所有 `mmcblk0*` 节点第 7 列（writes completed）与第 10 列（sectors written）**严格为 `0`**。<br>• 已恢复 `active.json` 为 `gba_1798286847`（`skippable: false`），SHA-256 与升级前逐字节一致：`883dd4351f767e161deb15ff4fa71f73a7388d3a76e452bf66cee2019054cb42`。 |

---

### 4.2 关键原始日志

#### Test 1：`baseos-update status`、`BASEOS_BUILD` 与 `fluxui` SHA-256

```text
BASEOS_VERSION=0.1.0-rk3562-alpha
BASEOS_BUILD=7571cd8fd5f2527917d41be219cb3fe51cba8e1b
---STATUS---
version: 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card
---SHA---
b200a115ffd3632974d4dea320ada461b2dfca572c61ec7b3fb17100e78f00d8  /opt/fluxui/bin/fluxui
-rwxr-xr-x    1 1001     1001      10788592 Jan  1  1970 /opt/fluxui/bin/fluxui
---HISTORY (tail -n 3)---
44e36089b01705f45ea7777d84cf282c529b0d65bc4082c530ac75b13ded7765 0.1.0-rk3562-alpha 35551c4d873bb780af717c72f34a4643b9ebe27c
8c2846ac2b2ffeb2681af08ae6a6a092d730ef1366e1798513a2f28d7ab80285 0.1.0-rk3562-alpha 018e86a1231dac5c2518a8fe62f657ce6c027994
2e7b842e4c092cf671eda180a2c5fd5f58a6898784c4e9228523dc2c309b69ce 0.1.0-rk3562-alpha 7571cd8fd5f2527917d41be219cb3fe51cba8e1b
---BOOT_UPDATE---
2.29 update: installing 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
39.63 update: 0.1.0-rk3562-alpha written and checked; restarting into it
2.20 update: update to 0.1.0-rk3562-alpha confirmed
2.15 update: trying 0.1.0-rk3562-alpha, start 1 of 3
```

#### Test 2：`segacd_1798292574`（3 次冷启动完整统计行）

```text
# 冷启动 #1
FluxUI boot_anim: id=segacd_1798292574 target=60fps frames=421/480 trimmed=0 dropped=59 elapsed=7987ms actual_fps=52.7 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=2000ms uptime_ui=12550ms total=10559ms (pre_ui=15ms fb0=40ms sdl=1905ms canvas=0ms state=4ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=8541ms first_present=0ms)

# 冷启动 #2
FluxUI boot_anim: id=segacd_1798292574 target=60fps frames=427/480 trimmed=0 dropped=53 elapsed=7991ms actual_fps=53.4 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1220ms uptime_ui=11320ms total=10109ms (pre_ui=15ms fb0=53ms sdl=1442ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=8544ms first_present=0ms)

# 冷启动 #3（用户肉眼/听感复测）
FluxUI boot_anim: id=segacd_1798292574 target=60fps frames=421/480 trimmed=0 dropped=59 elapsed=7989ms actual_fps=52.7 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1290ms uptime_ui=11420ms total=10135ms (pre_ui=15ms fb0=55ms sdl=1466ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=8543ms first_present=0ms)
```

#### Test 3：`ps1_1798298036` 播放统计行

```text
FluxUI boot_anim: id=ps1_1798298036 target=60fps frames=805/960 trimmed=130 dropped=25 elapsed=13847ms actual_fps=58.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1210ms uptime_ui=17310ms total=16112ms (pre_ui=14ms fb0=57ms sdl=1461ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=14523ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1038ms (dlopen=785ms sdl_init=141ms win_ctx=97ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=423ms first_render=50ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### Test 4：`gba_1798286847` 回归（含 OTA 首启）

```text
# OTA 后首次启动（已达零掉帧）
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4113ms actual_fps=60.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=2560ms uptime_ui=8830ms total=6270ms (pre_ui=14ms fb0=52ms sdl=1482ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=4667ms first_present=0ms)

# Test 4 干净冷启动回归
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4115ms actual_fps=60.0 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1270ms uptime_ui=7490ms total=6230ms (pre_ui=15ms fb0=51ms sdl=1441ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4669ms first_present=0ms)
```

#### `/proc/diskstats` 与 `/sys/block/mmcblk0*/stat` 零写入证明

- **升级前基线（Slot B）**：
  `179       0 mmcblk0 4240 92 57784 839 0 0 0 0 0 1204 839 0 0 0 0 0 0`
- **OTA 升级完成并重启提交后（Slot A）**：
  `179       0 mmcblk0 4218 114 57784 826 0 0 0 0 0 1204 826 0 0 0 0 0 0`
- **Test 4 完成后**：
```text
 179       0 mmcblk0 4241 91 57784 827 0 0 0 0 0 1197 827 0 0 0 0 0 0
 179       1 mmcblk0p1 13 0 981 8 0 0 0 0 0 24 8 0 0 0 0 0 0
 179       2 mmcblk0p2 13 0 981 7 0 0 0 0 0 20 7 0 0 0 0 0 0
 179       3 mmcblk0p3 4177 24 53656 794 0 0 0 0 0 1127 794 0 0 0 0 0 0
 179       4 mmcblk0p4 23 67 1598 13 0 0 0 0 0 27 13 0 0 0 0 0 0
 179       5 mmcblk0p5 5 0 488 3 0 0 0 0 0 7 3 0 0 0 0 0 0
 179      64 mmcblk0boot1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
 179      32 mmcblk0boot0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
```
- **Sega CD 复测并恢复配置后最终状态**：
  `179       0 mmcblk0 4221 111 57784 829 0 0 0 0 0 1214 829 0 0 0 0 0 0`（全部子分区及 `mmcblk0boot0/1` 第 7 列与第 10 列均为 **`0`**）。

---

### 4.3 补充诊断线索（供上游定位掉帧与 PS1 比例）

三段 `FXBA0001` 文件经 `adb pull` 实测 TF 卡读取吞吐均在 `15.7–19.5 MB/s`（`segacd` `13.2 MB` 仅需 `0.716s`），SD 卡 I/O 并非瓶颈。解析帧索引后的分布如下：

| 片段 ID | 分辨率 | 像素数 | RAW RGB565 | 帧数 | `frames.bin` | 编码统计 | 单帧 `p50 / p90 / max` | 掉帧 | 实际 FPS |
|---|---|---|---|---|---|---|---|---|---|
| `gba_1798286847` | `240×160` | 38,400 | 76,800 B | 270 | 1,090,945 B | `codec=1:270` | `4,608 / 4,894 / 5,976` B | `0` | `60.0–60.1` |
| `ps1_1798298036` | `256×240` | 61,440 | 122,880 B | 960 | 8,871,276 B | `codec=1:960` | `7,342 / 16,557 / 16,557` B | `25` | `58.1` |
| `segacd_1798292574` | `320×224` | 71,680 | 143,360 B | 480 | 13,187,863 B | `codec=1:480` | `30,195 / 30,285 / 31,241` B | `53–59` | `52.7–53.4` |

1. **掉帧随像素量与 RLE 单帧复杂度单调上升**：`gba` (`38.4k px`, `p50=4.6KB`, `dropped=0`) → `ps1` (`61.4k px`, `p90=16.5KB`, `dropped=25`) → `segacd` (`71.7k px`, `p50=30.2KB`, `dropped=53–59`)。PR #113 的 `BufReader(512KB)` + `recycle_tx/rx` 仅追回 `11–17` 帧，建议上游在 `boot_fx.rs` 补充 `decode_ms` / `present_ms` 分段打点（排查 `decode_rgb565_frame_to_argb` 与 `draw_game_frame` / `eglSwapBuffers` 各自耗时），并评估将 `segacd_1798292574` 重录（或延长录制时长超过 8s 以覆盖完整 Sega CD BIOS 音效）。
2. **PS1 非全屏原因**：`boot_fx.rs` 调用 `present_game_frame` 时传入 `aspect = (sw as f32) / (sh as f32)`，PS1 BIOS 分辨率 `256×240`（`16:15 ≈ 1.067:1`）在 `1024×768`（`4:3`）屏幕上左右出现黑边；建议针对家用机平台（PS1/Sega CD 等）按 DAR `4:3` 呈现。
3. **Sega CD 声音未放完原因**：`segacd_1798292574/audio.wav`（`data = 1,413,020 B`, `44.1kHz/16bit/2ch`）总时长仅 `8.010s`，与 `manifest.duration_ms=8000` 及 `elapsed=7989ms` 一致，需重新以更长时长（如 12–16s）录制 Sega CD BIOS 开机动画。
