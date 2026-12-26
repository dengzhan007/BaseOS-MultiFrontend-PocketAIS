# Pocket AIS (RK3562) 实机复测交接单 — BaseOS Run #291（P0 eMMC 零写 + P1/P2 开机动画与充电帧修复）

> **角色分工**：本交接单由 `Gemini-Web` 生成，仅包含需本地 `Antigravity` 通过 `adb` / 实机执行的升级与验证任务。所有代码修改与 CI 构建均已由 `Gemini-Web` 合并并通过。

---

## 0. 安全与操作红线（强制遵守）

1. **严禁写入内部 eMMC `/dev/mmcblk0`**（仅允许读写 TF 卡 `/dev/mmcblk1` 与内存 `/tmp`）。
2. **所有变更均须留底与回滚**：测试开机动画与充电帧前，先记录原始 `charge_*.bmp` SHA256 与目录状态，测试完毕必须完整清理/还原并二次校验 SHA256。
3. **重启方式注意**：如热重启（`sync; reboot`）偶发回落到原厂 eMMC，请使用**完全断电冷启动**确保稳定从 TF 卡进入 BaseOS。
4. **Git 流程**：实测结果回填到本文件 Section 4 后，通过分支 + PR 提交到 `BaseOS-MultiFrontend-PocketAIS`；**严禁直接 push 到 `main`，严禁在用户明确确认前合并 PR**。

---

## 1. 目标构建产物与修复清单

