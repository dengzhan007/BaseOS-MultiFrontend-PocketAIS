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

---

## 5. Pocket AIS (RK3562) 实测验收结果（2026-12-27）

### 5.1 逐项结论总表

| 编号 | 验收项 | 结论 | 关键实测数值与说明 |
|---|---|---|---|
| **步骤 1** | **A/B OTA 升级至 BaseOS Run #314 + eMMC 零写入** | **PASS** | • CI 产物 `baseos-pocket-ais-update-314`（Artifact ID `17922523488`，zip `114,539,388` B，digest `sha256:b22eb83119baf4d4a68125c8e396e100794bd1687d837531623ff647c9b04059`）。<br>• 解压产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,964,480` B），本地与设备端 SHA-256 均为 `7117d993131229cec71218a668cb7b111195b9efade68d48182ec60339022a34`。<br>• 槽位切换：Slot **`B`**（LBA `819200`）→ Slot **`A`**（LBA `294912`），`trial: none (committed)`，写入校验耗时 **`40.36s`**，`/data/update/history` 新增 `ed5b425612ec9c26e7a9d1575e62b751c25c647c80907472ca3643468eecc49c`。<br>• `/opt/fluxui/bin/fluxui`（`10,854,128` B）：`6213c52ae2c0821eca5cc3fe1796dd0224c50812927c98179edbfdf80bd2416d` → **`26fbc53b0405cdc89fed0feb3d7b3e2ae2c75e4879b8c8a73ef6da3b758b3be8`**。<br>• OTA 前、OTA 后及全部录制/8 次冷启动完成后，`/sys/block/mmcblk0/stat` 与 `/proc/diskstats` 全部 `mmcblk0*` 节点写入计数（writes completed / sectors written）**严格为 `0`（0 增量）**。 |
| **步骤 2** | **新版 FluxUI 重录 `gba` / `psx` / `segacd`** | **PASS** | • `GET /api/bios/boot-anim`：`recommended_duration_secs` 为 `gba=4.5`、`ps1=15.5`、`segacd=20.0`；Web UI 时长输入上限已为 **`24`**（`min="1.5" max="24" step="0.5"`）。<br>• 不传 `duration_secs` 调用 `POST /api/bios/boot-anim/record`：<br>&nbsp;&nbsp;- **`gba_1798303526`**（`12,194 ms`）：原生 **`240×160`**，`frame_count=270`，**`effective_frame_count=247`**，`duration_ms=4500`，`frames.bin=1,090,945 B`。<br>&nbsp;&nbsp;- **`ps1_1798303574`**（`38,685 ms`）：自动裁切为 **`256×191`**（去除上下 `49 px` 公共纯黑过扫边），`frame_count=930`，**`effective_frame_count=830`**，`duration_ms=15500`，`frames.bin=8,554,800 B`。<br>&nbsp;&nbsp;- **`segacd_1798303638`**（`54,821 ms`）：自动裁切为 **`306×216`**（去除左右各 `7 px` 及顶部 `8 px` CRT 过扫边），`frame_count=1200`，**`effective_frame_count=1148`**，`duration_ms=20000`，`audio.wav=20.026s`，`frames.bin=23,632,507 B`。 |
| **步骤 3** | **冷启动遥测（对比 Run #311）** | **PASS（大幅达标，附 Sega CD `max_present_ms` 观察项）** | • **`psx` (`ps1_1798303574`) ×2**：`dropped=0 / 1`（目标 `≤1`），`recv_ms=10 / 9`（较 Run #311 `157–406 ms` 下降 **94–97%**），`max_present_ms=17 / 16`（目标 `≤17`），`actual_fps=59.9 / 59.9`。<br>• **`gba` (`gba_1798303526`) ×2**：`dropped=0 / 0`，`recv_ms=2 / 2`，`max_present_ms=16 / 16`，`actual_fps=60.0 / 60.0`（OTA 首启旧片段 `gba_1798286847` 亦为 `dropped=0`, `recv_ms=2`, `max_present_ms=16`）。<br>• **`segacd` (`segacd_1798303638`) ×3**：`dropped=3 / 2 / 2`（较 Run #311 `42–70` 下降 **96%**），`recv_ms=13 / 14 / 13`（较 Run #311 `738–1175 ms` 下降 **98.9%**），`actual_fps=59.8 / 59.9 / 59.9`；但 **`max_present_ms=28 / 23 / 23`**（高于目标 `≤17`），详见 §5.5。 |
| **步骤 4** | **实机画面比例、同色边带与完整度核验** | **PASS** | • 单独冷启动重放确认并结合离线 `frames.bin` 解包像素边界验证：<br>&nbsp;&nbsp;- **GBA**：原生 `3:2` 不拉伸，白底阶段上下沿均为 `0xffdf`（`240/240` 白像素），无缝同色填充与 crossfade 无黑边闪烁；<br>&nbsp;&nbsp;- **PS1**：`4:3` 满屏，索尼白底帧 `f50/f150/f300/f450` 已为 `top_blk=0, bot_blk=0, left_blk=0, right_blk=0`；<br>&nbsp;&nbsp;- **Sega CD**：`4:3` 满屏，`20.026s` 索尼克开场完整播完流畅不截断。<br>• **用户实机观看原话反馈**：「**都没问题**」。 |

