# BaseOS Handoff — P0 R1 实机验收（RK817 静态 PMIC 工具 + `power-quiesce.sh` 关机/重启加固）

- **Active Owner**: `Antigravity`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch**: `fix/p0-poweroff-reboot-hang`
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. 根因定位与 P0 R1 修复清单

基于上一轮免刷机诊断定位的实锤缺陷，本次 R1 修复如下：

1. **新增静态 C 工具 `src/baseos-rk817-pmic.c`（`/usr/sbin/baseos-rk817-pmic`）**：
   - 直接走 `/dev/i2c-0` `I2C_SLAVE_FORCE(0x20)` + `I2C_SMBUS_BYTE_DATA` ioctl，零外部依赖，彻底替代此前因 Alpine `busybox-static` 缺失 `i2c*` applet 而 100% 空跑的 `i2cset`/`i2cget`。
   - 支持 `--clear-only`（清 `0x99`/`0xa4` `POWER_EN_SAVE0/1`）、`--poweroff`（清位 + `sync` + 置位 `0xf4` bit0 `DEV_OFF`）、`--status`（打印三个寄存器值），所有失败显式写入 `/dev/kmsg` 与 `stderr`。
2. **更新 `overlay/usr/sbin/baseos-rk817-poweroff-prep`**：改为直接 `exec /usr/sbin/baseos-rk817-pmic "$@"`。
3. **清理构建脚本（`build-tools.sh` / `build-rootfs.sh`）**：编译并安装静态 `baseos-rk817-pmic`，同时**删除 `build-rootfs.sh` 中失效的 `i2cdetect`/`i2cdump`/`i2cget`/`i2cset` BusyBox 软链**。
4. **加固 `overlay/usr/share/baseos/power-quiesce.sh`**：
   - `power_holders()` 扩展检查 `/proc/<pid>/root` 并匹配 `/run/emmc-sys*`，关机/重启前干净终止 `chroot /run/emmc-sys` 内的 `smbd` 等遗留进程（避免持住 `/dev/dma_heap/system-uncached`）；
   - 解绑 USB gadget 前先 `/sbin/ip link set wlan0 down` 静默 Wi-Fi 链路，规避 `aic8800_fdrv` 关机竞态；
   - 解绑任意活跃 `UDC`（如 `g1/UDC`）后统一等待 `0.15s` 收敛，再 `sync` + `remount,ro`，并输出 `baseos: power_quiesce done` 到 `/dev/kmsg`。
5. **本地校验**：`gcc -O2 -Wall -Wextra -Werror` 编译 `src/baseos-rk817-pmic.c` 通过，`sh -n` 与 `./tools/test-offline-runtime.sh` 全绿。

---

## 2. 本轮实机验收任务（Antigravity 执行）

等待 `fix/p0-poweroff-reboot-hang` 最新 CI Run 编绿后，下载 `.aisupd` 刷机验证，回填下方第 3 节并将 `Active Owner` 改回 `Gemini-Web` 推送至 `fix/p0-poweroff-reboot-hang`：

1. **[A/B 升级与安全校验]**：核对 SHA-256、manifest `build=`、Slot A→B 切换与自动提交、`.aisupd` 自动清理，零触碰 eMMC / U-Boot。
2. **[P0 RK817 PMIC 实效验证]**：
   - 确认失效软链已清除（`which i2cset` 为空）；
   - 开机后运行 `/usr/sbin/baseos-rk817-pmic --status`，确认 `rcS:131` 已真正将 **`save0=0x00 save1=0x00`**（对比此前始终残留 `0x7f`/`0x07`），且 `dmesg | grep rk817-pmic` 可见 `cleared POWER_EN_SAVE0/1`。
3. **[P0 FluxUI 菜单「关机」连续 3 次压测（拔 USB）]**：每次从 FluxUI 菜单触发「关机」，确认屏/灯干净熄灭、物理断电（短按电源键即可正常开机，无需长按 5–6s）、下次开机 `dmesg` 确认 `off=0x08` 且 `/data`（`mmcblk1p3`）**无** ext4 journal recovery。
4. **[P0 FluxUI 菜单「重启」连续 3 次压测（拔 USB + 插 USB 各测）]**：确认每次都能干净重启进入前端 UI，无半关机假死、`/data` 无 ext4 journal recovery。
5. **[P1 LED 回归]**：确认开机单次白灯呼吸（`4250ms`）与关机不跳白无回归。

---

## 3. P0 R1 Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：`<pending>`
- **Head / Merge Commit SHA**：`<pending>`
- **A/B 升级与校验摘要**：`<pending>`
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | `<pending>` | |
| 2 | RK817 PMIC `--status`（`save0=0x00 save1=0x00`）与清理失效 `i2c*` 软链 | `<pending>` | |
| 3 | FluxUI 菜单「关机」连续 3 次（拔 USB） | `<pending>` | |
| 4 | FluxUI 菜单「重启」连续 3 次（拔 USB / 插 USB） | `<pending>` | |
| 5 | 开机白灯与关机不跳白回归 | `<pending>` | |

- **放行建议 / 备注**：`<pending>`
