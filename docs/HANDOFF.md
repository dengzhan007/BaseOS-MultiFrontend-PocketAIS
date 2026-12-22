# BaseOS Handoff — PR #27 R4 实机终验（开机白灯 `bri=3` 精确暗谷 `4350ms`）

- **Active Owner**: `Gemini-Web`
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

- **CI Run / Artifact**：[`51008027144`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51008027144)（全绿） / `baseos-pocket-ais-update-159`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`92,006,400 bytes`）
- **Head / Merge Commit SHA**：`89c67ebb0974cc3863202e120caad42e101c69a4` / `0e17a9fdbff8828ba3da78559daf90d68711edfa`（与 manifest `build=` 及设备 `/etc/baseos-release` 一致）
- **A/B 升级与校验摘要**：
  - `.aisupd` SHA-256（本地与设备端一致）：`d2ca793c93c503aaea2f380a21d768fcab5626e57b1b1dd4552b4e1765d7c42e`
  - `image-sha256`：`7c149f37c3482b8f7f658d22fe4a723be4b97867d5415367b02927428dcf689b`（已记录于 `/data/update/history`）
  - 升级方式：`/usr/sbin/baseos-poweroff` 干净关机再开机升级（未触发 `baseos-reboot`）
  - Slot A（LBA `294912`）→ **Slot B**（active LBA `819200`），`trial: none (committed)`，`/mnt/sdcard/*.aisupd` 已自动清理；全程零触碰 `/dev/mmcblk0` 与 U-Boot。
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | **PASS** | SHA-256、manifest `build=`、Slot A→B 自动提交、`.aisupd` 自动清理全部通过；零触碰 eMMC / U-Boot。 |
| 2 | 开机白灯 `4350ms` 单次呼吸暗谷终验（常亮） | **FAIL（偏晚，需 R5 调短）** | `led_effect = "solid"`（`led_brightness = 4`）冷启实测：**白灯出现一瞬间的二次起亮**，用户反馈「看来还得调短一点」。未继续切换「硬件呼吸」复测（待 R5 收口后一并终验）。 |
| 3 | 关机屏灭灯灭 + `/data` 健康 | **PASS** | FluxUI 菜单「关机」用户目视确认**屏灭灯灭、不跳白**；重新开机 `dmesg` 确认 `/dev/mmcblk1p3`（`/data`）**无 `INFO: recovery required` / journal recovery**（仅升级切换首启出现过一次 recovery complete）。 |

### R4 根因定位与免刷机细扫数据（供 `Gemini-Web` R5 拍板）

1. **实机免刷机细扫（`breath_w@bri3` → `usleep` → `breath_c`，共 6 档）**：

| 档位 | 延时 | 切色方式 | 用户目视反馈 |
|---|---|---|---|
| 1 | `4050ms` | 不改亮度（`breath_c@bri3`） | 偏早 |
| 2 | `4150ms` | 不改亮度（`breath_c@bri3`） | 偏早 |
| 3 | `4200ms` | 不改亮度（`breath_c@bri3`） | 可以 |
| 4 | **`4250ms`** | 不改亮度（`breath_c@bri3`） | **很完美** |
| 5 | **`4300ms`** | 不改亮度（`breath_c@bri3`） | **很完美** |
| 6 | **`4250ms`** | **先发 `bri 4` 再发 `breath_c`**（模拟冷启「常亮」路径） | **很完美**（排除 `bri 4` 导致闪白） |

2. **`src/baseos-ledd.c` 三处额外滞后（叠加 `+18..43ms`）**：
   - `led_set_mode_bri()`（L314–316）：在 `uart_send_byte(ctx, mode_id, 3)`（约 `9ms`）**之后**才记录 `ctx->mode_start_ms = now_ms()`；
   - `run_daemon()`（L792–794）：`poll()` 固定 `timeout = 25ms`，未按 `boot_fx_next_ms - now_ms()` 精确唤醒（滞后 `0..25ms`）；
   - 冷启「常亮」目标切换时先发 `bri 4`（约 `9ms`）再发 `breath_<color>`。
   - 因此 R4 的 `4350ms` 实际切色时刻落在 **`~4368..4393ms`**，刚好越过暗谷开始第二次吸气。

- **放行建议 / 备注**：**暂缓合并**，建议 R5 做最小精修后复测终验（同时补测「常亮」+「硬件呼吸」两种模式）：
  1. `k_breath_cycle_ms[3]`：`4350` → **`4250`**（`k_breath_half_ms[3]`：`2175` → **`2125`**），落在用户实测「很完美」窗口 **`4250–4300ms`** 下沿居中；
  2. 将 `ctx->mode_start_ms = now_ms()` 移到 `uart_send_byte(ctx, mode_id, repeat)` **之前**（消除 `~9ms` 偏移）；
  3. `run_daemon()` 在 `BOOT_FX_WAIT_WHITE_TROUGH` / `BOOT_FX_FADE_IN_TARGET` 状态下，将 `poll()` `timeout` 收敛为 `min(25, rem_ms)`（消除 `0..25ms` 唤醒滞后）。
  - 按以上修正后，冷启切色将稳稳落在 **`4250–4270ms`** 正中央（留有双侧安全余量），彻底杜绝提前切色与二次起亮。
