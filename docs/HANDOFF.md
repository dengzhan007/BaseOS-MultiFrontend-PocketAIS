# Pocket AIS Real-Device Re-Check Handoff (Run #745: T2 BIOS Case Fix + T1 HEAD Favicon)

**当前持球方**: 已完成（等待用户确认）
**发起时间**: 2027-01-02
**目标设备**: Pocket AIS (`RK3562 / 4×Cortex-A53 / 2GB RAM / Mali-G52 / aarch64`)
**前置验收记录**: Run #739 + Extensions `v1.1.0`（PR #274，已合并 `f8768e4`）中 T0/T3/T4/T5/T6 全部 `PASS`，仅 T2 命中 vfat `BIOS`/`Bios` 大小写 bug（P1）、T1 附注 `HEAD /favicon.ico` 返回 404（P3）。

## 1. 目标构建产物与修复基线

| 仓库 | 提交 / PR | 构建 Run | 状态 | 修复内容 |
| :--- | :--- | :--- | :--- | :--- |
| `dengzhan007/FluxUI` | `main @ 9aed48f` (PR #228) | [Run #902](https://github.com/dengzhan007/FluxUI/actions/runs/53265209030) | **已绿 (`success`)** | `resolve_existing_dir_ci` 对 `$FLUXUI_BIOS_DIR` 与默认 BIOS 目录做父目录大小写无关匹配；`build_fxp_roots` 统一复用 `resolve_bios_dir_from_games`；`/favicon.ico` 支持 `GET | HEAD` |
| `dengzhan007/FluxOS` | `main @ 5f22916` (PR #275) | [Run #745](https://github.com/dengzhan007/FluxOS/actions/runs/53265223607) | **已绿 (`success`)** | `overlay/usr/sbin/frontend-session` 优先复用 TF 卡已有 `BIOS`/`Bios`/`bios` 目录大小写（新建默认 `BIOS`）；产出 `fluxos-pocket-ais-update-745`（`.aisupd` OTA 包，内置 `FluxUI @ 9aed48f`） |

## 2. 不可违背的安全红线

1. **eMMC 严格零写入**：严禁对 `/dev/mmcblk0*` 执行任何写入、分区或挂载 rw 操作。OTA 前后必须校验 `cat /sys/block/mmcblk0/stat` 第 5–8 列为 `0 0 0 0`。
2. **保护用户数据与现有配置**：严禁删除或覆写 `/data/audio.conf`、`perf_profile="auto"`、`Roms/`、`Saves/`、现有 `BIOS/` 文件。
3. **测试文件无痕清理**：临时上传的测试 BIOS 文件与 `.aisupd` 包必须在复检完成后清理干净。

## 3. 轻量复检脚本清单（R0–R3）

### R0: 下载并应用 Run #745 OTA 更新

```bash
# 1. 宿主机下载 Run #745 OTA 产物
mkdir -p /tmp/fluxos-run745
gh run download 53265223607 -R dengzhan007/FluxOS -n fluxos-pocket-ais-update-745 -D /tmp/fluxos-run745
ls -lh /tmp/fluxos-run745/*.aisupd

# 2. 升级前基线检查
adb shell "fluxos-update status; awk '{print \$5,\$6,\$7,\$8}' /sys/block/mmcblk0/stat"

# 3. 推送到 /mnt/sdcard/ 后无参执行 fluxos-update apply 并重启
AISUPD=$(ls /tmp/fluxos-run745/*.aisupd | head -n1)
adb push "$AISUPD" /mnt/sdcard/update-745.aisupd
adb shell "fluxos-update apply"
adb shell "fluxos-reboot"

# 4. 等待设备重连后确认 slot 切换（B -> A）、健康提交、新环境变量与 eMMC 零写入
adb wait-for-device
sleep 15
adb shell "fluxos-update status"
adb shell "tr '\0' '\n' < /proc/\$(pidof fluxui | awk '{print \$1}')/environ | grep -E 'BIOS_DIR'"
adb shell "awk '{print \$5,\$6,\$7,\$8}' /sys/block/mmcblk0/stat"
```

**通过标准**：
- `fluxos-update status` 显示已切至新槽位（`5f22916...`）且 `trial: none (committed)`；
- `fluxui` 进程环境变量中 `FLUXUI_BIOS_DIR=/mnt/sdcard/BIOS`、`BASEOS_BIOS_DIR=/mnt/sdcard/BIOS`；
- `/sys/block/mmcblk0/stat` 第 5–8 列为 `0 0 0 0`。

### R1: T1 复检（`HEAD /favicon.ico` + `GET /favicon.ico`）

```bash
adb shell '
  set -e
  echo "=== HEAD /favicon.ico ==="
  curl -fsSI http://127.0.0.1:8080/favicon.ico | grep -iE "HTTP/|Content-Type:"
  echo "=== GET /favicon.ico ==="
  curl -fsS http://127.0.0.1:8080/favicon.ico | grep -q "<svg" && echo "FAVICON_SVG=OK"
'
```

**通过标准**：
- `HEAD /favicon.ico` 返回 `HTTP/1.1 200 OK` 且 `Content-Type: image/svg+xml`；
- `GET /favicon.ico` 正文包含 `<svg`。

### R2: T2 复检（`/api/bios/scan` + `/api/bios/upload?subdir=auto` + 回读 + 删除）

```bash
adb shell '
  set -e
  echo "=== GET /api/bios/scan ==="
  curl -fsS http://127.0.0.1:8080/api/bios/scan | head -c 500; echo ""

  echo "=== POST /api/bios/upload (subdir=auto, dummy file) ==="
  printf "FLUX_ACCEPT_DUMMY_BIOS" | curl -fsS -X POST \
    "http://127.0.0.1:8080/api/bios/upload?filename=flux_accept_dummy_bios.bin&subdir=auto" \
    --data-binary @-
  echo ""

  echo "=== Verify file on /mnt/sdcard/BIOS and via /api/bios ==="
  ls -la /mnt/sdcard/BIOS/flux_accept_dummy_bios.bin
  curl -fsS http://127.0.0.1:8080/api/bios | grep -q "flux_accept_dummy_bios.bin" && echo "BIOS_UPLOAD_VISIBLE=OK"

  echo "=== DELETE /api/bios?rel_path=flux_accept_dummy_bios.bin ==="
  curl -fsS -X DELETE "http://127.0.0.1:8080/api/bios?rel_path=flux_accept_dummy_bios.bin"
  echo ""
  test ! -e /mnt/sdcard/BIOS/flux_accept_dummy_bios.bin && echo "BIOS_CLEANUP=OK"
'
```

**通过标准**：
- `GET /api/bios/scan` 返回 HTTP 200 且 `bios_dir` 为 `"/mnt/sdcard/BIOS"`；
- `POST /api/bios/upload?filename=flux_accept_dummy_bios.bin&subdir=auto` 返回 HTTP 200、`"ok":true` 及 `rel_path`；
- 文件实际写入 `/mnt/sdcard/BIOS/flux_accept_dummy_bios.bin` 且在 `GET /api/bios` 中可见；
- `DELETE /api/bios?rel_path=flux_accept_dummy_bios.bin` 返回 HTTP 200 且文件清理干净。

### R3: 最终清理与 eMMC 零写入收口

```bash
adb shell '
  rm -f /mnt/sdcard/update-745.aisupd
  echo "=== Final eMMC stat (must be 0 0 0 0) ==="
  awk "{print \$5,\$6,\$7,\$8}" /sys/block/mmcblk0/stat
  echo "=== Final FluxOS status ==="
  fluxos-update status
'
```

## 4. Antigravity 复检回执模板（完成后回填并提 PR）

| 复检项 | 结果 (`PASS`/`FAIL`/`BLOCKED`) | 关键实测证据（摘要） |
| :--- | :--- | :--- |
| R0: Run #745 OTA 升级 + slot 切换 + `FLUXUI_BIOS_DIR=/mnt/sdcard/BIOS` + eMMC `0 0 0 0` | `PASS` | 下载 `fluxos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（139,898,880 B，SHA256 `E72DC585BC9DBF0450F1BF8E1F19850CED00A2DFD94817A990867ECD076A494D`）推送至 `/mnt/sdcard/update-745.aisupd`（21.0 MB/s）；无参执行 `fluxos-update apply`（53s，exit 0，自动触发重启）后重连：`uptime` `up 0 min`，槽位由 `B`（`1c6b98118c0e0d5bf27a30b617c7f2ddc21f094d`）切至 `A`（`5f229163fd365f4dd2aaff8307350d6348204b9d`，`trial: none (committed)`）；`fluxui` PID `253` 环境变量 `FLUXUI_BIOS_DIR=/mnt/sdcard/BIOS`、`BASEOS_BIOS_DIR=/mnt/sdcard/BIOS`；OTA 前后 `/sys/block/mmcblk0/stat` 第 5–8 列均为 `0 0 0 0`。 |
| R1: `HEAD /favicon.ico` 200 OK (`image/svg+xml`) + `GET /favicon.ico` | `PASS` | `HEAD /favicon.ico` 返回 `HTTP/1.1 200 OK` 与 `Content-Type: image/svg+xml`；`GET /favicon.ico` 返回 978 字节 SVG（含 `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">...`），`FAVICON_SVG=OK`。 |
| R2: `/api/bios/scan` (`bios_dir="/mnt/sdcard/BIOS"`) + `/api/bios/upload?subdir=auto` + `DELETE` | `PASS` | `GET /api/bios/scan` HTTP 200，`"bios_dir":"/mnt/sdcard/BIOS"`、`builtin_cores_count: 131`、`extension_cores_count: 0`、`invalid_count: 0`；`POST /api/bios/upload?filename=flux_accept_dummy_bios.bin&subdir=auto` HTTP 200，`{"auto_routed":false,"bios_dir":"/mnt/sdcard/BIOS","ok":true,"rel_path":"flux_accept_dummy_bios.bin","size_bytes":22}`；实体落盘 `/mnt/sdcard/BIOS/flux_accept_dummy_bios.bin`（22 B）且 `GET /api/bios` HTTP 200 可见（`BIOS_UPLOAD_VISIBLE=OK`）；`DELETE /api/bios?rel_path=flux_accept_dummy_bios.bin` HTTP 200，`{"deleted":"flux_accept_dummy_bios.bin","ok":true}`（`BIOS_CLEANUP=OK`）。 |
| R3: 临时文件清理 + 最终 eMMC `0 0 0 0` | `PASS` | `/mnt/sdcard/*.aisupd` 不存在（`fluxos-update status` 显示 `payload: none on the card`），`/mnt/sdcard/BIOS` 已恢复为空目录（仅 `.` / `..`）；宿主机临时下载目录已删除；最终 `awk '{print $5,$6,$7,$8}' /sys/block/mmcblk0/stat` 输出 `0 0 0 0`，槽位保持 `A`（`5f229163fd365f4dd2aaff8307350d6348204b9d`，`trial: none (committed)`）。 |

### 实测摘要（2027-01-02）

- **复检结论**：R0–R3 全部 `PASS`，Run #739 验收发现的 T2（P1：BIOS 大小写路径与上传）与 T1（P3：`HEAD /favicon.ico`）已全部修复通过。
- **补充说明**：无参 `fluxos-update apply` 执行完成后（53s，exit 0）设备已自动重启并切换至槽位 `A` 完成提交，无需额外手动执行 `fluxos-reboot`。
- **安全校验**：升级前、升级后及最终收口三次读取 `/sys/block/mmcblk0/stat`，第 5–8 列均为 `0 0 0 0`；未触碰任何用户配置、ROM 或存档。
- **基线记录**：`dengzhan007/FluxOS` `main @ 5f22916`（Run #745 / `53265223607`），内置 `FluxUI @ 9aed48f`（Run #902）。

**回传要求**：
- 若 R0–R3 全部 `PASS`，将本文件顶部的 `当前持球方` 改为 `已完成（等待用户确认）`，并附上简短实测摘要；
- 若出现任何 `FAIL` 或 `BLOCKED`，请保留完整错误响应与日志片段，将 `当前持球方` 改回 `Gemini`，不要自行修改源码。
