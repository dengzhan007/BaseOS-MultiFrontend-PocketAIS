# BaseOS Handoff — P0 R1 实机验收（RK817 静态 PMIC 工具 + `power-quiesce.sh` 关机/重启加固）

- **Active Owner**: `Gemini-Web`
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

- **CI Run / Artifact**：Run [`51017326510`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51017326510)（4/4 job 全绿）/ `baseos-pocket-ais-update-164`（artifact id `17530700075`，`.aisupd` SHA-256 `9ccdf5313002b06282df80f70dcbb8fff06494070913b82cac8d82734f9d8a47`）
- **Head / Merge Commit SHA**：Head `8f21fb01db1fa77157d6cdbfbd5c4a18d1e2cfd2` / PR merge `build=4dd5b3c217f0623d833e052397584c4c4de0f30a`（`image-sha256=a04d7a1b91f26384cf3da814ceb56e9a169cb07ad52752704ce61baf907cafd8`）
- **A/B 升级与校验摘要**：升级前 Slot A（`dd9b307e...`, LBA `294912`）→ 写入校验 35s → 切至 Slot B（`4dd5b3c2...`, LBA `819200`）并自动 `confirmed`、`trial: none (committed)`、`.aisupd` 自动删除；零触碰 `/dev/mmcblk0` 与 TF 卡 U-Boot。
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | **PASS** | `baseos-update status` 确认 `version: 0.1.0-rk3562-alpha (4dd5b3c2...)`、`slot: B (active LBA 819200)`、`trial: none (committed)`、`payload: none on the card`；正常启动 `2.08–2.20s`。 |
| 2 | RK817 PMIC `--status`（`save0=0x00 save1=0x00`）与清理失效 `i2c*` 软链 | **PASS** | `/usr/sbin/i2c*` 已清除（`which i2cset i2cget` 为空）；`/usr/sbin/baseos-rk817-pmic`（67,176B 静态）正常执行，`--status` 实测 `save0=0x00 save1=0x00 sys_cfg3=0x18`，`dmesg` 多次确认 `baseos: rk817-pmic cleared POWER_EN_SAVE0/1`。 |
| 3 | FluxUI 菜单「关机」连续 3 次（拔 USB） | **PASS** | 3/3 干净断电，短按电源键均可正常开机（无需长按 5–6s）；最后一次开机 `dmesg` 实测 `rk808 0-0020: source: on=0x80, off=0x08`、`mmcblk1p3` **NO_RECOVERY**。 |
| 4 | FluxUI 菜单「重启」连续 3 次（拔 USB / 插 USB） | **FAIL（插 USB 1/2 复现卡死；拔 USB 3/3 通过）** | **拔 USB 3/3 正常**；但**插 USB** 压测（`/usr/sbin/baseos-reboot`）：第 1 次 16s 回连 `NO_RECOVERY`，**第 2 次卡死**（背光亮黑屏、摇杆灯灭、ADB 断开、8s watchdog 未能拉起；长按强关后 `off=0x04`、`EXT4-fs (mmcblk1p3): INFO: recovery required`、`FAT-fs (mmcblk1p4): Volume was not properly unmounted.`）。后续带逐行 `sync` 的 `p0-trace.log` 重启成功并抓到 `power-quiesce.sh` 顺序 Bug（见备注）。 |
| 5 | 开机白灯与关机不跳白回归 | **PASS（附 1 次冷启异常观察）** | 拔 USB 关机 3 次后，**第 1 次冷启动呼吸灯亮了两次**，后 2 次冷启动与 3 次重启均正常。 |

- **放行建议 / 备注**：**暂缓合并 PR #28，建议出 R2 修复后复测**：
  1. **【P0 实锤顺序 Bug】`power_stop_holders()` 漏杀 `chroot /run/emmc-sys` 内的 `smbd`**：
     - 正常运行期实测 `power_holders()` 可命中 3 个 `smbd`（`/proc/<pid>/root -> /run/emmc-sys`）与 3 个 FluxUI 进程；
     - 但 `power-quiesce.sh` 第 127 行先执行了 `baseos-emmc-bridge unmount`（`umount -l /run/emmc-sys`），导致第 132 行 `power_stop_holders()` 执行时 `readlink /proc/<pid>/root` 失配，`p0-trace.log` 实测 `HOLDERS: 223 261 280` **完全漏掉了 3 个 `smbd`**。
     - **建议**：将 `power_stop_holders` 移到 `baseos-emmc-bridge unmount` **之前**（或在 `umount -l /run/emmc-sys` 前显式先终止 `root=/run/emmc-sys*` 进程）。
  2. **【P0 插 USB 重启第 2 次卡死排查线索】**：
     - 摇杆灯已灭说明过了 `baseos-led stop`，但 `mmcblk1p3` 与 `mmcblk1p4` 均为 dirty recovery，说明卡在 `remount,ro` 完成前，且 8s watchdog 未生效（疑为内核 D-state 或 `sync`/`reboot -f` 卡住；单独测试 `/sbin/ip link set wlan0 down` 空闲态 0.04s `RC=0`）。
     - 建议 R2 同步评估：在 `power-quiesce.sh` 中对 `watchdog` 跳过可能阻塞的 `sync` 或先 `kill` `wpa_supplicant` 再 `wlan0 down`，以及修正 `power_stop_holders` 与 `baseos-emmc-bridge unmount` 顺序后再压测插 USB 重启 ≥5 次。
  3. **【P1 观察】**：拔 USB 第 1 次冷启动白灯呼吸亮了两次，后 2 次正常，可供 R2 一并留意。
  4. **【环境说明】**：测试临时文件 `/mnt/sdcard/p0-trace.log` 与 `/tmp/traced-reboot.sh` 已删除；`mmcblk1p4` 的 FAT dirty bit 系插 USB 重启 #2 强关残留（未运行 `fsck.fat`），设备当前停留在 Slot B（`4dd5b3c2...`）正常运行。