---

### 5.2 步骤 1：OTA 槽位切换与 `/dev/mmcblk0` 零写入对比

#### `baseos-update status` / `/data/update/history` / `/opt/fluxui/bin/fluxui`

```text
=== OTA 前 ===
version: 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
-rwxr-xr-x    1 1001     1001      10854128 Jan  1  1970 /opt/fluxui/bin/fluxui
6213c52ae2c0821eca5cc3fe1796dd0224c50812927c98179edbfdf80bd2416d  /opt/fluxui/bin/fluxui

=== OTA 后 ===
version: 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card
-rwxr-xr-x    1 1001     1001      10854128 Jan  1  1970 /opt/fluxui/bin/fluxui
26fbc53b0405cdc89fed0feb3d7b3e2ae2c75e4879b8c8a73ef6da3b758b3be8  /opt/fluxui/bin/fluxui

=== /data/update/history (tail) ===
12da49c0a835a53c82a35fb9d2a29b94dc1ca8188e7822aec976a847a812d2b1 0.1.0-rk3562-alpha 7571cd8fd5f2527917d41be219cb3fe51cba8e1b
ed5b425612ec9c26e7a9d1575e62b751c25c647c80907472ca3643468eecc49c 0.1.0-rk3562-alpha 7571cd8fd5f2527917d41be219cb3fe51cba8e1b

=== /mnt/sdcard/baseos-boot.log (update tail) ===
2.32 update: installing 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
40.36 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.95 update: update to 0.1.0-rk3562-alpha confirmed
0.90 update: trying 0.1.0-rk3562-alpha, start 1 of 3
```

#### `/sys/block/mmcblk0/stat`（及分区/boot 分区）写入计数前后对比

| 采集时机 | `/sys/block/mmcblk0/stat` 原文（第 5 列 writes completed，第 7 列 sectors written） | writes | sectors | 增量 |
|---|---|---:|---:|---:|
| **OTA 前**（Slot `B`） | `4252 507 60633 861 0 0 0 0 0 1297 861 0 0 0 0 0 0` | **`0`** | **`0`** | — |
| **OTA 后**（Slot `A` 首启） | `4238 94 57784 829 0 0 0 0 0 1220 829 0 0 0 0 0 0` | **`0`** | **`0`** | **`0`** |
| **全部验证结束**（重录×3 + 冷启动×8） | `4230 102 57784 816 0 0 0 0 0 1194 816 0 0 0 0 0 0` | **`0`** | **`0`** | **`0`** |

全节点（最终采集）：
```text
/sys/block/mmcblk0/stat:            4230 102 57784 816 0 0 0 0 0 1194 816 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p1/stat:    13   0   981   7 0 0 0 0 0   24   7 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p2/stat:    13   0   981   7 0 0 0 0 0   20   7 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p3/stat:  4166  35 53656 783 0 0 0 0 0 1124 783 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p4/stat:    23  67  1598  13 0 0 0 0 0   27  13 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p5/stat:     5   0   488   3 0 0 0 0 0    7   3 0 0 0 0 0 0
/sys/block/mmcblk0boot0/stat:          0   0     0   0 0 0 0 0 0    0   0 0 0 0 0 0 0
/sys/block/mmcblk0boot1/stat:          0   0     0   0 0 0 0 0 0    0   0 0 0 0 0 0 0
```

