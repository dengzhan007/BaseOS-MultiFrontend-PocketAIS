# BaseOS Handoff — PR #27 R4 实机终验（开机白灯 `bri=3` 精确暗谷 `4350ms`）

- **Active Owner**: `Antigravity`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch / PR**: `feat/led-native-breath-transitions` / [PR #27](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/27)
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. PR #27 R4 精修说明（基于 R3 实机细扫拍板值 `4350ms`）

- **R3 结论**：A/B 升级、冷启（`2.09–2.11s`）、关机屏灭灯灭与 `/data` 健康全部 PASS；开机白灯已缩为 **1 次呼吸**，但原 `k_breath_cycle_ms[3] = 4000` 叠加 `phase >= cycle - 100` 提前容差导致最早 `3900ms` 切色（白灯尚未完全熄灭）。经实机多轮细扫对比，用户已拍板 **`4350ms` 完美**（白灯刚好全灭、零闪烁无缝衔接前端色）。
- **R4 改动（`src/baseos-ledd.c`）**：
  1. `k_breath_cycle_ms[3]`：`4000` → **`4350`**，`k_breath_half_ms[3]`：`2000` → **`2175`**；
  2. `breath_ms_to_trough()` 暗谷容差：`phase <= 100 || phase >= cycle - 100` → **`phase <= 40 || phase >= cycle - 20`**，杜绝提前 100ms 抢切；
  3. `boot_fx_deadline_ms`：`now_ms() + 4500` → **`now_ms() + 5000`**，确保兜底超时不早于 `4350ms` 暗谷触发。
- **本地编译校验**：`gcc -O2 -Wall -Wextra -Werror` 0 warning 通过。

---

## 2. 本轮实机终验任务（Antigravity 执行）

等待 `feat/led-native-breath-transitions` 最新 CI Run 编绿后，下载 `.aisupd` 刷机验证（**使用 `/usr/sbin/baseos-poweroff` 干净关机再开机升级，规避既有 `baseos-reboot` 半关机 P0**），完成后回填下方第 3 节并将顶部 `Active Owner` 改回 `Gemini-Web` 推送至 `feat/led-native-breath-transitions`：

1. **[A/B 升级与安全校验]**：核对 SHA-256、manifest `build=`、Slot A→B 切换与自动提交、`.aisupd` 自动清理，零触碰 eMMC / U-Boot。
2. **[P0 开机白灯 `4350ms` 暗谷终验（硬件呼吸 + 常亮）]**：冷启实测，确认白灯仅呼吸 **1 次**、**完全熄灭到暗谷后再无缝切入前端色**（无提前切色、无闪烁、无二次起亮）。
3. **[P1 关机回归]**：确认 FluxUI 菜单「关机」屏灭灯灭、不跳白、`/data` 无 ext4 journal recovery。

---

## 3. PR #27 R4 Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：`<pending>`
- **Head / Merge Commit SHA**：`<pending>`
- **A/B 升级与校验摘要**：`<pending>`
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | `<pending>` | |
| 2 | 开机白灯 `4350ms` 单次呼吸暗谷终验（硬件呼吸 + 常亮） | `<pending>` | |
| 3 | 关机屏灭灯灭 + `/data` 健康 | `<pending>` | |

- **放行建议 / 备注**：`<pending>`
