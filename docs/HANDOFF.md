# HANDOFF · Pocket AIS 实机验收交接（FluxUI PR #102：FourPass 色彩合并 + Glow/Bezel 过绘消除，修复 `balanced` 模式 GBA 掉帧）

- **Active Owner**: `Antigravity`（请完成 `FluxUI` PR #102 真机部署与 `balanced` 模式 GBA《逆转裁判3》帧率/视觉/基础回归验收，回填第 4 节后通过分支 PR 交回 `Gemini-Web`；**禁止直推 `main`，未经用户明确确认禁止合并 PR**）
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
- [ ] **配置确认**：在 `balanced` 性能档位下，开启 **`four_pass` + `mix` + `reflective_bezel`**（以及 GBA 4:3 bezel），启动 `N 逆转裁判3[简] CGP小组.gba`（`mgba_libretro.so`）。
- [ ] **开场动画与稳态帧率采样**：记录开场动画重负载段落及稳态画面下的实际 FPS（对比 PR #91 基线 `55.8–56.8 FPS`），同时采集游戏内 CPU / GPU / DMC 实际频率（确认 GPU 仍运行在 `balanced` 上限 `600 MHz` 以内且未误切至 `performance`）。
  - 目标：开场动画与稳态均能稳住 **`~59.5–60.0 FPS`**（显著消除掉帧与音频爆音）。
- [ ] **视觉完整性截图核验**：在 `FLUXUI_TEST_HOOK=1` 下抓取游戏运行截图（`GET /api/debug/screenshot`），重点核查：
  - `four_pass` LCD 网格与色彩/Gamma 还原是否正常，无偏色、过暗或色带异常；
  - `reflective_bezel` 四边反光过渡是否连续自然，4 条边带接缝处无断层、黑边或裁切；
  - `bezel` 边框与游戏画面边缘衔接是否严密，透明中空区无残影/遮挡。

### 2.2 滤镜/Bezel 切换与基础回归（必测）
- [ ] **动态切换回归**：在游戏内/配置中切换 `reflective_bezel` 开关、`bezel` 开关及其他着色器（如 `lcd` / `sharp` / `four_pass`），确认无 GL 报错、花屏或崩溃。
- [ ] **冷启动与内存快速复核**：至少做 1 次常规冷重启，确认 `uptime_ui` 仍保持 **`< 3.0 s`**（参考 PR #101 `2940 ms`）、`RssAnon ≈ 14.7 MB`、`ui_shader_v1.bin` 命中（`hit`）、ALSA 音频与 Web 管理后台（`:8080`）均正常。
- [ ] **环境还原（必做）**：测试结束后，**完整还原所有 GBA 存档（`.srm` / `.resume.state` / `.resume.state.png`）与配置文件（`user.toml` / `play_stats.toml` / `cloud_sync.toml`）并校验 SHA256 一致**，清理 `/tmp` 临时文件与 `adb forward`，重启常态 `cover-gallery` FluxUI。

## 3. 历史实机验收基线
- **PR #91（GBA `balanced` 压测基线）**：`four_pass + mix + reflective_bezel` 下《逆转裁判3》开场动画 `55.8–56.8 FPS`（Mali-G52 2EE 600 MHz 片元与多 Pass 压力导致轻微掉帧）。
- **PR #101（Run #562，冷启动基线）**：Cold #2/#3 `uptime_ui = 2940 ms`（`2.94 s`），`total = 1735–1737 ms`，`pre_ui = 14–15 ms`，`fb0 = 50–56 ms`，`RssAnon = 14,660–14,668 kB`，3 字体 `Private_Dirty = 0 kB`。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与校验**：
  - CI Run / 二进制 SHA256：
  - 备份路径与确认零写入 `/dev/mmcblk0`：[ ] 是
- **2.1 `balanced` 模式 GBA《逆转裁判3》帧率与视觉核验**：[ ] PASS / [ ] FAIL
  - 开场动画 FPS / 稳态 FPS（对比 PR #91 `55.8–56.8 FPS`）：
  - 游戏内 CPU / GPU / DMC 实际频率：
  - 视觉截图核验（`four_pass` 色彩、`reflective_bezel` 边带衔接、`bezel` 边框）：
- **2.2 滤镜/Bezel 切换、冷启动复核与环境还原**：[ ] PASS / [ ] FAIL
  - 切换回归结果：
  - 冷启动 `uptime_ui` / `total` / `RssAnon`：
  - 存档与配置 SHA256 还原确认：
- **发现的问题 / 关键日志片段**：
