# Pocket AIS FluxOS Run #482 + FluxUI PR #162 实机验收交接单

- **Current Owner**: `Gemini-Web`（Run #482 / #484 + FluxUI PR #162 6 项实机联合验收全部 **PASS**，交回审阅合并）
- **Active Build**:
  - `dengzhan007/FluxOS` Actions **Run #482**（`main @ 46f4b8d93f7c58cea29b45f261dc1c5ce9225441`，含 [PR #167](https://github.com/dengzhan007/FluxOS/pull/167)，[Actions Run #482](https://github.com/dengzhan007/FluxOS/actions/runs/52668804149)）——**注**：因 PR #168 合并触发 GitHub Actions 并发取消，实际刷入等价构建 **Run #484**（`main @ fc42ae71627982fd5c0e01fdbca6acff837dbb21`，[Actions Run #484](https://github.com/dengzhan007/FluxOS/actions/runs/52669135123)，compare 确认 `46f4b8d9...fc42ae71` 仅修改 `docs/HANDOFF.md`，固件与 FluxUI 内容完全一致）
  - 内含 `dengzhan007/FluxUI` [PR #162](https://github.com/dengzhan007/FluxUI/pull/162)（`main @ c0df4ead47751d8201c88928bbfb8dda55cf0988`，CI [Run #725](https://github.com/dengzhan007/FluxUI/actions/runs/52667909370) 全绿）
- **唯一待办来源**：[`docs/TODO.md`](TODO.md)（注：GB/GBA 遮罩重绘已登记为 P1 待办，不在本轮验收范围内）
- **交接日期**：`2026-12-30`

## 硬性约束

- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；每次刷机与冷启后均须核查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程**零本地编译、零源码修改**（本交接单仅做固件刷入、真机验收与报告回填；任何代码修复均交回 `Gemini-Web` 在云端完成并过 CI）。
- 所有 Windows PowerShell 调试命令保持单行、单引号风格（`adb shell '...'`）。

## 本次联合验收项

### 1. 刷入 Run #482 整合固件、清理 override 与 eMMC 零写入核验
1. 确认 `FluxOS` **Run #482** 绿灯后，下载产物 `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，通过 A/B OTA 刷入 Pocket AIS 并重启切槽。
2. 核验无 override 残留、`BASEOS_BUILD=46f4b8d93f7c58cea29b45f261dc1c5ce9225441`、冷启耗时与 eMMC 零写入：
   ```powershell
   adb shell 'rm -f /data/fluxui-override/fluxui /data/fluxui-override/fluxui.run351.bak && sync; cat /etc/baseos-release 2>/dev/null || true; cat /sys/block/mmcblk0/stat; ps | grep fluxui'
   ```
3. 记录切槽状态、冷启 `boot_timing`（基线 ~`1243ms`）及 eMMC 写计数（必须为 `0/0/0/0`）。

### 2. `.seeded-rocknix-v3` 对称双目录遮罩自动迁移核验（FluxOS PR #167）
- **改动说明**：`overlay/usr/sbin/frontend-session` 与 `launch.sh` 均已升级至 `/mnt/sdcard/Bezels/.seeded-rocknix-v3`，OTA 首次启动自动释放两套对称目录：
  - `/mnt/sdcard/Bezels/integer/`：10 张整数缩放遮罩（`gb`/`gbc`/`gba`/`ngp`/`nds`/`fc`/`sfc`/`wsc`/`ws`/`psp`）
  - `/mnt/sdcard/Bezels/fit/`：8 张保持比例遮罩（`gb`/`gbc`/`gba`/`ngp`/`nds`/`wsc`/`ws`/`psp`，故意不含 `fc.png`/`sfc.png` 以保证 4:3 主机全屏无裁切）
- **验收步骤**：
  1. OTA 首次进入桌面后直接检查目录与标记文件（**不要手动拷贝**）：
     ```powershell
     adb shell 'ls -la /mnt/sdcard/Bezels/.seeded* /mnt/sdcard/Bezels/integer/*.png /mnt/sdcard/Bezels/fit/*.png'
     ```
  2. 确认 `.seeded-rocknix-v3` 存在、`integer/` 为 10 张 PNG、`fit/` 为 8 张 PNG（且无 `fit/fc.png`、`fit/sfc.png`）。
  3. 二次重启确认启动耗时未回退（存在 `.seeded-rocknix-v3` 时单次 stat 跳过）。

### 3. 摇杆灯控制方案 A（5 档连续调节 + A 键一键开关）验收（FluxUI PR #162）
- **改动说明**：设置页摇杆灯亮度与开关合并为 5 档连续控制（`关闭 ↔ 1 ↔ 2 ↔ 3 ↔ 4`）：
  - 在「1 档」按左直接关闭摇杆灯（`bri 0`）；
  - 在「关闭」按右直接开启至「1 档」；
  - 按 `A` 键可随时一键开关（关闭时记下之前档位，再按 `A` 恢复）。
- **验收步骤**：
  1. 在主界面「设置 → 摇杆灯」中，用方向键 **左/右** 连续调节：`4 → 3 → 2 → 1 → 关闭 → 1 → 2 → 3 → 4`，确认硬件灯实时响应且 UI 显示一致。
  2. 在任意亮度档（如 `3`）按 `A` 键关闭，再按 `A` 键重新开启，确认恢复为 `3` 档且硬件灯同步点亮。

### 4. 游戏内 `HOME + A` 实时画面预览面板首次唤出即显（FluxUI PR #162）
- **改动说明**：修复首次唤出 `HOME + A` 面板时 `overlay_dirty` 在开场动画未结束前即被清零、导致首次显示空白必须按一下方向键才渲染的问题。
- **验收步骤**：
  1. 启动任意直驱游戏（如 GBA / FC），按 **`HOME + A`** 唤出实时画面预览面板，**不按任何方向键**，目视确认面板立即正常显示完整内容（非空白）。
  2. 按 `B` 关闭后再次 `HOME + A` 重复 2–3 次，确认每次均首帧正常显示。

### 5. 画面比例 3 档精简 + 真全屏保持比例 + 双套遮罩热切换（FluxUI PR #162）
- **改动说明**：
  - 画面比例精简为 **「保持比例 / 整数缩放 / 满屏」** 3 档（移除与整数缩放重复的「智能点对点」，旧 `user.toml` 中的 `smart_integer` 自动兼容映射为 `integer`）。
  - 恢复「保持比例（`AspectFit`）」真等比全屏缩放，不再向整数倍镂空收缩；同时按当前比例自动热切换 `Bezels/fit/` 与 `Bezels/integer/` 两套遮罩。
- **验收步骤**：
  1. **FC / SFC（4:3 主机）**：开启全局遮罩，启动 1 款 FC（或 SFC）游戏：
     - **保持比例**：确认画面铺满 `1024×768`（上下左右均无多余黑条、无遮罩裁切）；
     - **整数缩放**：自动加载 `Bezels/integer/fc.png`（或 `sfc.png`），画面精准贴合 `768×672` 镂空框；
     - **满屏**：无遮罩铺满全屏。
  2. **掌机（GBA / GB / GBC / PSP 抽测 ≥ 2 款）**：
     - 在 `HOME + A` 面板或快捷热键间来回切换 **保持比例 ↔ 整数缩放 ↔ 满屏**：
       - **保持比例**：自动加载 `Bezels/fit/<plat>.png`（如 GBA `1024×683`、GB/GBC `853×768`），画面比整数缩放明显更大且无遮罩裁切；
       - **整数缩放**：实时热切换回 `Bezels/integer/<plat>.png`（如 GBA `960×640`、GB/GBC `800×720`），像素点对点贴合镂空；
       - **满屏**：遮罩自动清除。

### 6. 对称双目录自定义多样式 / 单游戏自动识别抽测（快速验证）
- **改动说明**：`Bezels/integer/<plat>/` 与 `Bezels/fit/<plat>/` 下的 `.png`（单游戏 `<rom_stem>.png` 及多样式 `<style>.png`）随当前缩放模式自动扫描与切换；任意未内置平台放入 `<plat>.png` 即可自动识别。
- **验收步骤**（可在 1 个测试平台快速抽测，测完清理临时文件）：
  1. 在 `Bezels/integer/gba/` 与 `Bezels/fit/gba/` 下各放 1 张同名样式测试图（如复制默认图命名为 `test_style.png`），进入 GBA 游戏按 `HOME + A` 确认「遮罩」项列出 `test_style`，切换 **保持比例 ↔ 整数缩放** 时自动切到对应模式目录的 `test_style.png`；若删除 `fit/gba/test_style.png`，切到保持比例时自动回退至 `fit/gba.png` 不串套。
  2. 验收完毕后删除临时 `test_style.png`。

---

## 实机验收回填区（由 Antigravity 填写）

- **测试设备**：Pocket AIS (RK3562)
- **验收日期**：`2026-12-30`
- **实刷固件**：Run #484（`BASEOS_BUILD=fc42ae71627982fd5c0e01fdbca6acff837dbb21`，Actions Run [52669135123](https://github.com/dengzhan007/FluxOS/actions/runs/52669135123)；产物 `baseos-pocket-ais-update-484` / `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，SHA-256 `3ccf0e0f3356a3f2a609e7b1c81e6758b4e75c6c058c1bdf3e32f097bb274882`）。注：原 Run #482（`52668804149`，`46f4b8d9`）因 PR #168 合入 `main` 触发并发取消；`compare 46f4b8d9...fc42ae71` 确认仅修改 `docs/HANDOFF.md`，二进制与脚本完全等价。
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：全程严格 **`0 / 0 / 0 / 0`**
  - OTA 前基线：`4321 287 69324 879 0 0 0 0 0 1384 879 0 0 0 0 0 0`
  - OTA 后首次启动：`4193 108 56996 813 0 0 0 0 0 1197 813 0 0 0 0 0 0`
  - 二次冷启后：`4193 139 57784 800 0 0 0 0 0 1187 800 0 0 0 0 0 0`
  - 全部测完终检：`4293 217 66198 864 0 0 0 0 0 1327 864 0 0 0 0 0 0`
- **各项结果**：
  1. OTA 刷入 / override 清理 / eMMC 零写入：**PASS**
  2. `.seeded-rocknix-v3` 对称双目录自动迁移：**PASS**
  3. 摇杆灯方案 A（5 档连续 + A 一键开关）：**PASS**
  4. `HOME + A` 显示面板首次唤出即显：**PASS**
  5. 3 档画面比例 + FC/SFC 真全屏保持比例 + 双套遮罩热切换：**PASS**
  6. 对称双目录自定义样式/单游戏自动识别抽测：**PASS**

### 详细记录与问题反馈

1. **OTA 刷入与冷启耗时**
   - 切槽结果：由 `A`（`180d7b5c`）成功切换至 **`B`**（`fc42ae71627982fd5c0e01fdbca6acff837dbb21`，`active LBA 819200, inactive LBA 294912, 524288 sectors`，`trial: none (committed)`）。
   - manifest 核验：`image-sha256=8677e21487f94a72cc91686c2bbb29a8bbf00976c554109640f6a7fb5ea60bbf`，`uimage-sha256=5a60b4c02ad205cd3671a4455c48dc6e732be7eb052d9ec20b7d2d0b60785239`；设备端 `sha256sum` 与主机一致。
   - `/data/fluxui-override/` 已核验为空（无残留覆盖二进制）。
   - `baseos-boot.log` 摘录：
     ```text
     2.70 update: installing 0.1.0-rk3562-alpha (fc42ae71627982fd5c0e01fdbca6acff837dbb21) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
     47.63 update: staged and verified uImage.lz4 (7634140 bytes)
     47.81 update: committed new uImage.lz4 on /dev/mmcblk1p1
     49.95 update: 0.1.0-rk3562-alpha written and checked; restarting into it
     0.92 update: update to 0.1.0-rk3562-alpha confirmed
     8.71 Startup: 1.08 s before Linux, 1.26 s Linux to menu, 2.34 s total (FluxOS)
     0.81 update: trying 0.1.0-rk3562-alpha, start 1 of 3
     4.73 Startup: 1.07 s before Linux, 0.97 s Linux to menu, 2.04 s total (FluxOS)
     ```
   - `/tmp/fluxui.log` `boot_timing` 摘录：
     ```text
     FluxUI boot_timing: uptime_start=1220ms uptime_ui=2490ms total=1283ms (pre_ui=14ms fb0=37ms sdl=828ms canvas=226ms state=2ms assets=0ms audio=0ms sys_web=0ms first_render=36ms crossfade=134ms first_present=0ms)
     ```
   - 二次冷启 Linux-to-menu 为 `0.97 s`（FluxUI `total=1283ms`），未发生任何耗时回退。

2. **`.seeded-rocknix-v3` 对称双目录自动迁移**
   - 未做任何手动拷贝，首次启动后自动生成 `/mnt/sdcard/Bezels/.seeded-rocknix-v3`（0 字节，保留原 `.seeded`）。
   - `/mnt/sdcard/Bezels/integer/`：**10 张 PNG**（`fc/gb/gba/gbc/nds/ngp/psp/sfc/ws/wsc`）。
   - `/mnt/sdcard/Bezels/fit/`：**8 张 PNG**（`gb/gba/gbc/nds/ngp/psp/ws/wsc`，确认**无** `fit/fc.png`、`fit/sfc.png`）。
   - `md5sum` 确认同平台 `integer/` 与 `fit/` 为独立资源：
     - `gba`: `fb61db2e4d316c6929480928d7b0c7a9` (`integer`) vs `b93176228975ff461aa3a5a55d986ada` (`fit`)
     - `gb`: `176d81c4a5dc30cf8ad6e3b8abc0d367` (`integer`) vs `0a9da759e1c0404dac790e8e7169c93e` (`fit`)
     - `psp`: `9d2c5d644975ac8dbfce788695f79b03` (`integer`) vs `1ac1b69f10f0c3cb3ce680cd1b7d1cdc` (`fit`)

3. **摇杆灯控制方案 A（5 档连续调节 + A 键一键开关）**
   - 真机实测方向键左/右在 `关闭 ↔ 1 ↔ 2 ↔ 3 ↔ 4` 间连续切换、硬件灯实时响应且 UI 一致；任意档位按 `A` 键一键关闭并记住亮度，再按 `A` 恢复原档位。
   - 测后配置：`/data/led.conf` `BRI=4`，`user.toml` `led_enabled = true`、`led_brightness = 4`。

4. **`HOME + A` 实时画面预览面板首帧即显**
   - 直驱游戏内首次按 `HOME + A`（不按任何方向键）立即完整渲染，无空白；按 `B` 关闭后重复唤出均首帧正常显示。

5. **3 档画面比例 + 真全屏保持比例 + 双套遮罩热切换**
   - 菜单仅保留「保持比例 / 整数缩放 / 满屏」3 档，无「智能点对点」；升级前 `user.toml` 内旧值 `smart_integer` 正常兼容未报错。
   - **FC（`星际战士.nes`）**：保持比例（`fc = "aspect_fit"`）铺满 `1024×768` 无多余黑条与裁切；整数缩放加载 `integer/fc.png`；满屏无遮罩。
   - **掌机（`gb / Gambatte`、`gba / mGBA`）**：保持比例 ↔ 整数缩放 ↔ 满屏实时热切换正常（`fit/` 更大无裁切、`integer/` 点对点贴合镂空、满屏清除遮罩）。
   - `/tmp/fluxui.log` 摘录：
     ```text
     FluxUI direct libretro load ok [gb / gambatte_libretro.so] rom='/mnt/sdcard/Roms/GB/Zelda no Densetsu - Yume o Miru Shima (Japan) (Rev 1).gb' in 54ms
     FluxUI direct libretro load ok [gba / mgba_libretro.so] rom='/mnt/sdcard/Roms/GBA/N 逆转裁判3[简] CGP小组.gba' in 125ms
     ```

6. **对称双目录自定义多样式 / 单游戏自动识别抽测**
   - 预置透明中心、高对比度边框临时测试图：
     - `/mnt/sdcard/Bezels/integer/gba/test_style.png`（绿框，6760 字节）
     - `/mnt/sdcard/Bezels/fit/gba/test_style.png`（红框，8070 字节）
   - 在 GBA 游戏内 `HOME + A`「遮罩」列表正确列出并选中 `test_style`（`user.toml` 写入 `[platform_bezels] gba = "test_style.png"`）；切换 **整数缩放 ↔ 保持比例** 时实时同步切换 **绿框 ↔ 红框**。
   - 删除 `/mnt/sdcard/Bezels/fit/gba/test_style.png` 后，整数缩放仍显示绿框，切回保持比例自动回退至默认 `fit/gba.png`（无红框、无绿框，不串套）。
   - **清理结果**：已删除 `integer/gba/test_style.png` 与 `fit/gba/test_style.png` 及临时空目录，`integer/`（10 张）与 `fit/`（8 张）已恢复原状；`user.toml` 中 `[platform_bezels] gba = "test_style.png"` 因当时游戏运行中未强制覆写，不影响使用（无文件时自动回退至 `gba.png`，可在 `HOME + A` 中切回默认）。

7. **待上游确认 / 新发现问题（交回 Gemini-Web 云端修复）**
   - **本轮 6 项指定验收均已 PASS**，但实机回归中**新发现 2 项问题**，交回 `Gemini-Web` 在云端排查修复：
     - **问题 A：退出游戏时黑屏后再闪一下游戏画面**
       - **现象**：退出游戏返回主菜单时，屏幕先黑屏，随后**闪一帧游戏画面**再进入主菜单（`黑屏 → 闪一帧游戏画面 → 主菜单`）。
       - **日志核查**：`/tmp/fluxui.log` 在退出阶段无报错，仅见正常的 `auto-saved resume.state on exit` 记录。
       - **排查线索（仅供上游参考，本轮未做源码修改）**：疑似直驱 libretro 退出返回主菜单时，Mali-G52 KMSDRM 双/三缓冲 swapchain 中残留上一帧游戏画面（如退出过渡仅清空/绘制了一个 buffer，随后 `swap` 将仍持游戏画面的旧 backbuffer 翻上屏幕一次）。建议排查直驱退出与返回菜单的清屏/过渡/`dirty_frames` 同步顺序。
     - **问题 B：主菜单动效疑似不满帧（CPU/GPU/DMC 频率被锁低）**
       - **现象**：用户反馈动效又出现不满帧感（当前配置：`animation_speed = "fast"`、`dynamic_bg_shader = "waves"`、`perf_profile = "auto"`、`auto_refresh_rate = true`）。
       - **实机采样（非过热、非低电、DRM 模式正常）**：
         - DRM 显示模式：`1024x768p60`（正常）
         - 温度：`thermal_zone0 = 52426`（52.4°C，trip points `75000 / 85000 / 115000`，未触发热节流）；电池：`100% / Full`
         - 启动与进游戏时日志均显示：`cpu=performance@2016MHz`
         - **回到主菜单后实测**：
           - `cpu0..cpu3`: `gov=schedutil`，`cur=1008000`，**`scaling_max_freq=1008000`（被锁在 2.016 GHz 的 50%）**
           - `ff320000.gpu`: `gov=simple_ondemand`，`cur=300000000`（最低档），**`max_freq=400000000`（被锁在 900 MHz 的 44%）**
           - `dmc`: `gov=dmc_ondemand`，`cur=528000000`，**`max_freq=528000000`（最高 798 MHz）**
       - **排查线索（仅供上游参考，本轮未做源码修改）**：疑似主菜单/退出游戏后的 `perf_profile = "auto"` 省电挡位将 CPU/GPU/DMC 上限压得过低（CPU 1.0GHz / GPU 300–400MHz / DMC 528MHz），或动效/切页/`waves` 动态背景激活期间未做临时升频（boost），导致 UI 光栅化与动态着色器掉帧。建议上游排查菜单态频率上限与动效期间的升频策略（以及是否回退了此前的满帧优化）。