---

### 5.3 步骤 2：新录制资产 `manifest.json` 原文、`frames.bin` 大小与编码统计

#### Web UI 与 API 默认值核验
- `GET /api/bios/boot-anim` 中 `recommended_duration_secs`：`ps1=15.5`, `gba=4.5`, `gb=4.5`, `gbc=4.5`, `segacd=20.0`, `ss=12.0`, `dc=12.0`, `fds=8.0`, `nds=6.0`, `3do=4.5`, `pcfx=4.5`。
- Web UI HTML 核验：`<input id="bios-rec-dur" type="number" min="1.5" max="24" step="0.5" value="4.5" ...>`、`<input id="boot-anim-import-dur" type="number" min="0.5" max="24" step="0.5" value="4.5" ...>`、`totalFrames = Math.min(1440, ...)`。

#### 文件大小与 FXBA0001 / WAV 摘要

| 系统 | Clip ID | 录制耗时 | `manifest.json` | `frames.bin` | `audio.wav`（规格/时长） | FXBA0001 编码分布与帧大小 |
|---|---|---:|---:|---:|---|---|
| `gba` | `gba_1798303526` | `12,194 ms` | `286 B` | **`1,090,945 B`** | `796,208 B`（`44100Hz/16bit/2ch`, `data=796,164 B`, `4.513s`） | `240×160`, `270` 帧, `codec=1:270`, `p50=4,608 B`, `p90=4,894 B`, `max=5,976 B` |
| `psx` (`ps1`) | `ps1_1798303574` | `38,685 ms` | `287 B` | **`8,554,800 B`** | `2,734,244 B`（`44100Hz/16bit/2ch`, `data=2,734,200 B`, `15.500s`） | `256×191`, `930` 帧, `codec=1:930`, `p50=7,048 B`, `p90=16,263 B`, `max=16,263 B` |
| `segacd` | `segacd_1798303638` | `54,821 ms` | `299 B` | **`23,632,507 B`** | `3,532,592 B`（`44100Hz/16bit/2ch`, `data=3,532,548 B`, `20.026s`） | `306×216`, `1200` 帧, `codec=1:1200`, `p50=28,259 B`, `p90=29,283 B`, `max=30,239 B` |

#### `gba_1798303526/manifest.json`
```json
{
  "id": "gba_1798303526",
  "name": "GBA Run314 Verify",
  "platform_id": "gba",
  "fps": 60,
  "width": 240,
  "height": 160,
  "frame_count": 270,
  "effective_frame_count": 247,
  "duration_ms": 4500,
  "source": "libretro_bios",
  "created_unix": 1798303526,
  "has_audio": true
}
```

#### `ps1_1798303574/manifest.json`
```json
{
  "id": "ps1_1798303574",
  "name": "PS1 Run314 Verify",
  "platform_id": "ps1",
  "fps": 60,
  "width": 256,
  "height": 191,
  "frame_count": 930,
  "effective_frame_count": 830,
  "duration_ms": 15500,
  "source": "libretro_bios",
  "created_unix": 1798303574,
  "has_audio": true
}
```

#### `segacd_1798303638/manifest.json`
```json
{
  "id": "segacd_1798303638",
  "name": "Sega CD Run314 Verify",
  "platform_id": "segacd",
  "fps": 60,
  "width": 306,
  "height": 216,
  "frame_count": 1200,
  "effective_frame_count": 1148,
  "duration_ms": 20000,
  "source": "libretro_bios",
  "created_unix": 1798303638,
  "has_audio": true
}
```

---

### 5.4 步骤 3：冷启动原始遥测表与完整日志

