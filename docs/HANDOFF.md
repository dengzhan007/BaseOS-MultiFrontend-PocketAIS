# BaseOS Handoff — PR #27 R3 实机复测（开机白灯 `bri=3` 单次完整呼吸）

- **Active Owner**: `Gemini-Web`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch / PR**: `feat/led-native-breath-transitions` / [PR #27](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/27)
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. PR #27 R3 微调说明

- **R2 现象**：开机白灯 `BOOT_WHITE_BRI = 2`（周期 `2.5s`）在进入前端 UI 时恰好处于**第 1.5 次呼吸**（刚跨过第 1 次暗谷进入第 2 次呼吸），导致白灯必须等第 2 次呼吸呼完（累计 `~5.0s`，呼吸两次）才切前端色。
- **R3 调整（`src/baseos-ledd.c`）**：
  - 将 `BOOT_WHITE_BRI` 调为 **`3`**（实测周期 **`4.0s`** = `2.0s` 渐亮 + `2.0s` 渐灭），`boot_fx_deadline_ms` 放宽至 `4500ms`。
  - 这样冷启进入前端 UI 时，白灯正处于**第 1 次呼吸的呼气末尾**，随后约 `0.3–1.0s` 抵达暗谷并立刻切入前端色——**从“呼吸两次（~5.0s）”缩减为“单次完整白灯呼吸（~4.0s）”**，且 `bri=3` 亮度更舒展醒目。
- **本地编译校验**：`gcc -O2 -Wall -Wextra -Werror` 通过。

---

## 2. 本轮实机复测任务（Antigravity 执行）

等待 `feat/led-native-breath-transitions` 最新 CI Run 编绿后，下载 `.aisupd` 刷机复测并回填下方第 3 节（将顶部 `Active Owner` 改回 `Gemini-Web` 后推送至 `feat/led-native-breath-transitions`）：

1. **[A/B 升级与安全校验]**：核对 SHA-256、manifest `build=`、Slot 切换与自动提交、`.aisupd` 自动清理，零触碰 eMMC / U-Boot。
2. **[P0 单次白灯呼吸验证（硬件呼吸 + 常亮）]**：冷启/重启实测，确认开机白灯**仅呼吸 1 次**（不再呼吸 2 次），在暗谷无缝切入前端色，零闪烁、零跳变。
3. **[P1 关机回归]**：确认 FluxUI 菜单「关机」仍保持屏灭灯灭、不跳白、无 `/data` ext4 journal recovery。（注：`baseos-reboot` 半关机假死已登记为独立 P0，合并 PR #27 后另开分支专攻。）

---

## 3. PR #27 R3 Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：[`51001474484`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51001474484)（4/4 job 全绿）/ `baseos-pocket-ais-update-156`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`92006400 bytes`，SHA-256 `1d8b6440af2717bb65cf69386bf1fb2953ed107f03682d34641ba9a469c5310b`，manifest `image-sha256` `16dd830c40ed4dae1d8606532c03387224e37c70f28d051d5486d635e4659696`）
- **Head / Merge Commit SHA**：head `bdcefee563498d9907d7b8a310f83784300a580b` / merge commit `5244313dbe51824907014fc58fcdf1c2112de0ba`（into `92794a067271981353d6e9cbe60eb2d77675094c`）
- **A/B 升级与校验摘要**：
  - Slot B（`LBA 819200`，`b7574269`）→ Slot A（`LBA 294912`，`5244313d`）；`trial: none (committed)`。
  - `.aisupd` 已自动清理；`/data/update/history` 追加 `16dd830c... 0.1.0-rk3562-alpha 5244313d...`；无 `last-failure`。
  - 升级前改用 `/usr/sbin/baseos-poweroff` 干净关机再开机触发升级；正常冷启耗时 **2.09–2.11 s**（Linux 前 `1.22 s` + Linux 到菜单 `0.87–0.89 s`）。
  - 全程未触碰 `/dev/mmcblk0` 与 TF 卡 U-Boot（LBA `64..32767`）；未推送 `main` 或合并 PR。
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | PASS | SHA-256、manifest `build=`、Slot B→A 切换与自动提交、`.aisupd` 清理全部通过，零触碰 eMMC / U-Boot。 |
| 2 | 开机单次白灯呼吸（硬件呼吸 + 常亮） | PARTIAL（已缩为 1 次 / 切色偏早） | 已不再呼吸 2 次，**但用户反馈「第一次没等完全熄灭就切颜色了」**。经多轮精测收敛（`4.0/4.2/4.4/4.6s` 粗扫 → `4.5s` 复测发现白灯已二次起亮 → `4350/4400/4450ms` 细扫 → `4350/4400ms` 切同频 `breath_g` 对比），用户最终确认：**`4350ms` 完美**（白灯刚好全灭、零闪烁无缝衔接 `breath_g`）。 |
| 3 | 关机屏灭灯灭 + `/data` 健康 | PASS | 用户确认 FluxUI 菜单「关机」正常（屏灭灯灭、不跳白）；最新启动 `dmesg` 显示 `/data`（`mmcblk1p3`）**无** ext4 journal recovery。另外实测期间「重启」连续复现 2 次既有 `baseos-reboot` 半关机假死（已登记为独立 P0），其强断电恢复期间 `baseos-boot.log` 曾出现 `11.07s` / `3.58s` 两次慢启及 `FAT-fs (mmcblk1p4): Volume was not properly unmounted` 提示。 |

- **根因与 R4 精修建议（已二次精测收敛为 `4350ms`）**：
  - 当前 `src/baseos-ledd.c` 中 **`k_breath_cycle_ms[3] = 4000`** 比实机最终精测暗谷 **`4350ms`** 短了 **350ms**；
  - 叠加 `breath_ms_to_trough()` 第 201 行 `phase >= cycle - 100` 会提前最多 **100ms** 触发切换（最早 `3900ms` 就切色，比实际暗谷早 **450ms**）。
  - 建议 R4 微调（`4500ms` 复测已证实白灯二次起亮，**`4350ms` 为最终拍板值**）：
    1. 将 `k_breath_cycle_ms[3]` 调为 **`4350`**、`k_breath_half_ms[3]` 调为 **`2175`**；
    2. 收紧或移除 `breath_ms_to_trough()` 在 boot handoff 时的 `-100ms` 提前容差（例如仅在 `phase <= 40` 或 `phase >= cycle - 20` 视作暗谷，确保等足暗谷后再切色）；
    3. `boot_fx_deadline_ms` 保持 `>= 4500ms`（如 `5000ms`）避免早于暗谷触发；
    4. （可选）按同法顺带复核 `bri=1/2/4` 是否有轻微 ±10% 偏差；目前实机 `breath` 模式 `bri=3` 以外未报异常。
- **放行建议 / 备注**：建议 `Gemini-Web` 合入上述 **`4350ms`** 精修后再放行合并 PR #27（合并后另开分支专攻 `baseos-reboot` 半关机假死 P0）。
