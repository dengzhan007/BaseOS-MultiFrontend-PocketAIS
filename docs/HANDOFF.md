# Pocket AIS (RK3562) 实机验收交接单 — BaseOS Run #311

## 1. 目标产物与改动背景
- **BaseOS CI Run**：[#311](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51969924928)（`status=completed`, `conclusion=success`）
- **OTA 产物**：`baseos-pocket-ais-update-311`（Artifact ID `17920697494`，大小 `114,521,442` B）
- **内含 FluxUI 版本**：`main` `42db7d3a7e50483c515890918e7eb92c77e2c898`（[FluxUI PR #114](https://github.com/dengzhan007/FluxUI/pull/114)）
- **本次修复内容**（针对 Run #308 实机验收暴露的 3 个问题）：
  1. **家用机 `4:3` DAR 全屏渲染**：`boot_anim_display_aspect()` + `blit_argb_fit_to_canvas_with_aspect()`，解决 PS1 `256×240` 两侧黑边及交接比例一致；掌机保持原生比例。
  2. **GLES2 `game_tex_ids` 双纹理乒乓 + VSync `4 ms` 提交余量 + 阶段耗时遥测**：消除 Mali-G52 单纹理上传等待与 sleep 过线掉帧，并在 `FluxUI boot_anim:` 日志新增 `recv_ms` / `present_ms` / `max_present_ms`。
  3. **按平台自动推荐 BIOS 录制时长**：`ps1=15.5s`、`segacd=15.0s`、`ss/saturn/dc=12.0s`、`fds=8.0s`、`nds=6.0s`、掌机 `4.5s`，后端默认值与 Web 面板联动，解决 Sega CD 音频 8s 截断。

## 2. 铁律与边界
- **严禁向内置 eMMC `/dev/mmcblk0` 写入任何数据**；仅允许操作 TF 卡 `/dev/mmcblk1`。
- **严禁在本地重新编译 FluxUI 或 BaseOS**；仅下载并使用 GitHub CI Run #311 的 `baseos-pocket-ais-update-311` 产物。
- 涉及屏幕显示比例、流畅度、音频完整性的主观确认，直接请用户实机观看/聆听后简短回复并原样记录。

## 3. 实机验收步骤（4 项）

### 测试 1：A/B OTA 升级至 BaseOS Run #311
1. 下载 `baseos-pocket-ais-update-311` 并解压 `.aisupd`，按 Pocket AIS 现有 OTA 流程完成升级与冷重启。
2. 校验槽位切换成功，记录 `/opt/fluxui/bin/fluxui` 文件大小与 SHA-256（需不同于 Run #308 的 `b200a115ffd3632974d4dea320ada461b2dfca572c61ec7b3fb17100e78f00d8`）。

### 测试 2：PS1 开机动画 `4:3` 全屏 + 掉帧/遥测对比
1. 将 `/mnt/sdcard/.fluxui/boot_anim/active.json` 设为已有片段 `ps1_1798298036`（无需重录），冷重启 1–2 次。
2. 采集完整 `FluxUI boot_anim:` 日志（含 `dropped`、`actual_fps`、`recv_ms`、`present_ms`、`max_present_ms`），对比 Run #308 基线（`dropped=25`, `actual_fps=58.1`）。
3. 请用户确认：**PS1 开机动画是否已全屏铺满 `1024×768`（无左右黑边）、淡出交接无跳变、声音正常**。

### 测试 3：Sega CD 推荐时长（`15.0s`）校验 + 重录 + 掉帧/音频验收
1. 调用 `GET http://127.0.0.1:8080/api/bios/boot-anim`（或设备实际 Web 端口），核对 `recordable_platforms` 中 `recommended_duration_secs` 字段（`ps1=15.5`、`segacd=15.0`、`gba=4.5` 等）。
2. 调用 `POST /api/bios/boot-anim/record` 重录 Sega CD BIOS 开机动画（不传 `duration_secs` 以验证后端自动采用 `15.0s`，并设 `activate: true`），记录新片段 ID、帧数、`frames.bin` 与 `audio.wav` 字节数及音频时长（应约 `15s`）。
3. 连续冷重启 2–3 次，采集每次完整 `FluxUI boot_anim:` 日志（`dropped`、`actual_fps`、`recv_ms`、`present_ms`、`max_present_ms`），对比 Run #308 基线（`dropped=53–59`, `actual_fps=52.7–53.4`）。
4. 请用户确认：**Sega CD 画面是否全屏流畅、音乐是否完整播放不再 8s 截断**。

### 测试 4：GBA 60 FPS 回归 + eMMC 零写入校验 + 恢复默认
1. 切回 `gba_1798286847` 冷重启 1 次，确认保持 `dropped=0 / actual_fps=60.0` 并记录 `recv_ms`/`present_ms`/`max_present_ms`。
2. 读取 `/proc/diskstats` 与 `/sys/block/mmcblk0*/stat`，确认 eMMC 写入扇区/请求计数严格为 `0`。
3. 验收完毕保持 `active.json` 为 `gba_1798286847`（若用户指定保留其他开机动画则按用户意愿）。

## 4. 结果回传要求
将上述 4 项验收结论（PASS/FAIL）、原始 `FluxUI boot_anim:` 日志行、文件 SHA-256/尺寸及用户实机观感原话更新到本文件 `docs/HANDOFF.md`，提交至分支 `handoff/verify-baseos-run311-results` 并向 `main` 发起 PR（禁止直接推送 `main`）。
