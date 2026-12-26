# Pocket AIS (RK3562) 实机验证结果 — BaseOS Run #301（FluxUI `a0eabdbb`：通用末尾纯白/纯黑帧裁剪 `boot_fx.rs`）

> **角色分工**：本交接单记录 `Antigravity` 在 Pocket AIS (RK3562) 真机上对 BaseOS **Run #301**（含 FluxUI `main@a0eabdbb`，`crates/flux-app/src/ui/boot_fx.rs` 通用末尾纯白/纯黑帧裁剪）执行的 A/B OTA 升级与 4 项实机验证结论、原始日志、帧像素分析及上游精修建议，供 `Gemini-Web` 审阅。

---

## 0. 安全与环境信息

| 项目 | 详情 |
|---|---|
| **测试日期** | `2026-12-26` |
| **设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562） |
| **BaseOS CI Run** | [BaseOS `main` Run #301](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51954511329)（Run ID `51954511329`，`completed / success`） |
| **BaseOS Build** | `e6b03bff6a8dbef2c1478d09e9c98a57676adaa1` → **`35551c4d873bb780af717c72f34a4643b9ebe27c`** |
| **OTA 产物** | `baseos-pocket-ais-update-301` / `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,933,760` bytes，SHA-256 `ed80c9f1bb00cbd5d26abcd9a75be811df51e835f9de0e023fc8acf310161c09`；`image-size=268435456`，`image-sha256=44e36089b01705f45ea7777d84cf282c529b0d65bc4082c530ac75b13ded7765`，`slot-sectors=524288`） |
| **内置 FluxUI** | `main@a0eabdbb`；`/opt/fluxui/bin/fluxui`（`10,788,592` B）SHA-256 `5ca090151642fe34874d0695bacdec4de27d13dccaf37906419b4c25427fabbd` → **`d378047925d447a185f02064967891e7a0e1347caca12f28263c12249019ed75`** |
| **槽位变化** | 槽位 `B`（LBA `819200`）经 `.aisupd` A/B 升级至槽位 **`A`**（`active LBA 294912, inactive LBA 819200, 524288 sectors`，`trial: none (committed)`） |
| **eMMC 安全红线** | 全程仅操作 TF 卡 `/dev/mmcblk1`，**零写入 `/dev/mmcblk0`**；未在本地重新编译 FluxUI / BaseOS |
| **收尾状态** | 已恢复 `user.toml`（`bgm_enabled = false`, `bgm_volume = 0`）与 `active.json`（`active_id = "gba_1798286847"`, `skippable = false`）；已清理临时合成测试片段 `test_black_trim` / `test_white_trim`（保留真实录制的 `segacd_1798292574`）。 |

---

## 1. 实测总表（4 项）

| 编号 | 测试项 | 结果（PASS / FAIL） | 关键实测结论 |
|---|---|---|---|
| **测试 1** | **Run #301 A/B OTA 升级 & `trimmed=` 日志字段** | **PASS** | • `.aisupd` 经 `baseos-update apply` 成功写入槽位 `A` 并校验提交，重启后 `BASEOS_BUILD=35551c4d873bb780af717c72f34a4643b9ebe27c`，`fluxui` SHA-256 更新为 `d3780479...`，`payload: none on the card`。<br>• `FluxUI boot_anim:` 已正常输出 `trimmed=<n>` 字段。 |
| **测试 2** | **GBA `gba_1798286847` 末尾空白帧裁剪、过渡观感与 BGM 衔接** | **FAIL（裁剪与音频 PASS，视觉过渡呈「跳变」需精修）** | • **日志裁剪生效**：干净冷启动 #2 与 #3 均为 **`frames=249/270 trimmed=21 dropped=0 elapsed=4144ms/4143ms actual_fps=60.1 fmt=bin skipped=false`**，`crossfade=4416ms`（比 Run #299 的 `4751ms` 缩短 **`335ms`**）。注：OTA 后首次启动因首启任务并发出现 `dropped=21`（`frames=228/270`），后续冷启动均 `dropped=0`。<br>• **音频衔接 PASS**（临时开启 `bgm_enabled=true, bgm_volume=60`）：用户确认 `audio.wav` 收尾与 UI BGM 渐起**正常**。<br>• **视觉过渡 FAIL**：用户反馈 **「现在动画到UI不是渐变，更像是跳变」**。经对 `gba_1798286847/frames.bin` 逐帧解码与源码核查，已定位精确根因（见 §3）：<br>&nbsp;&nbsp;1. `boot_crossfade_duration_ms(Full)` 仅 **`160ms`** 且为 **ease-out cubic**（`40ms` 即达 57.8% UI，`80ms` 即达 87.5% UI，约 4~5 帧）；<br>&nbsp;&nbsp;2. `gba_1798286847` 末尾 21 帧（`f249..f269`）实为 **`99.115%` 纯黑 + `0.885%` 白边**（已精确裁掉），而 **`f247..f248`** 为近白淡出帧（主色 `(239,235,255)`，比 `241` 白帧阈值仅低 `2`），因此裁掉黑场缓冲后变成了**从整屏近白在 ~80ms 内压到深色 UI**，肉眼观感如同硬切跳变。 |
| **测试 3** | **黑帧/白帧结尾裁剪与非空白负例回归** | **PASS** | • **PS1 环境**：`/mnt/sdcard/Bios` 仍无 `scph*.bin`（`has_bios: false`）。<br>• **真实 Sega CD BIOS 录制负例**：通过 Web API 录制 `segacd_1798292574`（`bios_CD_U.bin`，`320×224`，`60fps`，`480` 帧 / `8s`），因待机停留在旋转 Logo 无末尾空白帧，实测 **`trimmed=0`**（`frames=408/480 trimmed=0 dropped=72 elapsed=7996ms actual_fps=51.0`），确认不误裁。<br>• **可控纯黑结尾验证 `test_black_trim`**（`320×240`，`150` 帧，45 帧纯 `#000000` + 1 帧暗场渐隐，理论 `trimmed=46`）：实测 **`frames=104/150 trimmed=46 dropped=0 elapsed=1719ms actual_fps=60.5 fmt=bin skipped=false`**（**零误差精确匹配**）。<br>• **可控纯白结尾验证 `test_white_trim`**（`240×160`，`150` 帧，45 帧纯 `(255,251,255)` + 1 帧近白渐隐，理论 `trimmed=46`）：实测 **`frames=104/150 trimmed=46 dropped=0 elapsed=1719ms actual_fps=60.5 fmt=bin skipped=false`**（**零误差精确匹配**）。 |
| **测试 4** | **按键跳过静音、无穿透与 `/dev/mmcblk0` 零写入** | **PASS** | • `skippable=true` 下按 `A` 跳过：`frames=49/270 trimmed=21 dropped=0 elapsed=803ms actual_fps=61.0 fmt=bin skipped=true`、`crossfade=1205ms`、`total=2797ms`；用户确认 **「没问题」**（立即静音、无按键穿透启动首页游戏）。<br>• 全程（OTA 前、OTA 后、多轮冷启动与最终）`/proc/diskstats` 中 `mmcblk0`（含 `p1..p5`、`boot0`、`boot1`）writes/sectors_written 均严格为 **`0`**。 |

---

## 2. 原始日志摘录

### 2.1 OTA 升级与状态校验

```text
version: 0.1.0-rk3562-alpha (35551c4d873bb780af717c72f34a4643b9ebe27c)
slot:    A (active LBA 294912, inactive LBA 819200, 524288 sectors)
trial:   none (committed)
payload: none on the card

d378047925d447a185f02064967891e7a0e1347caca12f28263c12249019ed75  /opt/fluxui/bin/fluxui
```

`/mnt/sdcard/baseos-boot.log` 末尾升级记录：
```text
1.01 update: installing 0.1.0-rk3562-alpha (35551c4d873bb780af717c72f34a4643b9ebe27c) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
39.23 update: 0.1.0-rk3562-alpha written and checked; restarting into it
2.82 update: update to 0.1.0-rk3562-alpha confirmed
2.29 update: trying 0.1.0-rk3562-alpha, start 1 of 3
```

### 2.2 `gba_1798286847`（OTA 后首次启动，存在首启抖动 `dropped=21`）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=228/270 trimmed=21 dropped=21 elapsed=4136ms actual_fps=55.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=3180ms uptime_ui=9170ms total=5997ms (pre_ui=13ms fb0=45ms sdl=1476ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4408ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1046ms (dlopen=812ms sdl_init=127ms win_ctx=93ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=429ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.3 `gba_1798286847`（干净冷启动 #2，满帧 60.1 FPS）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=249/270 trimmed=21 dropped=0 elapsed=4144ms actual_fps=60.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=2020ms uptime_ui=8490ms total=6479ms (pre_ui=14ms fb0=50ms sdl=1944ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4416ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1516ms (dlopen=1268ms sdl_init=140ms win_ctx=94ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=428ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.4 `gba_1798286847`（用户肉眼复看轮冷启动 #3 — 反馈「更像是跳变」）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=249/270 trimmed=21 dropped=0 elapsed=4143ms actual_fps=60.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1640ms uptime_ui=7640ms total=6006ms (pre_ui=17ms fb0=55ms sdl=1463ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4416ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1048ms (dlopen=804ms sdl_init=140ms win_ctx=90ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=414ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.5 黑帧结尾 `test_black_trim`（预期 `104/150 trimmed=46`）

```text
FluxUI boot_anim: id=test_black_trim target=60fps frames=104/150 trimmed=46 dropped=0 elapsed=1719ms actual_fps=60.5 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1180ms uptime_ui=4890ms total=3709ms (pre_ui=13ms fb0=43ms sdl=1435ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=2163ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1022ms (dlopen=777ms sdl_init=138ms win_ctx=93ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=412ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.6 白帧结尾 `test_white_trim`（预期 `104/150 trimmed=46`）

```text
FluxUI boot_anim: id=test_white_trim target=60fps frames=104/150 trimmed=46 dropped=0 elapsed=1719ms actual_fps=60.5 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1180ms uptime_ui=4830ms total=3659ms (pre_ui=15ms fb0=50ms sdl=1460ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=2078ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1041ms (dlopen=783ms sdl_init=145ms win_ctx=95ms gles_dlopen=0ms ui_shader=8ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=419ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.7 非空白结尾负例 `segacd_1798292574`（预期 `trimmed=0`）

```text
FluxUI boot_anim: id=segacd_1798292574 target=60fps frames=408/480 trimmed=0 dropped=72 elapsed=7996ms actual_fps=51.0 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1220ms uptime_ui=11050ms total=9837ms (pre_ui=13ms fb0=48ms sdl=1444ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=8276ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1029ms (dlopen=786ms sdl_init=138ms win_ctx=92ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=415ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.8 按键跳过回归（`skippable=true` 按 `A` 跳过）

```text
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=49/270 trimmed=21 dropped=0 elapsed=803ms actual_fps=61.0 fmt=bin skipped=true
FluxUI boot_timing: uptime_start=1220ms uptime_ui=4010ms total=2797ms (pre_ui=15ms fb0=46ms sdl=1476ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=50ms crossfade=1205ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1064ms (dlopen=815ms sdl_init=144ms win_ctx=91ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=411ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=1ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

### 2.9 `/proc/diskstats` eMMC 零写入证明

- OTA 前基线：`179 0 mmcblk0 4263 484 60145 842 0 0 0 0 0 1257 842 0 0 0 0 0 0`
- 全部测试完成后：
```text
 179       0 mmcblk0 4220 112 57784 817 0 0 0 0 0 1190 817 0 0 0 0 0 0
 179       1 mmcblk0p1 13 0 981 7 0 0 0 0 0 20 7 0 0 0 0 0 0
 179       2 mmcblk0p2 13 0 981 7 0 0 0 0 0 20 7 0 0 0 0 0 0
 179       3 mmcblk0p3 4156 45 53656 783 0 0 0 0 0 1124 783 0 0 0 0 0 0
 179       4 mmcblk0p4 23 67 1598 13 0 0 0 0 0 27 13 0 0 0 0 0 0
 179       5 mmcblk0p5 5 0 488 3 0 0 0 0 0 7 3 0 0 0 0 0 0
 179      64 mmcblk0boot1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
 179      32 mmcblk0boot0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0
```
（全部节点第 7 列 writes completed = `0`，第 10 列 sectors written = `0`。）

---

## 3. 关键发现与上游精修建议

### 3.1 `gba_1798286847/frames.bin` 尾部帧 RGB 实测分布

对真机 `gba_1798286847/frames.bin`（`240×160`，270 帧，`FXBA0001` RLE，`1,090,945` B）解码统计：

| 帧范围 | Top RGB 分布 | 判定结果 |
|---|---|---|
| `f220` | `(8,8,255): 16719`, `(255,251,255): 16345` | 正常 GBA Logo |
| `f235` | `(140,138,255): 16719`, `(255,251,255): 16345` | 正常淡出 |
| `f240` | `(173,170,255): 16719`, `(255,251,255): 16345` | 正常淡出 |
| `f245..f246` | `(222,219,255): 19680`, `(255,251,255): 16345` | 浅蓝白淡出 |
| **`f247..f248`** | **`(239,235,255): 20287`, `(255,251,255): 17521`, `(247,243,255): 592`** | **未裁掉**（`(239,235,255)` 略低于 `241` 白帧阈值，整屏肉眼几乎全白） |
| **`f249..f269` (21 帧)** | **`(0,0,0): 38060 (99.115%)`, `(255,251,255): 340 (0.885%)`** | **已裁掉**（`trimmed=21`，命中黑场阈值 `<= 1%` 异常像素） |

### 3.2 「动画到 UI 像跳变」的建议修法

1. **拉长自定义开机动画收尾 `crossfade` 时长并改用平滑曲线**：目前 `boot_crossfade_duration_ms(Full)` 为 `160ms` 且使用 ease-out cubic（前 `80ms` 即完成 `87.5%` 过渡）；建议对开机动画收尾单独给到 **`380~500ms`**，并采用 `smoothstep`（`t²(3-2t)`）或缓入缓出曲线，同时核实 `Mali-G52` 上 `glBlendColor(GL_CONSTANT_ALPHA)` 的逐帧混合效果是否符合预期。
2. **优化近白帧判定**：`f247..f248` 主色 `(239,235,255)` 已属视觉极淡白屏，可考虑适度放宽白帧阈值（如 `>= 234` 或叠加均值亮度判定），让 `gba_1798286847` 在 Logo 尚有淡影时就开始缓慢溶解进 UI。
3. **（附带观察）高熵 `320×224` `FXBA0001` RLE 解码丢帧**：`segacd_1798292574`（`12.6 MB`）实测 `dropped=72`（`actual_fps=51.0`），而 `240×160` GBA（`1.09 MB`）和 `320×240` `codec=0` raw 合成片（`23 MB`）均稳定 `60.1~60.5 FPS`、`dropped=0`。后续可评估 `FXBA0001` RLE 解码热点或录制端按熵/耗时自动降级 `codec=0`。
4. **（附带观察）`crossfade - elapsed ≈ 273ms`**：冷启动 #2/#3 均为 `4416 - 4143 = 273ms`（含 `160ms` 渐变 + ~`113ms` `decoder_handle.join()` / 纹理上传 / 尾帧拷贝）。

---

## 4. 验收结论与下一步

- **底层裁剪逻辑（纯白 / 纯黑 / 负例不误裁）、音频尾音无缝衔接 BGM、跳过立即静音无穿透、eMMC 0 写入**：**全部 PASS**。
- **视觉渐变观感**：**FAIL（用户肉眼感知为「跳变」）**，请 `Gemini-Web` 基于 §3.1/§3.2 发起下一轮 FluxUI `boot_fx.rs` 精修（拉长渐变 + 平滑曲线 + 近白帧阈值/亮度优化 + 排查 `glBlendColor` 表现）。
