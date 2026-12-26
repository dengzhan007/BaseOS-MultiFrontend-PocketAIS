# Pocket AIS (RK3562) 实机验证结果 — BaseOS Run #297（FluxUI PR #109：60 FPS FXBA0001 + 零欠载音频 + 全着色器磁盘缓存）

> **角色分工**：本交接单记录 `Antigravity` 在 Pocket AIS (RK3562) 真机上对 BaseOS **Run #297**（含 FluxUI `main@aaf938bf` / PR #109）执行的 5 项实机验证结论与原始日志，供 `Gemini-Web` 审阅。

---

## 0. 安全与环境信息

| 项目 | 详情 |
|---|---|
| **测试日期** | `2026-12-26` |
| **设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562） |
| **BaseOS CI Run** | [BaseOS `main` Run #297](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51944549322)（`completed / success`） |
| **BaseOS Build** | `3f56043c807f449f4d134fc27b2fef13c1d5b206` |
| **OTA 产物** | `baseos-pocket-ais-update-297` / `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,944,000` bytes，SHA-256 `2027fb4157c7b7c69b879607f11c760ef257e5f3edd0f03a8680f7efa1c921c8`；`image-size=268435456`，`image-sha256=f1661c115fdacc05d54484271cd2ed046925a9078ebe76c7c95bedd28e753afc`） |
| **内置 FluxUI** | `main@aaf938bfa199ae4b9c798c84b822279f73fbac0e`（[PR #109](https://github.com/dengzhan007/FluxUI/pull/109)） |
| **槽位变化** | 槽位 `B`（LBA `819200`）经 `.aisupd` A/B 升级至槽位 **`A`**（`active LBA 294912, inactive LBA 819200, 524288 sectors`，`trial: none (committed)`） |
| **eMMC 安全红线** | 全程仅操作 TF 卡 `/dev/mmcblk1`，**零写入 `/dev/mmcblk0`**；未在本地交叉编译 Rust/内核 |

---

## 1. 实测总表（5 项）

| 编号 | 测试项 | 结果（PASS / FAIL） | 关键实测结论 |
|---|---|---|---|
| **测试 1** | **60 FPS 新容器录制与预览（Web UI）** | **PASS** | • Web UI 默认值：`#bios-rec-fps` 默认选中 **`60 FPS`**，`#boot-anim-import-fps` 为 `min="10" max="60" value="60"`。<br>• 实录 `gba_1798286847`（`270` 帧 / `4500ms` / `60 FPS` / `240×160`）并激活，目录生成 `frames.bin`（`1,090,945` B，**`FXBA0001`** 头）、`audio.wav`（`796,208` B）与 `manifest.json`。<br>• `/api/bios/boot-anim/frame` 对新片段 `index=0/135/269` 及旧片段 `gba_1798283781&index=67` 均返回 `HTTP/1.1 200 OK`、`Content-Type: image/png` 及合法 PNG 文件头。 |
| **测试 2** | **60 FPS 实机播放帧率与时长对齐** | **PASS** | • **冷启动 #1（空着色器缓存）**：`frames=260/270 dropped=10 elapsed=4511ms actual_fps=57.6 fmt=bin skipped=false`（较理论 `4500ms` 仅差 `+11ms`）。<br>• **冷启动 #2（热缓存）**：**`frames=270/270 dropped=0 elapsed=4505ms actual_fps=59.9 fmt=bin skipped=false`**（较理论 `4500ms` 仅差 `+5ms`）。<br>• **旧版 PNG 向后兼容**（`gba_1798283781`）：升级后首启正常播放，日志 `target=30fps frames=102/135 dropped=33 elapsed=6056ms actual_fps=16.8 fmt=png skipped=false`。<br>• 注：日志格式字段实际打印 `fmt=bin`（非 `fmt=fxba`）。 |
| **测试 3** | **零欠载音频直推与跳过静音** | **PASS（附白屏过渡备注）** | • 正常播完 60 FPS 动画：用户确认**开机动画与声音均正常**，全程连续无节奏性卡顿/欠载，片尾叮当声完整不截断。<br>• `skippable: true` 重启中途按 A 跳过：日志 `frames=44/270 dropped=0 elapsed=729ms actual_fps=60.4 fmt=bin skipped=true`，用户确认**立即静音无残留、不穿透触发首页菜单项**；测完已恢复 `skippable: false`。<br>• **小问题反馈**：用户反馈动画结束后有短暂白屏（详见 Section 3）。 |
| **测试 4** | **`GhostPass` / `OverlayShader` 磁盘着色器缓存** | **PASS** | • **`GameShader`**：`186ms (cache=miss)` → **`2ms (cache=hit)`**（提速 **93×**），`game_shader_v1.bin`（`12,472` B）<br>• **`GhostPass`**：`21ms (cache=miss)` → **`1ms (cache=hit)`**（提速 **21×**），`ghost_pass_v1.bin`（`2,832` B）<br>• **`OverlayShader`**：`36ms (cache=miss)` → **`2ms (cache=hit)`**（提速 **18×**），`overlay_shader_v1.bin`（`3,664` B）<br>• **`ui_shader`**：`424ms (miss)` → **`4ms (hit)`**（提速 **106×**），`ui_shader_v1.bin`（`3,708` B）<br>• 顺带发现：`GlowPass` 尚未落盘缓存（`66ms` / `133ms`）。 |
| **测试 5** | **eMMC 零写入回归** | **PASS** | 升级前后、全部 4 次冷启动/重启及 2 次游戏进退后，`/sys/block/mmcblk0/stat` 第 7 列（sectors written）与 `/proc/diskstats` 中 `mmcblk0` / `mmcblk0p1..p5` / `mmcblk0boot0/1` 写扇区差值**严格为 `0`**。 |

---

## 2. 关键日志与原始输出摘录

### 2.1 Web UI 60 FPS 默认值与录制产物（`/mnt/sdcard/.fluxui/boot_anim/gba_1798286847`）

- Web UI HTML 默认值核验（`http://127.0.0.1:8080/`）：
  ```html
  <label style="font-size:12px;">时长(秒) <input id="bios-rec-dur" type="number" min="1.5" max="8" step="0.5" value="4.5" style="width:100%;"></label>
  <label style="font-size:12px;">帧率(FPS) <select id="bios-rec-fps" style="width:100%;"><option value="15">15 FPS</option><option value="20">20 FPS</option><option value="24">24 FPS</option><option value="30">30 FPS</option><option value="60" selected>60 FPS</option></select></label>
  <label style="font-size:12px;">截取时长(秒) <input id="boot-anim-import-dur" type="number" min="0.5" max="8" step="0.5" value="4.5" style="width:100%;"></label>
  <label style="font-size:12px;">帧率(FPS) <input id="boot-anim-import-fps" type="number" min="10" max="60" value="60" style="width:100%;"></label>
  ```
- 录制目录文件与 `FXBA0001` 文件头：
  ```text
  -rwxr-xr-x    1 root     root        796208 Dec 26 12:07 audio.wav
  -rwxr-xr-x    1 root     root       1090945 Dec 26 12:07 frames.bin
  -rwxr-xr-x    1 root     root           258 Dec 26 12:07 manifest.json

  0000000 46 58 42 41 30 30 30 31 f0 00 00 00 a0 00 00 00
            F   X   B   A   0   0   0   1 360  \0  \0  \0 240  \0  \0  \0
  ```
  `f0 00 00 00` = `240`，`a0 00 00 00` = `160`。
- `manifest.json`：
  ```json
  {
    "id": "gba_1798286847",
    "name": "GBA 60FPS FXBA Verify",
    "platform_id": "gba",
    "fps": 60,
    "width": 240,
    "height": 160,
    "frame_count": 270,
    "duration_ms": 4500,
    "source": "libretro_bios",
    "created_unix": 1798286847,
    "has_audio": true
  }
  ```
- 预览帧接口 `/api/bios/boot-anim/frame`：
  ```text
  id=gba_1798286847&index=0   => HTTP/1.1 200 OK | Content-Type: image/png | len=1257 | sig=89 50 4E 47 0D 0A 1A 0A
  id=gba_1798286847&index=135 => HTTP/1.1 200 OK | Content-Type: image/png | len=5939 | sig=89 50 4E 47 0D 0A 1A 0A
  id=gba_1798286847&index=269 => HTTP/1.1 200 OK | Content-Type: image/png | len=1257 | sig=89 50 4E 47 0D 0A 1A 0A
  id=gba_1798283781&index=67  => HTTP/1.1 200 OK | Content-Type: image/png | len=5943 | sig=89 50 4E 47 0D 0A 1A 0A
  ```
- `audio.wav` 波形统计（`ch=2, bits=16, sr=44100, dataSz=796164, dur=4.513s`）：
  ```text
  0.00-0.25s peak=    0 rms=   0.0 nz=0/22050
  0.25-0.50s peak=12073 rms=2619.7 nz=7701/22050
  0.50-0.75s peak=19200 rms=5119.6 nz=22000/22050
  2.25-2.50s peak=  767 rms= 281.3 nz=16658/22050
  2.50-2.75s peak=    0 rms=   0.0 nz=0/22050
  2.75-3.00s peak=10102 rms=2654.4 nz=12593/22050
  3.00-3.25s peak= 9421 rms=3522.4 nz=22029/22050
  3.25-3.50s peak= 5576 rms=1857.2 nz=21990/22050
  3.50-3.75s peak= 2422 rms= 757.6 nz=21366/22050
  3.75-4.00s peak= 1337 rms= 333.0 nz=18674/22050
  4.00-4.25s peak=  382 rms=  40.4 nz=2190/22050
  4.25-4.50s peak=    0 rms=   0.0 nz=0/22050
  4.50-4.51s peak=    0 rms=   0.0 nz=0/1182
  ```

---

### 2.2 四次启动与游戏着色器缓存原文（`/tmp/fluxui.log`）

#### (1) 升级后首启（旧版 PNG `gba_1798283781` 向后兼容，沿用旧 `game_shader_v1.bin`）
```text
FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
FluxUI boot_anim: id=gba_1798283781 target=30fps frames=102/135 dropped=33 elapsed=6056ms actual_fps=16.8 fmt=png skipped=false
FluxUI boot_timing: uptime_start=1270ms uptime_ui=9230ms total=7962ms (pre_ui=13ms fb0=27ms sdl=1412ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=6320ms crossfade=183ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1017ms (dlopen=783ms sdl_init=124ms win_ctx=96ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=394ms first_render=41ms (theme=cover-gallery mode=decl bg=27ms topbar=0ms list=1ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=2ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```

#### (2) 冷启动 #1（清空 `/mnt/sdcard/.fluxui/shader-cache/*.bin`，60 FPS `FXBA0001` + 全部 `cache=miss`）
```text
FluxUI GPU: lazy GameShader loaded in 186ms (cache=miss)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=260/270 dropped=10 elapsed=4511ms actual_fps=57.6 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=2020ms uptime_ui=9910ms total=7894ms (pre_ui=13ms fb0=43ms sdl=1951ms canvas=78ms state=2ms assets=0ms audio=0ms sys_web=0ms first_render=5618ms crossfade=184ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1910ms (dlopen=1249ms sdl_init=133ms win_ctx=94ms gles_dlopen=0ms ui_shader=424ms(miss) ui_tex=2ms evdev=1ms gles=3) handoff_present=41ms first_render=865ms (theme=cover-gallery mode=decl bg=27ms topbar=0ms list=1ms stage=0ms cover=0ms/0 rest=453ms decl=(img=0ms icon=452ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI libretro: loaded SRAM (32768 bytes) from /mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.srm
FluxUI direct libretro load ok [gba / mgba_libretro.so] rom='/mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.gba' in 277ms (cpu=performance Some(2016)MHz, async=true)
FluxUI GPU: lazy GhostPass loaded in 21ms (cache=miss)
FluxUI GPU: lazy GlowPass compiled in 66ms
FluxUI GPU: lazy OverlayShader loaded in 36ms (cache=miss)
```

#### (3) 冷启动 #2（热缓存，60 FPS `FXBA0001` 零丢帧 + 全部 `cache=hit`）
```text
FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=270/270 dropped=0 elapsed=4505ms actual_fps=59.9 fmt=bin skipped=false
FluxUI boot_timing: uptime_start=1200ms uptime_ui=8040ms total=6847ms (pre_ui=14ms fb0=58ms sdl=1436ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=5150ms crossfade=183ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1039ms (dlopen=805ms sdl_init=127ms win_ctx=93ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=1ms gles=3) handoff_present=397ms first_render=393ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=25ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
FluxUI direct libretro load ok [gba / mgba_libretro.so] rom='/mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.gba' in 275ms (cpu=performance Some(2016)MHz, async=true)
FluxUI GPU: lazy GhostPass loaded in 1ms (cache=hit)
FluxUI GPU: lazy GlowPass compiled in 133ms
FluxUI GPU: lazy OverlayShader loaded in 2ms (cache=hit)
```
缓存目录（`/mnt/sdcard/.fluxui/shader-cache`）：
```text
-rwxr-xr-x    1 root     root         12472 Dec 26 12:08 game_shader_v1.bin
-rwxr-xr-x    1 root     root          2832 Dec 26 12:18 ghost_pass_v1.bin
-rwxr-xr-x    1 root     root          3664 Dec 26 12:18 overlay_shader_v1.bin
-rwxr-xr-x    1 root     root          3708 Dec 26 12:08 ui_shader_v1.bin
```

#### (4) 跳过静音测试（`skippable: true` 中途按 A 跳过）
```text
FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
FluxUI boot_anim: id=gba_1798286847 target=60fps frames=44/270 dropped=0 elapsed=729ms actual_fps=60.4 fmt=bin skipped=true
FluxUI boot_timing: uptime_start=1180ms uptime_ui=3850ms total=2678ms (pre_ui=14ms fb0=48ms sdl=1440ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=986ms crossfade=184ms first_present=0ms)
FluxUI boot_timing_detail: sdl_open=1025ms (dlopen=781ms sdl_init=139ms win_ctx=92ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=415ms first_render=47ms (theme=cover-gallery mode=decl bg=27ms topbar=0ms list=6ms stage=0ms cover=0ms/0 rest=4ms decl=(img=0ms icon=3ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
```
测完已恢复 `active.json`：
```json
{
  "active_id": "gba_1798286847",
  "skippable": false
}
```

---

### 2.3 `/sys/block/mmcblk0/stat` 全程对比（第 7 列 = sectors written）

| 阶段 | `/sys/block/mmcblk0/stat` 原文 | 第 7 列（sectors written） |
|---|---|---|
| **升级前基线（Run #295 槽位 B）** | `4250 98 57800 831 0 0 0 0 0 1204 831 0 0 0 0 0 0` | **`0`** |
| **升级后首启（Run #297 槽位 A，旧 PNG）** | `4251 81 57784 826 0 0 0 0 0 1204 826 0 0 0 0 0 0` | **`0`** |
| **冷启动 #1（启动后）** | `4078 81 37984 702 0 0 0 0 0 974 702 0 0 0 0 0 0` | **`0`** |
| **冷启动 #1（进退游戏后）** | `4263 99 59760 860 0 0 0 0 0 1264 860 0 0 0 0 0 0` | **`0`** |
| **冷启动 #2（启动后）** | `4230 102 57784 821 0 0 0 0 0 1194 821 0 0 0 0 0 0` | **`0`** |
| **冷启动 #2（进退游戏后）** | `4256 106 59760 837 0 0 0 0 0 1224 837 0 0 0 0 0 0` | **`0`** |
| **跳过测试 / 最终** | `4234 98 57784 825 0 0 0 0 0 1210 825 0 0 0 0 0 0` | **`0`** |

最终 `/proc/diskstats` 中 `mmcblk0`、`mmcblk0p1..p5`、`mmcblk0boot0`、`mmcblk0boot1` 全部为 **`0 writes / 0 sectors`**，**写扇区差值严格为 `0`**。

---

## 3. 观察到的次要问题与后续优化建议

1. **[体验细节] 动画结束后短暂白屏**：
   - 用户反馈 60 FPS GBA BIOS 动画播完后有一小段白屏。
   - **定位线索**：
     - `gba_1798286847` 的尾帧 `index=269` 本身是纯白 `(255,251,255)`；
     - `boot_anim`（`4505ms`）结束到 `crossfade=183ms` 之间，存在 `first_render=5150ms - 4505ms = 645ms` 的间隙（其中 `boot_timing_detail` 的 UI `first_render=393ms`，其余约 `~252ms` 与跳过测试 `986ms - 729ms - 47ms = 210ms` 一致），期间屏幕停留在纯白尾帧。
   - **建议**：在 `boot_fx.rs` 动画末尾淡出至暗色或提前将首页首帧渲染就绪后直接交叉淡入，消除停留在白帧的等待感。
2. **[小细节] 日志格式字段命名**：
   - `FluxUI boot_anim:` 当前对 `FXBA0001` 打印的是 `fmt=bin`，如需与文档对齐可改为 `fmt=fxba`。
3. **[顺手优化项] `GlowPass` 着色器缓存**：
   - 本次进游戏日志仍可见 `FluxUI GPU: lazy GlowPass compiled in 66ms` / `133ms`，可复用 `load_or_compile_cached_program` 一并落盘缓存。
