# Pocket AIS (RK3562) 实机复测交接单 — BaseOS Run #291（P0 eMMC 零写 + P1/P2 开机动画与充电帧修复）

> **角色分工**：本交接单由 `Gemini-Web` 生成，仅包含需本地 `Antigravity` 通过 `adb` / 实机执行的升级与验证任务。所有代码修改与 CI 构建均已由 `Gemini-Web` 合并并通过。

---

## 0. 安全与操作红线（强制遵守）

1. **严禁写入内部 eMMC `/dev/mmcblk0`**（仅允许读写 TF 卡 `/dev/mmcblk1` 与内存 `/tmp`）。
2. **所有变更均须留底与回滚**：测试开机动画与充电帧前，先记录原始 `charge_*.bmp` SHA256 与目录状态，测试完毕必须完整清理/还原并二次校验 SHA256。
3. **重启方式注意**：如热重启（`sync; reboot`）偶发回落到原厂 eMMC，请使用**完全断电冷启动**确保稳定从 TF 卡进入 BaseOS。
4. **Git 流程**：实测结果回填到本文件 Section 4 后，通过分支 + PR 提交到 `BaseOS-MultiFrontend-PocketAIS`；**严禁直接 push 到 `main`，严禁在用户明确确认前合并 PR**。

---

## 1. 目标构建产物与修复清单

