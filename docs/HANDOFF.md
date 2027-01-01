# Pocket AIS 联测交接单（2027-01-01 · Run #669 + U-Boot #115 · V1 `O(1)` 128 字预热 + R3 绿灯黑屏定位与 `; reset` 兜底）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。仅当 R3 重启真的复现黑屏卡死需要长按复位时，顺便请用户或现场确认**电源绿灯是灭着还是亮着**。
> - **本轮目标制品（均已 `success`，直接下载，无需重编，无需重刷 DTB，无需重装 `.fxp`）**：
>   - **`FluxOS` 整机 Run #669（`success`）**：`https://github.com/dengzhan007/FluxOS/actions/runs/53142332053`
>     - `FluxOS` `main @ 9f4a690546f50db902bd75a61efd40c6e4134426`（PR #251：`power-quiesce.sh` 在 `reboot -f`/`poweroff -f` 前熄灭 `/sys/class/leds/green/brightness` 实现 Linux vs U-Boot 硬件级二分定责 + `TODO.md` 归档 Run #662 R1/R2 PASS）
>     - `FluxUI` `main @ 94c4774349ff06e4d4060d1ecb716fbed3c2db80`（PR #216 / Run #874：`collect_boot_prewarm_text()` 硬上限收紧为 `O(1)` `128` 字、优先当前与 `±2` 相邻平台、`take(16)` + `fluxui-font-warm` 提前至 `250ms`）
>     - 关键制品：`baseos-pocket-ais-update-669`（`.aisupd`）
>   - **`FluxOS` U-Boot Run #115（`success`）**：`https://github.com/dengzhan007/FluxOS/actions/runs/53142332155`
>     - 含 `uboot/patches/0013` 在 `bootcmd` 末尾追加 `; reset`，消除 TF 读取异常时跌落 U-Boot `=>` 提示符导致绿灯黑屏挂死。
>     - 关键制品：`rk3562-uboot-standard-115`（内含 `rk3562-uboot-16m.bin`）
>   - 注：若本交接单 PR 合入触发仅文档构建，仍直接下载 **Run #669** 与 **U-Boot Run #115**。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. **刷写 U-Boot 必须且仅能写入 TF 卡 `/dev/mmcblk1`（`seek=64`）**，严禁触碰 `/dev/mmcblk0`，写入后必须回读比对 SHA-256。
3. 验收全程（升级前、OTA 后、U-Boot 刷入后、R3 压测后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
4. 禁止破坏用户 `/data/audio.conf`、`perf_profile="auto"` 及已装 `.fxp`。

## 1. 全自动升级流水线（Run #669 OTA + U-Boot Run #115）

```bash
# 1. 下载 Run #669 升级包与 U-Boot Run #115
mkdir -p /tmp/run669-verify/update /tmp/run669-verify/uboot
gh run download 53142332053 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-669 -D /tmp/run669-verify/update
gh run download 53142332155 -R dengzhan007/FluxOS -n rk3562-uboot-standard-115 -D /tmp/run669-verify/uboot

# 2. 升级前记录 eMMC 写计数与当前槽位（预期当前在 slot: B）
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 推送并应用 Run #669 .aisupd（B -> A，入 FluxUI #216 + 新 power-quiesce.sh）
AISUPD=$(ls /tmp/run669-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
adb wait-for-device
sleep 8
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"

# 4. 仅向 TF 卡 /dev/mmcblk1 (seek=64) 刷入新版 U-Boot 并回读校验 SHA-256
UBOOT_BIN=$(ls /tmp/run669-verify/uboot/rk3562-uboot-16m.bin | head -n 1)
EXPECTED_SHA=$(sha256sum "$UBOOT_BIN" | awk '{print $1}')
UBOOT_BYTES=$(stat -c%s "$UBOOT_BIN" 2>/dev/null || wc -c < "$UBOOT_BIN")
adb push "$UBOOT_BIN" /tmp/rk3562-uboot-16m.bin
adb shell "dd if=/tmp/rk3562-uboot-16m.bin of=/dev/mmcblk1 bs=512 seek=64 conv=fsync && sync"
adb shell "dd if=/dev/mmcblk1 bs=512 skip=64 count=$(( (UBOOT_BYTES + 511) / 512 )) 2>/dev/null | head -c $UBOOT_BYTES | sha256sum"
adb shell "rm -f /tmp/rk3562-uboot-16m.bin && cat /sys/block/mmcblk0/stat"
```