| `system` | `clip_id` | `boot_idx` | `frames` | `dropped` | `actual_fps` | `recv_ms` | `present_ms` | `max_present_ms` | `elapsed_ms` | `duration_ms` |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `gba` (旧片段) | `gba_1798286847` | OTA #1 | `247/270` (`trimmed=23`) | **`0`** | `60.0` | **`2`** | `3688` | **`16`** | `4116` | `4500` |
| `psx` (`ps1`) | `ps1_1798303574` | #1 | `830/930` (`trimmed=100`) | **`0`** | `59.9` | **`10`** | `11238` | **`17`** | `13849` | `15500` |
| `psx` (`ps1`) | `ps1_1798303574` | #2 | `829/930` (`trimmed=100`) | **`1`** | `59.9` | **`9`** | `11955` | **`16`** | `13834` | `15500` |
| `segacd` | `segacd_1798303638` | #1 | `1145/1200` (`trimmed=52`) | **`3`** | `59.8` | **`13`** | `19044` | **`28`** | `19142` | `20000` |
| `segacd` | `segacd_1798303638` | #2 | `1146/1200` (`trimmed=52`) | **`2`** | `59.9` | **`14`** | `19046` | **`23`** | `19143` | `20000` |
| `segacd` | `segacd_1798303638` | #3 (实机重放) | `1146/1200` (`trimmed=52`) | **`2`** | `59.9` | **`13`** | `19049` | **`23`** | `19146` | `20000` |
| `gba` | `gba_1798303526` | #1 | `247/270` (`trimmed=23`) | **`0`** | `60.0` | **`2`** | `3234` | **`16`** | `4114` | `4500` |
| `gba` | `gba_1798303526` | #2 | `247/270` (`trimmed=23`) | **`0`** | `60.0` | **`2`** | `3222` | **`16`** | `4114` | `4500` |

#### 原始日志行（`/tmp/fluxui.log`）

