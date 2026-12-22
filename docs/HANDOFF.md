# BaseOS Handoff — PR #28 P0 R2 实机终验（`setsid` 自脱离会话 + `smbd` 清理顺序修复）

- **Active Owner**: `Antigravity`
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

- **CI Run / Artifact**：`<pending>`
- **Head / Merge Commit SHA**：`<pending>`
- **A/B 升级与校验摘要**：`<pending>`
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | `<pending>` | |
| 2 | 插 USB 裸跑 `adb shell '/usr/sbin/baseos-reboot'` 连续 5 次 | `<pending>` | |
| 3 | 拔 USB FluxUI 菜单「关机」×2 +「重启」×2 回归 | `<pending>` | |
| 4 | `smbd` 清理验证 + LED 回归 | `<pending>` | |

- **放行建议 / 备注**：`<pending>`
