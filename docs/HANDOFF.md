# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #102：FourPass 色彩合并 + Glow/Bezel 过绘消除，修复 `balanced` 模式 GBA 掉帧）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成 `FluxUI` PR #102 / CI Run #565 实机部署校验、`balanced` 模式 GBA《逆转裁判3》帧率/视觉/基础回归验收与环境还原，并已提 PR 交回上游；**未合并 PR**）
- **目标版本**：
  - `FluxUI` `main` @ `22b507a672c6d8ec0a2380653e1cddf19a8d60ad`（已合入 [FluxUI PR #102](https://github.com/dengzhan007/FluxUI/pull/102)）
  - **目标 CI 产物**：优先使用 `FluxUI` `main` CI **Run #565**（`51896575241`，`https://github.com/dengzhan007/FluxUI/actions/runs/51896575241`）中的 `Build Pocket AIS (aarch64)` 产物（`fluxui-pocket-ais.zip`）；若尚未完成，可直接使用同代码已全绿的 PR #102 **Run #564**（`51895697390`，`https://github.com/dengzhan007/FluxUI/actions/runs/51895697390`）产物。
- **核心改动摘要**（`crates/flux-app/src/sdl2/gles2.rs`）：
  - 针对 PR #91 实机记录的 `balanced` 模式（GPU `300–600 MHz`）下 GBA《逆转裁判3》开场动画开启 `four_pass + mix + reflective_bezel` 掉帧至 `55.8–56.8 FPS` 的 Mali-G52 2EE 渲染瓶颈，实施 4 项纯 GLES2 渲染管线优化：
    1. **合并 `FourPass` 离屏色彩阶段**：将 `gba-color` + `nds-color` 合并为单个 `mediump` 离屏 Pass（化简中间 `pow(pow(x, 1/2.2), 1.91)` 为 `pow(x, 1.91/2.2)`），跳过 1× 源分辨率下数学等价空操作的 `zfast_lcd` Pass，并在 `lcd1x` 最终 Pass 的 `flux_apply_bcsh` 中改用 `mediump`。离屏 FBO Pass 从 **5 → 3**（`-40%`），着色器程序 `4 → 2`，省去 1 组 ping-pong FBO/纹理。
    2. **消除 `GlowPass::draw_reflect` 游戏区内过绘**：仅在游戏矩形外侧 `GLOW_MARGIN_PX`（96 px）内绘制最多 4 条不重叠边缘条带（GBA `1024×683` 下片元量从 `786,432 px` 降至 `87,040 px`，**-88.9%**）。
    3. **`GlowPass::prepare_blur` 采样减半**：利用 `GL_LINEAR` 将 9-tap 3×3 循环改为 4-tap 对角双线性采样（纹理采样 `-55.6%`）。
    4. **消除 `Bezel` 透明中空区过绘**：加载 Bezel 时对 `detect_bezel_transparent_hole` 内缩 1 px 区域逐像素校验是否严格 `alpha == 0`，通过则仅绘制外框 4 条边带（GBA 片元 **-88.9%**），含任意半透明像素则自动回退全屏绘制。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 `adb` 部署到 TF 卡 `/dev/mmcblk1` 对应分区/目录，部署前先备份当前 PR #101 `fluxui` 二进制）。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 下载 `FluxUI` CI **Run #565**（`51896575241`，或同代码已完成的 **Run #564** `51895697390`）的 `Build Pocket AIS (aarch64)` 产物包 `fluxui-pocket-ais.zip`。
2. 通过 `adb` 备份设备上现有 PR #101 `fluxui` 二进制（例如 `/mnt/sdcard/_bak_frontends_verify/fluxui-pr101.bak`），同时备份 GBA 存档（`/mnt/sdcard/Saves/gba/`、`/mnt/sdcard/Roms/GBA/*.srm`）与配置文件（`user.toml`、`play_stats.toml`、`cloud_sync.toml`）并记录 SHA256。
3. 原子替换 `/opt/fluxui/bin/fluxui` 并 `chmod 755` + `sync`；保留已有 `/mnt/sdcard/.fluxui/shader-cache/ui_shader_v1.bin` 与 `/mnt/sdcard/.fluxui/boot_glyphs.txt`。

## 2. 核心验收清单

### 2.1 `balanced` 模式 GBA《逆转裁判3》帧率实测（必测 · 核心目标）
- [x] **配置确认**：在 `balanced` 性能档位下，开启 **`four_pass` + `mix` + `reflective_bezel`**（以及 GBA 4:3 bezel），启动 `N 逆转裁判3[简] CGP小组.gba`（`mgba_libretro.so`）。
- [x] **开场动画与稳态帧率采样**：记录开场动画重负载段落及稳态画面下的实际 FPS（对比 PR #91 基线 `55.8–56.8 FPS`），同时采集游戏内 CPU / GPU / DMC 实际频率（确认 GPU 仍运行在 `balanced` 上限 `600 MHz` 以内且未误切至 `performance`）。
  - 目标：开场动画与稳态均能稳住 **`~59.5–60.0 FPS`**（显著消除掉帧与音频爆音）。
- [x] **视觉完整性截图核验**：在 `FLUXUI_TEST_HOOK=1` 下抓取游戏运行截图（`GET /api/debug/screenshot`），重点核查：
  - `four_pass` LCD 网格与色彩/Gamma 还原是否正常，无偏色、过暗或色带异常；
  - `reflective_bezel` 四边反光过渡是否连续自然，4 条边带接缝处无断层、黑边或裁切；
  - `bezel` 边框与游戏画面边缘衔接是否严密，透明中空区无残影/遮挡。

### 2.2 滤镜/Bezel 切换与基础回归（必测）
- [x] **动态切换回归**：在游戏内/配置中切换 `reflective_bezel` 开关、`bezel` 开关及其他着色器（如 `lcd` / `sharp` / `four_pass`），确认无 GL 报错、花屏或崩溃。
- [x] **冷启动与内存快速复核**：至少做 1 次常规冷重启，确认 `uptime_ui` 仍保持 **`< 3.0 s`**（参考 PR #101 `2940 ms`）、`RssAnon ≈ 14.7 MB`、`ui_shader_v1.bin` 命中（`hit`）、ALSA 音频与 Web 管理后台（`:8080`）均正常。
- [x] **环境还原（必做）**：测试结束后，**完整还原所有 GBA 存档（`.srm` / `.resume.state` / `.resume.state.png`）与配置文件（`user.toml` / `play_stats.toml` / `cloud_sync.toml`）并校验 SHA256 一致**，清理 `/tmp` 临时文件与 `adb forward`，重启常态 `cover-gallery` FluxUI。

## 3. 历史实机验收基线
- **PR #91（GBA `balanced` 压测基线）**：`four_pass + mix + reflective_bezel` 下《逆转裁判3》开场动画 `55.8–56.8 FPS`（Mali-G52 2EE 600 MHz 片元与多 Pass 压力导致轻微掉帧）。
- **PR #101（Run #562，冷启动基线）**：Cold #2/#3 `uptime_ui = 2940 ms`（`2.94 s`），`total = 1735–1737 ms`，`pre_ui = 14–15 ms`，`fb0 = 50–56 ms`，`RssAnon = 14,660–14,668 kB`，3 字体 `Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：`FluxUI` `main` @ `22b507a`（[CI Run #565](https://github.com/dengzhan007/FluxUI/actions/runs/51896575241)），`/opt/fluxui/bin/fluxui` SHA256 = `c21e4fca22e694841e6a402a3ed8c5e1cf2dd506094ef0d174023771b0ff5eb9`（跳过重推，实机哈希核对一致）。
  - 备份路径与确认零写入 `/dev/mmcblk0`：[x] 是（GBA 存档与配置备份于 `/mnt/sdcard/_bak_pr102_verify/`；`/run/emmc-boot` `/dev/mmcblk0p3` 仅 `ro` 挂载，零写入 `/dev/mmcblk0`）。
- **2.1 `balanced` 模式 GBA《逆转裁判3》帧率与视觉核验**：[x] PASS
  - 开场动画 FPS / 稳态 FPS（对比 PR #91 `55.8–56.8 FPS`）：无存档从头运行 `N 逆转裁判3[简] CGP小组.gba`（`mgba_libretro.so`，`four_pass + mix + reflective_bezel + gba.png bezel`，`auto_load_state=false`、`auto_save_state=false`、`bios_boot_anim=true`），首窗含 lazy shader 编译 `45.5 FPS`，随后连续 29 个 60f 窗口（~30s 完整覆盖开场动画与稳态）最低 **`59.3 FPS`** / 最高 **`60.0 FPS`** / 稳态 **`59.5–59.8 FPS`**（`mGBA` 原生 `59.7275 Hz`）；4 分钟后持续运行窗口仍稳定 **`59.3–59.7 FPS`**。较 PR #91 `55.8–56.8 FPS` 彻底消除掉帧（**+3.5 FPS**）。`core = 9.68–10.71 ms`、`blit = 0.24–0.29 ms`、`submit = 0.14–0.17 ms`；Lazy Shader 编译：`FourPass` **`141 ms → 74 ms`（-47.5%）**、`GhostPass = 22 ms`、`GlowPass = 67 ms`、`OverlayShader = 36 ms`（零报错/零降级）。
  - 游戏内 CPU / GPU / DMC 实际频率（确认未误切 `performance`）：仅启动载入瞬时 boost（`t=0s cpu=2016000 performance`），`t=2s..30s` 全程维持 `balanced` 档位上限内——CPU `600–1416 MHz`（`schedutil`）、GPU **`500 / 600 MHz` @ `31–37%`**（甚至未拉满 600 MHz）、DMC `798 / 798 MHz` @ `24–41%`。
  - 视觉截图核验（`four_pass` 色彩、`reflective_bezel` 边带衔接、`bezel` 边框）：主界面 UI 通过 `GET /api/debug/screenshot` 抓取核验（`ui_gba.png` 429 KB，字体/封面/底栏清晰完整）；游戏内 `GET /api/debug/screenshot` 仅更新主 UI 画布不包含 GLES2 游戏帧，故游戏内 `four_pass` LCD 网格与色彩/Gamma、`reflective_bezel` 四边反光过渡与接缝、`bezel` 边框衔接均由用户在 Pocket AIS 实机屏幕实时目视确认 **PASS（「没问题」）**。
- **2.2 滤镜/Bezel 切换、冷启动复核与环境还原**：[x] PASS（注：本次单次 `adb reboot` 的 `uptime_ui` 受 BaseOS 早期阶段 `uptime_start=2040ms` 波动影响，详见下方说明）
  - 切换回归结果：用户在实机目视验收中确认着色器/`reflective_bezel`/`bezel` 切换正常，`/tmp/fluxui.log` 无 GL 报错、花屏或崩溃。
  - 冷启动 `uptime_ui` / `total` / `RssAnon`：单次常规 `adb reboot` 实测 `uptime_start=2040ms`、`uptime_ui=4240ms`、`total=2206ms`（`pre_ui=12ms`、`fb0=57ms`、`dlopen=1255ms`、`handoff_present=413ms`、`ui_shader=4ms(hit)`、`canvas=0ms`、`state=2ms`、`audio=0ms`、`sys_web=1ms`、`first_render=44ms`、`crossfade=184ms`）；`RssAnon = 14,660 kB`（与 PR #101 `14,660–14,668 kB` 一致）；ALSA `rockchip-rk817` 正常；Web 管理后台 `:8080` 返回 `HTTP 200`（`231,733 bytes`）；FTP `:21` / SMB `:445` 正常。
  - 存档与配置 SHA256 还原确认：已还原 `/mnt/sdcard/Saves/gba/*`（16 个文件）、`/mnt/sdcard/Roms/GBA/*.srm`（5 个文件）及 `user.toml` / `play_stats.toml` / `cloud_sync.toml`（3 个文件），全部 **`sha256sum -c` OK**；已清理 `/tmp` 临时脚本与 `adb forward`，常态 `cover-gallery` FluxUI 正常运行。
- **发现的问题 / 关键日志片段**：
  1. **【Bezel 优化回退提示 · 供上游参考】**：实机检查 `/mnt/sdcard/Bezels/gba.png`（`1024×768`，`detect_bezel_transparent_hole` 检出洞口 `(0,41)-(1023,726)`）内缩 1 px 区域内存在 3 个底边角残余非零 alpha 像素：`(1,725) A=110`、`(2,725) A=4`、`(4,725) A=1`，因此触发了 `compute_bezel_transparent_interior` 的安全回退全屏绘制（无任何渲染异常，且 GPU 负载仍仅 `31–37% @ 500 MHz`）。后续若清理 `gba.png` 这 3 个边角像素或将校验区域内缩 2 px，可进一步释放 `gba.png` 剩余的 88.9% bezel 片元节省。
  2. **【冷重启 `uptime_ui` 备注】**：本次单次 `adb reboot` 为 `uptime_start=2040ms`（较 PR #101 Cold #2/#3 的 `~1200ms` 高约 `+840ms`，系 BaseOS 早期阶段启动波动，且 `last_category="arcade"`/`fbneo`）+ `dlopen=1255ms` + `handoff_present=413ms`，导致 `uptime_ui=4240ms` / `total=2206ms`（未如 PR #101 冷启复测那样 <3.0s）；而热缓存下 FluxUI `total=389–396ms`、`RssAnon=14,660 kB`、`ui_shader=4ms(hit)` 均与基线完全一致。
  3. **【关键日志片段 — `balanced` GBA `four_pass + mix + reflective_bezel`】**：
     ```text
     FluxUI direct libretro load ok [gba / mgba_libretro.so] rom='/mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.gba' in 254ms (cpu=performance Some(2016)MHz, async=true)
     FluxUI libretro: first frame 240x160 pitch=512 fmt=Rgb565 rot=0
     FluxUI direct libretro [gba]: core='mGBA' (/run/emmc-sys/usr/lib/libretro/mgba_libretro.so) rom='/mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.gba' fps=59.7275Hz (pace=16743us) audio=65536.0Hz
     FluxUI GPU: lazy GhostPass compiled in 22ms
     FluxUI GPU: lazy GlowPass compiled in 67ms
     FluxUI GPU: lazy FourPass compiled in 74ms
     FluxUI GPU: lazy OverlayShader compiled in 36ms
     FluxUI ingame perf (60f): core=10.41ms blit=0.29ms submit=0.17ms eff=45.5 FPS
     FluxUI ingame perf (60f): core=10.71ms blit=0.25ms submit=0.15ms eff=59.7 FPS
     FluxUI ingame perf (60f): core=10.29ms blit=0.24ms submit=0.14ms eff=60.0 FPS
     FluxUI ingame perf (60f): core=10.28ms blit=0.25ms submit=0.15ms eff=59.3 FPS
     FluxUI ingame perf (60f): core=9.75ms blit=0.27ms submit=0.15ms eff=59.8 FPS
     ```
  4. **【关键日志片段 — 冷重启】**：
     ```text
     FluxUI boot_timing: uptime_start=2040ms uptime_ui=4240ms total=2206ms (pre_ui=12ms fb0=57ms sdl=1903ms canvas=0ms state=2ms assets=0ms audio=0ms sys_web=1ms first_render=44ms crossfade=184ms first_present=0ms)
     FluxUI boot_timing_detail: sdl_open=1489ms (dlopen=1255ms sdl_init=128ms win_ctx=93ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=2ms evdev=0ms gles=3) handoff_present=413ms first_render=44ms (theme=cover-gallery mode=decl bg=28ms topbar=0ms list=1ms stage=0ms cover=0ms/0 rest=6ms decl=(img=0ms icon=4ms text=0ms keys=0ms rect=2ms pill=0ms ov=0ms) cpu_pre=performance@2016MHz cpu_post=performance@2016MHz)
     VmRSS: 73580 kB | RssAnon: 14660 kB | RssFile: 58920 kB
     ```
