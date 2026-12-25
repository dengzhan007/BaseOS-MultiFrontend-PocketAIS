# Antigravity 实机验证交接（BaseOS PR #50：U-Boot 0012 CMD11 HTO + vcc_sd GPIO 断电 + Wi-Fi 缓存清理）

> **交接方向**：Gemini-Web → Antigravity（本地实机刷卡与 ADB 验证）  
> **基准提交**：`dengzhan007/BaseOS-MultiFrontend-PocketAIS` `main` @ `c58460ba`（[PR #50](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/50)）

## 安全红线
- **严禁向 `/dev/mmcblk0`（板载 eMMC）写入任何数据**，只允许操作 TF 卡（`/dev/mmcblk1`）。
- **禁止本地重新编译**：直接等待并拉取下方 `main` 分支 CI 产物刷入（本轮未改内核，沿用当前已验证通过的 Stage 4C Slim Kernel）。

## 一、CI 产物与一键拉取

| 产物 | Workflow Run | 说明 |
|---|---|---|
| U-Boot & SPL（Standard + Falcon） | [#98 (`51711937461`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51711937461) | 含 `0012` CMD11 `HTO` 中断修复 + `vcc_sd` `regulator_set_value(0/3300000)` 断电复位 |
| Pocket AIS 整包（`uboot-boot-222` + `update-222`） | [#222 (`51711937449`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51711937449) | 含新版 `rk3562-uboot-16m.bin` + `baseos-wifi-load` 自动清理残留 `/data/wifi-modules/` |

一键等待并下载：

```sh
gh run watch 51711937461 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS --exit-status
gh run watch 51711937449 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS --exit-status
mkdir -p /tmp/handoff-pr50/{uboot,rootfs}
gh run download 51711937461 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr50/uboot
gh run download 51711937449 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr50/rootfs
```

## 二、本轮核心修复点
1. **冷启 `v18_cmd11_-110` 修复**：`dwmci_send_cmd()` 对 `SD_CMD_SWITCH_UHS18V`（`CMD11`）允许 `DWMCI_INTMSK_CDONE | DWMCI_INTMSK_HTO`（`1 << 10`，即 Synopsys `VOLT_SWITCH_INT`）判定命令完成，不再因死等 `CDONE` 而超时。
2. **热重启 `no_s18a` 修复**：`dwmci_rk3562_restore_voltage_3v3()` 改用 `regulator_set_value(vmmc, 0)` / `regulator_set_value(vmmc, 3300000)` 真正控制 `regulator-gpio`（`GPIO0_A5`）断电 50 ms 复位 TF 卡。
3. **旧 Wi-Fi 缓存清理**：`overlay/usr/sbin/baseos-wifi-load` 步骤 1 加载 `/lib/modules/$KVER/` 成功后自动删除残留 `/data/wifi-modules/`。

## 三、实机验证步骤与 ADB 采集清单

更新 TF 卡上的 U-Boot（`rk3562-uboot-16m.bin`）与 Rootfs（或 `baseos-update apply` + 更新 `/usr/sbin/baseos-wifi-load`）后，依次执行：

### 1. 热重启验证（ADB 自动执行）
执行 `adb shell reboot`，开机连上 ADB 后采集：

```sh
adb shell "cat /proc/cmdline | tr ' ' '\n' | grep -E '^baseos\.uboot_(sd_uhs|ts|kdtb_ts)='; echo '---MMC1_IOS---'; cat /sys/kernel/debug/mmc1/ios; echo '---BOOT_LOG---'; tail -n 5 /tmp/baseos-boot.log 2>/dev/null || tail -n 5 /run/baseos-boot.log 2>/dev/null; echo '---WIFI_LOAD---'; baseos-wifi-load --driver-only; echo rc=\$?; ls -la /data/wifi-modules 2>&1"
```

### 2. 拔线冷启验证（需提示用户拔掉 USB 线冷启）
提示用户关机、拔掉 USB 线冷启开机；亮屏进入 FluxUI 后插回 USB，采集：

```sh
adb shell "cat /proc/cmdline | tr ' ' '\n' | grep -E '^baseos\.uboot_(sd_uhs|ts|kdtb_ts)='; echo '---MMC1_IOS---'; cat /sys/kernel/debug/mmc1/ios; echo '---BOOT_LOG---'; tail -n 5 /tmp/baseos-boot.log 2>/dev/null || tail -n 5 /run/baseos-boot.log 2>/dev/null"
```

### 重点验收标准
- `baseos.uboot_sd_uhs=` 是否在**拔线冷启**和**热重启**下都成功切到 `sdr104,198,<tune_ms>`（或 `sdr50,99,<tune_ms>`）。
- 对比 `baseos.uboot_ts=` 与 `Startup:` 启动耗时（特别是 `chg→kern` 与总 `before Linux` 时间是否明显缩短）。
- `/data/wifi-modules` 在 `baseos-wifi-load --driver-only` 后是否已被自动清理（`No such file or directory`）。

## 四、回传方式
验证完成后，请把实测原始输出与结论更新到 `docs/HANDOFF.md` 并在新分支提 PR。
