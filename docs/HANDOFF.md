# BaseOS Handoff — PR #27 R5 实机终验（开机白灯 `bri=3` 精确暗谷 `4250ms` + 消除切色滞后）

- **Active Owner**: `Gemini-Web`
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

- **CI Run / Artifact**：[`51010964345`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51010964345)（`run_number: 161`，4 个 job 全绿）/ `baseos-pocket-ais-update-161`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`92006400 bytes`，SHA-256 `ef03343e522bc52ace13108f83be31d9a229fa8e8be0bcc7c1224a1e1dec6932`；解压 `rootfs.img` SHA-256 `792d9ed913dacf5bb373977f3f1577484162c9e13183f00b360aca53922faf7c` 与 manifest `image-sha256` 一致）
- **Head / Merge Commit SHA**：branch head `8b6a904148bc290249be6ad470392d1ff61ffe58` / manifest `build=dd9b307e398db1f0c0387e02e28da7f53184d548`
- **A/B 升级与校验摘要**：主机与实机 `.aisupd` SHA-256 一致；通过 `/usr/sbin/baseos-poweroff` 干净关机再开机升级（该次 `/data` 无 journal recovery），**Slot B (`LBA 819200`) → Slot A (`LBA 294912`)**，`BASEOS_BUILD=dd9b307e398db1f0c0387e02e28da7f53184d548`，`trial: none (committed)`（`update to 0.1.0-rk3562-alpha confirmed`），`/data/update/history` 已记录 `792d9ed9... dd9b307e...`，`.aisupd` 已自动清理（`payload: none on the card`）；全程零触碰 `/dev/mmcblk0` 与 TF 卡 U-Boot。
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | **PASS** | SHA-256 双端与解压 `image-sha256` 全匹配，Slot B→A 自动提交，`.aisupd` 自动清理，零触碰 eMMC / U-Boot |
| 2 | 开机白灯 `4250ms` 终验（常亮模式 `solid`） | **PASS** | `led_effect = "solid"`、`led_brightness = 4` 升级后重启实测，用户反馈「**开机了 非常完美**」 |
| 3 | 开机白灯 `4250ms` 终验（硬件呼吸模式 `breath`） | **PASS** | 经 WebUI API（`POST /api/system/hardware`）切为 `led_effect = "breath"`、`led_brightness = 4` 并确认落盘后冷启实测，用户反馈「**呼吸正常**」 |
| 4 | 关机屏灭灯灭 + `/data` 健康 | **FAIL / PARTIAL** | **关机未跳白**；但从 FluxUI 菜单「关机」触发了**半关机假死**：用户反馈「**和关机一样，屏幕、摇杆灯、电源灯都不亮，只是需要长按电源键5、6秒关机才能再次开机**」。下次开机 `dmesg` 实测 `mmcblk1p3` (`/data`) 触发 **ext4 journal recovery**（`[2.038289] INFO: recovery required on readonly filesystem` → `[4.278511] recovery complete`），`uboot.charge` 为 `usb-mv:23,dc-valid:0,sys-sts:2,on-src:128,online:0,return:0` |

- **放行建议 / 备注**：
  - **PR #27 R5 的 LED 核心目标已全部达标**：常亮（`solid`）与硬件呼吸（`breath`）冷启 `4250ms` 暗谷交接均已目视通过，关机不再跳白。
  - **建议**：在用户明确批准后**可先放行合并 PR #27**；同时**单独开 P0 单**排查关机半假死（FluxUI 菜单「关机」调用链 `crates/flux-app/src/ui/sysinfo.rs:exec_power_command("/usr/sbin/baseos-poweroff")` vs `adb shell 'nohup /usr/sbin/baseos-poweroff'`，以及 `power-quiesce.sh` / RK817 PMIC `DEV_OFF` 断电路径）。备注：已核对 R5 `src/baseos-ledd.c` 中 `led_fade_out_and_power_off()` 仅直接调用 `led_power_off(ctx)`，无阻塞逻辑；此前用 `adb shell 'nohup /usr/sbin/baseos-poweroff'` 关机后开机 `/data` 无 ext4 journal recovery。
  - **次要文档备注**：PR #27 描述正文仍保留早期 R1 的 `power-quiesce.sh led_wait 2.5s` / 关机等暗谷表述，而实际 R5 代码为 `led_wait -lt 6`（`0.6s`）配 `led_power_off(ctx)`（与现行实现一致，建议合并前顺手更新 PR 描述或留档即可）。
