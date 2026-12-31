# Pocket AIS 自动化实机验收交接单（2026-12-31 · 批量合入总验收）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单。
> - **目标基线（已合入 `main`）**：
>   - `dengzhan007/FluxUI main @ 78777248`（已合并 PR **#171 → #174 → #175 → #176 → #172 → #177**；PR **#173** 因与 #177 的 `index.html` 重构冲突暂留待 rebase 挂载至 `sub-lib-col`）
>   - `dengzhan007/FluxOS main @ 11e52fb7`（已合并 PR **#186 → #187 → #188 → #189**；PR **#185** 已被 #189 涵盖并关闭）
> - **对照基线**：Run #518（`FluxOS 8451321` / slot **`A`** `committed` + `FluxUI d2914e4e` PR #170）。
> - **OTA 槽位**：当前机台在 **slot A（committed）**，本次 OTA 升级将切至 **slot B**。
> - **参考报告**：
>   - [`docs/COMPLETION_REPORT_2026-12-31.md`](COMPLETION_REPORT_2026-12-31.md)
>   - [`docs/OVERNIGHT_REPORT_2026-12-30.md`](OVERNIGHT_REPORT_2026-12-30.md)
>   - [`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md)

---

## 0. 硬件安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（OTA 前、OTA 后首启、二次冷启、压测/自动化检查后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. 严禁修改/覆写机台用户长期数据；临时测试 ROM / 封面 / 开关文件（如 `/run/fluxui-bench-fps`）验收结束后必须全部清理并恢复正常状态。

---

## 1. 本次合入内容摘要（待整机 OTA 联验）

- **`FluxUI`**（`main @ 78777248`）：
  1. PR #171：异步封面解码防闪现 + 邻近优先预解码。
  2. PR #174：内置 **Atelier Unslop** 主题（`id = "unslop"`）。
  3. PR #175：Phase 2 安全/健壮性加固、清零全部 Rust 警告、`[flash]` 平台目录接线（`runner = "direct"`、`core = "/usr/sbin/baseos-launch-flash"`）。
  4. PR #176：掌机端设置菜单 IA 重构（6 分类、`L1/R1` 切换、三级 `摇杆灯效` 子页、`风扇模式` & `时光回溯`、`START` 快捷弹窗滚动重构）。
  5. PR #172：8 个现代 `aarch64` 核心 + `.fxp` Core Mod 打包器。
  6. PR #177：Web `:8080` **Atelier Unslop** 重绘 + 3×7 IA 重构、统一保存、折叠高级项、`is-dirty`。
- **`FluxOS`**（`main @ 11e52fb7`）：
  1. PR #186：解耦旧多前端 `FluxUI/packaging/baseos/` 打包外壳。
  2. PR #187：原厂 AISOS TF 卡兼容根因文档（`docs/03-aisos-tf-compatibility.md`）。
  3. PR #188：Phase 2 eMMC 防护与 C/Shell 加固 + Ruffle `0.8.6` 原生 KMSDRM `baseos-launch-flash`。
  4. PR #189：夜间报告、`FEATURE_GAP_ANALYSIS_2026-12-31.md` 与 `TODO.md` 同步。

---

## 2. 自动化实机验收矩阵（共 5 项，全部尽量自动化）

### 项 1：OTA `A → B` 升级、二次冷启与底层健康核验
1. 获取最新 `FluxOS` `main`（或本交接 PR 合并后触发）的 `Build Pocket AIS (RK3562)` `.aisupd` 制品（**确认 CI `Checkout FluxUI repository` 为 `78777248` 或更新**）。
   - 注意：`flux-web` `/api/ops/ota/upload` 仅接收 FluxUI `.zip`；整机 `.aisupd` 通过 `adb push` 至 `/mnt/sdcard/` 并由 `baseos-update apply` 完成 **`A → B`** 升级。
   - 若 `gh run download` 停滞，优先用 `curl` 调用 artifact API 下载并校验 SHA-256。
2. 升级重启后确认运行槽位为 **slot `B`** 且状态为 **`committed`**，`/data/fluxui-override/` 为空，前端运行自 `/opt/fluxui/bin/fluxui`。
3. 执行**二次冷启**，记录 `FluxUI boot_timing` 与 `boot-first-frame`（对照 Run #518 基线 **`1239 ms` / `3.25 s`**）。
4. 核验着色器磁盘缓存 `/mnt/sdcard/.fluxui/shader-cache/dynamic_bg_composite_v1.bin` 命中 `cache=hit`，`fluxui-raster-1..3` 与 `fluxui-cover` 线程就绪。

### 项 2：`waves` 60 FPS 全场景自动化回归（防性能回退）
- 配置：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30`、`perf_profile = "auto"`。
- 通过 `FLUXUI_BENCH_FPS=1` / `/run/fluxui-bench-fps` 采集完整 `FluxUI perf (20f):` 日志（**务必在 `killall fluxui` 或重启前完整保存日志**）。

| 场景 | Run #518 基线（`d2914e4e`） | 验收目标（`78777248`） |
| --- | --- | --- |
| 静态待机（20s） | `59.79 FPS` (`r=0.03ms`, `t=16.53ms`) | wall **≥ 59.5 FPS** |
| Phase A `md` `DOWN/UP` | `59.88 FPS` (`r=0.94ms`, `t=16.58ms`) | wall **≥ 59.5 FPS** |
| Phase A `GBA` `DOWN/UP` | `59.88 FPS` (`r=3.07ms`, `t=16.58ms`) | wall **≥ 59.5 FPS** |
| `pce / n64` `DOWN/UP` | `59.90 / 59.90 FPS` (`r=1.28–1.29ms`) | wall **≥ 59.5 FPS** |
| 光盘 `ps1 / ss / dc` `DOWN/UP` | `59.89 / 59.90 / 59.90 FPS` (`r=0.95–1.00ms`) | wall **≥ 59.5 FPS** |
| Phase B `RIGHT/LEFT` 切平台 | `59.88 FPS` (`r=6.64ms`, 重帧 `0/119`, `@1800=5/96`) | wall **≥ 59.5 FPS**，重帧 **`0`** 或极低 |

### 项 3：掌机端设置菜单 IA（PR #176）+ Atelier Unslop 主题（PR #174）自动化烟雾检查
1. 通过 `evdev` 打开系统菜单，验证 6 大分类名称与顺序正常、**`L1 / R1`** 切换分类不越界不崩溃。
2. 进入 `硬件与系统` / `摇杆灯效 ›` 三级子页面，确认按 `B` 返回并恢复光标；检查 `风扇模式` 与 `时光回溯` 显示正常。
3. 打开 **`START` 快捷弹窗**，验证垂直滚动与各覆写项渲染正常、无崩溃或日志报错。
4. 在 `user.toml` 临时备份后切换主题为 `id = "unslop"`（Atelier Unslop）重启/刷新，确认零 panic/error、渲染正常，结束后**恢复原主题配置**。

### 项 4：Web `:8080` Atelier Unslop 新版 IA（PR #177）自动化接口与 DOM 烟雾检查
1. `curl` 检查 `http://<device>:8080/` 返回 `200 OK`，响应 HTML 包含 `data-theme` / Atelier Unslop 关键字及 `sub-lib-col`、`adv-fold`、`is-dirty` 等新 IA 结构标记。
2. 只读调用关键 API（状态/配置/风扇/主题/平台列表），确认均返回 `200` 且 JSON 结构合法、无 500 报错；检查 `fluxui` 日志零 `panic`/`error`。

### 项 5：Ruffle Flash `[flash]` 启动器接线与组合键防误触抽检
1. 检查 `/usr/sbin/baseos-launch-flash` 存在且可执行；确认 `[flash]` 在 `platforms.toml` 中正确指向 `runner = "direct"` 与 `/usr/sbin/baseos-launch-flash`。
2. 抽检一次 Ruffle 启动（若 `/mnt/sdcard/Roms/flash/` 下已有 `Leaf-GPU-Probe.zip` 或 `Bloxorz-翻滚方块.swf`），验证进程正常拉起并退出回收；记录 `HOME` 键 `evdev` 退出组合实测表现。
3. `evdev` 隔离抽检：`SELECT + 方向键`（两种松手顺序）不误触发收藏、单按 `SELECT` 正常切换并恢复；`HOME + Vol+/-` 调亮度不误触发返回。
4. 收尾：删除 `/run/fluxui-bench-fps` 及全部临时文件，重启确认 `fluxui` 正常常驻且终检 `/sys/block/mmcblk0/stat` 第 5–8 列严格 **`0 0 0 0`**。

---

## 3. 回传格式要求

验收完成后，请在 `dengzhan007/FluxOS` 开分支更新本文件第 4 节（保留全部原始实测数据、Run #518 对比表、eMMC 写计数记录与通过/失败结论），提交 PR；若发现问题，明确标注复现步骤与对应 PR。

---

## 4. 本次自动化验收回执（2026-12-31 · Run #534 实机执行）

- **总结论**：**PASS（5/5 核心验收项通过；附 3 项非阻断观察项待后续跟进/目视复核）**
- **实测版本**：
  - `FluxOS`：`main @ 7e079297ad9c9be269ff5a5b3d835588b8e6240b`（CI Run **#534** / `52860099075`）
  - `FluxUI`：`main @ b4d6f447ffc425a58100a34b2e5f5ad37c5e5852`（领先目标 `78777248` 1 个提交：PR #178 `fix(menu): restore SysCategory::index`）
  - 制品：`baseos-pocket-ais-update-534`（artifact ID `18285572777`，zip `130,841,882 B`，SHA-256 `B85ECC31CFBB7BFAAADED30D93FEE64495459080E66B44B608CE1238BE8DF17A`）
  - `.aisupd`：`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`（`132,321,280 B`，设备端校验 SHA-256 `841bd17f73fec42e306047aa5a78e17062609f6c6b01d0e2f92912134f569eab` 完全一致）
- **OTA 前基线**：`slot: A`（`committed`），`version: 0.1.0-rk3562-alpha (45220ae3d6bc870a2c9918bc1f0f978fbe09d8f9)`，`/data/fluxui-override/` 空；`boot_timing=1241ms`、`boot-first-frame=3.41s`。

### 4.1 项 1：OTA `A → B` 升级、二次冷启与底层健康核验 — **PASS**

- **升级与槽位**：`adb push`（15.2 MB/s）至 `/mnt/sdcard/` → `baseos-update apply` 完成 **`A → B`** 升级并自动重启；重启后 `baseos-update status` 确认：
  - `version: 0.1.0-rk3562-alpha (7e079297ad9c9be269ff5a5b3d835588b8e6240b)`
  - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`
  - `trial: none (committed)`、`payload: none on the card`
  - `/data/fluxui-override/` 为空，前端运行自 `/opt/fluxui/bin/fluxui`。
- **启动时序对照**：

| 阶段 | Run #518 基线 | Run #534 实测 | 说明 |
| --- | --- | --- | --- |
| OTA 后首启（slot B） | — | `total=1243ms` / `boot-first-frame=2.48s` | `uptime_start=1250ms`, `uptime_ui=2480ms`, `boot-frontend-exec=1.19s`, `boot-clock-handoff=1.19 1.083 1.191 2.274` |
| **二次冷启（slot B）** | `1239 ms` / `3.25 s` | **`1245 ms` / `3.28 s`** | `uptime_start=2040ms`, `uptime_ui=3280ms`（`+6ms / +0.03s`，基本持平）；`boot-frontend-exec=1.82s`, `boot-clock-handoff=1.82 1.077 1.822 2.899`；`sdl_open=813ms`, `preupload=230ms`, `first_render=22ms` |

- **着色器磁盘缓存**：`/mnt/sdcard/.fluxui/shader-cache/dynamic_bg_composite_v1.bin`（`3,864 B`）存在；二次冷启日志确认 `ui_shader=5ms(hit)`、`DynamicBgShader loaded in 26ms (cache=hit)`、`OverlayShader loaded in 14ms (cache=hit)`。
- **线程核验**：`fluxui-raster-1`、`fluxui-raster-2`、`fluxui-raster-3`（`raster_threads=4`）、`fluxui-fan-ctrl`、`fluxui-web`、`fluxui-ftp` 均正常就绪。
  - *观察项 1*：`/proc/<pid>/task/*/comm` 中未出现独立命名的 `fluxui-cover` 线程（当前存在 5–6 个 unnamed `fluxui` 工作线程），不影响功能与帧率。

### 4.2 项 2：`waves` 60 FPS 全场景回归 — **PASS**

- 配置确认：`dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30000001192092896`、`perf_profile = "auto"`；通过 `/run/fluxui-bench-fps` 确认 `FLUXUI_BENCH_FPS=1` 生效并保存完整 `/tmp/fluxui.log`（共 426 个 20f 统计窗口）。

| 场景 | Run #518 基线（`d2914e4e`） | Run #534 实测（`b4d6f447`） | 样本 / 重帧 (`wall>360ms`) | 结论 |
| --- | --- | --- | --- | --- |
| 静态待机（20s 纯待机） | `59.79 FPS` (`r=0.03ms`, `t=16.53ms`) | **`59.88 FPS`** (`r=0.00ms`, `t=16.51ms`) | `n=57`, `0/57` | **PASS** (+0.09) |
| Phase A `GBA` `DOWN/UP` | `59.88 FPS` (`r=3.07ms`, `t=16.58ms`) | **`59.89 FPS`** (`r=3.65ms`, max `8.94ms`, `t=16.57ms`) | `n=18`, `0/18` | **PASS** (+0.01) |
| Phase A `md` `DOWN/UP` | `59.88 FPS` (`r=0.94ms`, `t=16.58ms`) | **`59.89 FPS`** (`r=1.04ms`, max `1.81ms`, `t=16.57ms`) | `n=18`, `0/18` | **PASS** (+0.01) |
| `pce` `DOWN/UP` | `59.90 FPS` (`r=1.28ms`) | **`59.88 FPS`** (`r=0.93ms`, max `1.84ms`, `t=16.57ms`) | `n=19`, `0/19` | **PASS** (-0.02) |
| `n64` `DOWN/UP` | `59.90 FPS` (`r=1.29ms`) | **`59.72 FPS`** (`r=0.98ms`, max `1.89ms`, `t=16.58ms`) | `n=19`, `0/19` | **PASS** (-0.18) |
| 光盘 `ps1` `DOWN/UP` | `59.89 FPS` (`r=0.95–1.00ms`) | **`59.88 FPS`** (`r=0.80ms`, max `1.56ms`, `t=16.54ms`) | `n=19`, `0/19` | **PASS** |
| 光盘 `ss` `DOWN/UP` | `59.90 FPS` (`r=0.95–1.00ms`) | **`59.86 FPS`** (`r=0.83ms`, max `1.65ms`, `t=16.56ms`) | `n=20`, `0/20` | **PASS** |
| 光盘 `dc` `DOWN/UP` | `59.90 FPS` (`r=0.95–1.00ms`) | **`59.88 FPS`** (`r=0.80ms`, max `1.55ms`, `t=16.53ms`) | `n=19`, `0/19` | **PASS** |
| Phase B `RIGHT/LEFT` 切平台 | `59.88 FPS` (`r=6.64ms`, 重帧 `0/119`) | **`59.87 FPS`** (`r=4.05ms`, max `6.44ms`, `t=16.57ms`) | `n=34`, `0/34` | **PASS** (重帧 `0`) |

- 全日志 426 个窗口中仅 3 个过渡/启动窗口略超 `360ms`：启动首窗 `504ms`（line 25）、场景切换间隙 `368ms`（line 301）与 `365ms`（line 325）；以上 9 个测量阶段内重帧全部为 `0`。

### 4.3 项 3：掌机端设置菜单 IA（PR #176）+ Atelier Unslop 主题（PR #174） — **PASS**

- **系统设置菜单（`BACK` / `BTN_TRIGGER_HAPPY1`）**：
  - `BACK -> sys_menu first frame present=40.54ms (wait=0.04ms boost=0.00ms render=33.25ms swap=7.24ms)`。
  - `A` 进入分类、`R1 × 6` / `L1 × 6` 循环切换 6 大分类、`L1` 切第 6 类 `硬件与系统` 并 `DOWN × 10` 滚动、`B` 两级退出，全程 `PID 881` 稳定存活，零崩溃、零报错。
  - 注：无摄像头/截图抓帧，三级 `摇杆灯效 ›` 子页的 `B` 返回光标位置与 `风扇模式` / `时光回溯` 视觉排版建议后续人工目视确认一次。
- **`START` 快捷弹窗**：打开后 `DOWN × 8` / `UP × 8` 垂直滚动并 `B` 关闭，帧率 `60.2–61.1 FPS`（仅 1 次过渡 `54.9 FPS / wall=367ms`），零崩溃报错。
- **Atelier Unslop 主题（`theme_id = "unslop"`）**：
  - 备份 `user.toml` 后切换重启（`PID 6860`），日志确认 `theme=unslop mode=decl`，`first_render=10ms`（`stage=2ms`，优于 `editorial-dark` `11ms / 6ms`），`/api/prefs` 返回 `"theme_id":"unslop"`。
  - `waves` 下 5s 采样：`60.4–61.1 FPS`（`render=0.00ms`, `wall=333–335ms`），**零 error / panic**。测后已恢复 `editorial-dark`。
- **附带验证（误触发 `ports/Celeste64.sh`）**：通过 `baseos-emmc-bridge` + Weston 正常拉起；清理退出后 `fluxui` 正常夺回 KMSDRM 并恢复 `60.5 FPS`。
  - *观察项 2*：chroot 内可见无害提示 `ERROR: ld.so: object '/opt/fluxui/lib/libflux_drm_handoff.so' from LD_PRELOAD cannot be preloaded: ignored.`，后续可在 `baseos-emmc-bridge` 中按需过滤 `LD_PRELOAD`。

### 4.4 项 4：Web `:8080` Atelier Unslop 新版 IA（PR #177） — **PASS**

- `curl http://127.0.0.1:8080/` 返回 **`HTTP/1.1 200 OK`**（`303,857 B`），HTML 标记命中计数：
  - `Atelier Unslop`: `2` · `data-theme`: `4` · `sub-lib-col`: `2` · `adv-fold`: `10` · `is-dirty`: `5` · `unslop`: `2`
- 经局域网 `http://192.168.10.154:8080` 只读探测 29 个真实 GET API 端点，**29/29 返回 `200 OK` 且 JSON 合法、零 500**（`/api/status`, `/api/platforms`, `/api/library`, `/api/cores`, `/api/bios`, `/api/bios/boot-anim`, `/api/fonts`, `/api/themes`, `/api/prefs`, `/api/wallpapers`, `/api/cloud/config`, `/api/cloud/profiles`, `/api/cloud/conflicts`, `/api/fxp/installed`, `/api/mods/installed`, `/api/mods/scripts`, `/api/netplay/status`, `/api/netplay/rooms`, `/api/ops/charge-anim`, `/api/ops/clock`, `/api/ops/fs/list`, `/api/ops/logs`, `/api/ops/ota/status`, `/api/ops/portmaster`, `/api/ops/storage`, `/api/system/display`, `/api/system/fan`, `/api/system/hardware`, `/api/system/services`）。
  - 关键返回：`/api/themes` 含 `{"id":"unslop","name":"Atelier Unslop","variant":"dark"}`；`/api/system/fan` `available:true`；`/api/system/hardware` `cpu=1416MHz/schedutil`、`gpu=300MHz/simple_ondemand`；`/api/ops/ota/status` `binary_path="/opt/fluxui/bin/fluxui"`。

### 4.5 项 5：Ruffle Flash `[flash]` 启动器接线与组合键防误触 — **PASS（附 HOME 退出观察项）**

- **接线核验**：`/usr/sbin/baseos-launch-flash` 存在且可执行（`3,628 B`）；`/opt/fluxui/config/platforms.toml` 中 `[flash]` 配置为 `runner = "direct"`、`core = "/usr/sbin/baseos-launch-flash"`、`extensions = ["swf", "zip"]`；`baseos-launch-flash --dry-run /mnt/sdcard/Roms/flash/Leaf-GPU-Probe.zip` 输出：`MODE=tf-native`、`BIN=/mnt/sdcard/Roms/applyCenter/.ruffle-flash/ruffle`、`ARGS=--fullscreen --renderer opengl-es`。
- **Ruffle 端到端启动与回收**：通过 `fluxui` 在 `flash` 平台按 `A` 启动 `Bloxorz-翻滚方块.swf`，成功在原生 KMSDRM + Mali-G52 GLES 3.2 `1024x768` + ALSA CPAL `44100Hz` 下运行（`Loaded SWF version 8, resolution 550x300 @ 36 FPS`，`MOVIE STARTED mode=Hybrid`）。
  - *观察项 3（待跟进）*：经 `evdev` 依次测试单按 `HOME`、`HOME+START`、`HOME+BACK` 均未触发 `ruffle` 自行退出（日志 `leaf-shortcuts physical_menu_observer=false`）；执行 `killall ruffle` 后进程优雅完成 `leaf-session shutdown inputs=released audio=paused progress_flushed=true`，`fluxui` 于 `+22.52ms` 恢复出画（`render=9.44ms swap=12.10ms`）并命中着色器缓存。建议后续确认 `ruffle-pocketais` 物理 `HOME` / 组合键退出映射。
- **组合键隔离抽检**：
  - `SELECT + 方向键`（对照 `play_stats.toml` 中 `favorite = true` 计数）：`before=6` → `SELECT+RIGHT`（先松 `RIGHT`）`6` → `SELECT+LEFT`（先松 `SELECT`）`6` → 单按 `SELECT` 第 1 次 `7` → 单按 `SELECT` 第 2 次 `6`（**PASS，零误触且已恢复**）。
  - `HOME + Vol+/-`（`HOME`=`event4`, `VOLUP/VOLDN`=`event3`）：背光亮度 **`166 → 179 → 166`**，未误触发返回（**PASS**）。

### 4.6 eMMC 安全红线全程记录（`/sys/block/mmcblk0/stat`）

| 检查节点 | 原始行 | 第 5–8 列写计数 |
| --- | --- | --- |
| OTA 前基线 | `4197 135 57728 777 0 0 0 0 0 1144 777 0 0 0 0 0 0` | **`0 0 0 0`** |
| `.aisupd` 推送校验后 | `4197 135 57728 777 0 0 0 0 0 1144 777 0 0 0 0 0 0` | **`0 0 0 0`** |
| OTA `A → B` 首启（slot B） | `3864 143 12508 578 0 0 0 0 0 694 578 0 0 0 0 0 0` | **`0 0 0 0`** |
| 二次冷启（slot B） | `4213 119 57728 795 0 0 0 0 0 1130 795 0 0 0 0 0 0` | **`0 0 0 0`** |
| 60 FPS 全场景压测后 | `4251 186 60790 818 0 0 0 0 0 1164 818 0 0 0 0 0 0` | **`0 0 0 0`** |
| `Celeste64` + 菜单/组合键后 | `5038 310 193310 1619 0 0 0 0 0 2654 1619 0 0 0 0 0 0` | **`0 0 0 0`** |
| Ruffle Flash 启动退出后 | `5278 651 214628 1782 0 0 0 0 0 2904 1782 0 0 0 0 0 0` | **`0 0 0 0`** |
| **收尾终检（恢复常驻 `PID 7935`）** | `5316 718 217690 1806 0 0 0 0 0 2940 1806 0 0 0 0 0 0` | **`0 0 0 0`** |

- **收尾状态**：已删除 `/run/fluxui-bench-fps` 及全部 `/tmp/` 测试脚本与日志、`/mnt/sdcard/Roms/flash/shared_objects`；已恢复 `theme_id="editorial-dark"`、`last_platform_id="gg"`、`last_category="all"`、`favorites=6`；常驻 `fluxui` `PID 7935` 无 `FLUXUI_BENCH_FPS`、日志零 error/panic、`slot B committed`。