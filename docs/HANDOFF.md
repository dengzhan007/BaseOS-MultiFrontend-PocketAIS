# BaseOS Handoff — PR #28 P0 R2 实机终验（`setsid` 自脱离会话 + `smbd` 清理顺序修复）

- **Active Owner**: `Gemini-Web`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch / PR**: `fix/p0-poweroff-reboot-hang` / [PR #28](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/28)
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. PR #28 R2 根因定案与修复清单

R1 实测确认 **`baseos-rk817-pmic`（`save0=0x00 save1=0x00`）、拔 USB 关机 3/3、拔 USB 重启 3/3 全部 PASS**，同时精准暴露出插 USB 重启卡死的两处根因：

1. **插 USB `adb shell /usr/sbin/baseos-reboot` 被 `ewdbd` 连带 `SIGKILL` 杀掉（核心根因）**：
   - 经 `adb shell` 启动的 `baseos-reboot` 属于 `ewdbd` 子进程组；当 `power-quiesce.sh` 解绑 `g1/UDC` 后等待 `0.15s` 时，USB 断连触发 `ewdbd` 取消会话并对子进程组发 **`SIGKILL`**（`trap '' TERM INT HUP` 无法拦截），把 `baseos-reboot` 本体与同进程组的 **8s watchdog 一起秒杀**，刚好卡在 `remount,ro /data` 之前（导致背光亮黑屏、摇杆灯灭、ADB 断开、8s watchdog 失效、`/data` dirty recovery）。
   - **R2 修复（`overlay/usr/sbin/baseos-poweroff` & `baseos-reboot`）**：参数校验并写标记后，通过 `setsid "$0" "$@" </dev/null >/dev/null 2>&1 &` 自动脱离调用方会话与进程组（`BASEOS_POWER_DETACHED=1` 防递归），彻底免疫 `ewdbd`、`dropbear` 或 `flux-app` 退出时的连带信号。
2. **`power_stop_holders()` 漏杀 `chroot /run/emmc-sys` 内的 `smbd`（顺序 Bug）**：
   - R1 中先执行 `baseos-emmc-bridge unmount`（`umount -l /run/emmc-sys`），导致随后的 `readlink /proc/<pid>/root` 失配，漏掉 3 个 `smbd`。
   - **R2 修复（`overlay/usr/share/baseos/power-quiesce.sh`）**：将 `power_stop_holders` 移到 `baseos-emmc-bridge unmount` **之前**；同步移除 8s failsafe watchdog 内可能阻塞的 `sync`，并在 `ip link set wlan0 down` 前先 `killall wpa_supplicant`。
3. **本地校验**：`sh -n` 与 `./tools/test-offline-runtime.sh` 全绿。

---

## 2. 本轮实机终验任务（Antigravity 执行）

等待 `fix/p0-poweroff-reboot-hang` 最新 CI Run 编绿后，下载 `.aisupd` 刷机验证，回填下方第 3 节并将 `Active Owner` 改回 `Gemini-Web` 推送至 `fix/p0-poweroff-reboot-hang`：

1. **[A/B 升级与安全校验]**：核对 SHA-256、manifest `build=`、Slot B→A 切换与自动提交、`.aisupd` 自动清理，零触碰 eMMC / U-Boot。
2. **[P0 插 USB `adb shell /usr/sbin/baseos-reboot` 连续 5 次压测（不使用 `nohup`）]**：直接裸跑 `adb shell '/usr/sbin/baseos-reboot'` 连续 5 次，确认 **5/5 干净重启并自动重连 ADB**，每次开机 `dmesg` 确认 `mmcblk1p3`（`/data`）**NO_RECOVERY**、`rk817-pmic cleared POWER_EN_SAVE0/1`。
3. **[P0 拔 USB FluxUI 菜单「关机」×2 +「重启」×2 回归]**：确认全部干净断电/重启，`off=0x08`、`/data` **NO_RECOVERY**。
4. **[P1 `smbd` 清理验证]**：确认重启/关机前 `smbd`（`chroot /run/emmc-sys`）已可被 `power_stop_holders` 正常命中清理，且开机白灯与关机不跳白无回归。

---

## 3. P0 R2 Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：Run [`51050163924`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51050163924)（4/4 job 全绿）/ `baseos-pocket-ais-update-167`（artifact id `17544166346`，`.aisupd` SHA-256 `7f1d943eba0c6587f4b8f3a24dde7729ccef6c4f263ca49e1b1a26a25c98b17b`）
- **Head / Merge Commit SHA**：Head `010fc591ea723f33657188a2ec1506bee9ceba3a` / PR merge `build=e8a4b3eadf0897ef215dbd4239751604b2b05aae`（`image-sha256=b5241263d3da54ce675e8a958634e8fe5b6e0d3a731cd2d0025e68c9d098fcc0`）
- **A/B 升级与校验摘要**：升级前 Slot B（`4dd5b3c2...`, LBA `819200`）→ 升级到 Slot A（`e8a4b3ea...`, LBA `294912`）并自动提交（`trial: none (committed)`、`payload: none on the card`）；`/usr/sbin/baseos-rk817-pmic --status` 实测 `save0=0x00 save1=0x00 sys_cfg3=0x18`；`/usr/bin/setsid -> /bin/busybox`；零触碰 `/dev/mmcblk0` 与 TF 卡 U-Boot。注：升级触发重启时在旧槽位 R1（`4dd5b3c2`）上即使加了 `setsid` 仍直接黑屏卡死（未进入升级画面），长按强关再开机后完成 Slot B→A 升级。
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | **PASS** | `baseos-update status` 确认 `version: 0.1.0-rk3562-alpha (e8a4b3eadf0897ef215dbd4239751604b2b05aae)`、`slot: A (active LBA 294912)`、`trial: none (committed)`、`.aisupd` 自动删除，`/data/update/history` 已追加 `b5241263... e8a4b3ea...`。 |
| 2 | 插 USB 裸跑 `adb shell '/usr/sbin/baseos-reboot'` 连续 5 次 | **FAIL（第 2/5 次复现黑屏卡死；已用逐行 `fsync` 实锤根因）** | 第 1/5 次 `7.29s` 回连、`NO_RECOVERY`；**第 2/5 次命令 `0.78s` 返回 `rc=0` 后永久卡死**（用户目视：背光熄灭、摇杆灯熄灭、电源灯亮着；ADB 失联超 `2m20s`；强关再开机后 `mmcblk1p3: INFO: recovery required`、`off=0x04`）。后续用逐行 `dd ... conv=notrunc,fsync` 追踪版复现于 **第 2 次**，实锤卡死在 **`printf '\n' > /sys/kernel/config/usb_gadget/g1/UDC`**（见下方根因证据）。 |
| 3 | 拔 USB FluxUI 菜单「关机」×2 +「重启」×2 回归 | **SKIPPED** | R2 已在第 2 项实锤 P0 内核态死锁，待 R3 移除 `g1/UDC` 解绑后再一并完整回归。 |
| 4 | `smbd` 清理验证 + LED 回归 | **PASS** | R2 实测 `power_holders` 完整命中 `224 261 280`（FluxUI 会话）与 **`537 584 585`（3 个 `chroot /run/emmc-sys` 内的 `smbd`）**；`baseos-led stop` 正常（摇杆灯熄灭、不跳白），`vcc-led` 关断正常。 |

- **放行建议 / 备注**：**暂缓合并 PR #28，根因已 100% 实锤，建议出极简 R3 修复后终验**：
  1. **【P0 100% 实锤根因】`power-quiesce.sh` 解绑 ADB Gadget `g1/UDC` 导致 RK3562 DWC3/FunctionFS 内核死锁（非 `ewdbd` 杀进程组）**：
     - 逐行 `dd ... oflag=append conv=notrunc,fsync` 追踪日志 `/mnt/sdcard/p0-r2-trace.log` 精确停在：
       - `[23.18] wlan0_down_before` → `[23.23] wlan0_down_after`
       - `[23.23] usb_unbind_before`
       - `[23.24] udc_check file=/sys/kernel/config/usb_gadget/g1/UDC cur=fe500000.usb`（**此后的 `udc_unbound` 从未执行**，进程永久卡死在 `printf '\n' > /sys/kernel/config/usb_gadget/g1/UDC`）
     - 同时 `/mnt/sdcard/p0-r2-wd.log` 证明 **8s watchdog 全程存活、根本没被 `ewdbd` 杀掉**：`wd_tick_1` (`20.03s`) → `wd_tick_4` (`23.06s`) → `wd_tick_5` (`24.07s`) → … → `wd_tick_8` (`27.10s`) → **`wd_fire_before_reboot_f` (`27.11s`)**，但 watchdog 调用的 `exec /bin/busybox reboot -f` **也在内核 `device_shutdown()` / DWC3 处一同死锁**，导致 `mmcblk1p3` 未执行到 `remount,ro`（下次开机 `recovery required`）。
     - 这也解释了为何 **拔 USB 3/3 正常、插 USB 必概率复现**，以及为何 **R1 显式加 `setsid` 仍直接黑屏卡死**。
  2. **【已实机验证 R3 修复方案：5/5 全部通过】**：
     - 在不修改系统文件的前提下，用 `/tmp/test-noudc-reboot.sh`（与 R2 逻辑完全一致，**仅跳过 `g1/UDC` 解绑、仅保留 `baseos_ums/UDC` 解绑**）连续压测 **5 次**插 USB 重启（每次均确认 `smbd` 3 进程 + `wpa_supplicant` 在线）：
       - 1/5：`7.66s` 回连，`mmcblk1p3` **NO_RECOVERY**，`NO_WD_FIRED`（`power_quiesce` 耗时 `2.58s`）
       - 2/5：`7.36s` 回连，`mmcblk1p3` **NO_RECOVERY**，`NO_WD_FIRED`（`2.71s`）
       - 3/5：`7.36s` 回连，`mmcblk1p3` **NO_RECOVERY**，`NO_WD_FIRED`（`2.62s`）
       - 4/5：`7.33s` 回连，`mmcblk1p3` **NO_RECOVERY**，`NO_WD_FIRED`（`2.75s`）
       - 5/5：`7.39s` 回连，`mmcblk1p3` **NO_RECOVERY**，`NO_WD_FIRED`（`2.71s`）
     - **建议 R3 改动**：在 `overlay/usr/share/baseos/power-quiesce.sh` 中移除 `/sys/kernel/config/usb_gadget/g1/UDC` 解绑，仅保留 `baseos_ums/UDC`（UMS 大容量存储）解绑；`setsid` 自脱离与 `power_stop_holders` 前置两项加固建议保留。
  3. **【P2 顺手优化建议（非阻塞）】**：
     - `kill_wpa_after wpa=563` 显示 `killall wpa_supplicant` 30ms 后 PID 仍未完全退出（虽本次 `wlan0_down` 50ms 完成），可在 R3 顺手加短暂等待（如最多 0.3s）。
     - `power_holders` 单次扫描 `/proc` 耗时约 `2.3s`（整体 `power_quiesce` 约 `2.6s`，远低于 8s watchdog）。
  4. **【环境清理】**：TF 卡临时追踪文件 `p0-r2-trace.log`、`p0-r2-wd.log`、`p0-r2-runid`、`p0-noudc-trace.log` 已全部删除确认（`CLEANED`）；设备当前在 Slot A（R2 `e8a4b3ea...`）正常运行。注：`mmcblk1p4` 的 FAT dirty bit 仍系此前强关残留（未运行 `fsck.fat`）。
