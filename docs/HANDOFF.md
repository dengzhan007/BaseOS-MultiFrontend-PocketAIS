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

## 4. 本次自动化验收回执（待回填）

- 待 Antigravity 实机执行后回填。
