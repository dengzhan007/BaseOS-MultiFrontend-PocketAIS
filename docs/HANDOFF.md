# Pocket AIS FluxOS Run #482 + FluxUI PR #162 实机验收交接单

- **Current Owner**: `Antigravity`（负责下载 Run #482 整合固件、A/B OTA 刷机、6 项真机联合验收并回填本文件）
- **Active Build**:
  - `dengzhan007/FluxOS` Actions **Run #482**（`main @ 46f4b8d93f7c58cea29b45f261dc1c5ce9225441`，含 [PR #167](https://github.com/dengzhan007/FluxOS/pull/167)，[Actions Run #482](https://github.com/dengzhan007/FluxOS/actions/runs/52668804149)）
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
- **验收日期**：`TBD`
- **实刷固件**：Run #482（`BASEOS_BUILD=...`）
- **eMMC 写计数（`/sys/block/mmcblk0/stat` 第 5–8 列）**：`TBD`
- **各项结果**：
  1. OTA 刷入 / override 清理 / eMMC 零写入：`TBD`
  2. `.seeded-rocknix-v3` 对称双目录自动迁移：`TBD`
  3. 摇杆灯方案 A（5 档连续 + A 一键开关）：`TBD`
  4. `HOME + A` 显示面板首次唤出即显：`TBD`
  5. 3 档画面比例 + FC/SFC 真全屏保持比例 + 双套遮罩热切换：`TBD`
  6. 对称双目录自定义样式/单游戏自动识别抽测：`TBD`

### 详细记录与问题反馈
- （待 Antigravity 实机验收后回填）
