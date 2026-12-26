# Pocket AIS (RK3562) 实机验证交接单 — BaseOS Run #304（FluxUI `e13fed50`：平滑 420ms/240ms Smoothstep 渐变 & 近白帧阈值 `>= 232`）

> **角色分工**：本交接单由 `Gemini-Web` 生成，交由本地 `Antigravity` 在 **Pocket AIS (RK3562)** 真机上拉取 **BaseOS Run #304** 的 `.aisupd` 产物执行 A/B OTA 升级与实机验收，并将原始日志与用户肉眼观感反馈回写本文件后提 PR（禁止直接推送 `main`，禁止本地重编译 FluxUI / BaseOS）。

---

## 0. 构建与产物信息

| 项目 | 详情 |
|---|---|
| **BaseOS CI Run** | [BaseOS Run #304](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51960220174)（Run ID `51960220174`，`5/5` 全绿，`main@018e86a1231dac5c2518a8fe62f657ce6c027994`） |
| **OTA 产物名** | `baseos-pocket-ais-update-304`（含 `baseos-pocket-ais-*.aisupd` 与 `SHA256SUMS`，`114,513,572` bytes） |
| **内置 FluxUI** | `main@e13fed5084cd774bc34c76ec45af02d8fff3f1f4`（[FluxUI PR #112](https://github.com/dengzhan007/FluxUI/pull/112)，`main` CI [Run #586](https://github.com/dengzhan007/FluxUI/actions/runs/51960179040) 全绿） |
| **本次改动要点** | 1. **`boot_fx.rs` 近白帧阈值放宽**：`is_frame_nearly_solid_white_or_black` 近白阈值由 `>= 240` 放宽至 **`>= 232`**（覆盖 `gba_1798286847` 的 `f247..f248` `(239,235,255)`，让过渡从柔淡余影开始而非刺眼纯白）。<br>2. **开机动画收尾独立 Smoothstep 渐变**：新增 `boot_anim_crossfade_duration_ms`（`Off=0ms / Fast=240ms / Full=420ms`），`SdlVideo::present_boot_crossfade(..., smoothstep=true)` 采用 `t²(3-2t)` 平滑曲线；保留无开机动画时的冷启动 `fb0` 渐变（`0 / 100 / 160ms` ease-out cubic）不变。 |
| **安全红线** | • 全程仅操作 TF 卡 `/dev/mmcblk1`，**严禁写入内部 eMMC `/dev/mmcblk0`**。<br>• 严禁在本地重新编译 `fluxui` 或 `BaseOS`，必须直接烧录/OTA 验证 Run #304 产物。<br>• 测试结束后恢复设备原有 `user.toml` 与 `active.json` 配置。 |

---

## 1. 实机验证清单（4 项）

### 测试 1：Run #304 A/B OTA 升级与版本确认
1. 在升级前记录 `/proc/diskstats` 中 `mmcblk0*` 基线与当前 `baseos-update status`、`sha256sum /opt/fluxui/bin/fluxui`。
2. 通过 `gh run download 51960220174 -n baseos-pocket-ais-update-304` 下载 OTA 包，校验 `SHA256SUMS`，推至 TF 卡并执行 `baseos-update apply` 完成 A/B 切换与重启提交。
3. **通过标准**：
   - `baseos-update status` 显示已切换到新槽位且 `trial: none (committed)`、`payload: none on the card`。
   - `/opt/fluxui/bin/fluxui` SHA-256 较 Run #301（`d3780479...`）已更新。

### 测试 2：GBA `gba_1798286847` 近白帧裁剪 + 420ms Smoothstep 视觉过渡（核心验收）
1. 保持 `active_id = "gba_1798286847"`、动效模式为默认 `Full`（必要时可额外对比一次 `Fast` 240ms），执行至少 2 次干净冷启动（避开 OTA 首次启动后台抖动）。
2. 提取完整 `FluxUI boot_anim:` 与 `FluxUI boot_timing:` / `boot_timing_detail:` 日志。
3. **请用户肉眼观察真机屏幕**，明确确认本次开机动画收尾进入主 UI 的视觉过渡是否已从「跳变」变为「平滑渐变」。
4. **预期指标**：
   - `gba_1798286847` 日志预期 **`frames=247/270 trimmed=23`**（Run #301 为 `249/270 trimmed=21`，本次多裁掉近白帧 `f247..f248`），`dropped=0`，`actual_fps ≈ 60.0`。
   - `crossfade - elapsed` 预期由 Run #301 的 `~273ms` 增加至 **`~530–560ms`**（体现 420ms smoothstep 渐变窗）。
   - **排障分叉（仅当用户肉眼仍觉得有硬切/跳变时）**：记录 `crossfade - elapsed` 实测值；若时长已达 `~530ms` 但画面仍瞬间跳变，请在报告中明确标出，便于后续定向排查 Mali-G52 上 `glBlendColor(0,0,0,alpha)` + `GL_CONSTANT_ALPHA` 混合路径。

### 测试 3：非空白负例 & 音频衔接回归
1. 切换 `segacd_1798292574` 验证 1 次冷启动，确认 **`trimmed=0`**（放宽至 `>= 232` 后仍不误裁正常彩色画面）。
2. 临时开启 BGM（如 `bgm_enabled=true, bgm_volume=60`）复测 `gba_1798286847` 1 次，确认 `audio.wav` 尾音与 UI BGM 衔接自然，随后恢复原有 `user.toml` 静音设置。

### 测试 4：按键跳过回归 & `/dev/mmcblk0` 全程零写入
1. 临时开启 `skippable=true`，在 `gba_1798286847` 播放中按 `A` 跳过，确认立即静音、平滑切入 UI、无按键穿透启动首页游戏，随后恢复 `skippable=false`、`active_id="gba_1798286847"`。
2. 全程结束后读取 `/proc/diskstats` 全部 `mmcblk0*` 节点，确认第 7 列（writes completed）与第 10 列（sectors written）**严格为 `0`**。

---

## 2. 交接回传要求
- 在新分支（如 `handoff/verify-baseos-run304-results`）更新 `docs/HANDOFF.md`，包含：
  1. 4 项测试总表（PASS / FAIL + 关键实测数值）
  2. `baseos-update status`、`fluxui` SHA-256、完整 `boot_anim` / `boot_timing` 原始日志
  3. 用户对 420ms Smoothstep 视觉过渡的直接观感反馈
  4. `/proc/diskstats` `mmcblk0*` 全程 0 写入证据
- 提交 PR 到 `dengzhan007/BaseOS-MultiFrontend-PocketAIS`（不要自行合并）。
