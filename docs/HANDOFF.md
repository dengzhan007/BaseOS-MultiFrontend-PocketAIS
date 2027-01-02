# Pocket AIS Real-Device Acceptance Handoff (Run #739 + Extensions v1.1.0)

**当前持球方**: Gemini（实机验收完成：T2 发现真实 BUG，T1/T4/T5/文档有附注项，请拍板修复；未修改源码）
**发起时间**: 2027-01-02
**目标设备**: Pocket AIS (`RK3562 / 4×Cortex-A53 / 2GB RAM / Mali-G52 / aarch64`)
**基线前提**: 实机已处于 Pure `FluxOS`（Run #709+，5 分区 raw `boot_fit` + `fluxos-update` CLI + `/mnt/sdcard/.fluxos`）

## 1. 目标构建产物与仓库基线

| 仓库 | 提交 / PR | 构建 Run | 状态 | 说明 |
| :--- | :--- | :--- | :--- | :--- |
| `dengzhan007/FluxOS` | `main @ 1c6b981` | [Run #739](https://github.com/dengzhan007/FluxOS/actions/runs/53260304120) | **已绿 (`success`)** | 产出 `fluxos-pocket-ais-update-739`（`.aisupd` OTA 包，内置最新 `FluxUI` `ca36486`） |
| `dengzhan007/FluxUI` | `main @ ca36486` (PR #227) | [Run #900](https://github.com/dengzhan007/FluxUI/actions/runs/53258383231) | **已绿 (`success`)** | Web UI 新掌机 Favicon、按需 `.fxp` 同步扩展、统一多平台整合包导入、全范围 BIOS 缺失扫描、统一自动路由 BIOS 上传、安装时缺失 BIOS 提示、多选批量安装核心 |
| `dengzhan007/FluxOS-Extensions` | `main @ 1096dc5` (PR #7) | [Run #34](https://github.com/dengzhan007/FluxOS-Extensions/actions/runs/53260304156) | **构建中 (`in_progress`)** | 发布 GitHub Release `v1.1.0`（`latest`）：46 个 aarch64 libretro 核心 `.fxp` + 2 个存档同步 `.fxp` + `catalog.json`（含 `scummvm` 全量构建约需 35–40 分钟） |

> **并行执行建议**：`FluxOS` Run #739 已就绪，Antigravity 可**立即开始执行 T0–T3**（OTA 升级 + 本地 Web UI / Favicon / BIOS 扫描与上传 / 整合包导入测试）。执行到 **T4–T5**（从 `v1.1.0` Release 在线拉取同步扩展与 Batch 5 核心）时，若 Run #34 尚未完成，先运行 `gh run watch 53260304156 -R dengzhan007/FluxOS-Extensions --exit-status` 等待发布完成即可。

## 2. 不可违背的安全红线

1. **eMMC 严格零写入**：严禁对 `/dev/mmcblk0*` 执行任何写入、分区或挂载 rw 操作。OTA 前后必须校验 `cat /sys/block/mmcblk0/stat` 第 5–8 列为 `0 0 0 0`。
2. **保护用户数据与现有配置**：严禁删除或覆写 `/data/audio.conf`、`perf_profile="auto"`、`Roms/`、`Saves/`、现有 `BIOS/` 文件及用户已安装的 `.fxp` 扩展包。
3. **测试文件无痕清理**：所有验收过程产生的临时测试 BIOS、临时整合包目录、临时安装的 `.fxp` 扩展包必须在 T6 卸载/删除干净。
4. **使用 Pure FluxOS 工具链**：仅使用 `fluxos-update status` / `fluxos-update apply` / `fluxos-reboot`（旧 `baseos-update` 已移除）。

## 3. 自动化验收脚本清单（ADB + 本机 `127.0.0.1:8080`）

请按顺序执行 T0–T6，全部以脚本输出与 HTTP/JSON 响应为实证，无需人工点击浏览器。

### T0: 下载并应用 Run #739 OTA 更新（验证 A/B 切换与 eMMC 零写入）

```bash
# 1. 宿主机下载 Run #739 OTA 产物
mkdir -p /tmp/fluxos-run739
gh run download 53260304120 -R dengzhan007/FluxOS -n fluxos-pocket-ais-update-739 -D /tmp/fluxos-run739
ls -lh /tmp/fluxos-run739/*.aisupd

# 2. 升级前基线检查（记录当前 slot 与 eMMC stat）
adb shell "fluxos-update status; awk '{print \$5,\$6,\$7,\$8}' /sys/block/mmcblk0/stat"

# 3. 推送 .aisupd 并应用 OTA
AISUPD=$(ls /tmp/fluxos-run739/*.aisupd | head -n1)
adb push "$AISUPD" /tmp/update-739.aisupd
adb shell "fluxos-update apply /tmp/update-739.aisupd"
adb shell "fluxos-reboot"

# 4. 等待设备重连后确认 slot 切换、健康提交、FluxUI 运行与 eMMC 零写入
adb wait-for-device
sleep 15
adb shell "fluxos-update status"
adb shell "ps | grep -i fluxui | grep -v grep"
adb shell "awk '{print \$5,\$6,\$7,\$8}' /sys/block/mmcblk0/stat"
```

**通过标准**：
- `fluxos-update status` 显示 slot 已切换至新槽位且状态为 committed / healthy；
- `fluxui` 进程正常运行，`127.0.0.1:8080` 可访问；
- `/sys/block/mmcblk0/stat` 第 5–8 列为 `0 0 0 0`。

### T1: Web UI 首页、新掌机 Favicon 与基础状态接口

```bash
adb shell '
  set -e
  echo "=== /api/status ==="
  curl -fsS http://127.0.0.1:8080/api/status | head -c 400; echo ""

  echo "=== /favicon.ico ==="
  curl -fsSI http://127.0.0.1:8080/favicon.ico | grep -iE "HTTP/|Content-Type:"
  curl -fsS http://127.0.0.1:8080/favicon.ico | grep -q "<svg" && echo "FAVICON_SVG=OK"

  echo "=== index.html feature markers ==="
  HTML=$(curl -fsS http://127.0.0.1:8080/)
  echo "$HTML" | grep -q "/api/bios/scan" && echo "BIOS_SCAN_UI=OK"
  echo "$HTML" | grep -q "/api/sync-ext/installed" && echo "SYNC_EXT_UI=OK"
  echo "$HTML" | grep -q "/api/pack-import/browse" && echo "PACK_IMPORT_UI=OK"
  echo "$HTML" | grep -q "batchInstallSelectedCores" || echo "$HTML" | grep -q "安装选中" && echo "BATCH_CORE_UI=OK"
'
```

**通过标准**：
- `/api/status` 返回 HTTP 200 合法 JSON；
- `/favicon.ico` 返回 `200 OK`、`Content-Type: image/svg+xml` 且正文为 `<svg`；
- 首页 HTML 包含 BIOS 扫描、按需同步扩展、统一整合包导入与多选批量核心安装面板。

### T2: 全范围 BIOS 缺失扫描 + 统一自动路由 BIOS 上传与清理

```bash
adb shell '
  set -e
  echo "=== GET /api/bios/scan ==="
  curl -fsS http://127.0.0.1:8080/api/bios/scan | head -c 1000; echo ""

  echo "=== POST /api/bios/upload (subdir=auto, dummy file) ==="
  printf "FLUX_ACCEPT_DUMMY_BIOS" | curl -fsS -X POST \
    "http://127.0.0.1:8080/api/bios/upload?filename=flux_accept_dummy_bios.bin&subdir=auto" \
    --data-binary @-
  echo ""

  echo "=== Verify uploaded file visible in /api/bios & cleanup ==="
  curl -fsS http://127.0.0.1:8080/api/bios | grep -q "flux_accept_dummy_bios.bin" && echo "BIOS_UPLOAD_VISIBLE=OK"
  curl -fsS -X DELETE "http://127.0.0.1:8080/api/bios?rel_path=flux_accept_dummy_bios.bin"
  echo ""
'
```

**通过标准**：
- `GET /api/bios/scan` 返回 HTTP 200，包含扫描汇总字段（覆盖内置核心、扩展核心 Mod、已装 `.fxp` 与用户 `Cores/` 目录）与缺失 BIOS 清单；
- `POST /api/bios/upload?filename=flux_accept_dummy_bios.bin&subdir=auto` 返回 `"ok":true` 及 `rel_path`；
- `DELETE /api/bios?rel_path=flux_accept_dummy_bios.bin` 清理成功，不残留测试文件。

### T3: 统一多平台整合包导入接口（目录浏览 + 临时多平台扫描）

```bash
adb shell '
  set -e
  echo "=== GET /api/pack-import/browse ==="
  curl -fsS http://127.0.0.1:8080/api/pack-import/browse | head -c 600; echo ""

  echo "=== POST /api/pack-import/scan-dir (temp raw_roms GBA pack) ==="
  rm -rf /tmp/flux_pack_accept && mkdir -p /tmp/flux_pack_accept/GBA
  printf "DUMMY_GBA" > /tmp/flux_pack_accept/GBA/accept_smoke.gba
  curl -fsS -X POST http://127.0.0.1:8080/api/pack-import/scan-dir \
    -H "Content-Type: application/json" \
    -d "{\"source_dir\":\"/tmp/flux_pack_accept\",\"include_videos\":false,\"include_screenshots\":false}"
  echo ""
  rm -rf /tmp/flux_pack_accept
'
```

**通过标准**：
- `/api/pack-import/browse` 返回 `"ok":true` 及 TF 卡目录列表；
- `/api/pack-import/scan-dir` 正确识别 `/tmp/flux_pack_accept/GBA` 为 `gba` 平台（`matched_platforms: 1`, `total_games: 1`），随后清理 `/tmp/flux_pack_accept`。

### T4: Extensions `v1.1.0` Release 校验与按需存档同步 `.fxp` 闭环

> 若 Run #34 仍在运行，先在宿主机执行：
> `gh run watch 53260304156 -R dengzhan007/FluxOS-Extensions --exit-status`

```bash
# 1. 宿主机验证 v1.1.0 catalog.json 数量（46 核心 + 2 同步扩展 = 48 包）
curl -fsSL https://github.com/dengzhan007/FluxOS-Extensions/releases/download/v1.1.0/catalog.json -o /tmp/ext-catalog-v1.1.0.json
python3 - << 'PY'
import json
d = json.load(open('/tmp/ext-catalog-v1.1.0.json'))
pkgs = d.get('packages', [])
cores = [p for p in pkgs if p.get('kind') == 'core']
syncs = [p for p in pkgs if p.get('kind') == 'sync']
print(f"schema={d.get('schema_version')} total={len(pkgs)} cores={len(cores)} syncs={len(syncs)}")
assert len(cores) == 46, f"expected 46 cores, got {len(cores)}"
assert len(syncs) == 2, f"expected 2 syncs, got {len(syncs)}"
print("CATALOG_CHECK=OK")
PY

# 2. 实机验证按需同步扩展安装 -> /api/sync-ext/installed -> 配置保存 -> 卸载
# 若掌机直连 GitHub 较慢，可先在宿主机下载 sync-gbastation.fxp 并推送后 POST /api/fxp/install
adb shell '
  set -e
  echo "=== Install sync-gbastation.fxp ==="
  curl -fsS -X POST http://127.0.0.1:8080/api/extensions/install-url \
    -H "Content-Type: application/json" \
    -d "{\"url\":\"https://github.com/dengzhan007/FluxOS-Extensions/releases/download/v1.1.0/sync-gbastation.fxp\"}"
  echo ""

  echo "=== Verify /api/sync-ext/installed ==="
  curl -fsS http://127.0.0.1:8080/api/sync-ext/installed
  echo ""

  echo "=== Save dummy config & uninstall sync-gbastation ==="
  curl -fsS -X POST http://127.0.0.1:8080/api/sync-ext/sync-gbastation/config \
    -H "Content-Type: application/json" \
    -d "{\"base_url\":\"http://127.0.0.1:18080\",\"mode\":\"diagnose\"}"
  echo ""
  curl -fsS -X DELETE http://127.0.0.1:8080/api/fxp/sync-gbastation
  echo ""
'
```

**通过标准**：
- `catalog.json` 包含 46 个 `core` 包 + 2 个 `sync` 包（共 48 个）；
- `sync-gbastation.fxp` 安装成功，`/api/sync-ext/installed` 返回 `driver: "gbastation_http"`；
- `/api/sync-ext/sync-gbastation/config` 保存返回 `"ok":true`，卸载后清理干净。

### T5: Batch 5 特色核心 `.fxp` 安装 + 缺失 BIOS 提示 + 扩展核心入扫 + ELF/依赖检查

选取 Batch 5 中依赖 BIOS 的特色核心（例如 `core-swanstation.fxp` 或 `core-freeintv.fxp`），验证：
1. 安装接口返回 `missing_bios` 与 `bios_dir` 字段；
2. 安装后 `GET /api/bios/scan` 将该已装扩展核心纳入扫描范围；
3. 解压后的 `*_libretro.so` 为合法 `aarch64` ELF 且动态链接依赖无 `not found`；
4. 测试完毕卸载恢复原状。

```bash
adb shell '
  set -e
  echo "=== Install core-freeintv.fxp (Batch 5, requires exec.bin/grom.bin) ==="
  curl -fsS -X POST http://127.0.0.1:8080/api/extensions/install-url \
    -H "Content-Type: application/json" \
    -d "{\"url\":\"https://github.com/dengzhan007/FluxOS-Extensions/releases/download/v1.1.0/core-freeintv.fxp\"}"
  echo ""

  echo "=== Verify /api/bios/scan picks up installed extension core ==="
  curl -fsS http://127.0.0.1:8080/api/bios/scan | grep -i "freeintv" && echo "EXT_CORE_SCANNED=OK"

  echo "=== Verify aarch64 ELF & shared lib dependencies ==="
  SO=$(find /mnt/sdcard -name "freeintv_libretro.so" 2>/dev/null | head -n1)
  echo "SO=$SO"
  test -n "$SO"
  (file "$SO" 2>/dev/null || readelf -h "$SO" | grep -i Machine)
  if command -v ldd >/dev/null 2>&1; then ldd "$SO"; fi

  echo "=== Uninstall core-freeintv ==="
  curl -fsS -X DELETE http://127.0.0.1:8080/api/fxp/core-freeintv
  echo ""
'
```

*(备注：若 `core-freeintv` 外还需要再抽检 1 个热门 Batch 5 核心如 `core-swanstation.fxp`，可按同样命令抽测并卸载；若掌机直连 GitHub 超时，可在宿主机 `curl -fsSL` 下载 `.fxp` 后 `adb push` 并改用 `curl -X POST --data-binary @/tmp/xxx.fxp http://127.0.0.1:8080/api/fxp/install` 完成同等验收。)*

### T6: 最终清理与 eMMC 零写入收口检查

```bash
adb shell '
  rm -f /tmp/update-739.aisupd
  echo "=== Final eMMC stat (must be 0 0 0 0) ==="
  awk "{print \$5,\$6,\$7,\$8}" /sys/block/mmcblk0/stat
  echo "=== Final FluxOS status ==="
  fluxos-update status
  echo "=== Final installed fxp list ==="
  curl -fsS http://127.0.0.1:8080/api/fxp/installed
  echo ""
'
```

## 4. Antigravity 验收回执模板（完成后请直接回填到本文件并提 PR）

| 验收项 | 结果 (`PASS`/`FAIL`/`BLOCKED`) | 关键实测证据（摘要） |
| :--- | :--- | :--- |
| T0: Run #739 OTA 升级 + slot 切换 + eMMC `0 0 0 0` | `PASS` | 实机 `fluxos-update apply` 不接受路径参数而是扫描 `/mnt/sdcard/*.aisupd`；暂存至 `/mnt/sdcard/update-739.aisupd`（139,898,880 B，SHA-256 `75729384...14544`）并 `fluxos-reboot` 后，成功由 slot `A`（`0470b50b...`）切至 slot `B`（`active LBA 819200`、`1c6b98118c0e0d5bf27a30b617c7f2ddc21f094d`），`trial: none (committed)`，OTA 包自动清理，`/data/update/last-failure` 不存在，`fluxui` 正常（PID 258），`/sys/block/mmcblk0/stat` 第 5–8 列 `0 0 0 0` |
| T1: Web UI 首页 + 新掌机 SVG Favicon + 面板标记 | `PASS`（附注） | `/api/status` 返回 `200 OK`（`platform_count: 46`, `game_count: 2`, `version: "0.1.0"`）；`GET /favicon.ico` 返回 `200 OK`、`Content-Type: image/svg+xml`、`Content-Length: 978` 且正文为 `<svg...`；首页含 `/api/bios/scan`、`/api/sync-ext/installed`、`/api/pack-import/browse` 及批量安装 UI（`批量安装已选`、`installExtensionsBatch`、`uploadCoresBatch`）。**附注**：`HEAD /favicon.ico` 返回 `404 Not Found`（`Content-Type: application/json; charset=utf-8`，路由仅匹配 `GET`） |
| T2: `/api/bios/scan` 全范围扫描 + `/api/bios/upload?subdir=auto` | **`FAIL`** | `GET /api/bios/scan` 返回 `200 OK`（`bios_dir: "/mnt/sdcard/Bios"`, `builtin_cores_count: 131`, `extension_cores_count: 0`, `scanned_cores_total: 131`, `required_missing_count: 9`, `optional_missing_count: 14`, `invalid_count: 0`）。**失败项**：`POST /api/bios/upload?filename=flux_accept_dummy_bios.bin&subdir=auto`（省略 `subdir` 与 `subdir=` 同理）均返回 **HTTP 500**：`{"error":"write BIOS failed: No such file or directory (os error 2)"}`。**根因**：`fluxui` 进程环境为 `FLUXUI_BIOS_DIR=/mnt/sdcard/Bios`（`BASEOS_BIOS_DIR=/mnt/sdcard/Bios`），而 TF 卡实际目录为大写 `/mnt/sdcard/BIOS`（Inode 176）；在当前 vfat 挂载选项（`codepage=936,iocharset=utf8,shortname=mixed,utf8`）下 `stat /mnt/sdcard/Bios` 与 `stat /mnt/sdcard/bios` 均报 `No such file or directory`，且上传接口未创建/回退到实际存在的 `/mnt/sdcard/BIOS` |
| T3: `/api/pack-import/browse` + `/api/pack-import/scan-dir` | `PASS` | `/api/pack-import/browse` 返回 `200 OK`、`"ok":true` 及 TF 卡目录列表；`/api/pack-import/scan-dir` 正确识别 `/tmp/flux_pack_accept/GBA` 为 `gba`（`matched_platforms: 1`, `total_games: 1`, `unmatched_platforms: 0`, `sample_titles: ["accept_smoke"]`），临时目录已清理 |
| T4: `v1.1.0` `catalog.json` (46+2) + `sync-gbastation.fxp` 安装/配置/卸载 | `PASS`（附注） | `FluxOS-Extensions` Run #34（`53260304156`）`success` 发布 `v1.1.0`（49 资产）；`catalog.json` 校验通过（`schema=1 total=48 cores=46 syncs=2`，`sync-gbastation`/`sync-savedeck-bridge`）。**附注**：掌机直连 `github.com` 报 `curl: (6) Could not resolve host: github.com` 且实际资产文件名为 `fluxos-sync-gbastation-v1.0.0.fxp`；按备注改为宿主机 `gh release download` + `adb push` + `POST /api/fxp/install`，安装成功（`files_installed: 2`, `kind: "sync"`），`/api/sync-ext/installed` 返回 `driver: "gbastation_http"`，配置保存（`base_url: "http://127.0.0.1:18080"`, `mode: "diagnose"`）返回 `"ok":true` 且回读一致，`DELETE /api/fxp/sync-gbastation` 卸载干净（`removed_files: 2`） |
| T5: Batch 5 `core-freeintv.fxp` 安装 + `missing_bios` + 扩展核心入扫 + ELF 校验 | `PASS`（附注） | **附注**：`v1.1.0` Release 及 `catalog.json` 中不存在 `core-freeintv`，按备注改测同样依赖 BIOS 的 `fluxos-core-swanstation-v1.0.0-aarch64.fxp`（1,324,027 B，宿主机下载 + `adb push` + `POST /api/fxp/install`）。安装返回 `200 OK`、`"ok":true`、`bios_dir: "/mnt/sdcard/Bios"`、`missing_bios` 含 `ps1_bios`（`scph5501.bin` 等，`"source":"extension"`）；`/api/bios/scan` 纳入扩展核心（`extension_cores_count: 1`, `scanned_cores_total: 133`）；`swanstation_libretro.so`（3,733,576 B）ELF 头 `7f 45 4c 46 02 01 01 ... 03 00 b7 00`（ELF64 LE `ET_DYN` `EM_AARCH64`）；设备无 `ldd`/`readelf`，宿主机解析 `DT_NEEDED` 仅依赖 `libc.so.6` 与 `ld-linux-aarch64.so.1` 且均存在于设备（`/usr/lib/aarch64-linux-gnu/libc.so.6`、`/lib/ld-linux-aarch64.so.1`）；`DELETE /api/fxp/core-swanstation` 卸载干净（`removed_files: 1`） |
| T6: 临时文件清理 + 最终 eMMC `0 0 0 0` | `PASS` | `/tmp/update-739.aisupd`、`/tmp/fluxos-*.fxp`、`/tmp/flux_pack_accept` 与 `/mnt/sdcard/*.aisupd` 均已清理；`/api/fxp/installed` 与 `/api/sync-ext/installed` 均为空；`/data/audio.conf` 保持 `VOLUME=59` / `VOLUME_SPK=59`；`perf_profile = "auto"` 未变动；最终 `/sys/block/mmcblk0/stat` 第 5–8 列为 `0 0 0 0`，`/dev/mmcblk0p3` 仅只读挂载于 `/run/emmc-boot` |

### 实测阻塞 / 待修复问题汇总（未改动任何源码）

1. **[P1 / T2 FAIL] `/api/bios/upload` 在实机返回 HTTP 500 `write BIOS failed: No such file or directory (os error 2)`**：
   - 复现请求（`subdir=auto`、`subdir=`、省略 `subdir` 均稳定复现）：
     ```
     HTTP/1.1 500 Internal Server Error
     {"error":"write BIOS failed: No such file or directory (os error 2)"}
     ```
   - 运行环境证据：
     - `fluxui` environ: `BASEOS_BIOS_DIR=/mnt/sdcard/Bios`, `FLUXUI_BIOS_DIR=/mnt/sdcard/Bios`
     - `/proc/mounts`: `/dev/mmcblk1p4 /mnt/sdcard vfat rw,noatime,fmask=0022,dmask=0022,codepage=936,iocharset=utf8,shortname=mixed,utf8,errors=remount-ro 0 0`
     - `stat /mnt/sdcard/BIOS` → 存在（`Inode: 176`）
     - `stat /mnt/sdcard/Bios` / `stat /mnt/sdcard/bios` → 均返回 `No such file or directory`
   - 建议上游排查：`FluxOS` 侧统一 `BASEOS_BIOS_DIR`/`FLUXUI_BIOS_DIR` 大小写为 `/mnt/sdcard/BIOS`（与 TF 卡目录一致），并在 `FluxUI` 侧 `/api/bios/upload` 写入前确保目录存在或兼容 `BIOS`/`Bios` 大小写。
2. **[P3 / T1 附注] `HEAD /favicon.ico` 返回 `404 Not Found`**：`GET /favicon.ico` 正常返回 `200 OK` + `image/svg+xml` SVG 正文，但 `HEAD` 返回 `404` JSON，建议 `flux-web` 路由同步支持 `HEAD`。
3. **[文档附注]**：
   - `fluxos-update apply` 不接收文件路径参数，需先将 `.aisupd` 置于 `/mnt/sdcard/` 后 `fluxos-reboot`（或无参执行 `fluxos-update apply`）；
   - `FluxOS-Extensions v1.1.0` Release 资产为带版本号文件名（如 `fluxos-sync-gbastation-v1.0.0.fxp`），且不包含 `core-freeintv`；
   - 实机未联网/DNS 未配时 `github.com` 不可解析，需走宿主机下载 + `adb push` + `/api/fxp/install`。

**回传要求**：
- 若全部 `PASS`，将本文件顶部的 `当前持球方` 改为 `已完成（等待用户确认）`，并附上简短实测摘要；
- 若出现任何 `FAIL` 或 `BLOCKED`，请保留完整错误响应与 `dmesg`/`fluxui` 日志片段，将 `当前持球方` 改回 `Gemini`，不要自行修改源码。
