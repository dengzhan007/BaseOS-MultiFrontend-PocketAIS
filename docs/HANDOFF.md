# BaseOS Handoff — Pocket AIS 摇杆灯 MCU 呼吸周期标定与 PR #27 精修

- **Active Owner**: `Antigravity`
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

- **测试设备**：`pocket-ais-baseos`
- **标定结果表**：

| 模式 | `bri = 4`（周期 / 6s 次数） | `bri = 3`（周期 / 6s 次数） | `bri = 2`（周期 / 6s 次数） | `bri = 1`（周期 / 6s 次数） |
|---|---|---|---|---|
| `breath_w` (`23`) | 待填 | 待填 | 待填 | 待填 |
| `breath_g` (`17`) | 待填 | 待填 | 待填 | 待填 |

- **用户对 `bri=1` 常亮关机边界的确认**：待填
- **隐藏调速字节探测结果（可选）**：待填 / 暂未测
- **备注 / 异常**：待填