| 项目 | 详情 |
|---|---|
| **BaseOS 完整镜像 CI** | [BaseOS `main` Run #291](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51929088331)（`completed / success`） |
| **BaseOS Commit** | `4e6fcd24249719853bf6859aeaf1947599f35abd`（[PR #81](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/81)） |
| **Artifact 名称** | `baseos-pocket-ais-update-291`（114,503,893 bytes，含 `.aisupd`） |
| **内置 FluxUI 构建** | [FluxUI `main` Run #575](https://github.com/dengzhan007/FluxUI/actions/runs/51928653150)（commit `2dd46d3a55d8778c80e06123ac62e038bfec46fc`，[PR #107](https://github.com/dengzhan007/FluxUI/pull/107)） |

### 本次待复测的 5 项修复

- **P0（BaseOS PR #81）**：`baseos-emmc-roms-hook` 的 `do_status()` 与 `baseos-wifi-load` 的 ext3/ext4 挂载改为 `ro,noload`，消除 ext4 journal replay 写入（Run #287 基线：`mmcblk0` 11 writes / 72 sectors、`mmcblk0p4` 8 writes / 72 sectors）。
- **P1（FluxUI PR #107）**：开机动画跳过后与游戏退出返回主界面前调用 `drain_pending_input()`，清除残留按键事件（Run #287 基线：连按 4 次 `A` 跳过导致连续 4 次自动启动游戏）。
- **P2a（FluxUI PR #107）**：自定义开机动画改为 Mali-G52 GLES2 硬件缩放直出（`decode_png_native_argb` + `present_game_frame`），消除 CPU 软件缩放瓶颈（Run #287 基线：38 帧耗时 `3,747 ms` / `98.6 ms/frame` / `10.1 FPS`）。
- **P2b（FluxUI PR #107）**：机内 BIOS 录制（`POST /api/bios/boot-anim/record`）新增 44.1 kHz 立体声 `audio.wav`（`manifest.has_audio: true`），冷启动 KMSDRM 播放时有声输出、按键跳过瞬间静音、结束后无缝衔接主题 BGM，且未启用自定义开机动画时零 ALSA 开销。
- **P2c（FluxUI PR #107）**：`POST /api/ops/charge-anim/reset` 恢复单帧后自动删除 `<boot_dir>/charge_bmp_stock/` 中对应备份文件（目录为空时自动删除目录），避免后续 `reset {"all":true}` 重复报告已恢复帧。

---

## 2. 实机部署与复测步骤

### 2.0 升级到 Run #291 并确认版本

1. 从 [Run #291](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51929088331) 下载 `baseos-pocket-ais-update-291`，通过 A/B `.aisupd` 升级到设备并冷启动进入新槽位。
2. 确认 `/etc/baseos-release`、活跃槽位（A/B）以及 `fluxui` 二进制时间戳/版本为 Run #291 & FluxUI `2dd46d3a`。
3. 备份当前 `<boot_dir>/charge_*.bmp` 的 SHA256 清单作为还原基线。

---

### 2.1 [P0] eMMC 严格零写验证（冷启动 + `baseos-emmc-roms-hook status`）

1. 冷启动进入 BaseOS 后，立即采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat` 中 `mmcblk0` 及所有 `mmcblk0p*` 的写入统计（第 8 列 writes completed、第 10 列 sectors written）。
2. 手动执行一次 `baseos-emmc-roms-hook status`，随后再次采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat`。
3. 如 `baseos-wifi-load` 在本次冷启动或手动只读测试中被触发，确认其日志无写入，且 `mmcblk0` / `mmcblk0p*` 仍保持严格 **`0 writes / 0 sectors`**。

**通过标准**：冷启动后与执行 `baseos-emmc-roms-hook status` 后，`mmcblk0` 及所有 `mmcblk0p*` 的写入次数与写入扇区数**全部严格为 `0`**。

---

### 2.2 [P2a + P2b] BIOS 录制含音频 + GPU 硬件缩放播放 + 冷启动基线

1. **未启用自定义开机动画的冷启动基线**：
   - 确保当前无自定义开机动画启用，执行冷启动，记录 `uptime_ui`（对比 Run #287 基线 `2880–2930 ms`），确认 `< 3.0 s` 且无多余 ALSA 初始化耗时。
2. **机内录制 GBA BIOS（`mgba_libretro.so`）**：
   - 调用 `POST /api/bios/boot-anim/record` 录制 GBA BIOS 开机动画。
   - 检查生成的动画目录：确认存在 `audio.wav`（文件大小 > 0，采样率 44.1 kHz / 立体声），且 `manifest.json` 中 `"has_audio": true`。
3. **冷启动完整播放（不跳过）**：
   - 启用该 BIOS 开机动画并冷启动。
   - 核查播放流畅度与日志中的帧率/耗时数据（对比 Run #287 的 `98.6 ms/frame` / `10.1 FPS`），确认 Mali-G52 GLES2 硬件缩放生效并接近目标 FPS。
   - 实机听感确认：BIOS 开机音效清晰可闻、无明显爆音/卡顿，动画结束后正常切入主界面并无缝播放主题 BGM。

---

### 2.3 [P1] 开机动画跳过 & 游戏退出按键防穿透

1. **开机动画连按 `A` 跳过**：
   - 启用上述自定义开机动画并冷启动。
   - 动画播放中途**快速连按 4 次 `A`**（或 `evemu-event` / 物理按键连按）。
   - 验证：
     - 动画立即中断，且 `audio.wav` **瞬间静音**（无尾音拖延）；
     - 进入主界面后**停留在菜单**，**零自动启动游戏**（无残留 `InputAction::Confirm` 穿透）；
     - 主题 BGM 正常恢复。
2. **游戏退出防穿透**：
   - 正常启动一款游戏，退出返回主界面过程中连按或按住 `A` 键，确认返回主界面后**不会立即二次重进游戏**。

---

### 2.4 [P2c] `charge_anim` 还原备份目录清理

1. 记录 `<boot_dir>/charge_*.bmp` 原始 SHA256。
2. 通过 Web API 上传 1 张测试充电帧（例如 `charge_0.bmp`），确认 `<boot_dir>/charge_bmp_stock/` 已生成原厂备份。
3. 调用 `POST /api/ops/charge-anim/reset` 仅还原该单帧：
   - 确认返回 HTTP `200` 且 `charge_0.bmp` SHA256 与原厂一致；
   - 确认 `<boot_dir>/charge_bmp_stock/` 中对应备份文件已删除，且目录为空时已被移除。
4. 紧接着调用 `POST /api/ops/charge-anim/reset`（body `{"all": true}`）：
   - 确认返回 HTTP `400` 及提示 `"当前所有充电帧均为出厂默认，无需恢复"`，不再重复报告已恢复帧。

---

### 2.5 清理与收尾还原

1. 删除测试用自定义开机动画并关闭启用状态。
2. 再次核对全部 `<boot_dir>/charge_*.bmp` SHA256 与升级前基线 100% 一致。
3. 再次确认 `/proc/diskstats` 中 `mmcblk0` / `mmcblk0p*` 仍为 `0 writes / 0 sectors`。

---

## 3. 交付要求

1. 将实测结果按下方 Section 4 模板如实回填（保留关键命令输出、日志片段、FPS/耗时数据、HTTP 状态码与 SHA256 核对结论）。
2. 在新分支提交本文件更新并开启 PR 到 `dengzhan007/BaseOS-MultiFrontend-PocketAIS` 的 `main` 分支（**不要合并 PR**）。

---

## 4. 实测结果回填区（由 `Antigravity` 填写）

- **测试日期 / 设备 / 槽位**：`2026-12-26` / `pocket-ais-baseos`（AISLPC Pocket AIS，RK3562） / 由槽位 `B`（LBA `819200`）经 `.aisupd` A/B 升级至槽位 **`A`**（`active LBA 294912, inactive LBA 819200, 524288 sectors`，`trial: none (committed)`）
- **镜像版本确认**（`/etc/baseos-release`、`fluxui` commit/时间戳）：
  - `BASEOS_VERSION=0.1.0-rk3562-alpha`
  - `BASEOS_BUILD=4e6fcd24249719853bf6859aeaf1947599f35abd`
  - `/opt/fluxui/bin/fluxui`：`10,723,056` → **`10,788,592` bytes**（`Jan 1 1970`，squashfs 只读挂载）

| 编号 | 验证项 | 结果（PASS / FAIL） | 关键实测数据 / 日志摘录 |
|---|---|---|---|
| **P0** | eMMC 严格零写（冷启动 + `baseos-emmc-roms-hook status`） | **PASS** | 升级后首启及执行 `baseos-emmc-roms-hook status`（返回 `installed`）后，`/proc/diskstats` 与 `/sys/block/mmcblk0/stat` 中 `mmcblk0`（reads `4227→4265`）、`mmcblk0p1..p5`、`mmcblk0boot0/1` **全部严格为 `0 writes / 0 sectors`**（对比 Run #287：`mmcblk0` 11 writes / 72 sectors、`mmcblk0p4` 8 writes / 72 sectors）。已核查 `/usr/sbin/baseos-emmc-roms-hook:202` 与 `/usr/sbin/baseos-wifi-load:124` 均使用 `-o ro,noload`（当前设备 `/data/wifi-disabled` 存在，`/run/wifi-status` 为 `disabled`，未擅自开启 Wi-Fi）。 |
| **P1** | 开机动画连按 4×`A` 跳过 + 游戏退出防穿透 | **FAIL** | 单按 1 次 `A` 可跳过动画且不启动游戏、BGM 正常；但**连按 4 次 `A` 跳过**时仍穿透自动启动 `sfiii3.zip`（日志：`first_render=855ms` − `40ms` = `815ms` 提前退出动画，紧接 `FluxUI direct libretro load ok [fbneo / fbneo_libretro.so] rom='/mnt/sdcard/Roms/FBNEO/sfiii3.zip' in 5127ms`）。**退出游戏时按住/连按 `A`** 亦穿透立刻二次重进 `sfiii3.zip`（`auto-saved resume.state on exit` 后紧接 `direct libretro load ok ... sfiii3.zip in 2405ms`）。 |
| **P2a** | 开机动画 GPU 硬件缩放帧率/耗时 | **PASS**（附流畅度备注） | 70 帧 / 20 FPS（目标 `3500 ms`）GBA BIOS 原生 `240×160` PNG 实测：<br>• 第 1 次（`bgm_enabled=false`）：`boot_timing.first_render=3807ms` − `detail.first_render=40ms` = **`3767 ms`**（含 `lazy GameShader compiled in 225ms` 为 **`53.8 ms/frame` / `18.6 FPS`**；扣除现编 `225ms` 为 `3542ms` / **`50.6 ms/frame` / `19.8 FPS`**）。<br>• 第 2 次（`bgm_enabled=true`）：`3812ms` − `41ms` = **`3771 ms`**（含 `lazy GameShader compiled in 231ms` 为 **`53.9 ms/frame` / `18.6 FPS`**；扣除现编 `231ms` 为 `3540ms` / **`50.6 ms/frame` / `19.8 FPS`**）。<br>对比 Run #287（`98.6 ms/frame` / `10.1 FPS`）提升近 **2×**，贴合目标 20 FPS；但实机观感仍“卡”（见下方遗留问题）。 |
| **P2b** | BIOS 录制 `audio.wav` + 冷启动有声 + 跳过静音 + 主题 BGM + 禁用基线 `uptime_ui` | **部分 PASS**（收尾音被截断） | • **禁用基线（最终正常重启）**：`uptime_start=1200ms uptime_ui=2950ms total=1759ms (pre_ui=14ms fb0=52ms sdl=1460ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=42ms crossfade=184ms first_present=0ms)`（`ALSA: closed`，`Startup: 1.09 s before Linux, 0.89 s Linux to menu, 1.98 s total`；首次 trial boot 为 `uptime_ui=2980ms`）。<br>• **BIOS 录制**：`POST /api/bios/boot-anim/record`（`gba_bios.bin` / `mgba_libretro.so`, `duration_secs=3.5`, `fps=20`）返回 HTTP `200`，生成 `/mnt/sdcard/.fluxui/boot_anim/gba_1798279965/`，`manifest.json` 含 `"has_audio": true`（70 帧，20 FPS，240×160，3500 ms）；`audio.wav` 为 `613,036` bytes、`RIFF/WAVE fmt=1 ch=2 sr=44100 bits=16 byteRate=176400 dataSz=612992 dur=3.475s peak=19200 rms=2896.3 nonzero=232675/306496`。<br>• **有声播放与主题 BGM**：BIOS 音效清晰正常、无爆音。因原机无 BGM 文件且 `bgm_enabled=false`，已将用户提供的 `4,324,046` bytes MP3 放入 `/mnt/sdcard/Bgm/default.mp3` 并临时开启 `bgm_enabled=true, bgm_volume=75` 实测；ALSA 保持 `state: RUNNING`（`44100 Hz / 2ch / S16_LE`），用户确认**正常播放与单按 `A` 跳过后主题 BGM 均正常响起并衔接**。<br>• **收尾截断问题**：用户反馈“收尾没放完就进系统了”（详见下方遗留问题）。 |
| **P2c** | `charge-anim/reset` 备份清理 + 二次 `reset {"all":true}` 返回 HTTP 400 | **PASS** | 实际帧位于 `/dev/mmcblk1p1`，命名为 `battery_0.bmp`..`battery_5.bmp` + `battery_fail.bmp`（7 帧 `420×280`，352,854 bytes；另含 `logo.bmp`）。<br>1. 上传测试 `battery_0.bmp`（`X-Fit-Mode: contain`）→ HTTP `200`，`battery_0.bmp` SHA256 变为 `5ec7e4ae...`，生成 `charge_bmp_stock/battery_0.bmp`（原 SHA256 `3feef1f3...`）；<br>2. 单帧 `POST /api/ops/charge-anim/reset {"name":"battery_0.bmp"}` → HTTP `200`，`restored: ["battery_0.bmp"]`，`battery_0.bmp` SHA256 精确还原为 `3feef1f3...`，`charge_bmp_stock/` 目录已自动移除（`No such file or directory`）；<br>3. 紧接着 `POST /api/ops/charge-anim/reset {"all":true}` → HTTP **`400`**，`{"error":"当前所有充电帧均为出厂默认，无需恢复","ok":false}`。 |
| **收尾** | 充电帧 SHA256 还原 + 最终 eMMC 零写复核 | **PASS** | 已 `DELETE /api/bios/boot-anim?id=gba_1798279965`（HTTP `200`）并移除 `/mnt/sdcard/.fluxui/boot_anim`；原 `user.toml` 已按字节还原（`bgm_enabled=false`, `bgm_volume=0`，3,449 bytes）；用户测试用 `/mnt/sdcard/Bgm/default.mp3` 保留在 TF 卡（`bgm_enabled=false` 时不生效）。最终重启后复核 `mmcblk0` / `mmcblk0p1..p5` / `boot0` / `boot1` 仍为 **`0 writes / 0 sectors`**，全部 8 个 `*.bmp` SHA256 与升级前基线 100% 一致且无 `charge_bmp_stock/`。 |

#### 升级前/收尾后 `/dev/mmcblk1p1` `*.bmp` SHA256 核对（100% 一致）

| 文件名 | 升级前 / 收尾后 SHA256 |
|---|---|
| `battery_0.bmp` | `3feef1f36a6effaa5e6bdda79ac37f4c70d9499ddeef671006fbd4639063eef3` |
| `battery_1.bmp` | `3da2696df3b0da5e9cc4966504963b5c6dec2b576a7451ef3139d2cbb452849a` |
| `battery_2.bmp` | `bf210e6ac656ce38c7ab68fd57e8c7639a58e8371b071552415d91b648e98cd4` |
| `battery_3.bmp` | `be7d6ba8fb02823b76fd3e8f0c085694e3588cf59074432b25fa13f6eb0d1972` |
| `battery_4.bmp` | `0045555719f32d069a2baa3579ffd7f84c12461f84b5859dd2698de927d7266b` |
| `battery_5.bmp` | `31b87da6fb2bbad2d8888b3e362c946e234a732ca1dd8c02357f46e3b129945b` |
| `battery_fail.bmp` | `71527ab3dc28697c4848b5731f53c7d9ddaa388279ff052ed94283ec1a983412` |
| `logo.bmp` | `1f6532bbedd7760fcf9ce4149f9a799b440f558951f397afac724945d1825c9b` |

### 异常 / 遗留问题（待 `FluxUI` 下一轮修复）

1. **[P1 FAIL] 按键防穿透仍存在时间窗口**：
   - `boot_fx.rs:277` 在 `render_frame`（`40ms`）+ `play_boot_handoff_crossfade`（`183ms`）+ `AudioEngine`/`WebServer` 初始化（~`20ms`）**之前**就调用了 `sdl.drain_inputs(axis_state, 400)`，留下约 `245ms` 的未清队列窗口；且 `sdl2/mod.rs:1034-1048` 在连按间隙看到 `is_a_held() == false` 会立即返回。后续连按的 `A` 留在内核 `evdev` 队列中，进入主循环首帧即触发 `InputAction::Confirm` 启动 `sfiii3.zip`。
   - 游戏退出（`ui/mod.rs:4351,4565`）同样仅在 `A` 持续按住 ≤`400ms` 时等待释放，超过 `400ms` 或持续连按仍会穿透二次重进游戏。
   - **修复建议**：将 `drain_inputs` 移到 `crossfade` + `sync_theme_bgm` + `WebServer` 启动之后、主循环开始前；并在主循环侧增加 `confirm_guard_until` 冷却窗口（如 `500ms`）与“必须先观察到 `A` 释放后的新按下沿”门控。
2. **[P2b 尾音截断] 正常播完时未排空音频缓冲区**：
   - 实测 `audio.wav` 能量分布：`2.50–2.75s` 静音，`2.75–3.00s` `peak=10102/rms=2654.4`（GBA “叮！”尾音），`3.00–3.25s` `peak=9421/rms=3522.4`，`3.25–3.48s` 仍有 `peak=5576/rms=1922.0`（录制时长 `3.5s` 偏短，建议 GBA 默认时长增至 `4.2–4.5s`）。
   - 同时 `boot_fx.rs:269-273` 在非跳过正常播完（`skipped == false`）后立即调用 `engine.end_game_stream()`，其内部直接 `guard.clear_pcm()` 丢弃了混音器/ALSA 缓冲区中尚未播放出的尾音。
   - **修复建议**：仅 `skipped == true` 时立即 `end_game_stream()` 静音；正常播完时先等待混音器/ALSA 环形缓冲区排空后再切入主题 BGM。
3. **[P2a 观感卡顿] 首帧 `GameShader` 未走磁盘缓存 + 默认 20 FPS**：
   - 两次冷启动均出现 `FluxUI GPU: lazy GameShader compiled in 225ms / 231ms`（首帧卡顿约 `0.23s`），且默认 `20 FPS`（50 ms/帧）在 60 Hz 屏上本身偏顿挫。建议缓存 `GameShader` 二进制并评估提高默认录制帧率至 `30 FPS`（或支持可选）。
4. **[UX 反馈] 开机动画默认不希望被随意跳过**：
   - 用户反馈“动画我不想被跳过”，建议在配置中增加 `boot_anim_skippable` 开关（或改为仅特定组合键/长按跳过，而非任意单键）。
5. **[备注] 测试范围说明**：
   - 本次设备 `/data/wifi-disabled` 存在（Wi-Fi 处于关闭状态），因此 `baseos-wifi-load` 的 `ro,noload` 通过检查 `/usr/sbin/baseos-wifi-load:124` 源码确认，未改动设备 Wi-Fi 开关。
   - 交接单文中提到的 `charge_*.bmp` 在 `/dev/mmcblk1p1` 上的实际文件名为 `battery_0.bmp`..`battery_5.bmp` 与 `battery_fail.bmp`。
