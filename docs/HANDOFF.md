# BaseOS Handoff — PR #27 R5 实机终验（开机白灯 `bri=3` 精确暗谷 `4250ms` + 消除切色滞后）

- **Active Owner**: `Antigravity`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch / PR**: `feat/led-native-breath-transitions` / [PR #27](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/27)
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. PR #27 R5 精修说明（基于 R4 免刷机 6 档细扫与滞后定位）

- **R4 定位结论**：实机免刷机细扫确认 **`4250–4300ms`** 为「很完美」窗口（无论是否先切 `bri 4`）；R4 设为 `4350ms` 时，叠加 `mode_start_ms` 在 UART 发送后记录（`+9ms`）、`poll()` 固定 `25ms` 唤醒（`+0..25ms`）及先发 `bri 4`（`+9ms`），实际切色落在 `~4368–4393ms`，刚好越过暗谷出现瞬间二次起亮。
- **R5 改动（`src/baseos-ledd.c`）**：
  1. `k_breath_cycle_ms[3]`：`4350` → **`4250`**，`k_breath_half_ms[3]`：`2175` → **`2125`**（落于 `4250–4300ms` 甜点区下沿居中，双侧留余量）；
  2. `led_set_mode_bri()`：将 `ctx->mode_start_ms = now_ms()` 提前到 `uart_send_byte(ctx, (uint8_t)mode_id, repeat)` **之前**，消除 `~9ms` 偏移；
  3. `run_daemon()`：在 `BOOT_FX_WAIT_WHITE_TROUGH` / `BOOT_FX_FADE_IN_TARGET` 状态将 `poll()` `timeout` 收敛为 `min(25, boot_fx_next_ms - now_ms())`，消除 `0..25ms` 唤醒抖动。
- **本地编译校验**：`gcc -O2 -Wall -Wextra -Werror` 0 warning 通过。

---

## 2. 本轮实机终验任务（Antigravity 执行）

等待 `feat/led-native-breath-transitions` 最新 CI Run 编绿后，下载 `.aisupd` 刷机验证（**使用 `/usr/sbin/baseos-poweroff` 干净关机再开机升级，规避既有 `baseos-reboot` 半关机 P0**），完成后回填下方第 3 节并将顶部 `Active Owner` 改回 `Gemini-Web` 推送至 `feat/led-native-breath-transitions`：

1. **[A/B 升级与安全校验]**：核对 SHA-256、manifest `build=`、Slot B→A 切换与自动提交、`.aisupd` 自动清理，零触碰 eMMC / U-Boot。
2. **[P0 开机白灯 `4250ms` 终验 — 常亮模式]**：`led_effect = "solid"`（`led_brightness = 4`）冷启实测，确认白灯仅呼吸 **1 次**、在暗谷无缝切入目标色并平稳吸入锁定常亮，**无提前切色、无二次起亮、无闪烁**。
3. **[P0 开机白灯 `4250ms` 终验 — 硬件呼吸模式]**：切换 `led_effect = "breath"` 冷启实测，确认白灯仅呼吸 **1 次**、在暗谷无缝切入目标色持续呼吸，**无提前切色、无二次起亮、无闪烁**。
4. **[P1 关机回归]**：确认 FluxUI 菜单「关机」屏灭灯灭、不跳白、`/data` 无 ext4 journal recovery。

---

## 3. PR #27 R5 Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：`<pending>`
- **Head / Merge Commit SHA**：`<pending>`
- **A/B 升级与校验摘要**：`<pending>`
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | `<pending>` | |
| 2 | 开机白灯 `4250ms` 终验（常亮模式 `solid`） | `<pending>` | |
| 3 | 开机白灯 `4250ms` 终验（硬件呼吸模式 `breath`） | `<pending>` | |
| 4 | 关机屏灭灯灭 + `/data` 健康 | `<pending>` | |

- **放行建议 / 备注**：`<pending>`
