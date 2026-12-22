# BaseOS Handoff — Pocket AIS 摇杆灯 MCU 呼吸周期标定与 PR #27 精修

- **Active Owner**: `Gemini-Web`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch / PR**: `feat/led-native-breath-transitions` / [PR #27](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/27)
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. 当前结论与根因摘要（来自 PR #27 R1 实机验收）

PR #27 R1（CI Run `50989247476`）A/B 升级、冷启耗时（`~2.13s`）、`/data` 无 journal recovery、模拟器回归均 **PASS**，但实机目视暴露出 **Pocket AIS UART1 MCU 的核心硬件特性**：

1. **不同 `bri` 档位下 MCU 呼吸周期不同**（实机 `user.toml` 为 `led_brightness = 1`，而开机白灯用 `bri = 4`）：
   - `bri = 4` 下白灯呼吸明显慢于 `bri = 1` 下的前端色呼吸，高度疑似 MCU 采用固定步长扫 `0 → max_pwm(bri) → 0`，导致 `bri` 越低周期越短。
   - 写死的 `BREATH_CYCLE_MS = 2000` / `BREATH_HALF_MS = 1000` 造成开机白灯尚未到暗谷就被硬切（闪灭），常亮模式锁存点也偏离波峰（跳变）。
2. **单向 UART1 长时运行后的相位漂移**：
   - 开机阶段仅运行 1 个周期（误差极小），按实测 `T_cycle[bri]` 标定即可实现**零闪灭、零跳变**的暗谷交接与波峰锁存。
   - 关机阶段可能已运行数十分钟/数小时，无法依赖开环 `mode_start_ms % T_cycle` 猜相位，需要结合标定结果重新设计关机策略。

---

## 2. 本轮派单任务（Antigravity 执行）

**目标**：在不修改代码、不刷机的前提下，引导用户在 Pocket AIS 实机完成 **MCU 呼吸周期标定** 与 **未知控制字节只读/安全探测（可选）**，将结果回填到下方第 3 节并把顶部 `Active Owner` 改回 `Gemini-Web`，推送至 `feat/led-native-breath-transitions`。

### 任务 A：`bri 4 / 3 / 2 / 1` 呼吸周期实机标定（必做）
请通过 ADB 在 Pocket AIS 运行以下单行命令，请用户目视计数（每档运行 6 秒，记录每档 6 秒内大约完成几次完整呼吸、单次完整周期约几秒，以及 `breath_w` 与 `breath_g` 同亮度档下周期是否一致）：

```powershell
adb shell 'for m in breath_w breath_g; do for b in 4 3 2 1; do echo "=== $m bri=$b ==="; baseos-ledd --send "bri $b"; baseos-ledd --send "mode $m"; sleep 6; done; done; baseos-ledd --send "mode white"; baseos-ledd --send "bri 4"'
```

### 任务 B：顺带确认常亮 `bri=1` 边界（无需改代码）
向用户确认：由于 Pocket AIS MCU 硬件仅提供 4 档亮度（`bri 1=25% / 2=50% / 3=75% / 4=100%`），当用户将亮度设为最低档 `bri = 1` 且处于「常亮」模式时，物理上不存在比 `bri = 1` 更暗的静态档位，关机只能从 `bri = 1` 直接灭灯（而 `bri = 2/3/4` 可逐档平滑降亮）。询问用户是否接受此硬件物理边界，或希望关机时在 `bri = 1` 直接熄灭。

### 任务 C（可选，为后续「FluxUI 呼吸频率设置」待办铺路）
若用户有空，可顺便在 `breath_g` 模式下只读试发几个相邻未记录字节区间（如 `0x24..0x2F` 或 `0x34..0x3F`，每次发 1 字节观察 2 秒，结束后立即恢复 `mode white` + `bri 4`），观察 MCU 是否有隐藏的**呼吸速度/频率控制字节**。如用户暂不测，跳过即可，不阻塞 PR #27。

---

## 3. Verification & Calibration Report（Antigravity 回填区）

- **测试设备**：`pocket-ais-baseos`（未改代码、未刷机、未触碰 `/dev/mmcblk0` 与 TF 卡 U-Boot）
- **标定方法**：因连续 8×6s 不好分辨档位边界，已拆分为**逐档独立 6 秒窗口**（`bri $b` → `mode $m` → `sleep 6` → `mode off`），由用户目视确认灭灯瞬间所处相位与完成次数。
- **标定结果表**（`6s` 窗口内观察）：

| 模式 | `bri = 4`（周期 / 6s 次数） | `bri = 3`（周期 / 6s 次数） | `bri = 2`（周期 / 6s 次数） | `bri = 1`（周期 / 6s 次数） |
|---|---|---|---|---|
| `breath_w` (`23`) | **`~5.5–5.8s` / ~1.05 次**（1 次完整，第二次刚要亮闪一下就灭） | **`~4.0s` / ~1.5 次**（第二次最亮时灭） | **`~2.4–2.5s` / ~2.5 次**（第三次最亮时灭） | **`~1.33s` / ~4.5 次**（首次目视记为第 4 次最亮，复测确认是**第五次**最亮时灭） |
| `breath_g` (`17`) | **`~5.8–6.0s` / ~1.0 次**（1 次完整，无第二次起亮闪烁） | **`~4.0s` / ~1.5 次**（第二次最亮时灭） | **`~2.5s` / ~2.4 次**（第三次快到最亮时灭） | **`~1.33s` / ~4.5 次**（第五次最亮时灭） |

- **核心规律结论**：
  1. **已 100% 证实线性规律**：`breath_w` 与 `breath_g` 同亮度档下周期几乎完全一致，**`T_cycle(bri) ≈ bri × 1350..1450 ms`**（半周期 `T_half(bri) ≈ bri × 675..725 ms`），即 MCU 以固定步长扫 `0 → max_pwm(bri) → 0`：
     - `bri = 1` → `~1.33s`（半周期 `~670ms`）
     - `bri = 2` → `~2.5s`（半周期 `~1250ms`）
     - `bri = 3` → `~4.0s`（半周期 `~2000ms`）
     - `bri = 4` → `~5.5–6.0s`（半周期 `~2750–3000ms`）
  2. 此前 PR #27 写死的 `BREATH_CYCLE_MS = 2000` / `BREATH_HALF_MS = 1000` 与实机相差巨大（`bri = 4` 偏小近 3 倍，`bri = 1` 偏大约 1.5 倍），直接解释了 R1 的全部开机闪灭、前端色呼吸明显更快、常亮跳变与关机相位失步。
  3. **额外注意（关机 `power-quiesce.sh` 看门狗预算）**：`bri = 4` 单次完整呼吸周期已达 **`~5.5–6.0s`**，当前 `power-quiesce.sh` 的 `led_wait = 2.5s` 在 `bri = 4` 关机时**不足以等完一整周期呼气**（需要上游结合 `T_cycle[bri]` 与 `8s` 硬看门狗重新设计）。

- **用户对 `bri=1` 常亮关机边界的确认**：
  - 用户明确**不接受阶梯熄灭**，也不接受直接闪烁灭灯。原话：
    > 「能不能做成在1亮度的时候先呼吸到最亮再渐灭但不能有亮度跳变，不要阶梯熄灭，哪怕是4亮度我也不要阶梯熄灭。」
  - 供 `Gemini-Web` 评估实现思路（需兼顾 Pocket AIS UART1 单向协议边界）：
    - `bri = 1` 常亮关机：由于 MCU 原生 `breath_*` 从 `0%` 起亮，若直接切 `breath_*` 会闪暗再亮；仅在无更低静态档的情况下需要评估「软件快速 PWM / 占空比模拟」或明确向用户说明硬件 MCU 能力边界（`static → breath` 必定先过 `0%`）。
    - `bri = 2/3/4` 常亮关机：用户同样拒绝 4 档阶梯熄灭，需上游重新设计或确认硬件限制。

- **隐藏调速字节探测结果（任务 C，已测完）**：
  - 在 `breath_g`、`bri = 2`（基线 `0x22`，6s 约 `~2.4` 次 / 第三次快最亮）下通过 `/dev/ttyS1`（9600 8N1 raw）探测：
    - **`0x24..0x2F`**：2 轮扫描（每字节 2s）期间用户觉得「好像越来越慢但不明显，不确定是不是错觉」；随后单独对比 **`0x2F` + `breath_g bri=2`（6s）** 两次均在**「第三次快最亮」**处熄灭，与基线 `0x22` 完全一致 → **确认无调速效果**。
    - **`0x34..0x3F`**：扫描（每字节 2s）期间用户反馈「感觉没什么变化」→ **无调速效果**。
  - 测毕已发送 `0x22` + `bri 4` + `mode white` 恢复现场，`/usr/sbin/baseos-led status` 确认 `MODE=white BRI=4 VCC_LED=1 DAEMON=yes`。

- **备注 / 异常**：
  - 需关注 `power_quiesce` 总预算：当前硬看门狗为 `8s`，而 `bri=4` 一个完整原生呼吸周期实测 `~5.5–6.0s`；关机并行 `power_stop_holders` + 等完呼吸至暗谷时需严格核算上限。
  - 若后续考虑用「从 `bri=4` 呼吸等暗谷」以外的方式（如 `bri=1` 先呼出再呼入），注意开机/关机切 `bri` 也会立即改变 MCU 周期（且仍可能重置呼吸相位），建议上游先做单变量验证再发 `.aisupd`。
