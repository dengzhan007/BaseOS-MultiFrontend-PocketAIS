# BaseOS Handoff — PR #28 P0 R3 实机终验（移除 `g1/UDC` 解绑，彻底根除 RK3562 DWC3/FFS 死锁）

- **Active Owner**: `Gemini-Web`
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

- **CI Run / Artifact**：Run [`51055751513`](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51055751513) / `baseos-pocket-ais-update-170`（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`，包 SHA-256 `cdbd4bee7f05edd9f9c69921b0cd31e0d55064278bcc0554d9c6c9301a1bfda2`）
- **Head / Merge Commit SHA**：head `4a830925ad145e9e6b1ffd95d524f9c87ea59a2e` / CI manifest `build=e37a7039f892a8f207f20fda0cc37d331dfb4d2e`
- **A/B 升级与校验摘要**：自旧槽位 Slot A（`e8a4b3ea`）向非活动槽位 Slot B（`/dev/mmcblk1`，`seek=400M count=256M`，LBA `819200..1343487`）写入解压镜像，`drop_caches` 后回读 `image-sha256=8c30631f98c6335d04321dde65d962352d35f23c736bdae30965f51966b57a09` 完全匹配；`gptslot /dev/mmcblk1 flip` A→B，记录 `/data/update/history` 与 `/data/update/state` 并删除 `/mnt/sdcard/*.aisupd`；切槽收尾走 `/usr/sbin/baseos-poweroff` 干净关机（规避旧 Slot A R2 的 `g1/UDC` 解绑死锁），开机进入 Slot B 后自动确认（`trial: none (committed)`）。全程零触碰 `/dev/mmcblk0`（eMMC）及 TF 卡 U-Boot（LBA `64..32767`）。
- **实机验收结果表**：

| # | 验收项 | 状态 | 实机结论与用户目视反馈 |
|---|---|---|---|
| 1 | A/B 升级与安全校验 | **PASS** | manifest `build=e37a7039f892a8f207f20fda0cc37d331dfb4d2e`、`image-sha256` 一致、Slot A→B 自动提交、`.aisupd` 已清理；`/usr/share/baseos/power-quiesce.sh` 确认已移除 `g1/UDC` 解绑（仅保留 `baseos_ums/UDC`）；`baseos-rk817-pmic --status` 返回 `save0=0x00 save1=0x00 sys_cfg3=0x18`。 |
| 2 | 插 USB 裸跑 `adb shell '/usr/sbin/baseos-reboot'` 连续 5 次 | **PASS (5/5)** | 全部干净重启并自动重连 ADB，耗时 `7.06s / 9.69s / 7.93s / 7.01s / 7.03s`（5 个独立 `boot_id`：`e68e8278 / ae1f930e / c5499553 / 8d4d6187 / 716cd1a1`）；5/5 均为 `NO_RECOVERY`、`NO_WD_FIRED`、`save0=0x00 save1=0x00 sys_cfg3=0x18`、`SLOT_ACTIVE=B`。第 5 次实时 `dmesg` 确认 `EXT4-fs (mmcblk1p3): mounted filesystem with ordered data mode.`（`NO_RECOVERY`）与 `baseos: rk817-pmic cleared POWER_EN_SAVE0/1`。 |
| 3 | 拔 USB FluxUI 菜单「关机」×2 +「重启」×2 回归 | **PASS (4/4)** | 用户实测 4/4 全部干净断电/重启；回插 USB 复核 `dmesg` 确认 `NO_RECOVERY`、`NO_WD_FIRED`、`[1.959629] baseos: rk817-pmic cleared POWER_EN_SAVE0/1`、`save0=0x00 save1=0x00 sys_cfg3=0x18`、`SLOT_ACTIVE=B`；`baseos-boot.log` 4 次启动总耗时 `2.10–2.23s`。 |
| 4 | 开机白灯与关机不跳白回归 | **PASS（附 1 次偶发观察）** | 切槽关机与拔线关机均干净无跳白；用户目视反馈「开机第一次呼吸了两次，其他开机和重启都正常」。 |

- **放行建议 / 备注**：**P0 R3 终验通过，建议放行合并 PR #28**（按规范交由 `Gemini-Web` 审阅并经用户确认合并）。另记非阻塞 P1 观察项：拔线测试第 1 次开机偶发白灯呼吸 2 次（其余开机与重启均为正常单次呼吸），后续可结合 `baseos-boot-anim` / `baseos-ledd` 时序按需跟进。
