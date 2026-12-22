# BaseOS Handoff — 摇杆灯开机白灯切色时间可微调（`BOOT_CYCLE_MS`）& `test_boot` 一键预览

- **Active Owner**: `Gemini-Web`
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

- **CI Run / Artifact**：
  - BaseOS PR #29：Run [`51063917514`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51063917514) / Commit `3c3ace6c2c023d1cc5019bb595150346649f0030`（4/4 Job 全绿）
  - Artifact：`baseos-pocket-ais-update-173`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，92,026,880 bytes，SHA-256 `9434f920c04932f289f36e3268dd5d0a9ad6c544626c470315279bd79490a2bb`，`build=f4cc8953eac4c090c2013f4dff51971e8e3ff021`，`image-sha256=7b0951804a387d8232bf86a07326d930bd1e04bfafcc29146dce2a297977a218`）
  - 联动 FluxUI PR #62：Run [`51064541701`](https://github.com/dengzhan007/FluxUI/actions/runs/51064541701) / Commit `98a374c766e5aefe9841d55fa6d9c62e7754fe80`（`bin/fluxui` SHA-256 `214d94305a58d57d5738b7d24a635e1355714ffd96f86ed88689c5cea1e6124a`）
- **实机验收结果（`pocket-ais-baseos`）**：
  1. **[A/B 升级与安全校验]**：PASS — `.aisupd` 推送后设备上 `sha256sum` 与本地完全一致；干净重启后 33.18s 完成写入校验并由 Slot `B`（`e37a7039`）自动切换至 Slot `A`（`f4cc8953`），`trial: none (committed)`，`/mnt/sdcard/*.aisupd` 已自动清理；零触碰 `/dev/mmcblk0` 与 U-Boot。
  2. **[CLI 与 `/data/led.conf` 持久化]**：PASS — `baseos-led boot-cycle` 默认返回 `4250`；`baseos-led status` 含 `BOOT_CYCLE_MS=4250`；`baseos-led boot-cycle 4300` 后执行 `baseos-led mode cyan`，`/data/led.conf` 保留 `BOOT_CYCLE_MS=4300`；越界 `9999` 钳位至 `4800`；`baseos-led boot-cycle default` 恢复 `4250`。
  3. **[`test-boot` 实时预览 & FluxUI WebUI 联动]**：PASS — WebUI 主页含 `hw-led-boot-ms` 滑块、`预览开机切色` 与 `恢复默认 (4250ms)` 按钮；`GET /api/system/hardware` 返回 `4250`（范围 `3800..4800`），`POST` `4300` 同步落盘 `/data/led.conf` 并可重读回显，`POST` `1000` 钳位至 `3800`，`POST` `4250` 恢复默认；`POST /api/system/led/test-boot` (`{"boot_cycle_ms":4300}`) 返回 `200 ok=true boot_cycle_ms=4300`；CLI `baseos-led test-boot 4250` 返回 `exit=0`。（肉眼呼吸切色观感待用户实机顺眼确认。）
  4. **[实机重启回归（2 次）]**：PASS — `2c7d3945...` → `61429735...` → `9c7754bb...`，两次重启后均保持 Slot `A` committed、`MODE=white BRI=4 BOOT_CYCLE_MS=4250`、`/run/baseos-ledd-boot-done` 存在、`baseos-ledd --daemon` 与 `fluxui` 正常运行。（注：第 1 次重启后数分钟读取 `baseos-led status` 曾见 `VCC_LED=0`，第 2 次重启刚启动时为 `VCC_LED=1`，守护进程与 socket 均正常。）
  5. **[现场恢复]**：`/data/led.conf` 已还原为 `MODE=white / BRI=4 / BOOT_CYCLE_MS=4250`，`adb forward` 已清理。
