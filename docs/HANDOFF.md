# BaseOS Handoff — 摇杆灯开机白灯切色时间可微调（`BOOT_CYCLE_MS`）& `test_boot` 一键预览

- **Active Owner**: `Antigravity`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`（联动 `dengzhan007/FluxUI` 同名分支 `feat/led-boot-cycle-tuning`）
- **Branch**: `feat/led-boot-cycle-tuning`
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. 本次改动摘要

1. **`src/baseos-ledd.c`**（本地 `gcc -O2 -Wall -Wextra -Werror` 零警告通过）：
   - `/data/led.conf` 新增可选配置项 `BOOT_CYCLE_MS`（默认 `4250`，钳位范围 `3800..4800` ms），用于兼容不同 Pocket AIS 机身摇杆灯 MCU 内部 RC 晶振频偏。
   - 新增 socket 指令：
     - `boot_cycle <ms>`：热更新守护进程内存中的 `cfg_boot_cycle_ms`（`3800..4800`）。
     - `test_boot [ms]`：免重启实时触发一次「开机白灯 `bri=3` 单次呼吸 → 谷底无缝切回当前活跃颜色/灯效」预览。
   - 将 `breath_ms_to_trough()` 谷底宽容窗口从 `40ms` 适度放宽到 `120ms`，避免冷启动略慢越过 4.25s 边界时偶发触发第 2 轮白灯呼吸。
2. **`overlay/usr/sbin/baseos-led`**（`sh -n` + `./tools/test-offline-runtime.sh` 全绿）：
   - `load_cfg()` / `save_cfg()` 完整读取并保留 `BOOT_CYCLE_MS`（执行 `mode`/`bri` 不会覆盖丢失）。
   - 新增 `baseos-led boot-cycle [3800-4800|default]`、`baseos-led test-boot [ms]`，并在 `baseos-led status` 输出 `BOOT_CYCLE_MS=`。

---

## 2. 本轮实机验证任务（Antigravity 执行，与 FluxUI 同名分支联动）

等本分支 CI 编绿后，下载 `.aisupd` 正常 A/B 升级（PR #28 已合入 `main`，可直接干净重启），并与 `FluxUI` `feat/led-boot-cycle-tuning` 联动完成以下验收，完成后回填下方第 3 节并将 `Active Owner` 改回 `Gemini-Web`：

1. **[A/B 升级与安全校验]**：核对 SHA-256、A/B 槽位自动提交、`.aisupd` 自动清理，零触碰 eMMC / U-Boot。
2. **[CLI 与 `/data/led.conf` 持久化]**：
   - `baseos-led boot-cycle` 默认返回 `4250`，`baseos-led status` 含 `BOOT_CYCLE_MS=4250`；
   - `baseos-led boot-cycle 4300` 后执行 `baseos-led mode cyan`，确认 `/data/led.conf` 仍保留 `BOOT_CYCLE_MS=4300`；
   - `baseos-led boot-cycle default` 恢复 `4250`。
3. **[`test-boot` 实时预览 & FluxUI WebUI 联动]**：
   - 验证 `baseos-led test-boot 4250` 及 FluxUI WebUI 滑块保存 +「预览开机切色」+「恢复默认」全链路生效，白灯单次呼吸后在谷底无缝切回当前 FluxUI 颜色/灯效。
4. **[实机重启回归]**：重启 2 次确认开机白灯单次呼吸切色顺滑、无双呼吸、关机无跳白。

---

## 3. Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：待回填
- **实机验收结果**：待回填
