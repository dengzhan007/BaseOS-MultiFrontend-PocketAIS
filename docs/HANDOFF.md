# Antigravity 实机验证交接（BaseOS PR #47 + FluxUI PR #86）

> **交接方向**：Gemini-Web → Antigravity（本地实机刷卡与 ADB 验证）  
> **基准提交**：
> - `dengzhan007/BaseOS-MultiFrontend-PocketAIS` `main` @ `20606c8d`（[PR #47](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/47)）
> - `dengzhan007/FluxUI` `main` @ `08f88b04`（[PR #86](https://github.com/dengzhan007/FluxUI/pull/86)）

## 安全红线
- **严禁向 `/dev/mmcblk0`（板载 eMMC）写入任何数据**，只允许操作 TF 卡（`/dev/mmcblk1`）。
- **禁止本地重新编译**：全部产物均已由 GitHub Actions `main` 构建通过，直接下载下方 artifacts 刷入即可。

## 一、CI 产物（已全部 `completed / success`）

| 产物 | Workflow Run | 下载命令 |
|---|---|---|
| Stage 4C Slim Kernel（恢复 `CONFIG_ROCKCHIP_VOP2=y`） | [#19 (`51706508058`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51706508058) | `gh run download 51706508058 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr47/kernel` |
| U-Boot & SPL（`0012` 1.8V 恢复/热重启/细分诊断） | [#96 (`51706508001`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51706508001) | `gh run download 51706508001 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr47/uboot` |
| Pocket AIS 整包（含 `baseos-wifi-load` `.ksig` + FluxUI `08f88b04`） | [#218 (`51706507987`)](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51706507987) | `gh run download 51706507987 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr47/rootfs` |

一键拉取：

```sh
mkdir -p /tmp/handoff-pr47/{kernel,uboot,rootfs}
gh run download 51706508058 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr47/kernel
gh run download 51706508001 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr47/uboot
gh run download 51706507987 --repo dengzhan007/BaseOS-MultiFrontend-PocketAIS -D /tmp/handoff-pr47/rootfs
```

## 二、本轮修复项回顾
1. **Stage 4C Slim Kernel 黑屏**：`kernel/configs/pocket-ais-slim.fragment` 重新开启 `CONFIG_ROCKCHIP_VOP2=y`。
2. **U-Boot `0012` 1.8V UHS-I**：
   - `dwmci_rk3562_restore_voltage_3v3()`：兼容 `vcc_sd` / `vcc3v3_sd`，断电放电延长至 `50 ms`，并在 `DWMCI_RESET_ALL` 后恢复 `DWMCI_PWREN=1` 与 `DWMCI_CTYPE_1BIT`。
   - `pocket_ais_upgrade_sd_uhs()`：保留首次失败诊断码（不再用 `init_-95` 覆盖）；热重启遇到 `no_s18a` 时主动断电复位 `vcc_sd` 一次并重试 UHS 枚举。
   - `dwmci_rk3562_switch_voltage_1v8()`：输出细分阶段码（`v18_reg` / `v18_cmd11_*` / `v18_r1` / `v18_busy` / `v18_clkoff` / `v18_setv_*` / `v18_clkon` / `v18_rel`），时钟更新改为 `20 ms` 定时超时。
3. **过期 `/data/wifi-modules/` 缓存**：`overlay/usr/sbin/baseos-wifi-load` 优先加载 `/lib/modules/$KVER/`，并校验 `/data/wifi-modules/.ksig`（`uname -rv`），不匹配时自动清除。
4. **FluxUI 状态栏 Wi-Fi 三态图标**（PR #86）：关闭不显示 / 打开未连接显示带斜线图标 / 打开已连接正常显示信号图标。

## 三、实机验证步骤与 ADB 采集清单

刷入上述 3 组产物到 TF 卡后，依次执行：

### 1. 热重启验证（ADB 自动执行）
先执行 `adb shell reboot`，开机连上 ADB 后采集：

```sh
adb shell "ls -la /dev/dri/; echo '---DRM---'; dmesg | grep -iE 'vop|drm|panel'; echo '---CMDLINE---'; cat /proc/cmdline | tr ' ' '\n' | grep -E '^baseos\.uboot_(sd_uhs|ts)='; echo '---MMC1_IOS---'; cat /sys/kernel/debug/mmc1/ios; echo '---DMESG_MMC---'; dmesg | grep -iE 'Startup|mmc1|uhs|sdr104'; echo '---WIFI_CACHE---'; ls -la /data/wifi-modules 2>&1; dmesg | grep -iE 'aic8800|Unknown symbol'"
```

### 2. 拔线冷启验证（需用户配合拔线开机）
提示用户拔掉 USB 线、关机后再拔线冷启；亮屏进入 FluxUI 主菜单后插回 USB，再采集一次：

```sh
adb shell "cat /proc/cmdline | tr ' ' '\n' | grep -E '^baseos\.uboot_(sd_uhs|ts)='; echo '---MMC1_IOS---'; cat /sys/kernel/debug/mmc1/ios; echo '---DMESG_MMC---'; dmesg | grep -iE 'Startup|mmc1|uhs|sdr104'"
```

### 3. FluxUI 状态栏 Wi-Fi 三态图标（肉眼确认）
在设置中切换并确认状态栏右上角图标：
- Wi-Fi 关闭 → 不显示图标
- Wi-Fi 打开但未连接 → 显示带斜线图标
- Wi-Fi 打开且已连接 → 正常显示信号图标

## 四、回传方式
验证完成后，请将实测结果（亮屏情况、热重启与拔线冷启两套 `baseos.uboot_sd_uhs` / `baseos.uboot_ts` 原始值、Wi-Fi 缓存日志、三态图标确认结果）写回 `docs/HANDOFF.md` 并在新分支提 PR。
