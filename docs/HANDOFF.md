# Pocket AIS Real-Device Acceptance Handoff (Run #755: Batch 1 + Batch 2 Cold-Boot & RK817 Short-Press)

**当前持球方**: Antigravity（真机验收）
**发起时间**: 2027-01-02
**目标设备**: Pocket AIS (`RK3562 / 4×Cortex-A53 / 2GB RAM / Mali-G52 / RK817 PMIC / aarch64`)
**前置基线**:
- 上一轮软件基线：`dengzhan007/FluxOS` `main @ 5f22916`（Run #745，R0–R3 全 `PASS`）。
- 冷启动性能参考基线（Run #691 / #709）：Pre-Linux `1.28–1.31s`，冷启动至首帧 `2.47s`（`FluxUI` `uptime_start=1170ms`、`uptime_ui=2520ms`、`first_render=14ms`）。

## 1. 目标构建产物与变更清单

| 仓库 | 提交 / PR | 构建 Run | 状态 | 变更摘要 |
| :--- | :--- | :--- | :--- | :--- |
| `dengzhan007/FluxUI` | `main @ 1ff6507` (PR #229) | [Run #903](https://github.com/dengzhan007/FluxUI/actions/runs/53267338028) | **已绿 (`success`)** | `cycle_wallpaper()` / `apply_hot_reload()` 增加 `needs_static_wallpaper_now()` 守卫，冷启动跳过非静态壁纸模式下的默认静态壁纸加载 |
| `dengzhan007/FluxOS` | `main @ 8bfce75` (PR #278) | [Run #752](https://github.com/dengzhan007/FluxOS/actions/runs/53269002328) | **已绿 (`success`)** | **Batch 1**：RK817 短按开机（`0xF4` bit 7 = `1`，`100ms`）设为默认（`short_press_power=true`，支持 `fluxos.conf` 或 `/data/short-press-power` 覆盖）；移除 `mount_squashfs_loop()` 冗余 `LOOP_SET_STATUS64`；`usr-lib.sqfs` 改为 `-b 262144`（256 KiB LZ4-HC） |
| `dengzhan007/FluxOS` | `main @ 3922499` (PR #279) | **[Run #755](https://github.com/dengzhan007/FluxOS/actions/runs/53270394828)**（统一主干构建） | **已绿 (`success`)** | **Batch 2（含全部 Batch 1 + FluxUI `1ff6507`）**：U-Boot 关闭 `CONFIG_SYS_MALLOC_CLEAR_ON_INIT`、8/4 字节对齐 `memmove`、通过 `bootargs` 透传 `fluxos.sd_phase=<deg>`；内核 SD 首轮调优快速复用相位（`±15°/0°` 3 次 CMD19 探针，失败自动回退完整扫描）、`mmc_send_app_op_cond` 4–5ms 轮询、SDIO Wi-Fi 延迟上电（`MMC_CAP2_NO_PRESCAN_POWERUP`） |

**Run #755 产物清单**（`run_id: 53270394828`）：
- `fluxos-pocket-ais-update-755`（`.aisupd` OTA 包：更新 rootfs + `boot_fit` 内核/DTB + `FluxUI @ 1ff6507`）
- `fluxos-pocket-ais-uboot-boot-755`（含自编译 Standard `uboot.img` 4 MiB FIT，供 TF 卡 LBA 16384 刷写以激活 U-Boot Batch 2 优化）
- `fluxos-pocket-ais-image-755`（完整 TF 卡镜像，备用）

> **部署说明**：`.aisupd` OTA 会原子更新 rootfs 与 `boot_fit`（内核 + DTB），但**不覆盖** TF 卡前 16 MiB 的 U-Boot。要完整验证 Batch 2 的 `fluxos.sd_phase=<deg>` 透传与 U-Boot 提速，需在 OTA 完成后将 Run #755 的 `uboot.img` 刷写到 TF 卡 `/dev/mmcblk1` 的 LBA `16384`（见 T0）。

## 2. 不可违背的安全红线

1. **eMMC 严格零写入**：严禁对 `/dev/mmcblk0*` 执行任何写入、分区、刷写 `uboot.img` 或挂载 rw 操作。刷写 U-Boot **只能**针对 TF 卡 `/dev/mmcblk1`（`seek=16384`），且刷前必须核验 `uboot.img` 精确大小为 `4194304` 字节并先备份旧 4 MiB，刷后必须清缓存回读 SHA-256 校验一致。全程各阶段必须校验 `awk '{print $5,$6,$7,$8}' /sys/block/mmcblk0/stat` 为 `0 0 0 0`。
2. **保护用户数据与现有配置**：严禁删除或覆写 `/data/audio.conf`、`perf_profile="auto"`、`Roms/`、`Saves/`、`BIOS/`。
3. **测试文件无痕清理**：临时 `.aisupd`、`/tmp/uboot-755.img`、`/data/short-press-power` 覆盖文件，以及确认新 U-Boot 稳定启动与热重启通过后的 `/mnt/sdcard/uboot-prev-backup.img`，必须在 T5 清理干净。

## 3. 真机验收脚本清单（T0–T5）

### T0: 部署 Run #755 OTA + 刷写 Standard `uboot.img` 到 TF 卡

```bash
# 1. 宿主机下载 Run #755 OTA 包与 U-Boot 产物
mkdir -p /tmp/fluxos-run755/ota /tmp/fluxos-run755/uboot
gh run download 53270394828 -R dengzhan007/FluxOS -n fluxos-pocket-ais-update-755 -D /tmp/fluxos-run755/ota
gh run download 53270394828 -R dengzhan007/FluxOS -n fluxos-pocket-ais-uboot-boot-755 -D /tmp/fluxos-run755/uboot
ls -lh /tmp/fluxos-run755/ota/*.aisupd /tmp/fluxos-run755/uboot/

# 2. 升级前基线检查
adb shell "fluxos-update status; awk '{print \$5,\$6,\$7,\$8}' /sys/block/mmcblk0/stat"

# 3. 推送 .aisupd 到 /mnt/sdcard/ 并无参执行 fluxos-update apply（自动重启切槽）
AISUPD=$(ls /tmp/fluxos-run755/ota/*.aisupd | head -n1)
adb push "$AISUPD" /mnt/sdcard/update-755.aisupd
adb shell "fluxos-update apply"

# 4. 等待重连后确认槽位切换至 3922499... 且 eMMC 零写入
adb wait-for-device
sleep 15
adb shell "fluxos-update status; awk '{print \$5,\$6,\$7,\$8}' /sys/block/mmcblk0/stat"

# 5. 定位 uboot.img（4194304 B），推送到设备 /tmp/uboot-755.img 并安全刷写到 TF 卡 /dev/mmcblk1 LBA 16384
UBOOT_IMG=$(find /tmp/fluxos-run755/uboot -name 'uboot.img' | head -n1)
test "$(wc -c < "$UBOOT_IMG")" -eq 4194304
adb push "$UBOOT_IMG" /tmp/uboot-755.img
adb shell '
  set -e
  test -b /dev/mmcblk1
  WANT_SIZE=$(wc -c < /tmp/uboot-755.img)
  test "$WANT_SIZE" -eq 4194304
  WANT_SHA=$(sha256sum /tmp/uboot-755.img | awk "{print \$1}")
  # 备份旧 U-Boot（4 MiB @ TF LBA 16384）
  dd if=/dev/mmcblk1 of=/mnt/sdcard/uboot-prev-backup.img bs=512 skip=16384 count=8192 status=none
  sync
  # 仅写入 TF 卡 /dev/mmcblk1（绝不触碰 /dev/mmcblk0）
  dd if=/tmp/uboot-755.img of=/dev/mmcblk1 bs=512 seek=16384 conv=notrunc,fsync status=none
  sync
  ( echo 3 > /proc/sys/vm/drop_caches ) 2>/dev/null || true
  GOT_SHA=$(dd if=/dev/mmcblk1 bs=512 skip=16384 count=8192 2>/dev/null | sha256sum | awk "{print \$1}")
  echo "WANT_SHA=$WANT_SHA"
  echo "GOT_SHA=$GOT_SHA"
  test "$WANT_SHA" = "$GOT_SHA"
  echo "UBOOT_FLASH_VERIFY=OK"
'
adb shell "fluxos-reboot"
adb wait-for-device
sleep 15
adb shell "fluxos-update status; awk '{print \$5,\$6,\$7,\$8}' /sys/block/mmcblk0/stat"
```

**通过标准**：
- `fluxos-update status` 显示已切换至 `3922499...` 且 `trial: none (committed)`；
- `UBOOT_FLASH_VERIFY=OK` 且刷写新 U-Boot 后设备正常重启进入 FluxUI；
- 升级前后及刷 U-Boot 后 `/sys/block/mmcblk0/stat` 第 5–8 列均为 `0 0 0 0`。

### T1: Batch 2 `fluxos.sd_phase` 透传、内核相位复用与 256K SquashFS 校验

```bash
adb shell '
  echo "=== /proc/cmdline ==="
  cat /proc/cmdline
  echo "=== dmesg SD phase reuse & mmc1 ==="
  dmesg | grep -iE "FluxOS: reused U-Boot SD tuned phase|FluxOS: U-Boot SD phase|mmc1|sdr104|tuning"
  echo "=== usr-lib.sqfs mount ==="
  mount | grep -E "/usr|squashfs|loop"
  echo "=== boot log check ==="
  for f in /data/fluxos-boot.log /tmp/fluxos-boot.log /mnt/sdcard/fluxos-boot.log; do
    [ -f "$f" ] && echo "--- $f ---" && tail -n 40 "$f"
  done
'
```

**通过标准**：
- `/proc/cmdline` 包含 `fluxos.uboot_sd_uhs=sdr104,...` 且包含 `fluxos.sd_phase=<deg>`（0–359 整数）；
- `dmesg` 出现 `FluxOS: reused U-Boot SD tuned phase <deg> (verified +/-15)`，无 SDR104 降速、CRC 或 I/O 报错；
- `usr-lib.sqfs` 正常挂载，无 `LOOP_SET_STATUS64` 相关告警。

### T2: 冷启动耗时实测（对比基线 `2.47s`）

```bash
# 在干净冷启动后采集各阶段时间戳（建议采集 2 次取对比）
adb shell '
  echo "=== cmdline uboot timestamps ==="
  tr " " "\n" < /proc/cmdline | grep -E "^fluxos\."
  echo "=== dmesg key milestones ==="
  dmesg | grep -iE "Linux version|mmc1:|reused U-Boot SD|Freeing unused|EXT4-fs.*mounted|aic8800"
  echo "=== FluxUI startup timing ==="
  grep -iE "uptime_start|uptime_ui|first_render|wallpaper" /tmp/fluxui*.log /data/fluxos-boot.log /tmp/fluxos-boot.log 2>/dev/null | tail -n 30
  echo "=== /proc/uptime ==="
  cat /proc/uptime
'
```

**通过标准**：
- 完整记录 U-Boot 时间戳、内核 `mmc1` 识别与挂载时间、`FluxUI` `uptime_start` / `uptime_ui` / `first_render`；
- 与基线（Pre-Linux `1.28–1.31s`、总冷启动 `2.47s`、`FluxUI` `uptime_ui=2520ms`）横向对比，确认无退化并量化收益。

### T3: Batch 1 RK817 短按开机（默认 `100ms`）与开关覆盖验证

```bash
# 1. 验证默认开启 short_press_power=true（100ms）
adb shell '
  echo "=== Default RK817 status ==="
  fluxos-rk817-poweroff-prep --status
  echo "=== /run/fluxos.conf ==="
  grep -i "short_press" /run/fluxos.conf 2>/dev/null || true
'

# 2. 验证 /data/short-press-power=0 覆盖回 500ms
adb shell 'printf "0\n" > /data/short-press-power && sync'
adb shell "fluxos-reboot"
adb wait-for-device
sleep 15
adb shell '
  echo "=== Overridden (0 -> 500ms) RK817 status ==="
  fluxos-rk817-poweroff-prep --status
  grep -i "short_press" /run/fluxos.conf 2>/dev/null || true
'

# 3. 删除覆盖文件并重启，验证自动恢复 100ms
adb shell 'rm -f /data/short-press-power && sync'
adb shell "fluxos-reboot"
adb wait-for-device
sleep 15
adb shell '
  echo "=== Restored default (100ms) RK817 status ==="
  fluxos-rk817-poweroff-prep --status
'
```

**物理按键实测（需人工配合）**：
- 在默认 `pwron_on_time=100ms` 状态下执行 `adb shell fluxos-poweroff` 关机，静待 3 秒后**短按电源键（约 0.1–0.2 秒即松手）**，确认机器直接点亮并冷启动进入 FluxUI（同时顺便记录本次冷启动的 T2 日志）。
- 若本次验收为纯远端无人值守，无法物理按键，则将物理按键子项标为 `BLOCKED（待人工短按电源键确认）`，软件寄存器与开关切换子项照常记录 `PASS`/`FAIL`。

**通过标准**：
- 默认 `fluxos-rk817-poweroff-prep --status` 输出 `pwron_on_time=100ms`；
- 写入 `/data/short-press-power` = `0` 重启后变为 `pwron_on_time=500ms`；删除后重启恢复 `pwron_on_time=100ms`；
- （人工按键后）短按电源键 `~0.1–0.2s` 可正常冷启动开机。

### T4: 回归校验（SDIO Wi-Fi 异步上电 + 连续热重启 + FluxUI 运行态）

```bash
adb shell '
  set -e
  echo "=== Wi-Fi / SDIO check ==="
  lsmod | grep -iE "aic8800|bsp" || true
  ip link show wlan0
  dmesg | grep -iE "mmc2|aic8800|sdio|pwrseq" | tail -n 25
  echo "=== FluxUI process & WebUI check ==="
  pidof fluxui
  curl -fsSI http://127.0.0.1:8080/ | head -n 5
'

# 连续 2 次热重启，确认不回退 eMMC 且每次均复用 sd_phase
for i in 1 2; do
  echo "=== Warm reboot #$i ==="
  adb shell "fluxos-reboot"
  adb wait-for-device
  sleep 15
  adb shell '
    echo "root=$(findmnt -no SOURCE /)"
    dmesg | grep -i "FluxOS: reused U-Boot SD tuned phase"
    ip link show wlan0 >/dev/null && echo "WLAN0=OK"
    awk "{print \$5,\$6,\$7,\$8}" /sys/block/mmcblk0/stat
  '
done
```

**通过标准**：
- `wlan0` 正常就绪、`aic8800` 驱动加载无超时或错误；
- 连续 2 次热重启均稳定从 TF 卡 `/dev/mmcblk1p*` 启动（无意外回退 eMMC），每次均命中 `FluxOS: reused U-Boot SD tuned phase`；
- `fluxui` 正常运行、WebUI 返回 HTTP 200。

### T5: 临时文件清理与最终 eMMC 零写入收口

```bash
adb shell '
  rm -f /mnt/sdcard/update-755.aisupd /mnt/sdcard/uboot-prev-backup.img /tmp/uboot-755.img /data/short-press-power
  sync
  echo "=== Final eMMC stat (must be 0 0 0 0) ==="
  awk "{print \$5,\$6,\$7,\$8}" /sys/block/mmcblk0/stat
  echo "=== Final FluxOS status ==="
  fluxos-update status
'
rm -rf /tmp/fluxos-run755
```

## 4. Antigravity 验收回执模板（完成后回填并提 PR）

| 验收项 | 结果 (`PASS`/`FAIL`/`BLOCKED`) | 关键实测证据（摘要） |
| :--- | :--- | :--- |
| T0: Run #755 OTA 升级 + TF 卡 `uboot.img` 刷写与校验 + eMMC `0 0 0 0` | `PENDING` | |
| T1: `fluxos.sd_phase` 透传 + 内核快速复用（`verified +/-15`）+ 256K `usr-lib.sqfs` | `PENDING` | |
| T2: 冷启动耗时实测（对比基线 `2.47s` / `uptime_ui=2520ms`） | `PENDING` | |
| T3: RK817 默认 `100ms` + `/data/short-press-power` 切换 `500ms`/恢复 + 短按实测 | `PENDING` | |
| T4: SDIO Wi-Fi (`wlan0`) + 连续 2 次热重启 + FluxUI 运行态 | `PENDING` | |
| T5: 临时文件清理 + 最终 eMMC `0 0 0 0` | `PENDING` | |

**回传要求**：
- 若全部 `PASS`（或仅人工物理按键待用户自测），将本文件顶部的 `当前持球方` 改为 `已完成（等待用户确认）`，并附上简短实测摘要（含冷启动耗时前后对比）；
- 若出现任何 `FAIL` 或 `BLOCKED`，请保留完整 `dmesg`、`/proc/cmdline` 与命令输出片段，将 `当前持球方` 改回 `Gemini`，不要自行修改源码。
