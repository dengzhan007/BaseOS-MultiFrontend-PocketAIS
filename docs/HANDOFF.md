# Pocket AIS (RK3562) 实机验证结果 — BaseOS Run #295（FluxUI Round-2 修复）

> **角色分工**：本交接单记录 `Antigravity` 在 Pocket AIS (RK3562) 真机上对 BaseOS **Run #295**（含 FluxUI `main@5f4d3e72` / PR #108）执行的 5 项实机验证结论与原始日志，供 `Gemini-Web` 审阅与规划下一轮修复。

---

## 0. 安全与环境信息

| 项目 | 详情 |
|---|---|
| **测试日期** | `2026-12-26` |
| **设备** | `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562） |
| **BaseOS CI Run** | [BaseOS `main` Run #295](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51938902967)（`completed / success`） |
| **BaseOS Build** | `6ee6983632c4fa53163139a3019cd69a29ba8c8d` |
| **OTA 产物** | `baseos-pocket-ais-update-295` / `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`114,923,520` bytes） |
| **内置 FluxUI** | `main@5f4d3e729830e9ef3a55aa8c69f4b63ae05e827c`（[PR #108](https://github.com/dengzhan007/FluxUI/pull/108)） |
| **槽位变化** | 槽位 `A`（LBA `294912`）经 `.aisupd` A/B 升级至槽位 **`B`**（`active LBA 819200, inactive LBA 294912, 524288 sectors`，`trial: none (committed)`） |
| **eMMC 安全红线** | 全程仅操作 TF 卡 `/dev/mmcblk1`，**零写入 `/dev/mmcblk0`**；未在本地编译 FluxUI/BaseOS |

---

## 1. 实测总表（5 项）

| 编号 | 测试项 | 结果（PASS / FAIL） | 关键实测结论 |
|---|---|---|---|
| **测试 1** | **P1 — 按键穿透防护（Input-drain + ConfirmGuard）** | **PASS** | 冷启动播放动画及交叉淡入期间连按/按住 A 键：**未触发误启动游戏**；进入 UI 松开 A 并等待 > 500 ms 后按 A 正常启动 `sfiii3.zip`；退出游戏时按住/连按 A 键：**未二次误重进游戏**。 |
| **测试 2** | **P2a — `GameShader` 磁盘缓存 & 30 FPS 录制默认值** | **PASS（附帧率备注）** | • `GameShader` 缓存：**`226ms (cache=miss)` → `3ms / 3ms / 2ms (cache=hit)`**（提速 **75×–113×**，远优于 `< 30 ms` 目标），`/mnt/sdcard/.fluxui/shader-cache/game_shader_v1.bin` 已落盘（`12,472` bytes）。<br>• Web UI 默认值：`30 FPS / 4.5s` 已确认生效；实录 `gba_1798283781`（`135` 帧 / `4500 ms` / `30 FPS` / `240×160`）。<br>• 观感接近 30 FPS，但实测 `first_render` 在热缓存下为 **`6075–6098 ms`**（扣除 `40ms` UI、`3ms` shader、`140ms` tail 后约 `5892–5915 ms`，即 **`43.6–43.8 ms/frame` ≈ `22.9 FPS`**，未能跑满 30 FPS）。 |
| **测试 3** | **P2b — 开机动画尾音完整播放（Audio Tail Drain & 4.5s / 240f）** | **部分 PASS / 声音固定卡顿（需修复）** | • `audio.wav` 录制本身完全干净（`44100 Hz / 2ch / 16-bit / 4.496s`，`4.25–4.50s` 自然衰减至 `peak=0 / rms=0.0`）。<br>• 跳过时音频立即停止无残留（**PASS**）。<br>• 自然播完时用户反馈**“声音有点卡顿，尤其收尾的时候，每次都是固定的卡顿”**（根因：视频帧耗时 `~5.9s` 慢于音频 `4.5s`，而 `boot_fx.rs` 按视频帧进度喂 PCM 导致持续 ALSA underrun，详见 Section 3）。 |
| **测试 4** | **UX — 开机动画默认不可跳过 + Web UI 开关** | **PASS** | • 默认 `GET /api/bios/boot-anim` 返回 `"skippable": false`，冷启动按键**无法跳过**且不穿透。<br>• `POST /api/bios/boot-anim/config` 切换 `true`/`false` 均与 `active.json` 双向持久化一致；`skippable: true` 重启后按 A **立刻跳过且音频即停**，测完已恢复为 `"skippable": false`。 |
| **测试 5** | **P0 回归 — 零写入 eMMC 检查** | **PASS** | 升级前后及全部 4 次重启与游戏启动/退出后，`/sys/block/mmcblk0/stat` 第 7 列（sectors written）与 `/proc/diskstats` 中 `mmcblk0` / `mmcblk0p1..p5` / `boot0/1` 写扇区差值**严格为 `0`**。 |

---

## 2. 关键日志与原始输出摘录

### 2.1 `GameShader` 缓存与 `boot_timing` 原文（`/tmp/fluxui.log`）

> 注：`boot_fx.rs` 当前不单独打印 `boot_fx:` 日志行，开机动画播放总耗时包含在 `FluxUI boot_timing:` 的 `first_render` 字段中。

1. **升级后首次冷启动（无自定义动画，`game_shader_v1.bin` 未触发）**：
   ```text
   FluxUI boot_timing: uptime_start=4240ms uptime_ui=9030ms total=4805ms (pre_ui=17ms fb0=46ms sdl=4510ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=43ms crossfade=184ms first_present=0ms)
   FluxUI boot_timing_detail: sdl_open=1047ms (dlopen=795ms sdl_init=141ms win_ctx=95ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=2ms gles=3) handoff_present=3463ms first_render=43ms (theme=cover-gallery mode=decl bg=29ms topbar=1ms list=1ms stage=0ms cover=0ms/0 rest=3ms decl=(img=0ms icon=2ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
   ```

2. **启用 `gba_1798283781` 后第 1 次重启（`cache=miss`，生成缓存）**：
   ```text
   FluxUI GPU: lazy GameShader loaded in 226ms (cache=miss)
   FluxUI boot_timing: uptime_start=1220ms uptime_ui=10510ms total=9296ms (pre_ui=15ms fb0=51ms sdl=1439ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=7601ms crossfade=184ms first_present=0ms)
   FluxUI boot_timing_detail: sdl_open=1031ms (dlopen=789ms sdl_init=132ms win_ctx=97ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=1ms gles=3) handoff_present=406ms first_render=40ms (theme=cover-gallery mode=decl bg=27ms topbar=0ms list=1ms stage=0ms cover=0ms/0 rest=3ms decl=(img=0ms icon=2ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
   ```
   缓存文件确认：
   ```text
   -rwxr-xr-x    1 root     root         12472 Dec 26 11:16 game_shader_v1.bin
   -rwxr-xr-x    1 root     root          3708 Dec 25 07:40 ui_shader_v1.bin
   ```

3. **第 2 次重启（`cache=hit`）**：
   ```text
   FluxUI GPU: lazy GameShader loaded in 3ms (cache=hit)
   FluxUI boot_timing: uptime_start=1210ms uptime_ui=8980ms total=7780ms (pre_ui=14ms fb0=46ms sdl=1455ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=6075ms crossfade=184ms first_present=0ms)
   FluxUI boot_timing_detail: sdl_open=1063ms (dlopen=811ms sdl_init=144ms win_ctx=95ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=2ms gles=3) handoff_present=392ms first_render=40ms (theme=cover-gallery mode=decl bg=27ms topbar=0ms list=1ms stage=0ms cover=0ms/0 rest=3ms decl=(img=0ms icon=2ms text=0ms keys=0ms rect=1ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
   ```

4. **Phase A 手动实测（`skippable: false` + 进/退 `sfiii3.zip`）**：
   ```text
   FluxUI GPU: lazy GameShader loaded in 3ms (cache=hit)
   FluxUI boot_timing: uptime_start=1220ms uptime_ui=8980ms total=7765ms (pre_ui=12ms fb0=27ms sdl=1437ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=6098ms crossfade=185ms first_present=0ms)
   FluxUI direct libretro load ok [fbneo / fbneo_libretro.so] rom='/mnt/sdcard/Roms/FBNEO/sfiii3.zip' in 3567ms (cpu=performance Some(2016)MHz, async=true)
   FluxUI GPU: lazy GhostPass compiled in 66ms
   FluxUI GPU: lazy OverlayShader compiled in 56ms
   FluxUI libretro: auto-saved resume.state on exit (10295404 bytes) -> /mnt/sdcard/Saves/fbneo/sfiii3.resume.state
   FluxUI direct libretro load ok [fbneo / fbneo_libretro.so] rom='/mnt/sdcard/Roms/FBNEO/sfiii3.zip' in 2484ms (cpu=performance Some(2016)MHz, async=true)
   FluxUI libretro: auto-saved resume.state on exit (10295404 bytes) -> /mnt/sdcard/Saves/fbneo/sfiii3.resume.state
   ```

5. **Phase B 手动实测（`skippable: true` 中途按 A 跳过）**：
   ```text
   FluxUI GPU: lazy GameShader loaded in 2ms (cache=hit)
   FluxUI boot_timing: uptime_start=1220ms uptime_ui=3930ms total=2719ms (pre_ui=15ms fb0=52ms sdl=1474ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=990ms crossfade=183ms first_present=0ms)
   ```

---

### 2.2 录制产物与 `audio.wav` 波形分析

- **`manifest.json`**（`/mnt/sdcard/.fluxui/boot_anim/gba_1798283781/manifest.json`，目录总大小 `1.8M`）：
  ```json
  {
    "id": "gba_1798283781",
    "name": "GBA Round2 Verify",
    "platform_id": "gba",
    "fps": 30,
    "width": 240,
    "height": 160,
    "frame_count": 135,
    "duration_ms": 4500,
    "source": "libretro_bios",
    "created_unix": 1798283781,
    "has_audio": true
  }
  ```
- **`audio.wav`**：`793,192` bytes（`ch=2, bits=16, sr=44100, dataSz=793148, dur=4.496s`）：
  ```text
  0.00-0.25s peak=0     rms=0.0     nz=0/22050
  0.25-0.50s peak=12073 rms=2619.7  nz=7701/22050
  0.50-0.75s peak=19200 rms=5119.6  nz=22000/22050
  2.25-2.50s peak=767   rms=281.3   nz=16658/22050
  2.50-2.75s peak=0     rms=0.0     nz=0/22050
  2.75-3.00s peak=10102 rms=2654.4  nz=12593/22050  # GBA "ding" 起音
  3.00-3.25s peak=9421  rms=3522.4  nz=22029/22050
  3.25-3.50s peak=5576  rms=1857.2  nz=21990/22050
  3.50-3.75s peak=2422  rms=757.6   nz=21366/22050
  3.75-4.00s peak=1337  rms=333.0   nz=18674/22050
  4.00-4.25s peak=382   rms=40.4    nz=2190/22050
  4.25-4.50s peak=0     rms=0.0     nz=0/21724      # 已完全静音
  ```

---

### 2.3 Web UI 默认值与 `/api/bios/boot-anim` 返回 JSON

- Web UI HTML 默认值核验（`http://127.0.0.1:8080/`）：
  - `#bios-rec-dur`: `value="4.5"`
  - `#bios-rec-fps`: `<option value="30" selected>30 FPS</option>`
  - `#boot-anim-import-dur`: `value="4.5"`
  - `#boot-anim-import-fps`: `value="30"`
  - `#boot-anim-skippable`: 存在并绑定 `POST /api/bios/boot-anim/config`
- 升级后初始 `GET /api/bios/boot-anim`（节选，末尾确认 `"skippable":false`）：
  ```json
  {"active_id":null,"available":true,"boot_anim_dir":"/mnt/sdcard/.fluxui/boot_anim","clips":[],"recordable_platforms":[...],"skippable":false}
  ```
- 最终恢复后 `GET /api/bios/boot-anim` 与 `active.json`：
  ```json
  {
    "active_id": "gba_1798283781",
    "skippable": false
  }
  ```
  `POST /api/bios/boot-anim/config` 往返测试：
  - `{"skippable":true}` → `ok=True`, `status.skippable=True`, `active.json` 为 `"skippable": true`
  - `{"skippable":false}` → `ok=True`, `status.skippable=False`, `active.json` 为 `"skippable": false`

---

### 2.4 `/sys/block/mmcblk0/stat` 前后对比（第 7 列 = sectors written）

| 阶段 | `/sys/block/mmcblk0/stat` 原文 | 第 7 列（sectors written） |
|---|---|---|
| **升级前基线（Run #291 槽位 A）** | `4236 96 57784 830 0 0 0 0 0 1190 830 0 0 0 0 0 0` | **`0`** |
| **升级后首启（Run #295 槽位 B）** | `4217 115 57784 817 0 0 0 0 0 1200 817 0 0 0 0 0 0` | **`0`** |
| **第 1 次重启（`cache=miss`）** | `3811 70 8504 481 0 0 0 0 0 624 481 0 0 0 0 0 0` | **`0`** |
| **第 2 次重启（`cache=hit`）** | `4233 99 57784 830 0 0 0 0 0 1207 830 0 0 0 0 0 0` | **`0`** |
| **Phase A（手动测试 + 进/退游戏）** | `4225 118 58144 826 0 0 0 0 0 1220 826 0 0 0 0 0 0` | **`0`** |
| **Phase B（跳过测试 / 最终）** | `4239 93 57784 823 0 0 0 0 0 1197 823 0 0 0 0 0 0` | **`0`** |

最终 `/proc/diskstats` 中 `mmcblk0`、`mmcblk0p1..p5`、`mmcblk0boot0`、`mmcblk0boot1` 全部为 **`0 writes / 0 sectors`**，**写扇区差值严格为 `0`**。

---

## 3. 根因分析与下一轮优化建议（待 `FluxUI` 处理）

1. **[P1 声音卡顿根因] `boot_fx.rs` 按视频帧喂 PCM，慢帧率导致持续 ALSA underrun**：
   - `audio.wav` 波形已证实**录制无问题**（`4.496s` 完整覆盖 "ding" 并衰减到 `peak=0`）。
   - 但 `play_custom_boot_animation` 在每帧结束时将 PCM 喂入上限锁死为 `target_pcm_end = ((idx + 1) * total_stereo_frames / frame_count) * 2`；而热缓存下 `135` 帧实际耗时 **`~5.9s`**（`43.7 ms/frame` ≈ `22.9 FPS`），冷缓存下 `~7.2s`（`53.3 ms/frame` ≈ `18.8 FPS`），视频比 `4.5s` 音频慢了 **31%**，导致 ALSA 缓冲在帧间及收尾阶段反复饿空（固定节奏卡顿）。
   - **修复建议**：将音频推送与视频帧索引解耦——由独立时钟（`elapsed_us`）持续向 `AudioEngine` 喂 PCM（或一次性/后台线程流式喂入保持缓冲水位充足），同时视频侧按真实时钟追帧/跳帧（drop frame if behind），保证音画不拖慢、声音零 underrun。
2. **[P2 帧率瓶颈 / 60 FPS 诉求] 同步解码 + vsync + sleep 边界**：
   - 目前代码硬上限为 `manifest.fps.clamp(5, 30)` 与 `MAX_BOOT_ANIM_FRAMES = 240`；且每帧同步执行 `std::fs::read` + `decode_png_native_argb` + `present_game_frame`（60 Hz vsync）+ `sleep(remain_us.min(16_000))`，极易跨过 2 个 vsync（`33.3ms`）滑落到 3 个 vsync（`50ms`）。
   - **优化方向**：预读/后台线程解码下一帧 PNG（双缓冲 pipeline）并改用绝对截止时间 `next_frame_deadline` 消除累积抖动；如需支持 60 FPS，还需放宽 `fps` 上限与帧数上限并评估轻量帧格式（如原始 RGB565/LZ4 或 MJPEG/预解码）以避免 CPU PNG 解码与内存峰值。
3. **[顺手优化项] `GhostPass` / `OverlayShader` 磁盘缓存**：
   - 进游戏日志可见 `lazy GhostPass compiled in 66ms` 与 `lazy OverlayShader compiled in 56ms`，可复用 PR #108 新增的 `load_or_compile_cached_program` 一并落盘缓存。
