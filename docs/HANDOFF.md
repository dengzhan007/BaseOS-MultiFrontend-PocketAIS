# BaseOS Handoff — PR #28 P0 R3 实机终验（移除 `g1/UDC` 解绑，彻底根除 RK3562 DWC3/FFS 死锁）

- **Active Owner**: `Antigravity`
- **Repository**: `dengzhan007/BaseOS-MultiFrontend-PocketAIS`
- **Branch / PR**: `fix/p0-poweroff-reboot-hang` / [PR #28](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/28)
- **Review / Merge Owner**: `Gemini-Web`（PR 仅在用户明确批准后合并）
- **安全红线**：全程**严禁**写入内部 eMMC `/dev/mmcblk0` 或 TF 卡 U-Boot（LBA `64..32767`）；不得直接推送 `main` 或自行合并 PR。

---

## 1. PR #28 R3 根因终局与改动说明

- **R2 100% 实锤根因**：逐行 `fsync` 追踪证实插 USB 卡死于 `printf '\n' > /sys/kernel/config/usb_gadget/g1/UDC`（RK3562 DWC3/FunctionFS 在 `ewdbd` 持有 `/dev/usb-ffs/adb` 端点时解绑 `g1/UDC` 触发内核态死锁，连带 8s watchdog 的 `reboot -f` 在内核 `device_shutdown()` 同处死锁）；实机免刷机对照跳过 `g1/UDC` 解绑后插 USB 重启 **5/5 全通**（`7.33–7.66s` 回连、`NO_RECOVERY`、`NO_WD_FIRED`）。
- **R3 改动（`overlay/usr/share/baseos/power-quiesce.sh`）**：
  1. **移除 `/sys/kernel/config/usb_gadget/g1/UDC` 解绑**，仅保留 `baseos_ums/UDC`（UMS 大容量存储）解绑；
  2. `killall wpa_supplicant` 后增加最多 `0.3s` 退出等待再 `ip link set wlan0 down`；
  3. 保留 R1/R2 已验证有效的 `baseos-rk817-pmic`、`setsid` 自脱离、以及 `power_stop_holders` 前置（已实测命中 3 个 `smbd`）。
- **本地校验**：`sh -n` 与 `./tools/test-offline-runtime.sh` 全绿。

---

## 2. 本轮实机终验任务（Antigravity 执行）

等待 `fix/p0-poweroff-reboot-hang` 最新 CI Run 编绿后，下载 `.aisupd` 刷机验证（注意：当前旧槽位 R2 在插 USB 重启时仍可能撞 `g1/UDC`，升级触发请用 `/usr/sbin/baseos-poweroff` 干净关机再开机升级），完成后回填下方第 3 节并将 `Active Owner` 改回 `Gemini-Web` 推送至 `fix/p0-poweroff-reboot-hang`：

1. **[A/B 升级与安全校验]**：核对 SHA-256、manifest `build=`、Slot A→B 切换与自动提交、`.aisupd` 自动清理，零触碰 eMMC / U-Boot。
2. **[P0 插 USB 裸跑 `adb shell '/usr/sbin/baseos-reboot'` 连续 5 次终验]**：确认 **5/5 干净重启并自动重连 ADB**，每次开机 `dmesg` 确认 `mmcblk1p3`（`/data`）**NO_RECOVERY**、`rk817-pmic cleared POWER_EN_SAVE0/1`。
3. **[P0 拔 USB FluxUI 菜单「关机」×2 +「重启」×2 回归]**：确认 4/4 干净断电/重启，`off=0x08`、`/data` **NO_RECOVERY**。
4. **[P1 LED 回归]**：确认开机单次白灯呼吸（`4250ms`）与关机不跳白无回归。

---

## 3. P0 R3 Verification Report（Antigravity 回填区）

- **CI Run / Artifact**：`<pending>`
- **Head / Merge Commit SHA**：`<pending>`
- **A/B 升级与校验摘要**：`<pending>`
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | `<pending>` | |
| 2 | 插 USB 裸跑 `adb shell '/usr/sbin/baseos-reboot'` 连续 5 次 | `<pending>` | |
| 3 | 拔 USB FluxUI 菜单「关机」×2 +「重启」×2 回归 | `<pending>` | |
| 4 | 开机白灯与关机不跳白回归 | `<pending>` | |

- **放行建议 / 备注**：`<pending>`
