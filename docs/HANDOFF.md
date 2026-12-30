# Pocket AIS FluxOS + FluxUI PR #163 & PR #164 实机验收交接单

- **Current Owner**: `Gemini-Web`（已完成 Run #491 实机联合验收，回填 5 项结果、频点采样、体感/老问题及遮罩精简意见，交回上游跟进）
- **Active Build**:
  - `dengzhan007/FluxOS` `main` 最新绿灯 `Build Pocket AIS` 产物（合入 PR #171 `.seeded-community-v4` 递归释放多样式社区遮罩；具体 Run ID 见对话交接提示词）
  - 内含 `dengzhan007/FluxUI` [PR #163](https://github.com/dengzhan007/FluxUI/pull/163)（`e4e83f78`，退出游戏防闪帧 + 主菜单 3 档调频 `Menu`/`MenuDynamic`/`MenuAnim`）与 [PR #164](https://github.com/dengzhan007/FluxUI/pull/164)（112 张社区 1024×768 多平台多样式遮罩合集 + `launch.sh` `.seeded-community-v4`）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)
- **交接日期**：`2026-12-30`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程**零本地编译、零源码修改**（本交接单仅做固件刷入、真机验收与报告回填；任何代码修复均交回 `Gemini-Web` 在云端完成并过 CI）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 本次联合验收项

### 1. 刷入最新整合固件、清理 override 与 eMMC 零写入核验
1. 确认 `FluxOS` `main` 最新 `Build Pocket AIS` 绿灯后，下载产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，通过 A/B OTA 刷入 Pocket AIS 并重启切槽。
2. 核验无 override 残留、`BASEOS_BUILD` 匹配最新 `main` commit、冷启耗时与 eMMC 零写入：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui && sync; cat /etc/baseos-release 2>/dev/null || true; cat /sys/block/mmcblk0/stat; ps | grep fluxui'
   ```
3. 记录切槽状态、OTA 首次启动与二次冷启 `boot_timing`（基线 ~`1283ms`）及 eMMC 写计数（必须为 `0/0/0/0`）。

### 2. 退出游戏防闪帧验收（FluxUI PR #163）
- **修复内容**：直驱 libretro 退出返回主菜单时，不再在清屏后额外翻转残留旧游戏画面的 KMSDRM backbuffer，彻底消除「黑屏 → 闪一帧游戏画面 → 主菜单」。
- **验收步骤**：
  1. 启动直驱游戏（GBA、FC、GB 各测 ≥ 1 款），分别通过 **快捷键退出** 与 **暂停菜单 → 退出游戏** 返回主界面，各重复 ≥ 3 次。
  2. 目视确认退出过程干净利落直达主菜单，**全程无残留游戏画面回闪**。

### 3. 主菜单 3 档调频与动态背景/动效满帧验收（FluxUI PR #163）
- **修复内容**：`perf_profile = "auto"` 下将主菜单拆为 3 档：
  - `Menu`（纯静态主菜单）：保持省电 `PowerSave`；
  - `MenuDynamic`（开启 `waves` 等动态背景待机）：提升至 `Balanced`（CPU `600–1416 MHz` / GPU `300–600 MHz` / DMC `324–798 MHz`）；
  - `MenuAnim`（按键与翻页/过渡动效期间，持续 `1000ms`）：提升至 `Performance`（全速满帧）。
- **验收步骤**：
  1. 确认当前配置开启 `dynamic_bg_shader = "waves"`、`animation_speed = "fast"`、`perf_profile = "auto"`。
  2. 分别在**主菜单待机（waves 运行中）**、**连续快速切换平台/列表动效中**、以及**关闭动态背景待机** 3 个状态采样 CPU/GPU/DMC 频率与温度：
     ```powershell
     adb shell 'cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq /sys/class/devfreq/ff320000.gpu/governor /sys/class/devfreq/ff320000.gpu/cur_freq /sys/class/devfreq/ff320000.gpu/max_freq /sys/class/devfreq/dmc/cur_freq /sys/class/devfreq/dmc/max_freq /sys/class/thermal/thermal_zone0/temp'
     ```
  3. 确认：
     - `waves` 待机时上限不再锁死在 `1008 MHz / 400 MHz / 528 MHz`，而是处于 `Balanced` 区间；
     - 按键/切页动效时瞬间升至 `Performance`，视觉流畅满帧无掉帧感；
     - 退出游戏返回主菜单后无频率锁低回退。

### 4. `.seeded-community-v4` 递归释放 156 张双套多样式社区遮罩核验（FluxUI PR #164 + FluxOS PR #171）
- **改动说明**：
  - `FluxUI` PR #164 打包来自 `LoveRetro/nextui-community-overlays`（`SkyWalker541` + `KrutzOtrem`）、`mugwomp93/1024x768_overlays`、`chrizzo-hb/knulli-bezels`、`svera/vertical-bezels-4-3` 及 `AveyondFly/bezels`（ROCKNIX）共 **112 张社区 + 10 组 ROCKNIX** 双模式 1024×768 遮罩（合计 **156 张 PNG，约 9.4 MB**），所有不重复样式均完整保留在 `<mode>/<plat>/<style>.png` 供实机挑选。
  - `FluxOS` `frontend-session` 与 `FluxUI` `launch.sh` 升级至 **`.seeded-community-v4`**，OTA 首启递归复制 `integer/` 与 `fit/` 全部默认图及各平台子目录。
- **验收步骤**：
  1. OTA 首次进入桌面后直接检查（**不要手动拷贝**）：
     ```powershell
     adb shell 'ls -la /mnt/sdcard/Bezels/.seeded*; find /mnt/sdcard/Bezels/integer /mnt/sdcard/Bezels/fit -name "*.png" | wc -l; ls /mnt/sdcard/Bezels/integer/*.png; ls /mnt/sdcard/Bezels/fit/*.png; ls /mnt/sdcard/Bezels/integer/gba/ /mnt/sdcard/Bezels/fit/gba/'
     ```
  2. 确认：
     - `/mnt/sdcard/Bezels/.seeded-community-v4` 存在；
     - `integer/` + `fit/` 下 PNG 总数 ≥ 156（含各平台多样式子目录）；
     - `fit/` 仍**不含** `fc.png`、`sfc.png`（4:3 主机保持比例全屏无裁切）；
     - `fbneo` / `mame` 仅在子目录提供 `svera_vertical.png` / `knulli_vertical.png`（**无**顶层 `fbneo.png`/`mame.png`，不影响横屏 4:3 街机）。
  3. 二次重启确认冷启耗时未回退（存在 `.seeded-community-v4` 时单次 stat 跳过）。

### 5. 社区多样式遮罩真机实看与筛选（`HOME + A` → 遮罩 ◀▶）
- **保留样式总览**（均可实时切换预览）：
  - **GB**：`integer` 12 款（默认 `sky_red_led`，含 `SkyWalker541` 3 款、`mugwomp_gbp`、`KrutzOtrem` 7 款、`rocknix`）；`fit` 9 款（默认 `mugwomp_dmg`，含 `mugwomp` 2 款、`SkyWalker541` 2 款、`KrutzOtrem` 3 款、`knulli_gb`、`rocknix`）
  - **GBC**：`integer` 15 款（默认 `sky_red_led`，含 `SkyWalker541` 5 款、`KrutzOtrem` 9 款、`rocknix`）；`fit` 12 款（默认 `mugwomp_gbc`，含 `mugwomp` 2 款、`SkyWalker541` 3 款、`KrutzOtrem` 5 款、`knulli_gbc`、`rocknix`）
  - **GBA**：`integer` 13 款（默认 `sky_og`，含 `SkyWalker541` 4 款、`KrutzOtrem` 8 款、`rocknix`）；`fit` 8 款（默认 `sky_og`，含 `SkyWalker541` 2 款、`KrutzOtrem` 3 款、`mugwomp_gba`/`mugwomp_gba_sp` 已居中适配、`rocknix`）
  - **GG**：`integer` 5 款 / `fit` 3 款（`KrutzOtrem`）
  - **LYNX**：`integer` 5 款（`KrutzOtrem`）/ `fit` 4 款（默认 `knulli_lynx` + `KrutzOtrem` 3 款）
  - **NGP / NGPC**：`integer` 8 款 / `fit` 6 款（默认 `mugwomp_ngpc`，含 `mugwomp_ngp`、`KrutzOtrem`、`knulli_ngpc`、`rocknix`）
  - **WS / WSC / PSP / PICO-8 / VB / PokeMini / NDS / FC / SFC**：已覆盖对应 `KNULLI` / `SkyWalker541` / `ROCKNIX` 样式
  - **FBNeo / MAME 竖屏街机（手动可选）**：`svera_vertical`、`knulli_vertical`
- **验收步骤**：
  1. 抽测 GB / GBC / GBA（及有 ROM 的其它平台如 NGP / GG / PSP / 竖屏街机），在游戏内按 **`HOME + A`**，使用 **遮罩 ◀▶** 逐个浏览不同作者风格，同时切换 **保持比例 ↔ 整数缩放** 验证对应模式子目录自动匹配且无画面裁切或错位。
  2. 记录用户真机看过后想保留/删除的样式偏好（便于下一轮精简）。

---

## 实机验收回填区（由 Antigravity 填写）

- **测试设备**：Pocket AIS (RK3562)
- **验收日期**：`2026-12-30`
- **实刷固件**：`Run #491 (52679178953)` / `BASEOS_BUILD=18346779966b2c985140aa2b728dbd07f8dbf2be` / `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,638,720` B，SHA-256 `b7ee0ff06cff60863b48a59c737121d51d1822e0e464bb1897fd8d732f709479`；manifest `image-sha256=44bf7b0d333d1d286bc12a7b4c8bd2701f929517162e91c7c2ad8e0a1c96b178`、`uimage-sha256=6bd2be0fffb27b48b21e4bd20b22c8ac55739fd5cafcc1a0eb1b9786e7678504`）
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：全程严格 **`0 / 0 / 0 / 0`**（刷前、OTA 首启、二次冷启、游戏实测收尾 4 次核验全部为 0）
- **各项结果**：
  1. OTA 刷入 / override 清理 / eMMC 零写入：**PASS**
  2. PR #163 退出游戏防闪帧：**PASS**（附记旧问题：进/退游戏瞬态着色器与校色先消失露出原始颜色）
  3. PR #163 主菜单 3 档调频（`Menu`/`MenuDynamic`/`MenuAnim`）与动效满帧：**部分通过 / 待优化**（3 档频点切换全部生效，但 `waves` 下快速切页体感仍**不满帧**；未测退出游戏回主菜单后的频率回退）
  4. PR #164 + `.seeded-community-v4` 递归释放 156 张双套多样式遮罩：**PASS**（实释放 **158 张**，与 `/opt/fluxui` 内置 `diff` 零差异，二次冷启无回退）
  5. 社区多样式遮罩真机实看与筛选：**已完成本轮抽测**（已记录精简清单与「保持比例模式下可选中整数缩放遮罩导致 GBA 变形」问题）

### 详细记录与遮罩筛选意见

#### 1. OTA 切槽、override 与冷启耗时
- 切槽状态：`B (active LBA 819200)` → **`A (active LBA 294912, inactive LBA 819200, 524288 sectors)`**，`trial: none (committed)`，`payload: none on the card`。
- `/data/fluxui-override/`：无 `fluxui` 残留；实际运行 `/opt/fluxui/bin/fluxui`。
- `boot_timing` 对比：
  - OTA 前基线（Run #484 `fc42ae71`）：`uptime_start=1220ms uptime_ui=2490ms total=1283ms`
  - OTA 首启（含释放 158 张遮罩）：`uptime_start=1760ms uptime_ui=3610ms total=1860ms`（`sdl_init=717ms`）
  - **二次冷启（存在 `.seeded-community-v4` 跳过）**：`uptime_start=1190ms uptime_ui=2430ms total=1245ms`（较基线 `-38ms`，无回退）

#### 2. 退出游戏防闪帧（FluxUI PR #163）
- 实测结论：**防闪帧没问题了（PASS）**，不再出现「黑屏 → 闪一帧游戏画面 → 主菜单」。
- **附记旧问题（供上游跟进）**：退出游戏时着色器与校色会先消失，短暂露出游戏原始颜色；进入游戏时也是先显示原始颜色，再叠加着色器。

#### 3. 主菜单 3 档调频采样（`animation_speed = "fast"`、`perf_profile = "auto"`）
60 秒高频采样（`0.5s` 间隔，共 120 点 `S0–S119`）+ 稳态复测：

| 状态 | 采样区间 | CPU (`schedutil`) | GPU (`simple_ondemand`) | DMC | 温度 |
| --- | --- | --- | --- | --- | --- |
| `MenuDynamic`（`waves` 待机） | 首采 5 点 + `S0–S16`, `S67–S71`, `S76` | `816–1416` / max **`1416 MHz`** | `300` / max **`600 MHz`** | `324–798` / max **`798 MHz`** | `49.5–51.8 °C` |
| `MenuAnim`（快速切页/动效） | `S17–S66`, `S72–S75`, `S77–S102`, `S104–S108`, `S111–S112` | `1200–1800` / max **`1800 MHz`** | **`500`** / max **`800 MHz`** | `528–798` / max **`798 MHz`** | `50.6–55.6 °C` |
| `Menu`（`dynamic_bg_shader = "none"` 静态待机） | `S103`, `S109–S110`, `S113–S119` + 复测 | `600–1008` / max **`1008 MHz`** | `300` / max **`400 MHz`** | `324–528` / max **`528 MHz`** | `50.1–52.4 °C` |

- **用户体感与未测项**：
  - 3 档调频策略已生效，不再锁死在 `1008 / 400 / 528 MHz`；
  - 但 `waves` 动态背景下快速切页动效体感**仍不满帧**（待上游排查 `waves` shader 开销或 `MenuAnim` 阶段帧率瓶颈）；
  - 本轮未专门测试退出游戏返回主菜单后的频率回退（收尾时 `dynamic_bg_shader = "none"`，采样为 `1008 / 400 / 528 MHz` 符合静态 `PowerSave`）。

#### 4. `.seeded-community-v4` 递归释放核验
- 未手动拷贝，OTA 首启自动生成 `/mnt/sdcard/Bezels/.seeded-community-v4`。
- `find /mnt/sdcard/Bezels/integer /mnt/sdcard/Bezels/fit -name "*.png" | wc -l` = **`158`**（`integer/` `88` 张 `6.5M` + `fit/` `70` 张 `4.9M`，合计 `11.4M`），与 `/opt/fluxui/assets/bezels` 内置 **`158`** 张 `diff` 零差异。
- `fit/` 顶层不含 `fc.png` / `sfc.png`。
- `fbneo/` 与 `mame/` 仅在子目录含 `knulli_vertical.png` / `svera_vertical.png`，无顶层默认 `fbneo.png` / `mame.png`。

#### 5. 社区遮罩精简清单与发现的问题
- **明确待删除的遮罩样式（交回 `Gemini-Web` 在 `FluxUI` 精简）**：
  - **GB**：删除两个 `rocknix`（`integer/gb/rocknix.png`、`fit/gb/rocknix.png`）
  - **GBA**：删除 `rocknix`（`integer/gba/rocknix.png`、`fit/gba/rocknix.png`）
  - **PSP**：删除 `rocknix`（`integer/psp/rocknix.png`、`fit/psp/rocknix.png`）
- **待上游排查的遮罩模式问题**：
  - 用户实测发现：**在「保持比例（fit）」模式下似乎也能显示「整数缩放（integer）」的遮罩，GBA 下部分遮罩会出现变形**。
  - 现场 `user.toml` 观察到 `[platform_bezels]` 仅按平台保存文件名（不含模式前缀，例如 `gba = "krutz_deep_space.png"`、`gbc = "sky_red_led.png"`、`gg = "krutz_deep_space.png"`、`psp = "knulli_psp.png"`、`mame = "knulli_vertical.png"`），请上游核查遮罩列表收集 / 回退逻辑是否在 `fit` 模式下误混入了 `integer/` 同名或独占样式。
- 收尾验证日志确认期间已启动并退出 `sfc`、`psp`（`战神-奥林匹斯之链`）、`mame`（`ddonpach.zip`）、`fbneo`（`sfiii3.zip`）等游戏；最终 `/sys/block/mmcblk0/stat` 第 5–8 列仍为 **`0 0 0 0`**。
