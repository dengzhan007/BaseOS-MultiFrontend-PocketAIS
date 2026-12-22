# BaseOS Handoff — PR #27 R2 实机复测与放行验收（摇杆灯校准后无级呼吸开机 + 屏灭灯灭关机）

- **Active Owner**: `Antigravity`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch / PR**: `feat/led-native-breath-transitions` / [PR #27](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/27)
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. PR #27 R2 改动摘要（基于实机标定结果定案）

已根据 R1 标定的 Pocket AIS MCU 线性呼吸周期（`bri 1..4` 分别对应 `1330 / 2500 / 4000 / 5700 ms`）与用户拍板方案（**开机白灯 `bri=2` + 关机方案 A 屏灭灯灭**）更新代码：

1. **`src/baseos-ledd.c`**：
   - 新增实测分档周期表：`k_breath_cycle_ms = {0, 1330, 2500, 4000, 5700}`、`k_breath_half_ms = {0, 665, 1250, 2000, 2850}`。
   - 开机白灯改以 **`BOOT_WHITE_BRI = 2`** 启动 `MODE_BREATH_W`（`~2.50s` 完整周期，贴合 `~2.1s` 冷启节奏，屏幕亮起即开始柔白呼吸）。
   - `breath_ms_to_trough()` 按当前 `cur_bri` 查表精准卡在 `0%` 暗谷交接前端色：
     - 目标为**硬件呼吸 / 彩虹呼吸**（`17..24`）：暗谷只切**一次**，零闪烁、零二次切换；
     - 目标为**常亮**（`1..7`）：暗谷切 `breath_<color>` 无级吸气至 `k_breath_half_ms[target_bri]` 波峰后无缝锁回静态色。
   - 关机/重启（**方案 A**）：`led_fade_out_and_power_off()` 直接 `led_power_off(ctx)`，取消 4 档阶梯降亮与单向 UART1 开环等谷，实现干脆的“屏灭灯灭”、无跳白、无相位漂移闪跳、不拖慢关机。
2. **`overlay/usr/share/baseos/power-quiesce.sh`**：
   - 将 `led_wait` 恢复为 `0.6s`（`-lt 6`）与屏幕同步收尾。
3. **本地编译校验**：`gcc -O2 -Wall -Wextra -Werror` 与 `sh -n` 均已通过。

---

## 2. 本轮实机验收任务（Antigravity 执行）

等待 `feat/led-native-breath-transitions` 最新 CI Run（`Build Pocket AIS (RK3562)`）编绿后，下载 `.aisupd` 产物推送至 Pocket AIS 执行 A/B 升级，并按以下清单完成实机验收；验收完毕后将结果回填至下方第 3 节，把顶部 `Active Owner` 改回 `Gemini-Web`，并推送回 `feat/led-native-breath-transitions`（**不要只发 PR 评论，请直接更新本文件**）：

1. **[A/B 升级与安全校验]**：核对 `.aisupd` SHA-256、manifest `build=` SHA、Slot 切换与自动提交、`.aisupd` 自动清理，全程零触碰 `/dev/mmcblk0` 与 TF 卡 U-Boot。
2. **[P0 开机无级呼吸 — 硬件呼吸模式（`bri = 1` 与 `bri = 2`）]**：
   - 在 FluxUI 将「摇杆灯效模式」设为「硬件呼吸」、选定非白色平台，冷启/重启实测：
   - 确认白灯在屏幕亮起后平滑无级渐亮→渐灭至暗谷（不再中途亮着被截断闪灭）→ 前端色从暗谷无缝无级渐亮并直接持续呼吸（零闪烁、零二次切换）。
3. **[P0 开机无级呼吸 — 常亮模式（`bri = 1` 与 `bri = 3`）]**：
   - 切回「常亮」模式冷启/重启实测：
   - 确认白灯平滑呼吸至暗谷 → 前端色无级渐亮至波峰后顺畅锁存为常亮（无明显亮度跳变）。
4. **[P0 关机/重启（方案 A：屏灭灯灭）]**：
   - 在「硬件呼吸」与「常亮」模式下分别从 FluxUI 菜单执行「关机」与「重启」：
   - 确认不跳白、无阶梯感、与屏幕黑屏干脆同步熄灭，无卡死、无 `/data` ext4 journal recovery。
5. **[回归]**：冷启耗时无回归、`baseos-emmc-bridge` 就绪、模拟器启动与存档正常。

---

## 3. PR #27 R2 Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：待填
- **Head / Merge Commit SHA**：待填
- **A/B 升级与校验摘要**：待填
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | 待填 | |
| 2 | 开机无级呼吸（硬件呼吸模式） | 待填 | |
| 3 | 开机无级呼吸（常亮模式） | 待填 | |
| 4 | 关机/重启（屏灭灯灭 + 稳定性） | 待填 | |
| 5 | 回归（冷启耗时 / eMMC 桥 / 模拟器） | 待填 | |

- **放行建议 / 备注**：待填
