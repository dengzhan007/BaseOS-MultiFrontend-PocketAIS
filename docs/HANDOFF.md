# Pocket AIS (RK3562) 实机验证结果 — BaseOS Run #304（FluxUI `e13fed50`：平滑 420ms/240ms Smoothstep 渐变 & 近白帧阈值 `>= 232`）

> **角色分工**：本交接单记录 `Antigravity` 在 **Pocket AIS (RK3562)** 真机上对 **BaseOS Run #304**（内置 FluxUI `main@e13fed50` / [PR #112](https://github.com/dengzhan007/FluxUI/pull/112)）执行 A/B OTA 升级与全部 4 项实机验证的结果、原始日志、用户观感反馈及 eMMC 零写入证明，供 `Gemini-Web` 审阅。

---

## 0. 安全与环境信息

| 项目 | 详情 |
|---|---|
| **测试日期** | `2026-12-26` |
| **设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562） |
| **BaseOS CI Run** | [BaseOS `main` Run #304](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51960220174)（Run ID `51960220174`，`5/5` 全绿） |
| **BaseOS Build** | `35551c4d873bb780af717c72f34a4643b9ebe27c` → **`018e86a1231dac5c2518a8fe62f657ce6c027994`** |
| **OTA 产物** | `baseos-pocket-ais-update-304`（Artifact zip `114,513,572` B，digest `sha256:3ae172cd9d4540b2c53ccc99b9f5cd833da3d3034dcc803467213a16c1cdcfc4`）<br>`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,933,760` B，本地及设备端 SHA-256 均为 `d664f3adbbd80883f25b0f0b2a66454294dc0e6d45a125ec493457aaa8590ab8`）<br>Manifest：`slot-sectors=524288`、`image-size=268435456`、`image-sha256=8c2846ac2b2ffeb2681af08ae6a6a092d730ef1366e1798513a2f28d7ab80285`（本地解压 `rootfs.img.gz` 计算一致；注：`firmware/SHA256SUMS` 覆盖固件二进制，不包含 `.aisupd` 本身） |
| **内置 FluxUI** | `main@e13fed5084cd774bc34c76ec45af02d8fff3f1f4`（[FluxUI PR #112](https://github.com/dengzhan007/FluxUI/pull/112)）；`/opt/fluxui/bin/fluxui`（`10,788,592` B）SHA-256 `d378047925d447a185f02064967891e7a0e1347caca12f28263c12249019ed75` → **`bb9dc4cc0cc9df1488a602e3b82d5e54bd93a5df3098f076d3ed91254763b12f`** |
| **槽位变化** | 槽位 `A`（LBA `294912`）经 `.aisupd` A/B 升级至槽位 **`B`**（`active LBA 819200, inactive LBA 294912, 524288 sectors`，`trial: none (committed)`，`payload: none on the card`） |
| **eMMC 安全红线** | 全程仅操作 TF 卡 `/dev/mmcblk1`，**零写入 `/dev/mmcblk0`**；未在本地重新编译 FluxUI / BaseOS |
| **收尾状态** | 已逐字节恢复原版配置并校验 SHA-256：<br>• `user.toml`（`bgm_enabled = false`, `bgm_volume = 0`, `animation_speed = "full"`）：`9db0b7408b9f8f5d71de754faa58ea9c494bf5d2e6904af8b324b0fe9ad752be`<br>• `active.json`（`active_id = "gba_1798286847"`, `skippable = false`）：`883dd4351f767e161deb15ff4fa71f73a7388d3a76e452bf66cee2019054cb42` |

---

## 1. 实测总表（4 项）

| 编号 | 测试项 | 结果 | 关键实测数值与结论 |
|---|---|---|---|
| **测试 1** | **Run #304 A/B OTA 升级与版本确认** | **PASS** | • `.aisupd` 本地与设备端 SHA-256 一致，解压 `rootfs.img.gz` 与 manifest `image-sha256`（`8c2846ac...`）完全匹配。<br>• `baseos-update` 写入槽位 `B` 并读回校验后自动重启提交：`BASEOS_BUILD=018e86a1231dac5c2518a8fe62f657ce6c027994`、`trial: none (committed)`、`payload: none on the card`。<br>• `/opt/fluxui/bin/fluxui` SHA-256 更新为 `bb9dc4cc...`（较 Run #301 `d3780479...` 已更新）。 |
| **测试 2** | **GBA `gba_1798286847` 近白帧裁剪 + 420ms Smoothstep 视觉过渡** | **PASS** | • 两次干净冷启动（默认 `Full`）毫秒级完全一致：**`frames=247/270 trimmed=23 dropped=0 elapsed=4107ms actual_fps=60.1 fmt=bin skipped=false`**、`crossfade=4649ms`。<br>• **`crossfade - elapsed = 542ms`**（较 Run #301 的 `~273ms` 增加 **`269ms`**，精准落在 `530–560ms` 预期区间）；另 BGM 复测那次为 `4647 - 4106 = 541ms`。<br>• **用户肉眼反馈：「过渡的很好」**（不再有硬切/跳变感，Mali-G52 `glBlendColor` 混合路径工作正常）。 |
| **测试 3** | **非空白负例 `segacd_1798292574` & BGM 音频衔接回归** | **PASS** | • `segacd_1798292574` 冷启动实测 **`frames=410/480 trimmed=0 dropped=70 elapsed=7986ms actual_fps=51.3 fmt=bin skipped=false`**、`crossfade=8530ms`（`crossfade - elapsed = 544ms`），**`trimmed=0` 确认不误裁**。<br>• 临时开启 `bgm_enabled=true, bgm_volume=60` 复测 `gba_1798286847`，**用户听感反馈：「很好」**（`audio.wav` 尾音与 UI BGM 渐起衔接自然），测完已恢复静音配置。 |
| **测试 4** | **`skippable=true` 按 `A` 跳过回归 & `/dev/mmcblk0` 全程零写入** | **PASS** | • `skippable=true` 下按 `A` 跳过实测 **`frames=33/270 trimmed=23 dropped=0 elapsed=540ms actual_fps=61.1 fmt=bin skipped=true`**、`crossfade=1212ms`；**用户反馈：「正常」**（立即静音、平滑切入 UI、无按键穿透启动首页游戏），测完已恢复 `skippable=false`。<br>• 升级前、OTA 完成后、全部测试结束后 `/proc/diskstats` 中全部 `mmcblk0*` 节点第 7 列（writes completed）与第 10 列（sectors written）均**严格为 `0`**。 |

---

## 2. 原始日志与证据

### 2.1 `baseos-update status`、`fluxui` SHA-256 与升级历史

```text
---STATUS---
version: 0.1.0-rk3562-alpha (018e86a1231dac5c2518a8fe62f657ce6c027994)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
---SHA---
bb9dc4cc0cc9df1488a602e3b82d5e54bd93a5df3098f076d3ed91254763b12f  /opt/fluxui/bin/fluxui
-rwxr-xr-x    1 1001     1001      10788592 Jan  1  1970 /opt/fluxui/bin/fluxui
---HISTORY (tail -n 3)---
c1fe9aa68680b827b801cd7f7832ebc9f66b1f243207dfd5a45c07cf989d8630 0.1.0-rk3562-alpha e6b03bff6a8dbef2c1478d09e9c98a57676adaa1
44e36089b01705f45ea7777d84cf282c529b0d65bc4082c530ac75b13ded7765 0.1.0-rk3562-alpha 35551c4d873bb780af717c72f34a4643b9ebe27c
8c2846ac2b2ffeb2681af08ae6a6a092d730ef1366e1798513a2f28d7ab80285 0.1.0-rk3562-alpha 018e86a1231dac5c2518a8fe62f657ce6c027994
---BOOT_UPDATE---
2.33 update: installing 0.1.0-rk3562-alpha (018e86a1231dac5c2518a8fe62f657ce6c027994) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
47.60 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.91 update: update to 0.1.0-rk3562-alpha confirmed
0.86 update: trying 0.1.0-rk3562-alpha, start 1 of 3
```

### 2.2 OTA 后首次启动（参考，含首启后台抖动）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=129/270 trimmed=23 dropped=118 elapsed=5680ms actual_fps=22.7 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1280ms uptime_ui=9080ms total=7800ms (pre_ui=12ms fb0=56ms sdl=1454ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=6222ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1051ms (dlopen=801ms sdl_init=136ms win_ctx=99ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=402ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.3 干净冷启动 #1（`gba_1798286847`，`Full` 模式）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4107ms actual_fps=60.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1210ms uptime_ui=7430ms total=6226ms (pre_ui=12ms fb0=27ms sdl=1481ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=51ms crossfade=4649ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1045ms (dlopen=794ms sdl_init=137ms win_ctx=100ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=435ms first_render=50ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=3ms text=0ms keys=1ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.4 干净冷启动 #2（`gba_1798286847`，`Full` 模式）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4107ms actual_fps=60.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1640ms uptime_ui=7860ms total=6232ms (pre_ui=13ms fb0=51ms sdl=1463ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=0ms first_render=50ms crossfade=4649ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1044ms (dlopen=784ms sdl_init=143ms win_ctx=100ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=418ms first_render=50ms (theme=cover-gallery mode=decl bg=29ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.5 非空白负例回归（`segacd_1798292574`，`Full` 模式）

```text
FluxUI boot_anim: id=segacd_1798292574 target=60fps frames=410/480 trimmed=0 dropped=70 elapsed=7986ms actual_fps=51.3 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1220ms uptime_ui=11340ms total=10129ms (pre_ui=16ms fb0=52ms sdl=1476ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=0ms first_render=49ms crossfade=8530ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1053ms (dlopen=799ms sdl_init=140ms win_ctx=97ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=422ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.6 BGM 音频衔接回归（`gba_1798286847`，`bgm_enabled=true, bgm_volume=60`）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4106ms actual_fps=60.2 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1200ms uptime_ui=7420ms total=6229ms (pre_ui=13ms fb0=50ms sdl=1461ms canvas=0ms state=5ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=4647ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1049ms (dlopen=813ms sdl_init=129ms win_ctx=94ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=412ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.7 按键跳过回归（`gba_1798286847`，`skippable=true`，按 `A` 跳过）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=33/270 trimmed=23 dropped=0 elapsed=540ms actual_fps=61.1 fmt=bin skipped=true
FluxUI boot_timing: uptime_start=1200ms uptime_ui=3970ms total=2777ms (pre_ui=13ms fb0=50ms sdl=1446ms canvas=0ms state=5ms assets=0ms audio=0ms sys_web=0ms first_render=49ms crossfade=1212ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1036ms (dlopen=798ms sdl_init=129ms win_ctx=96ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=409ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.8 用户观感反馈汇总

- **420ms Smoothstep 视觉过渡（测试 2）**：「过渡的很好」
- **BGM 音频衔接（测试 3）**：「很好」
- **`skippable=true` 按 `A` 跳过（测试 4）**：「正常」

### 2.9 `/proc/diskstats` eMMC 零写入证明

- **升级前基线**：
  `179       0 mmcblk0 4220 112 57784 817 0 0 0 0 0 1190 817 0 0 0 0 0 0`
- **OTA 升级完成并重启提交后**：
  `179       0 mmcblk0 4234 98 57784 821 0 0 0 0 0 1210 821 0 0 0 0 0 0`
- **全部 4 项测试完成后**：
```text
 179       0 mmcblk0 4240 92 57784 839 0 0 0 0 0 1204 839 0 0 0 0 0 0
 179       1 mmcblk0p1 13 0 981 7 0 0 0 0 0 24 7 0 0 0 0 0 0
 179       2 mmcblk0p2 13 0 981 7 0 0 0 0 0 14 7 0 0 0 0 0 0
 179       3 mmcblk0p3 4176 25 53656 806 0 0 0 0 0 1144 806 0 0 0 0 0 0
 179       4 mmcblk0p4 23 67 1598 13 0 0 0 0 0 27 13 0 0 0 0 0 0
 179       5 mmcblk0p5 5 0 488 3 0 0 0 0 0 7 3 0 0 0 0 0 0
 179      64 mmcblk0boot1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
 179      32 mmcblk0boot0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
```
（全程全部 `mmcblk0*` 节点第 7 列 writes completed = **`0`**，第 10 列 sectors written = **`0`**。）

---

## 3. 验收结论

**BaseOS Run #304（内置 FluxUI `e13fed50` / PR #112）4 项实机验证全部 PASS**，可以合入归档：
- `gba_1798286847` 近白帧阈值放宽至 `>= 232` 后精准多裁掉 `f247..f248`（`frames=247/270 trimmed=23`）；
- `420ms` Smoothstep 渐变使 `crossfade - elapsed` 稳定落在 **`541–542ms`**，用户肉眼确认「过渡的很好」（无需再排查 Mali-G52 `glBlendColor`）；
- `segacd_1798292574` 负例 `trimmed=0` 不误裁、BGM 衔接自然、按 `A` 跳过立即静音无穿透、`/dev/mmcblk0` 全程严格 0 写入。
