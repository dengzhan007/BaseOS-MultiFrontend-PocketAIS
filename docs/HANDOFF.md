# Pocket AIS (RK3562) 实机验收交接单 — BaseOS Run #311

## 1. 目标产物与改动背景
- **BaseOS CI Run**：[#311](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51969924928)（`status=completed`, `conclusion=success`）
- **OTA 产物**：`baseos-pocket-ais-update-311`（Artifact ID `17920697494`，大小 `114,521,442` B）
- **内含 FluxUI 版本**：`main` `42db7d3a7e50483c515890918e7eb92c77e2c898`（[FluxUI PR #114](https://github.com/dengzhan007/FluxUI/pull/114)）
- **本次修复内容**（针对 Run #308 实机验收暴露的 3 个问题）：
  1. **家用机 `4:3` DAR 全屏渲染**：`boot_anim_display_aspect()` + `blit_argb_fit_to_canvas_with_aspect()`，解决 PS1 `256×240` 两侧黑边及交接比例一致；掌机保持原生比例。
  2. **GLES2 `game_tex_ids` 双纹理乒乓 + VSync `4 ms` 提交余量 + 阶段耗时遥测**：消除 Mali-G52 单纹理上传等待与 sleep 过线掉帧，并在 `FluxUI boot_anim:` 日志新增 `recv_ms` / `present_ms` / `max_present_ms`。
  3. **按平台自动推荐 BIOS 录制时长**：`ps1=15.5s`、`segacd=15.0s`、`ss/saturn/dc=12.0s`、`fds=8.0s`、`nds=6.0s`、掌机 `4.5s`，后端默认值与 Web 面板联动，解决 Sega CD 音频 8s 截断。

## 2. 铁律与边界
- **严禁向内置 eMMC `/dev/mmcblk0` 写入任何数据**；仅允许操作 TF 卡 `/dev/mmcblk1`。
- **严禁在本地重新编译 FluxUI 或 BaseOS**；仅下载并使用 GitHub CI Run #311 的 `baseos-pocket-ais-update-311` 产物。
- 涉及屏幕显示比例、流畅度、音频完整性的主观确认，直接请用户实机观看/聆听后简短回复并原样记录。

## 3. 实机验收步骤（4 项）

### 测试 1：A/B OTA 升级至 BaseOS Run #311
1. 下载 `baseos-pocket-ais-update-311` 并解压 `.aisupd`，按 Pocket AIS 现有 OTA 流程完成升级与冷重启。
2. 校验槽位切换成功，记录 `/opt/fluxui/bin/fluxui` 文件大小与 SHA-256（需不同于 Run #308 的 `b200a115ffd3632974d4dea320ada461b2dfca572c61ec7b3fb17100e78f00d8`）。

### 测试 2：PS1 开机动画 `4:3` 全屏 + 掉帧/遥测对比
1. 将 `/mnt/sdcard/.fluxui/boot_anim/active.json` 设为已有片段 `ps1_1798298036`（无需重录），冷重启 1–2 次。
2. 采集完整 `FluxUI boot_anim:` 日志（含 `dropped`、`actual_fps`、`recv_ms`、`present_ms`、`max_present_ms`），对比 Run #308 基线（`dropped=25`, `actual_fps=58.1`）。
3. 请用户确认：**PS1 开机动画是否已全屏铺满 `1024×768`（无左右黑边）、淡出交接无跳变、声音正常**。

### 测试 3：Sega CD 推荐时长（`15.0s`）校验 + 重录 + 掉帧/音频验收
1. 调用 `GET http://127.0.0.1:8080/api/bios/boot-anim`（或设备实际 Web 端口），核对 `recordable_platforms` 中 `recommended_duration_secs` 字段（`ps1=15.5`、`segacd=15.0`、`gba=4.5` 等）。
2. 调用 `POST /api/bios/boot-anim/record` 重录 Sega CD BIOS 开机动画（不传 `duration_secs` 以验证后端自动采用 `15.0s`，并设 `activate: true`），记录新片段 ID、帧数、`frames.bin` 与 `audio.wav` 字节数及音频时长（应约 `15s`）。
3. 连续冷重启 2–3 次，采集每次完整 `FluxUI boot_anim:` 日志（`dropped`、`actual_fps`、`recv_ms`、`present_ms`、`max_present_ms`），对比 Run #308 基线（`dropped=53–59`, `actual_fps=52.7–53.4`）。
4. 请用户确认：**Sega CD 画面是否全屏流畅、音乐是否完整播放不再 8s 截断**。

### 测试 4：GBA 60 FPS 回归 + eMMC 零写入校验 + 恢复默认
1. 切回 `gba_1798286847` 冷重启 1 次，确认保持 `dropped=0 / actual_fps=60.0` 并记录 `recv_ms`/`present_ms`/`max_present_ms`。
2. 读取 `/proc/diskstats` 与 `/sys/block/mmcblk0*/stat`，确认 eMMC 写入扇区/请求计数严格为 `0`。
3. 验收完毕保持 `active.json` 为 `gba_1798286847`（若用户指定保留其他开机动画则按用户意愿）。

## 4. 结果回传要求
将上述 4 项验收结论（PASS/FAIL）、原始 `FluxUI boot_anim:` 日志行、文件 SHA-256/尺寸及用户实机观感原话更新到本文件 `docs/HANDOFF.md`，提交至分支 `handoff/verify-baseos-run311-results` 并向 `main` 发起 PR（禁止直接推送 `main`）。

---

## 5. Pocket AIS (RK3562) 实测验收结果（2026-12-26 / 2026-12-27）

### 5.1 逐项结论总表

| 编号 | 验收项 | 结论 | 关键实测数值与说明 |
|---|---|---|---|
| **测试 1** | **A/B OTA 升级至 BaseOS Run #311** | **PASS** | • OTA 产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,944,000` B），本地与设备端 SHA-256 均为 `af8a6565f8db546e29f8fb2cd2d108faf1e7b73c8bc145168ce7ac51acb68fcb`；`manifest` `image-sha256=12da49c0a835a53c82a35fb9d2a29b94dc1ca8188e7822aec976a847a812d2b1`。<br>• 槽位切换：Slot **`A`** → Slot **`B`**（`active LBA 819200, inactive LBA 294912, 524288 sectors`，`trial: none (committed)`，`payload: none on the card`），写入校验耗时 `38.91s`。<br>• `BASEOS_BUILD` 保持 `7571cd8fd5f2527917d41be219cb3fe51cba8e1b`（仅集成 FluxUI 升级至 `42db7d3a`）。<br>• `/opt/fluxui/bin/fluxui`：`10,788,592` B / `b200a115ffd3632974d4dea320ada461b2dfca572c61ec7b3fb17100e78f00d8` → **`10,854,128` B / `6213c52ae2c0821eca5cc3fe1796dd0224c50812927c98179edbfdf80bd2416d`**。 |
| **测试 2** | **PS1 `ps1_1798298036` `4:3` 全屏 + 掉帧/遥测对比** | **FAIL（左右黑边已消，源帧自带上下黑边；掉帧大幅改善但未归零）** | • 2 次冷重启：`dropped=9 / actual_fps=59.3`（`recv_ms=157, max_present_ms=17`）、`dropped=22 / actual_fps=58.4`（`recv_ms=406, max_present_ms=17`），相比 Run #308 基线（`dropped=25 / 58.1 FPS`）改善 `3–16` 帧。<br>• **用户原话反馈**：「没有铺满 上下有黑边，画面比例不对，声音正常，另外GBA的动画也是上下有黑边」<br>• **根因定位（已解包 `frames.bin` 验证）**：`4:3` DAR 已将 `256×240` 左右完全铺满（`left_blk=0, right_blk=0`），但 `pcsx_rearmed` 录制的源帧 `f50/f150/f300/f450` 本身仅在 `x=[0..255], y=[24..214]` 有内容（顶部 `24 px` + 底部 `25 px` 纯黑过扫描边），拉伸映射到 `1024×768` 后呈顶部 `~77 px` + 底部 `~80 px` 黑边、有效白屏被压成 `1024×611`（`1.68:1`）。 |
| **测试 3** | **Sega CD 推荐时长 `15.0s` + 重录 + 掉帧/音频验收** | **FAIL（推荐时长已生效，但仍被截断；掉帧未改善至 0）** | • `GET /api/bios/boot-anim` 中 `recommended_duration_secs` 全部正确：`ps1=15.5`, `segacd=15.0`, `ss=12.0`, `dc=12.0`, `fds=8.0`, `nds=6.0`, `gba/gb/gbc/3do/pcfx=4.5`。<br>• 不传 `duration_secs` 调用 `POST /api/bios/boot-anim/record` 耗时 **`38,383 ms`**，自动按 `15.0s` 生成 **`segacd_1798300907`**（`320×224`, `900` 帧, `duration_ms=15000`, `has_audio=true`；`frames.bin=22,115,348 B`、`audio.wav=2,649,456 B` / `44100Hz/16bit/2ch` / `data=2,649,412 B` / **`15.019s`**）。<br>• 3 次冷重启：`dropped=66 / 55.6 FPS`（`recv_ms=1121`）、`dropped=42 / 57.2 FPS`（`recv_ms=738`）、`dropped=70 / 55.3 FPS`（`recv_ms=1175`），`max_present_ms` 均为 `16–17 ms`；相对 Run #308（`480` 帧 `dropped=53–59 / 52.7–53.4 FPS`），帧率提升 `+1.9–4.5 FPS`，但因 `900` 帧时长翻倍且解码/喂帧阻塞仍严重，掉帧仍为 `42–70` 帧。<br>• **用户原话反馈**：「画面音乐都正常播放，但索尼克刚出来就截断了，应该是没放完吧」 |
| **测试 4** | **`gba_1798286847` 60 FPS 回归 + eMMC 零写入 + 恢复默认** | **PASS** | • OTA 首启与 Test 4 干净冷重启均保持 **`dropped=0 / actual_fps=60.0`**（`recv_ms=3, present_ms=3482–3489, max_present_ms=16`）。<br>• 全程 `/proc/diskstats` 与 `/sys/block/mmcblk0*/stat` 全部 `mmcblk0*` 节点第 7 列（writes completed）与第 10 列（sectors written）**严格为 `0`**。<br>• 已恢复 `active.json` 为 `gba_1798286847`（`skippable: false`），SHA-256 与测试前逐字节一致：`883dd4351f767e161deb15ff4fa71f73a7388d3a76e452bf66cee2019054cb42`。 |

---

### 5.2 关键原始日志

#### 测试 1：`baseos-update status`、`history`、`BASEOS_BUILD`、`fluxui` SHA-256

```text
BASEOS_VERSION=0.1.0-rk3562-alpha
BASEOS_BUILD=7571cd8fd5f2527917d41be219cb3fe51cba8e1b
---STATUS---
version: 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b)
slot:    B (active LBA 819200, inactive LBA 294912, 524288 sectors)
trial:   none (committed)
payload: none on the card
---HISTORY---
44e36089b01705f45ea7777d84cf282c529b0d65bc4082c530ac75b13ded7765 0.1.0-rk3562-alpha 35551c4d873bb780af717c72f34a4643b9ebe27c
8c2846ac2b2ffeb2681af08ae6a6a092d730ef1366e1798513a2f28d7ab80285 0.1.0-rk3562-alpha 018e86a1231dac5c2518a8fe62f657ce6c027994
2e7b842e4c092cf671eda180a2c5fd5f58a6898784c4e9228523dc2c309b69ce 0.1.0-rk3562-alpha 7571cd8fd5f2527917d41be219cb3fe51cba8e1b
12da49c0a835a53c82a35fb9d2a29b94dc1ca8188e7822aec976a847a812d2b1 0.1.0-rk3562-alpha 7571cd8fd5f2527917d41be219cb3fe51cba8e1b
---FLUXUI---
-rwxr-xr-x    1 1001     1001      10854128 Jan  1  1970 /opt/fluxui/bin/fluxui
6213c52ae2c0821eca5cc3fe1796dd0224c50812927c98179edbfdf80bd2416d  /opt/fluxui/bin/fluxui
---BOOT_LOG (tail)---
0.99 update: installing 0.1.0-rk3562-alpha (7571cd8fd5f2527917d41be219cb3fe51cba8e1b) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
38.91 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.92 update: update to 0.1.0-rk3562-alpha confirmed
0.88 update: trying 0.1.0-rk3562-alpha, start 1 of 3
```

#### 测试 2：`ps1_1798298036`（2 次冷重启完整统计行）

```text
# 冷重启 #1
FluxUI boot_anim: id=ps1_1798298036 target=60fps frames=821/960 trimmed=130 dropped=9 elapsed=13841ms actual_fps=59.3 recv_ms=157 present_ms=13217 max_present_ms=17 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1160ms uptime_ui=17250ms total=16101ms (pre_ui=12ms fb0=50ms sdl=1456ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=14528ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1034ms (dlopen=779ms sdl_init=144ms win_ctx=94ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=421ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# 冷重启 #2
FluxUI boot_anim: id=ps1_1798298036 target=60fps frames=808/960 trimmed=130 dropped=22 elapsed=13839ms actual_fps=58.4 recv_ms=406 present_ms=10622 max_present_ms=17 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1210ms uptime_ui=17300ms total=16095ms (pre_ui=13ms fb0=50ms sdl=1452ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=14525ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1032ms (dlopen=789ms sdl_init=128ms win_ctx=98ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=419ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### 测试 3：`GET /api/bios/boot-anim` 推荐时长核对 & `segacd_1798300907`（3 次冷重启完整统计行）

```text
recommended_duration_secs:
  ps1=15.5, gba=4.5, gb=4.5, gbc=4.5, segacd=15.0, ss=12.0, dc=12.0, fds=8.0, nds=6.0, 3do=4.5, pcfx=4.5

segacd_1798300907 文件详情（POST /api/bios/boot-anim/record 未传 duration_secs，耗时 38,383 ms）:
  audio.wav    2,649,456 B (44100Hz/16bit/2ch, data=2,649,412 B, dur=15.019s)
  frames.bin  22,115,348 B (FXBA0001, 320x224, 900 frames, codec=1:900, p50=29,486 B, p90=30,285 B, max=31,241 B)
  manifest.json      265 B (duration_ms=15000, fps=60, has_audio=true)

# 冷重启 #1
FluxUI boot_anim: id=segacd_1798300907 target=60fps frames=834/900 trimmed=0 dropped=66 elapsed=15010ms actual_fps=55.6 recv_ms=1121 present_ms=11994 max_present_ms=17 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1200ms uptime_ui=18400ms total=17205ms (pre_ui=13ms fb0=52ms sdl=1490ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=15595ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1069ms (dlopen=817ms sdl_init=139ms win_ctx=98ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=420ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# 冷重启 #2
FluxUI boot_anim: id=segacd_1798300907 target=60fps frames=858/900 trimmed=0 dropped=42 elapsed=15013ms actual_fps=57.2 recv_ms=738 present_ms=13676 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1660ms uptime_ui=18820ms total=17168ms (pre_ui=13ms fb0=56ms sdl=1448ms canvas=0ms state=7ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=15591ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1037ms (dlopen=801ms sdl_init=125ms win_ctx=97ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=410ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

# 冷重启 #3
FluxUI boot_anim: id=segacd_1798300907 target=60fps frames=830/900 trimmed=0 dropped=70 elapsed=15015ms actual_fps=55.3 recv_ms=1175 present_ms=13414 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1210ms uptime_ui=18350ms total=17143ms (pre_ui=15ms fb0=54ms sdl=1425ms canvas=0ms state=5ms assets=0ms audio=0ms sys_web=0ms first_render=49ms crossfade=15591ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1011ms (dlopen=774ms sdl_init=130ms win_ctx=94ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=413ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### 测试 4：`gba_1798286847` 回归（含 OTA 首启）与 `/dev/mmcblk0*` 零写入证明

```text
# OTA 后首次启动（Slot B）
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4115ms actual_fps=60.0 recv_ms=3 present_ms=3482 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1290ms uptime_ui=7540ms total=6254ms (pre_ui=13ms fb0=53ms sdl=1466ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4668ms first_present=0ms)

# Test 4 干净冷启动回归
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=247/270 trimmed=23 dropped=0 elapsed=4115ms actual_fps=60.0 recv_ms=3 present_ms=3489 max_present_ms=16 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1240ms uptime_ui=7510ms total=6269ms (pre_ui=15ms fb0=54ms sdl=1478ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4667ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1056ms (dlopen=805ms sdl_init=140ms win_ctx=97ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=422ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)

---DISKSTATS (Test 4 完成后)---
 179       0 mmcblk0 4210 122 57784 822 0 0 0 0 0 1244 822 0 0 0 0 0 0
 179       1 mmcblk0p1 13 0 981 7 0 0 0 0 0 20 7 0 0 0 0 0 0
 179       2 mmcblk0p2 13 0 981 7 0 0 0 0 0 17 7 0 0 0 0 0 0
 179       3 mmcblk0p3 4146 55 53656 789 0 0 0 0 0 1180 789 0 0 0 0 0 0
 179       4 mmcblk0p4 23 67 1598 13 0 0 0 0 0 27 13 0 0 0 0 0 0
 179       5 mmcblk0p5 5 0 488 3 0 0 0 0 0 7 3 0 0 0 0 0 0
 179      64 mmcblk0boot1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
 179      32 mmcblk0boot0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0

---SYS_STAT (Test 4 完成后)---
/sys/block/mmcblk0/stat               4210 122 57784 822 0 0 0 0 0 1244 822 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p1/stat       13   0   981   7 0 0 0 0 0   20   7 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p2/stat       13   0   981   7 0 0 0 0 0   17   7 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p3/stat     4146  55 53656 789 0 0 0 0 0 1180 789 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p4/stat       23  67  1598  13 0 0 0 0 0   27  13 0 0 0 0 0 0
/sys/block/mmcblk0/mmcblk0p5/stat        5   0   488   3 0 0 0 0 0    7   3 0 0 0 0 0 0
/sys/block/mmcblk0boot0/stat             0   0     0   0 0 0 0 0 0    0   0 0 0 0 0 0 0
/sys/block/mmcblk0boot1/stat             0   0     0   0 0 0 0 0 0    0   0 0 0 0 0 0 0

---ACTIVE RESTORED---
{"active_id": "gba_1798286847", "skippable": false}
883dd4351f767e161deb15ff4fa71f73a7388d3a76e452bf66cee2019054cb42  /mnt/sdcard/.fluxui/boot_anim/active.json
```

---

### 5.3 上游根因定位与修复建议

#### A. 掉帧 100% 由 `recv_ms`（解码/读帧线程喂帧阻塞）引起，而非 GPU 上传

全部 7 次冷启动的 `recv_ms` 与 `dropped` 呈现几乎完美的线性关系（`dropped ≈ recv_ms / 16.67 ms`），而 `max_present_ms` 全程稳定在 **`16–17 ms`**：

| 片段 ID | 冷启动 | `dropped` | `actual_fps` | `recv_ms` | `recv_ms / 16.67` | `present_ms` | `max_present_ms` |
|---|---|---:|---:|---:|---:|---:|---:|
| `gba_1798286847` | OTA #1 | `0` | `60.0` | `3` | `0.2` | `3482` | `16` |
| `gba_1798286847` | Test 4 | `0` | `60.0` | `3` | `0.2` | `3489` | `16` |
| `ps1_1798298036` | #1 | `9` | `59.3` | `157` | `9.4` | `13217` | `17` |
| `ps1_1798298036` | #2 | `22` | `58.4` | `406` | `24.4` | `10622` | `17` |
| `segacd_1798300907` | #1 | `66` | `55.6` | `1121` | `67.3` | `11994` | `17` |
| `segacd_1798300907` | #2 | `42` | `57.2` | `738` | `44.3` | `13676` | `16` |
| `segacd_1798300907` | #3 | `70` | `55.3` | `1175` | `70.5` | `13414` | `16` |

- **原因线索**：`segacd_1798300907/frames.bin`（`22.1 MB`）经 `adb pull` 实测 SD 卡顺序读吞吐为 `20.1 MB/s`，15 秒内仅需读 1.1s；但全部 900 帧均为 PackBits RLE（`codec=1:900`，单帧 `p50=29,486 B / p90=30,285 B / max=31,241 B`，因压缩率约 `21%` 未触发 `25%` RAW 回退阈值）。建议上游在解码线程进一步拆分 `read_ms` 与 `decode_ms`，并评估对高熵平台直接改用 **无压缩 RAW RGB565**（`320×224×2 = 143 KB`/帧，`900` 帧共 `129 MB` 顺读约 `6.4s` < `15s`）或优化 PackBits 循环 / 多线程解码 / 预读缓存，彻底将 `recv_ms` 压至 `0`。

#### B. 画面黑边与比例（精确源帧像素边界）

解包验证结果（PackBits 解码后逐像素扫描非黑边界）：
- **`ps1_1798298036` (`256×240`)**：
  - `f50/f150/f300/f450`（索尼白底）：`x=[0..255], y=[24..214]`（**`top_blk=24, bot_blk=25, left_blk=0, right_blk=0`**）
  - `f600/f750`（PlayStation 黑底 Logo）：`x=[48..207], y=[49..186]`
  - 结论：FluxUI PR #114 的 `4:3` DAR 已彻底消除左右黑边；用户看到的「上下有黑边、比例不对」是 `pcsx_rearmed` 源帧自带 `49 px` 上下纯黑过扫描边（放大到 `1024×768` 后变成顶部 `~77 px` + 底部 `~80 px` 黑边，有效白屏被压成 `1024×611` ≈ `1.68:1`）。**建议**：录制/裁剪阶段自动去除整段帧的公共外围纯黑过扫描边（或为 `ps1` 裁切 `y=[24..215]`）。
- **`segacd_1798300907` (`320×224`)**：
  - `f100/f300/f500/f700`：`x=[7..312], y=[8..207]`（`top_blk=8, bot_blk=16, left_blk=7, right_blk=7`，轻微 CRT 过扫描边，用户观感正常）。
- **`gba_1798286847` (`240×160`)**：
  - 原生 `3:2 (1.50)` 在 `1024×768 (4:3 = 1.333)` 屏幕上按 `AspectFit` 等比居中渲染为 `1024×683`，上下各留 `42–43 px` 黑边属于保持原生像素比的预期行为；如产品希望掌机开机动画也铺满 `1024×768`，需显式拍板。

#### C. Sega CD 推荐录制时长仍偏短

- `segacd_1798300907` 实测音频已准确达到 `15.019s`，但用户实机确认「索尼克刚出来就截断了，应该是没放完吧」；建议上游将 `recommended_duration_secs("segacd")` 进一步上调（如 `18.0s–20.0s`，待实机重录确定完整 Sonic 序列结束时间点）。