## 2. 精简自动化验收矩阵（V1–V3）

### V1 · `FluxUI` PR #216 `O(1)` 128 字冷启预热 + `250ms` 字体预读零卡顿复验
1. 核验 `boot_glyphs.txt` 字数 `<= 128`（执行 `wc -c /mnt/sdcard/.fluxui/boot_glyphs.txt` 与字符数统计）。
2. 在一次干净重启后，于 `uptime=3s–12s` 冷启窗口内通过 `/dev/uinput` 或 `evdev` 注入 `5× R1` + `6× Down` + `1.8s` 防抖 + `5× L1`。
3. 抓取 `boot_timing`、`first_render`、`/tmp/fluxui.log` 全文与 `/sys/block/mmcblk1/stat`。
4. **预期**：冷启 `boot_timing` 与 Run #662 持平或更快，全程 **零 `FluxUI stall:`**。

### V2 · R3 `A` 槽热重启 3 连压测（新 `power-quiesce.sh` 熄灯二分 + U-Boot `; reset`）
此时设备应处于 **`slot: A` (`9f4a6905`) + U-Boot Run #115**：
1. **连续 2 次 `adb reboot`（`A → A`）**：记录每次 `RECONNECT_S` 与是否出现黑屏卡死。
2. **1 次 OTA 二次切槽 `baseos-update apply`（`A → B`）**：备份 `/data/update/history` 后临时移除 Run #669 对应 SHA 行，重新推送 `.aisupd` 并执行 `baseos-update apply`，记录 `APPLY_S`、`RECONNECT_S` 及切槽后 `baseos-update status`（预期 `slot: B`、`trial: none (committed)`）。
3. **关键二分记录**：
   - 若 3/3 均 10–25s 自主恢复 → R3 `A` 槽热重启直接 PASS！
   - 若任意一次复现黑屏卡死，请务必在回执中标明**卡死瞬间电源绿灯状态**：
     - **绿灯熄灭且不再亮** → 100% 锁定 Linux `device_shutdown()` / `sys_reboot()` 内部挂死；
     - **绿灯先灭后重新点亮** → 100% 锁定 U-Boot 或 Linux 早期 `rootwait` 挂死。

### V3 · 硬件看门狗（`dw_wdt` / `/dev/watchdog`）只读探查 + 终检清理
- 执行只读探查并贴出输出：
  ```bash
  adb shell "ls -la /dev/watchdog* 2>&1; dmesg | grep -iE 'wdt|watchdog' | head -n 20; zcat /proc/config.gz 2>/dev/null | grep -iE 'CONFIG_WATCHDOG|CONFIG_DW_WATCHDOG'"
  ```
- 清理 `/mnt/sdcard/*.aisupd` 与宿主机 `/tmp/run669-verify`，确认 `perf_profile="auto"`、`/data/audio.conf` 完好，终检 `/sys/block/mmcblk0/stat` 第 5–8 列严格 **`0 0 0 0`**。

## 3. Antigravity 验收回执区（完成后请回填并提 PR 回传）

> **当前持球方**：**`Antigravity`**（待实机执行 Run #669 + U-Boot Run #115 联测并回填下方回执表）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| OTA 升级 (`Run #669`) + U-Boot (`Run #115`) & eMMC `0 0 0 0` | _待填_ | _升级前后槽位、`9f4a6905`、U-Boot SHA-256 回读、`mmcblk0/stat`_ |
| V1 · `FluxUI` #216 `O(1)` 128 字预热 + `250ms` 字体预读零卡顿 | _待填_ | _`boot_glyphs.txt` 字数、`boot_timing`、`first_render`、`FluxUI stall:` 计数_ |
| V2 · R3 `A` 槽热重启 3 连压测（2× `adb reboot` + 1× `A → B` OTA） | _待填_ | _3 次 `RECONNECT_S`；如复现黑屏务必注明绿灯灭/亮状态_ |
| V3 · `/dev/watchdog` 探查 + 收尾终检 eMMC `0 0 0 0` | _待填_ | _`watchdog` 探查输出、`/sys/fs/pstore`、终检 `mmcblk0/stat`_ |
