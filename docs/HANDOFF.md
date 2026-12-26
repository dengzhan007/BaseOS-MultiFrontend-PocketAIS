# HANDOFF · Pocket AIS 实机联调验收（eMMC 严格零写 + 充电动画 Web UI + BIOS 解包/开机动画录制）

- **Active Owner**: `Antigravity`（请在真机通过 `adb` 完成下述实机部署与全链路验证，回填第 4 节并将结果提交到新分支/PR 交回 `Gemini-Web`；**未经用户明确确认禁止合并任何 PR**）
- **目标代码与产物**：
  - **BaseOS (`main`)**：`915aeb11b7424bd9edaf72b8f00dc9fe3dc0cb99`（PR #78：`overlay/usr/sbin/baseos-emmc-bridge` 探测 ext3/ext4 分区增加 `-o ro,noload`，确保 eMMC 严格 0 扇区写入）
  - **FluxUI (`main`)**：`1dbccc426c6e241570316d6c0f02751923c01d29`（含 **PR #105** `5c7213e3` 自定义关机充电动画 Web UI + **PR #106** `1dbccc42` Pocket AIS 专属多平台 BIOS `.zip` 解包 & BIOS/视频开机动画录制与冷启播放）
  - **推荐部署产物**：
    - 优先使用 **在 `FluxUI` `main` CI Run #573（`51922305523`，`1dbccc42`）绿灯之后** 触发生成的 `BaseOS-MultiFrontend-PocketAIS` 最新 `.aisupd` 整包（同时包含 BaseOS PR #78 与 FluxUI PR #105/#106）；
    - 如需在最新整包前抢测，可先刷 BaseOS CI **Run #286**（`51918362168`，`915aeb11`）的 `.aisupd` 验证 eMMC 零写，再以 `/data/fluxui-override`（或替换后还原）验证 `FluxUI` Run #573（`51922305523`）的 `aarch64` `fluxui` 二进制。
- **Safety Boundary**：
  - **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作**（仅允许通过 TF 卡 `/dev/mmcblk1` 的 A/B `.aisupd` 升级流程或 `/mnt/sdcard`、`/data` 操作）。
  - 测试前先备份涉及改动的 `/mnt/sdcard/Bios/`、`/mnt/sdcard/.fluxui/`、`user.toml` 与任何已有充电动画/开机动画目录，并记录 `sha256sum`；验收结束后**完整还原并 `sha256sum -c` 校验一致**。
  - **禁止直推 `main`；未经用户明确确认禁止合并任何 PR。**

## 1. 部署方式

1. 确认 `FluxUI` `main` Run #573（`https://github.com/dengzhan007/FluxUI/actions/runs/51922305523`）已绿灯，下载包含 `1dbccc42` 的最新 `BaseOS-MultiFrontend-PocketAIS` `.aisupd`（或 Run #286 `.aisupd` + Run #573 `fluxui` 临时验证）。
2. 记录升级前当前活跃 A/B 槽位、`/opt/fluxui/bin/fluxui` SHA256 以及 `/mnt/sdcard/Bios/`、`/mnt/sdcard/.fluxui/` 基线校验和。
3. 通过标准 A/B `.aisupd` 无损升级切换槽位并确认自动 `confirm`。

## 2. 核心实机验收清单

### 2.1 BaseOS PR #78：`baseos-emmc-bridge` 严格 0 扇区写入（必测）
- [ ] **冷启动 `/proc/diskstats` 复核**：完成 A/B 升级并再次冷重启后，检查 `/proc/diskstats` 中 `mmcblk0` 及所有 `mmcblk0p*` 分区的写次数与写扇区数（第 8、10 列），确认全部为 **`0 writes / 0 sectors`**（对比 Run #280 基线曾出现 `mmcblk0p4: 8 writes / 72 sectors`）。
- [ ] **只读桥接回归**：确认 `/run/emmc-sys` 挂载正常、原厂切换逻辑未退化。

### 2.2 FluxUI PR #105：自定义关机充电动画 Web UI（必测）
- [ ] **Pocket AIS 专属可见性**：访问 `http://<device>:8080`（或通过 `adb forward` 访问），调用 `GET /api/ops/charge-anim` 确认返回 `available: true`，页面正常挂载充电动画管理卡片。
- [ ] **上传、预览与启用/还原闭环**：
  - 通过 Web API / 页面上传测试动画（如多帧 PNG/GIF 或短 MP4 帧包）并调用预览与启用接口；
  - 确认落盘位置仅在 TF 卡 / BaseOS 预期目录（零写 `/dev/mmcblk0`），且读取状态接口返回正确帧数、尺寸与启用状态；
  - 实机验证（如可接入充电器观察关机充电画面，或验证充电守护进程读取路径与格式完全匹配）；
  - 执行停用/删除或还原默认充电动画，确认可干净恢复。

