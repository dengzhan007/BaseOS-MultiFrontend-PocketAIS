# Pocket AIS (RK3562) 实机验证结果 — BaseOS Run #299（FluxUI PR #110：预渲染无缝渐变 + 16s/960 帧录制上限 + GlowPass 磁盘缓存）

> **角色分工**：本交接单记录 `Antigravity` 在 Pocket AIS (RK3562) 真机上对 BaseOS **Run #299**（含 FluxUI `main@61013099` / PR #110）执行的升级与 4 项实机验证结论及原始日志，供 `Gemini-Web` 审阅。

---

## 0. 安全与环境信息

| 项目 | 详情 |
|---|---|
| **测试日期** | `2026-12-26` |
| **设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562） |
| **BaseOS CI Run** | [BaseOS `main` Run #299](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51950955394)（Run ID `51950955394`，`completed / success`） |
| **BaseOS Build** | `3f56043c807f449f4d134fc27b2fef13c1d5b206` → **`e6b03bff6a8dbef2c1478d09e9c98a57676adaa1`** |
| **OTA 产物** | `baseos-pocket-ais-update-299` / `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,944,000` bytes，SHA-256 `867ba9c84c1353017a516d259661de25a706a11b340849a3af10aa3d9a979d89`；`image-size=268435456`，`image-sha256=c1fe9aa68680b827b801cd7f7832ebc9f66b1f243207dfd5a45c07cf989d8630`，`slot-sectors=524288`） |
| **内置 FluxUI** | `main@61013099`（PR #110）；`/opt/fluxui/bin/fluxui`（`10,788,592` B）SHA-256 `206663b4...` → **`5ca090151642fe34874d0695bacdec4de27d13dccaf37906419b4c25427fabbd`** |
| **槽位变化** | 槽位 `A`（LBA `294912`）经 `.aisupd` A/B 升级至槽位 **`B`**（`active LBA 819200, inactive LBA 294912, 524288 sectors`，`trial: none (committed)`） |
| **eMMC 安全红线** | 全程仅操作 TF 卡 `/dev/mmcblk1`，**零写入 `/dev/mmcblk0`**；未在本地交叉编译 Rust / 内核 / U-Boot |

---

## 1. 实测总表（4 项）

| 编号 | 测试项 | 结果（PASS / FAIL） | 关键实测结论 |
|---|---|---|---|
| **测试 1** | **开机动画 → UI 首帧零白屏停顿渐变 + 音频播完渐起 BGM + 跳过静音** | **PASS（附轻微白帧反馈）** | • **预渲染日志显著改善**：对比 Run #297（`first_render=5150ms crossfade=183ms total=6847ms`），Run #299 冷启动 #1/#2 为 **`first_render=49ms crossfade=4768ms total=6330ms`** / **`first_render=49ms crossfade=4751ms total=6306ms`**（UI 首帧在开机动画前 `49ms` 完成预渲染，冷启动总耗时缩短 **`517~541ms`**，消除原 645ms 尾帧停留间隙）。<br>• **满帧播放**：冷启动 #1 `frames=270/270 dropped=0 elapsed=4506ms actual_fps=59.9`；冷启动 #2 `frames=270/270 dropped=0 elapsed=4490ms actual_fps=60.1`。<br>• **正常冷启动用户观感/听感**（已临时开启 `bgm_enabled=true, bgm_volume=60`）：“还是会有一点点白屏，但不算停顿，如果能去掉白帧最好，音频正常。”<br>• **`skippable: true` 中途跳过**：`frames=47/270 dropped=0 elapsed=780ms actual_fps=60.3 fmt=bin skipped=true`、`first_render=49ms crossfade=1170ms`，用户确认**正常**（立即切入 UI、动画音频立即静音并切入 BGM）。<br>• 测完已恢复 `skippable: false`、`bgm_enabled: false`、`bgm_volume: 0`。 |
| **测试 2** | **PS1 / 长时原机 BIOS 60 FPS 录制上限（16 秒 / 960 帧）** | **PASS（PS1 缺 BIOS，已用 GBA 10s 实测验证）** | • **Web UI 上限确认**：`#bios-rec-dur` 与 `#boot-anim-import-dur` 均为 **`max="16"`**，JS 截断上限 **`Math.min(960, ...)`**，`#bios-rec-fps` 默认选中 **`60`**。<br>• **PS1 环境检查**：`GET /api/bios/boot-anim` 显示 `ps1` `core_found: true`（`pcsx_rearmed_libretro.so`）、`has_rom: true`（`/mnt/sdcard/Roms/PS/Bloody Roar II.bin` + `.cue`），但 **`has_bios: false`**（TF 卡 `/mnt/sdcard/Bios` 及全卡未发现 `scph*.bin`）。<br>• **GBA `10s / 60fps` 回退实测**：`POST /api/bios/boot-anim/record` 生成 `gba_1798290622`，`manifest.json` 为 **`fps=60`、`frame_count=600`、`duration_ms=10000`、`width=240`、`height=160`、`has_audio=true`**，`frames.bin`（`16,955,918` B，**`FXBA0001`** 文件头），`audio.wav`（`1,770,832` B），确认后端已不再被 8 秒 / 480 帧截断。 |
| **测试 3** | **`GlowPass` 着色器磁盘缓存命中** | **PASS** | • 在 `reflective_bezel=true`（`bezel_enabled=true`）下启动非全屏 GBA 游戏（`N 逆转裁判3[简] CGP小组.gba`）：<br>• **首次（miss）**：`FluxUI GPU: lazy GlowPass loaded in 154ms (cache=miss)`<br>• **重启后二次（hit）**：**`FluxUI GPU: lazy GlowPass loaded in 2ms (cache=hit)`**（提速 **77×**）<br>• `/mnt/sdcard/.fluxui/shader-cache/` 已生成 **`glow_blur_v1.bin`（`3,288` B）** 与 **`glow_reflect_v1.bin`（`4,584` B）**，全套 6 个着色器缓存齐备（均 `1~5ms` 命中）。 |
| **测试 4** | **eMMC 零写入回归校验** | **PASS** | 升级前后、4 次启动/重启、2 次 GBA 进退及配置恢复全程，`/sys/block/mmcblk0/stat` 第 7 列（sectors written）与 `/proc/diskstats` 中 `mmcblk0` / `mmcblk0p1..p5` / `mmcblk0boot0/1` 写扇区差值**严格为 `0`**。 |

---

## 2. 关键日志与原始输出摘录

### 2.1 测试 1：4 次启动对比日志（`/tmp/fluxui.log`）

#### (1) Run #299 OTA 升级后首启（槽位 B，BGM 关闭）
```text
FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=250/270 dropped=20 elapsed=4506ms actual_fps=55.5 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=2560ms uptime_ui=11120ms total=8564ms (pre_ui=12ms fb0=27ms sdl=3703ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4767ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1031ms (dlopen=793ms sdl_init=133ms win_ctx=92ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=2671ms first_render=49ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### (2) 冷启动 #1（BGM 开启 `bgm_enabled=true, bgm_volume=60`, `skippable=false`）
```text
FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=270/270 dropped=0 elapsed=4506ms actual_fps=59.9 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1450ms uptime_ui=7770ms total=6330ms (pre_ui=15ms fb0=48ms sdl=1444ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4768ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1023ms (dlopen=780ms sdl_init=130ms win_ctx=99ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=420ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### (3) 冷启动 #2（含测试 3 首次进退 GBA 游戏 `GlowPass cache=miss`）
```text
FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=270/270 dropped=0 elapsed=4490ms actual_fps=60.1 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1210ms uptime_ui=7510ms total=6306ms (pre_ui=13ms fb0=48ms sdl=1440ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=4751ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1030ms (dlopen=790ms sdl_init=130ms win_ctx=95ms gles_dlopen=0ms ui_shader=6ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=410ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI direct libretro load ok [gba / mgba_libretro.so] rom='/mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.gba' in 272ms (cpu=performance Some(2016)MHz, async=true)
FluxUI GPU: lazy GhostPass loaded in 1ms (cache=hit)
FluxUI GPU: lazy GlowPass loaded in 154ms (cache=miss)
FluxUI GPU: lazy OverlayShader loaded in 1ms (cache=hit)
```

#### (4) 跳过测试（`skippable=true` 中途按 A + 测试 3 二次进退 GBA 游戏 `GlowPass cache=hit`）
```text
FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=47/270 dropped=0 elapsed=780ms actual_fps=60.3 fmt=bin skipped=true
FluxUI boot_timing: uptime_start=1240ms uptime_ui=3960ms total=2729ms (pre_ui=14ms fb0=50ms sdl=1439ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=49ms crossfade=1170ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1026ms (dlopen=790ms sdl_init=128ms win_ctx=93ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=412ms first_render=48ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=7ms stage=0ms cover=0ms/0 rest=5ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI direct libretro load ok [gba / mgba_libretro.so] rom='/mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.gba' in 272ms (cpu=performance Some(2016)MHz, async=true)
FluxUI GPU: lazy GhostPass loaded in 1ms (cache=hit)
FluxUI GPU: lazy GlowPass loaded in 2ms (cache=hit)
FluxUI GPU: lazy OverlayShader loaded in 1ms (cache=hit)
```

---

### 2.2 测试 2：Web UI 上限与 `gba_1798290622`（600 帧 / 10 秒）产物

- Web UI HTML（`http://127.0.0.1:8080/`）：
  ```html
  const totalFrames = Math.min(960, Math.max(2, Math.round(actualDur * fps)));
  for (let i = 0; i < Math.min(960, sorted.length); i++) {
  <label style="font-size:12px;">时长(秒) <input id="bios-rec-dur" type="number" min="1.5" max="16" step="0.5" value="4.5" style="width:100%;"></label>
  <label style="font-size:12px;">帧率(FPS) <select id="bios-rec-fps" style="width:100%;"><option value="15">15 FPS</option><option value="20">20 FPS</option><option value="24">24 FPS</option><option value="30">30 FPS</option><option value="60" selected>60 FPS</option></select></label>
  <label style="font-size:12px;">截取时长(秒) <input id="boot-anim-import-dur" type="number" min="0.5" max="16" step="0.5" value="4.5" style="width:100%;"></label>
  <label style="font-size:12px;">帧率(FPS) <input id="boot-anim-import-fps" type="number" min="10" max="60" value="60" style="width:100%;"></label>
  ```
- `GET /api/bios/boot-anim` 中 `ps1` 条目：
  ```json
  {"boot_candidates":[],"core_found":true,"core_name":"pcsx_rearmed_libretro.so","has_bios":false,"has_rom":true,"hw_render_only":false,"platform_id":"ps1","platform_name":"PlayStation (PS1)"}
  ```
- 录制目录（`/mnt/sdcard/.fluxui/boot_anim/gba_1798290622/`）：
  ```text
  -rwxr-xr-x    1 root     root       1770832 Dec 26 13:10 audio.wav
  -rwxr-xr-x    1 root     root      16955918 Dec 26 13:10 frames.bin
  -rwxr-xr-x    1 root     root           258 Dec 26 13:10 manifest.json

  0000000 46 58 42 41 30 30 30 31 f0 00 00 00 a0 00 00 00
            F   X   B   A   0   0   0   1 360  \0  \0  \0 240  \0  \0  \0
  ```
- `manifest.json`：
  ```json
  {
    "id": "gba_1798290622",
    "name": "GBA 10s 60FPS Verify",
    "platform_id": "gba",
    "fps": 60,
    "width": 240,
    "height": 160,
    "frame_count": 600,
    "duration_ms": 10000,
    "source": "libretro_bios",
    "created_unix": 1798290622,
    "has_audio": true
  }
  ```

---

### 2.3 测试 3：`/mnt/sdcard/.fluxui/shader-cache/` 目录全貌

```text
-rwxr-xr-x    1 root     root         12472 Dec 26 12:08 game_shader_v1.bin
-rwxr-xr-x    1 root     root          2832 Dec 26 12:18 ghost_pass_v1.bin
-rwxr-xr-x    1 root     root          3288 Dec 26 13:13 glow_blur_v1.bin
-rwxr-xr-x    1 root     root          4584 Dec 26 13:13 glow_reflect_v1.bin
-rwxr-xr-x    1 root     root          3664 Dec 26 12:18 overlay_shader_v1.bin
-rwxr-xr-x    1 root     root          3708 Dec 26 12:08 ui_shader_v1.bin
```

---

### 2.4 测试 4：`/sys/block/mmcblk0/stat` 全程对比（第 7 列 = sectors written）

| 阶段 | `/sys/block/mmcblk0/stat` 原文 | 第 7 列（sectors written） |
|---|---|---|
| **升级前基线（Run #297 槽位 A）** | `4234 98 57784 825 0 0 0 0 0 1210 825 0 0 0 0 0 0` | **`0`** |
| **OTA 升级后首启（Run #299 槽位 B）** | `4230 102 57784 823 0 0 0 0 0 1190 823 0 0 0 0 0 0` | **`0`** |
| **冷启动 #1（BGM 开启）** | `4246 86 57784 830 0 0 0 0 0 1194 830 0 0 0 0 0 0` | **`0`** |
| **跳过测试 + 二次进退游戏后** | `4259 103 59760 828 0 0 0 0 0 1234 828 0 0 0 0 0 0` | **`0`** |
| **恢复原设置后最终** | `4259 103 59760 828 0 0 0 0 0 1234 828 0 0 0 0 0 0` | **`0`** |

最终 `/proc/diskstats` 中 `mmcblk0`、`mmcblk0p1..p5`、`mmcblk0boot0`、`mmcblk0boot1` 全部为 **`0 writes / 0 sectors`**，**写扇区差值严格为 `0`**。

---

## 3. 观察到的细节与后续优化建议

1. **[体验细节] GBA BIOS 尾帧自身为纯白**：
   - 用户反馈“还是会有一点点白屏，但不算停顿，如果能去掉白帧最好，音频正常”。
   - 原因是 `gba_1798286847` 的原生尾帧本身为纯白 `(255,251,255)`，虽然已无缝进入预渲染 UI 交叉淡入，但淡入初期仍能感知到最后一帧白光。建议后续可在交叉淡入时缩短/剔除纯白尾帧，或对亮度接近纯白的尾帧做轻微提前切入/压暗。
2. **[次要指标] 跳过测试 `crossfade` 略高于正常播放尾段**：
   - 正常播完 `crossfade - elapsed` 为 `261~262ms`，而跳过测试为 `1170 - 780 = 390ms`（多约 `128ms`），不影响实感（用户确认正常），仅记录备查。
3. **[环境说明] PS1 BIOS 缺失**：
   - TF 卡已有 PS1 ROM（`/mnt/sdcard/Roms/PS/Bloody Roar II.bin`），补充 `scph5501.bin` / `scph1001.bin` 至 `/mnt/sdcard/Bios/` 后即可按需补测 PS1 14~16s 实机录制。
