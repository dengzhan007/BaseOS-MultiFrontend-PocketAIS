# BaseOS Handoff — PR #27 R2 实机复测与放行验收（摇杆灯校准后无级呼吸开机 + 屏灭灯灭关机）

- **Active Owner**: `Gemini-Web`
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

- **CI Run / Artifact**：[`50998322967`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/50998322967)（4/4 job 全绿）/ `baseos-pocket-ais-update-153`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，`92006400 bytes`，SHA-256 `d5098d8835b06adc5c1558c76ad354157a95db89dbd94c4d2ba103e5d0f857b3`，manifest `image-sha256` `90fa4dcf309d8ffd600fd1b5d6d86a36291495c56f0f6fbd8752f9e7aa56d83a`）
- **Head / Merge Commit SHA**：head `8a723e2202090ab440fb56585f70d5e54cafd121` / merge commit `b7574269e6c2bf017dd267d44d22c0d164524532`（into `92794a067271981353d6e9cbe60eb2d77675094c`）
- **A/B 升级与校验摘要**：
  - Slot A（`LBA 294912`，`5598d842`）→ Slot B（`LBA 819200`，`b7574269`）；`trial: none (committed)`。
  - `baseos-boot.log` 记录 `3.61 update: installing ...` → `46.43 update: ... written and checked; restarting into it` → `0.79 update: update to 0.1.0-rk3562-alpha confirmed`。
  - `.aisupd` 已自动清理；`/data/update/history` 追加 `90fa4dcf... 0.1.0-rk3562-alpha b7574269...`；无 `last-failure`。
  - 实机 `/usr/share/baseos/power-quiesce.sh` 第 136 行已确认为 `led_wait -lt 6`（0.6s 上限）。
  - 全程未触碰 `/dev/mmcblk0` 与 TF 卡 U-Boot（LBA `64..32767`）；未推送 `main` 或合并 PR。
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | PASS | SHA-256、manifest `build=`、Slot A→B 切换与自动提交、`.aisupd` 清理全部通过，零触碰 eMMC / U-Boot。 |
| 2 | 开机无级呼吸（硬件呼吸模式） | PASS | 用户实测 PASS，无闪烁、无二次切换，呼吸频率与常亮模式测试一致。 |
| 3 | 开机无级呼吸（常亮模式） | PASS（附节奏反馈） | 无明显亮度跳变，锁存平滑；用户反馈「呼吸了两次，一次半的时候进入前端 UI」（供上游评估是否微调白灯 `BOOT_WHITE_BRI` 或交接节奏）。 |
| 4 | 关机/重启（屏灭灯灭 + 稳定性） | PARTIAL（灯效 PASS / 重启 FAIL） | **熄灯本身正常**（屏灭灯灭、不跳白、无阶梯感）。但**「重启」表现为半关机假死**：屏幕与灯全灭，既未重启也未完全断电，需长按电源键强断电后再长按开机（该现象在升级前 `5598d842` 执行 `adb shell 'sync; /usr/sbin/baseos-reboot &'` 时已复现，**非 PR #27 R2 新引入**，属既有 `baseos-reboot` / RK3562 `reboot -f` 问题）。强制断电后下次启动出现 `/data` ext4 journal recovery（`+1.56s`），`/mnt/sdcard` 提示 `FAT-fs (mmcblk1p4): Volume was not properly unmounted`。 |
| 5 | 回归（冷启耗时 / eMMC 桥 / 模拟器） | PASS | 正常冷启总耗时 **2.11–2.16 s**（Linux 前 `1.22 s` + Linux 到菜单 `0.89–0.94 s`，升级前 `2.11–2.23 s`，无回归）；强制断电恢复那次为 `4.26 s`（`1.30 s + 2.96 s`，由 ext4 journal recovery 引起）。`baseos-emmc-bridge`（`/run/emmc-sys`）正常就绪，模拟器启动与存档用户实测 **PASS**。 |

- **放行建议 / 备注**：
  - **PR #27 R2 摇杆灯改动本身达标可放行**（待用户确认是否合并），开机无级呼吸衔接与关机屏灭灯灭均符合预期；第 1 项「呼吸了两次，一次半进 UI」可视体验偏好另议。
  - **建议另开 P0 排查 `baseos-reboot` 半关机假死**：在 `5598d842` 与 `b7574269` 均复现（屏幕灯全灭但未断电、未重启，需长按电源键强关后再长按开机）。强断电后的异常启动 `cmdline` 含 `mode:11,detect-ms:0,rk817:33136,sys-before:2,usb-input:64,power-en:2,powerpath:210,usb-mv:23,dc-valid:0,sys-sts:2,on-src:128,online:0,return:0`，且引发 `/data` ext4 journal recovery 与 `FAT-fs` 脏卷提示。建议上游排查 `overlay/usr/sbin/baseos-reboot` 中 `busybox reboot -f`（及 `power-quiesce.sh` 的 USB/RK817 清理顺序）在 Pocket AIS RK3562 上的真机复位行为。
  - 另外 `baseos-boot.log` 中仍存在既有提示：`WARNING: frontend path map could not be applied for fluxui--pocket-ais`（非本 PR 引入）。