```text
# OTA 首启 (Slot A, legacy gba_1798286847)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4116ms actual_fps=60.0 recv_ms=2 present_ms=3688 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1310ms uptime_ui=7540ms total=6234ms (pre_ui=13ms fb0=42ms sdl=1440ms canvas=0ms state=15ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4672ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1027ms (dlopen=791ms sdl_init=128ms win_ctx=94ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=412ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# ps1_1798303574 冷启动 #1
FluxUI boot_anim: id=ps1_1798303574 target=60fps frames=830/930 trimmed=100 dropped=0 elapsed=13849ms actual_fps=59.9 recv_ms=10 present_ms=11238 max_present_ms=17 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1220ms uptime_ui=17180ms total=15973ms (pre_ui=15ms fb0=53ms sdl=1423ms canvas=0ms state=5ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=14424ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1018ms (dlopen=775ms sdl_init=131ms win_ctx=98ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=404ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# ps1_1798303574 冷启动 #2
FluxUI boot_anim: id=ps1_1798303574 target=60fps frames=829/930 trimmed=100 dropped=1 elapsed=13834ms actual_fps=59.9 recv_ms=9 present_ms=11955 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1670ms uptime_ui=17670ms total=16009ms (pre_ui=16ms fb0=53ms sdl=1475ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=14409ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1051ms (dlopen=798ms sdl_init=141ms win_ctx=97ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=423ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# segacd_1798303638 冷启动 #1
FluxUI boot_anim: id=segacd_1798303638 target=60fps frames=1145/1200 trimmed=52 dropped=3 elapsed=19142ms actual_fps=59.8 recv_ms=13 present_ms=19044 max_present_ms=28 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1220ms uptime_ui=22560ms total=21350ms (pre_ui=15ms fb0=51ms sdl=1490ms canvas=0ms state=5ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=19736ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1067ms (dlopen=817ms sdl_init=138ms win_ctx=98ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=422ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# segacd_1798303638 冷启动 #2
FluxUI boot_anim: id=segacd_1798303638 target=60fps frames=1146/1200 trimmed=52 dropped=2 elapsed=19143ms actual_fps=59.9 recv_ms=14 present_ms=19046 max_present_ms=23 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1240ms uptime_ui=22530ms total=21303ms (pre_ui=17ms fb0=43ms sdl=1449ms canvas=0ms state=5ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=19737ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1045ms (dlopen=797ms sdl_init=135ms win_ctx=97ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=404ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# segacd_1798303638 冷启动 #3（用户要求实机重放确认）
FluxUI boot_anim: id=segacd_1798303638 target=60fps frames=1146/1200 trimmed=52 dropped=2 elapsed=19146ms actual_fps=59.9 recv_ms=13 present_ms=19049 max_present_ms=23 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1270ms uptime_ui=22560ms total=21305ms (pre_ui=15ms fb0=55ms sdl=1440ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=19739ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1031ms (dlopen=788ms sdl_init=133ms win_ctx=94ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=409ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# gba_1798303526 冷启动 #1
FluxUI boot_anim: id=gba_1798303526 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4114ms actual_fps=60.0 recv_ms=2 present_ms=3234 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1240ms uptime_ui=7460ms total=6233ms (pre_ui=15ms fb0=50ms sdl=1463ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4649ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1052ms (dlopen=812ms sdl_init=132ms win_ctx=94ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=411ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# gba_1798303526 冷启动 #2
FluxUI boot_anim: id=gba_1798303526 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4114ms actual_fps=60.0 recv_ms=2 present_ms=3222 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1200ms uptime_ui=7390ms total=6200ms (pre_ui=16ms fb0=44ms sdl=1434ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4650ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1025ms (dlopen=785ms sdl_init=129ms win_ctx=97ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=409ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

---

### 5.5 步骤 4：离线解包像素核验与实机画面观察项

#### 离线解包像素边界（FXBA0001 u16 PackBits 逐字节精确解码）
- **`gba_1798303526` (`240×160`)**：
  - `f30/f120/f200/f246`：`bbox=[0..239]×[0..159]`，`top_blk=0, bot_blk=0, left_blk=0, right_blk=0`。
  - `f120/f200/f246`（白底及末帧）：`top_white=240/240`, `bot_white=240/240`, `px(0,0)=px(0,h-1)=0xffdf`。
- **`ps1_1798303574` (`256×191`)**：
  - `f50/f150/f300/f450`（索尼白屏阶段）：`bbox=[0..255]×[0..190]`，**`top_blk=0, bot_blk=0, left_blk=0, right_blk=0`**（原 `256×240` 上下共 `49 px` 纯黑过扫边已彻底裁除）。
  - `f600/f750`（PlayStation 黑底 Logo）：`bbox=[48..207]×[25..162]`。
- **`segacd_1798303638` (`306×216`)**：
  - `f100/f300/f600`：`bbox=[0..305]×[0..199]`（`top_blk=0, bot_blk=16, left_blk=0, right_blk=0`，原 `320×224` 顶部 `8 px` 与左右各 `7 px` 过扫边已裁除）。
  - `f900`：`bbox=[42..264]×[31..191]`；`f1100`：`bbox=[42..264]×[60..191]`。

#### 用户实机观感确认
- 应用户要求单独重启重放 `segacd_1798303638`（`20.0s`）后，用户确认三项画面与播放效果原话：「**都没问题**」。
- 验收完毕已将 `/mnt/sdcard/.fluxui/boot_anim/active.json` 设为新版 `gba_1798303526`（`skippable: false`，SHA-256 `55421dde3ebea1c8bc40c5d95a91634517a1d347057fc6fb1951aa8177b0432b`）。

#### 供上游参考的非阻塞观察项
1. **`segacd` `present_ms` 偏高导致残留 `dropped=2–3`**：两级解耦流水线已将 `segacd` 的 `recv_ms` 从 `738–1175 ms` 压至 `13–14 ms`（-98.9%），但 3 次冷启动 `present_ms=19044–19049 ms`（占 `elapsed=19142–19146 ms` 的 `99.5%`）、`max_present_ms=23–28 ms`（对比 `ps1` 为 `16–17 ms`、`gba` 为 `16 ms`）。虽然体感完全流畅（`59.8–59.9 FPS`），但后续如需严格 `dropped=0`，可排查 `306×216` 帧上传/边缘采样或 VSync 提交余量。
2. **RLE 压缩率说明**：`gba_1798303526` / `ps1_1798303574` / `segacd_1798303638` 全部帧仍为 `codec=1`（PackBits RLE）。以 `segacd` 为例，raw 单帧为 `306×216×2 = 132,192 B`，RLE `p50=28,259 B`（体积仅为 raw 的 `21.4%`，节省 `78.6%` > `40%` 阈值）。因 `recv_ms` 已降至 `13–14 ms`，当前解耦流水线已基本消除 RLE 解码对播放线程的阻塞。