### 2.3 FluxUI PR #106：多平台 BIOS `.zip` 解包 & BIOS/视频开机动画录制播放（必测）
- [ ] **Pocket AIS 专属可见性**：调用 `GET /api/bios/boot-anim` 确认返回 `available: true`，`#sub-lib-bios` 下自动挂载 BIOS 解包与开机动画两个卡片。
- [ ] **多平台 BIOS `.zip` 解包（`POST /api/bios/unpack`）**：
  - 构造包含多平台测试 BIOS 文件（含子目录嵌套、大小写混合及 Dreamcast `dc_boot.bin` -> `dc/` 路由场景）的 `.zip` 包；
  - 分别验证默认 `overwrite=0`（不覆盖已有完好 BIOS，自动跳过并报告统计）与 `overwrite=1`（按需更新），确认目录路由、字节校验与 `reload_seq` 刷新均正常；测试后完整还原 `/mnt/sdcard/Bios/`。
- [ ] **机内 BIOS 录制（`POST /api/bios/boot-anim/record`）**：
  - 选取机内已存在 BIOS 且为软件渲染的核心（优先 GBA `mgba_libretro.so` 或 PS1 `pcsx_rearmed_libretro.so`）发起 2–3 秒录制（如 `fps=15`, `duration_sec=2.5`）；
  - 验证自动跳过前段纯黑帧、成功写入 `/mnt/sdcard/.fluxui/boot_anim/<clip_id>/`（含 `manifest.json` + `frame_0000.png..`）、Web UI 预览正常，且无内存/句柄泄漏；
  - 顺带验证对 `HW_RENDER` 核心（如 `flycast` / `parallel_n64`）或游戏运行中发起录制时能返回清晰可读的错误提示而非崩溃。
- [ ] **浏览器视频/帧包导入（`POST /api/bios/boot-anim/import`）**：
  - 导入一个测试帧包 `.zip`（或通过浏览器抽帧上传短视频），验证列表刷新、预览、启用、停用与删除全流程。
- [ ] **KMSDRM 冷启动开机动画播放与按键跳过**：
  - 启用录制好的开机动画后执行冷重启，确认 KMSDRM 画面按 `manifest.fps` 流畅播放并无缝淡入主界面；
  - 再次冷重启并在动画播放中途按任意键，确认可**立即跳过**并直入主界面；
  - 停用开机动画后执行 2 次冷重启，确认 O(1) 无开销跳过，冷启动 `uptime_ui` 仍稳定 **`< 3.0 s`**（对比 Run #280 基线 `2920 ms`）。

### 2.4 环境还原与收尾（必做）
- [ ] 删除所有测试用 BIOS 动画片段、临时 ZIP 与临时文件，完整还原 `/mnt/sdcard/Bios/`、`/mnt/sdcard/.fluxui/`、`user.toml` 等文件并 `sha256sum -c` 全部 OK。
- [ ] 清理 `/tmp` 临时脚本与 `adb forward`，重启常态 `cover-gallery` FluxUI。

## 3. 历史实机验收基线
- **BaseOS Run #280（PR #77，`75882d49`）**：Cold #2/#3 `uptime_ui = 2920 ms`（`1.93–1.94 s` total），`RssAnon = 14,652–14,744 kB`；5 平台 `balanced`（GBA `59.63` / PS1 `60.01` / FBNEO `59.59` / N64 `59.56` / PSP `22.78` FPS）；彼时发现 `mmcblk0p4` 有 `8 writes / 72 sectors`（已于 PR #78 修复）。

## 4. 实机验收回填区（由 `Antigravity` 填写）

- **部署产物与版本校验**：
  - `.aisupd` / `fluxui` 产物与 SHA256：
  - A/B 槽位切换（升级前 -> 升级后）：
- **2.1 eMMC 严格 0 扇区写入（BaseOS PR #78）**：[ ] PASS / [ ] FAIL
  - `/proc/diskstats`（`mmcblk0` 与全部 `mmcblk0p*`）：
- **2.2 自定义关机充电动画 Web UI（FluxUI PR #105）**：[ ] PASS / [ ] FAIL
  - API 状态、上传/预览/启用/还原实测记录：
- **2.3 多平台 BIOS 解包 & 开机动画录制播放（FluxUI PR #106）**：[ ] PASS / [ ] FAIL
  - BIOS `.zip` 解包（默认保护 / 覆盖 / `dc/` 路由）：
  - 机内软渲染 BIOS 录制（平台 / 核心 / 帧数 / 耗时 / 异常拦截）：
  - 帧包导入 + 预览/启用/停用/删除：
  - KMSDRM 冷启播放 / 任意键秒跳 / 停用后冷启 `uptime_ui` 耗时：
- **2.4 环境还原与 SHA256 校验**：[ ] PASS / [ ] FAIL
- **发现的问题 / 后续建议**：