| 项目 | 详情 |
|---|---|
| **BaseOS 完整镜像 CI** | [BaseOS `main` Run #291](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51929088331)（`completed / success`） |
| **BaseOS Commit** | `4e6fcd24249719853bf6859aeaf1947599f35abd`（[PR #81](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/pull/81)） |
| **Artifact 名称** | `baseos-pocket-ais-update-291`（114,503,893 bytes，含 `.aisupd`） |
| **内置 FluxUI 构建** | [FluxUI `main` Run #575](https://github.com/dengzhan007/FluxUI/actions/runs/51928653150)（commit `2dd46d3a55d8778c80e06123ac62e038bfec46fc`，[PR #107](https://github.com/dengzhan007/FluxUI/pull/107)） |

### 本次待复测的 5 项修复

- **P0（BaseOS PR #81）**：`baseos-emmc-roms-hook` 的 `do_status()` 与 `baseos-wifi-load` 的 ext3/ext4 挂载改为 `ro,noload`，消除 ext4 journal replay 写入（Run #287 基线：`mmcblk0` 11 writes / 72 sectors、`mmcblk0p4` 8 writes / 72 sectors）。
- **P1（FluxUI PR #107）**：开机动画跳过后与游戏退出返回主界面前调用 `drain_pending_input()`，清除残留按键事件（Run #287 基线：连按 4 次 `A` 跳过导致连续 4 次自动启动游戏）。
- **P2a（FluxUI PR #107）**：自定义开机动画改为 Mali-G52 GLES2 硬件缩放直出（`decode_png_native_argb` + `present_game_frame`），消除 CPU 软件缩放瓶颈（Run #287 基线：38 帧耗时 `3,747 ms` / `98.6 ms/frame` / `10.1 FPS`）。
- **P2b（FluxUI PR #107）**：机内 BIOS 录制（`POST /api/bios/boot-anim/record`）新增 44.1 kHz 立体声 `audio.wav`（`manifest.has_audio: true`），冷启动 KMSDRM 播放时有声输出、按键跳过瞬间静音、结束后无缝衔接主题 BGM，且未启用自定义开机动画时零 ALSA 开销。
- **P2c（FluxUI PR #107）**：`POST /api/ops/charge-anim/reset` 恢复单帧后自动删除 `<boot_dir>/charge_bmp_stock/` 中对应备份文件（目录为空时自动删除目录），避免后续 `reset {"all":true}` 重复报告已恢复帧。

---

## 2. 实机部署与复测步骤

### 2.0 升级到 Run #291 并确认版本

1. 从 [Run #291](https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51929088331) 下载 `baseos-pocket-ais-update-291`，通过 A/B `.aisupd` 升级到设备并冷启动进入新槽位。
2. 确认 `/etc/baseos-release`、活跃槽位（A/B）以及 `fluxui` 二进制时间戳/版本为 Run #291 & FluxUI `2dd46d3a`。
3. 备份当前 `<boot_dir>/charge_*.bmp` 的 SHA256 清单作为还原基线。

---

### 2.1 [P0] eMMC 严格零写验证（冷启动 + `baseos-emmc-roms-hook status`）

1. 冷启动进入 BaseOS 后，立即采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat` 中 `mmcblk0` 及所有 `mmcblk0p*` 的写入统计（第 8 列 writes completed、第 10 列 sectors written）。
2. 手动执行一次 `baseos-emmc-roms-hook status`，随后再次采集 `/proc/diskstats` 与 `/sys/block/mmcblk0/stat`。
3. 如 `baseos-wifi-load` 在本次冷启动或手动只读测试中被触发，确认其日志无写入，且 `mmcblk0` / `mmcblk0p*` 仍保持严格 **`0 writes / 0 sectors`**。

**通过标准**：冷启动后与执行 `baseos-emmc-roms-hook status` 后，`mmcblk0` 及所有 `mmcblk0p*` 的写入次数与写入扇区数**全部严格为 `0`**。

---

### 2.2 [P2a + P2b] BIOS 录制含音频 + GPU 硬件缩放播放 + 冷启动基线

1. **未启用自定义开机动画的冷启动基线**：
   - 确保当前无自定义开机动画启用，执行冷启动，记录 `uptime_ui`（对比 Run #287 基线 `2880–2930 ms`），确认 `< 3.0 s` 且无多余 ALSA 初始化耗时。
2. **机内录制 GBA BIOS（`mgba_libretro.so`）**：
   - 调用 `POST /api/bios/boot-anim/record` 录制 GBA BIOS 开机动画。
   - 检查生成的动画目录：确认存在 `audio.wav`（文件大小 > 0，采样率 44.1 kHz / 立体声），且 `manifest.json` 中 `"has_audio": true`。
3. **冷启动完整播放（不跳过）**：
   - 启用该 BIOS 开机动画并冷启动。
   - 核查播放流畅度与日志中的帧率/耗时数据（对比 Run #287 的 `98.6 ms/frame` / `10.1 FPS`），确认 Mali-G52 GLES2 硬件缩放生效并接近目标 FPS。
   - 实机听感确认：BIOS 开机音效清晰可闻、无明显爆音/卡顿，动画结束后正常切入主界面并无缝播放主题 BGM。

---

### 2.3 [P1] 开机动画跳过 & 游戏退出按键防穿透

1. **开机动画连按 `A` 跳过**：
   - 启用上述自定义开机动画并冷启动。
   - 动画播放中途**快速连按 4 次 `A`**（或 `evemu-event` / 物理按键连按）。
   - 验证：
     - 动画立即中断，且 `audio.wav` **瞬间静音**（无尾音拖延）；
     - 进入主界面后**停留在菜单**，**零自动启动游戏**（无残留 `InputAction::Confirm` 穿透）；
     - 主题 BGM 正常恢复。
2. **游戏退出防穿透**：
   - 正常启动一款游戏，退出返回主界面过程中连按或按住 `A` 键，确认返回主界面后**不会立即二次重进游戏**。

---

### 2.4 [P2c] `charge_anim` 还原备份目录清理

1. 记录 `<boot_dir>/charge_*.bmp` 原始 SHA256。
2. 通过 Web API 上传 1 张测试充电帧（例如 `charge_0.bmp`），确认 `<boot_dir>/charge_bmp_stock/` 已生成原厂备份。
3. 调用 `POST /api/ops/charge-anim/reset` 仅还原该单帧：
   - 确认返回 HTTP `200` 且 `charge_0.bmp` SHA256 与原厂一致；
   - 确认 `<boot_dir>/charge_bmp_stock/` 中对应备份文件已删除，且目录为空时已被移除。
4. 紧接着调用 `POST /api/ops/charge-anim/reset`（body `{"all": true}`）：
   - 确认返回 HTTP `400` 及提示 `"当前所有充电帧均为出厂默认，无需恢复"`，不再重复报告已恢复帧。

---

### 2.5 清理与收尾还原

1. 删除测试用自定义开机动画并关闭启用状态。
2. 再次核对全部 `<boot_dir>/charge_*.bmp` SHA256 与升级前基线 100% 一致。
3. 再次确认 `/proc/diskstats` 中 `mmcblk0` / `mmcblk0p*` 仍为 `0 writes / 0 sectors`。

---

## 3. 交付要求

1. 将实测结果按下方 Section 4 模板如实回填（保留关键命令输出、日志片段、FPS/耗时数据、HTTP 状态码与 SHA256 核对结论）。
2. 在新分支提交本文件更新并开启 PR 到 `dengzhan007/BaseOS-MultiFrontend-PocketAIS` 的 `main` 分支（**不要合并 PR**）。

---

## 4. 实测结果回填区（由 `Antigravity` 填写）

- **测试日期 / 设备 / 槽位**：
- **镜像版本确认**（`/etc/baseos-release`、`fluxui` commit/时间戳）：

| 编号 | 验证项 | 结果（PASS / FAIL） | 关键实测数据 / 日志摘录 |
|---|---|---|---|
| **P0** | eMMC 严格零写（冷启动 + `baseos-emmc-roms-hook status`） | | |
| **P1** | 开机动画连按 4×`A` 跳过 + 游戏退出防穿透 | | |
| **P2a** | 开机动画 GPU 硬件缩放帧率/耗时 | | |
| **P2b** | BIOS 录制 `audio.wav` + 冷启动有声 + 跳过静音 + 主题 BGM + 禁用基线 `uptime_ui` | | |
| **P2c** | `charge-anim/reset` 备份清理 + 二次 `reset {"all":true}` 返回 HTTP 400 | | |
| **收尾** | 充电帧 SHA256 还原 + 最终 eMMC 零写复核 | | |

### 异常 / 遗留问题（如有）

- （如全部通过，填“无”）
