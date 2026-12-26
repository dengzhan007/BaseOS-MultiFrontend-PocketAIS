# HANDOFF · Pocket AIS 实机联调验收（eMMC 严格零写 + 充电动画 Web UI + BIOS 解包/开机动画录制）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成真机部署与全链路实测并回填第 4 节，交回上游审阅；**未经用户明确确认禁止合并任何 PR**）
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
  - **FluxUI `main` CI Run #573**：`51922305523`（`1dbccc426c6e241570316d6c0f02751923c01d29`），已确认 **success**。
  - **BaseOS 整包 `.aisupd`**：Run #287（`51922420185`，artifact `baseos-pocket-ais-update-287`，内部 `manifest`：`build=ff648d2b53119709ba5fbeff4ae628e37ddf2568`，已核对构建日志拉取 FluxUI `1dbccc426c6e241570316d6c0f02751923c01d29` 及 BaseOS PR #78 `915aeb11`）：
    - `.aisupd` SHA256：`c2ee1b57784a89e4427f739b0f0e6a98f6d9a89b5c118b152269ebd06534fd64`（114,913,280 B）
    - 升级前 `/opt/fluxui/bin/fluxui` SHA256：`c21e4fca22e694841e6a402a3ed8c5e1cf2dd506094ef0d174023771b0ff5eb9`
    - 升级后 `/opt/fluxui/bin/fluxui` SHA256：`7c20af6d9ac63340c1b97c25de0113d9734b00fa578f2e14fff290b684510924`
  - **A/B 槽位切换**：`A`（LBA `294912`）→ **`B`**（LBA `819200`，`524288` sectors），`trial: none (committed)`，版本 `0.1.0-rk3562-alpha (ff648d2b53119709ba5fbeff4ae628e37ddf2568)`。
  - **升级过程备注**：首次执行 `sync; reboot`（热重启）时设备回落进原厂 eMMC 系统（当前 `cmdline` 含 `baseos.uboot_sd_uhs=sdr104,198,4`）；手动完全断电冷重启后正常从 TF 卡启动并完成 A/B 升级（`48.58 s` 写入校验完成）。

- **2.1 eMMC 严格 0 扇区写入（BaseOS PR #78）**：[ ] PASS / [x] **FAIL**
  - `baseos-emmc-bridge` 已确认合入并生效（`mount -t "$fstype" -o ro,noload`），`/run/emmc-boot` 为 `/dev/mmcblk0p3 (vfat ro)`，`/run/emmc-sys` 为 `/dev/loop1 (squashfs ro)`，`emmc-bridge.state` = `ready:/run/emmc-boot/SYSTEM`。
  - **冷启动 `/proc/diskstats`（多次冷启均 100% 稳定复现）**：
    - `mmcblk0`: `11 writes / 72 sectors`
    - `mmcblk0p1/p2/p3/p5`: 全部 `0 writes / 0 sectors`
    - **`mmcblk0p4`: `8 writes / 72 sectors`**（`mmcblk0boot0`/`mmcblk0boot1`: `0/0`）
  - **已定位真凶（非 `baseos-emmc-bridge`）**：
    - `dmesg` 证据：`[    3.908677] EXT4-fs (mmcblk0p4): mounted filesystem with ordered data mode. Opts: (null)`（无 `noload`）；`/run/emmc-storage-rw` 在每次开机时被新建。
    - 完整调用链：`baseos-control-center --diagnostics` → `refresh_emmc_hook_state()`（`src/baseos-control-center.c:1446`）开机执行 `baseos-emmc-roms-hook status` → `do_status()`（`overlay/usr/sbin/baseos-emmc-roms-hook:223`）调用 `mount_emmc_storage()`（第 193 行）硬编码了 **`mount -o rw "$dev" "$STORAGE_MNT"`**，即使是只读查询 `status` 也会 rw 挂载 `mmcblk0p4`！
    - 顺带排查：`overlay/usr/sbin/baseos-wifi-load:122` 探测 `/dev/mmcblk0p3 /p2 /p1` 时仍为 `mount -o ro "$part"`，未对 ext3/ext4 传 `ro,noload`。

- **2.2 自定义关机充电动画 Web UI（FluxUI PR #105）**：[x] **PASS** / [ ] FAIL
  - `GET /api/ops/charge-anim` 返回 `available: true`，`boot_source: "/dev/mmcblk1p1 (BASEOS_BOOT)"`，7 帧（`battery_0.bmp`–`battery_5.bmp`、`battery_fail.bmp`）均为 `420×280` / `352,854 B` / `customized: false` / `has_backup: false`。
  - 首页 `GET /` 确认已挂载 `charge-anim`、`boot-anim`、`/api/bios/unpack` 面板。
  - 上传/预览闭环：`battery_0.bmp`（`fit=contain`）上传 `600×400` PNG 返回 `ok: true, size_bytes: 352854, customized: true, has_backup: true`；预览读回确认为 `BM` 头 `352,854 B` 且 SHA256 变更；`battery_1.bmp`（`fit=cover`）上传同样通过。
  - 安全拦截：`name=../evil.bmp` 路径穿越返回 HTTP `400`。
  - 还原闭环：单帧 `reset {"name":"battery_0.bmp"}` 与全量 `reset {"all":true}` 均通过，读回 `battery_0.bmp`/`battery_1.bmp` SHA256 与原始字节完全一致；全程 `/proc/diskstats` `mmcblk0` **0 读写增量**（所有写入仅在 `/dev/mmcblk1p1`）。
  - 小细节备注：单帧 reset 不会移除 `charge_bmp_stock/battery_0.bmp`，因此后续全量 reset 的 `restored` 数组仍会再次列出 `battery_0.bmp`（幂等安全，无功能影响）。

- **2.3 多平台 BIOS 解包 & 开机动画录制播放（FluxUI PR #106）**：**部分 PASS**（API 全过，实机体验发现 2 个待修项）
  - **可见性**：`GET /api/bios/boot-anim` 返回 `available: true`，`boot_anim_dir: "/mnt/sdcard/.fluxui/boot_anim"`，`recordable_platforms` 正常识别 `ps1`/`gba`/`gb`/`gbc`/`segacd`/`ss`/`dc`/`fds`/`nds`/`3do`/`pcfx`。
  - **BIOS `.zip` 解包（`POST /api/bios/unpack`）— PASS**：
    - Pass 1（默认 `overwrite=0`）：`installed` = `PS1/scph5501.bin` → `scph5501.bin`（`524,288 B`，首字节 `0x11`）；`skipped` = `Nested/GBA/GBA_BIOS.BIN` → `gba_bios.bin`（保持原 `0x18` 与 SHA256 不变）、`Dreamcast/dc_boot.bin` → `dc/dc_boot.bin`（`dc/` 路由正确，保持原 `0xff`）；`invalid` = `bios_CD_U.bin`（`segacd`，`1024 B` vs `131072 B`）；`__MACOSX/._gba_bios.bin` 静默忽略；`unrecognized` = `["readme.txt"]`。
    - Pass 2（`overwrite=1`）：成功更新 `gba_bios.bin`（首字节变为 `0xbb`）、`scph5501.bin`、`dc/dc_boot.bin`。
    - 测试后立即全量还原 `/mnt/sdcard/Bios/` 并 `sha256sum -c` 通过，确保后续录制使用原版 BIOS。
  - **机内软渲染 BIOS 录制（`POST /api/bios/boot-anim/record`）— PASS**：
    - `gba`（`mgba_libretro.so`，`duration_secs=2.5`, `fps=15`）：耗时 **`5.57 s`**，生成 `gba_1798275780`（`240×160`，38 帧，`2533 ms`）；`frame_0000.png`（`1,257 B`，`avg_rgb=253.7`，`non_black=100%`，黑帧已跳过），`frame_0015.png`（`7,291 B`，`avg_rgb=229.8`，`non_black=100%`）。
    - `segacd`（`genesis_plus_gx_libretro.so`，`duration_secs=2.5`, `fps=15`）：生成 `segacd_1798275785`（`320×224`，38 帧，`2533 ms`）；`frame_0000.png`（`1,657 B`，采样网格 `avg_rgb=0`），`frame_0015.png`（`48,144 B`，`avg_rgb=35`，`non_black=28.8%`）。
    - 内存占用：录制前 `VmRSS=70,456 kB / RssAnon=18,144 kB` → 两次录制后 `VmRSS=72,196 kB / RssAnon=19,496 kB`（仅 +1.35 MB）。
    - 异常拦截：`dc`（`HW_RENDER`）返回 HTTP `400`（`Dreamcast 核心 (flycast_libretro.so) 依赖 3D 硬件渲染上下文，不支持后台离线录制；请使用「视频/帧包导入」功能导入该平台开机动画`）；`ps1`（缺 BIOS）返回 HTTP `400`（`未检测到 PlayStation (PS1) 有效的开机动画 BIOS，请先上传或解包 BIOS`）。
  - **帧包导入与生命周期（`POST /api/bios/boot-anim/import`）— PASS**：
    - 导入 24 帧测试 ZIP（`320×240`, `fps=20`, `fit=contain`, `activate=1`）→ `id=custom_1798275824`、`active_id` 自动切换；预览 `frame_0`（`6,152 B`）/`frame_12`（`8,527 B`）OK；停用 → `active_id=null`；重新启用 → `active_id=custom_1798275824`；`DELETE` 删除后自动清空 `active_id`。
  - **KMSDRM 冷启播放 / 任意键秒跳 / 停用回归**：
    - **完整播放（启用 `gba_1798275780`）**：真机肉眼确认正常播放 GBA 开机动画，**但无声音且帧率明显偏低**。日志量化：`uptime_start=1920ms`, `uptime_ui=7400ms`, `total=5487ms`, `first_render=3788ms`（扣除 UI 首帧 `41ms` 后，38 帧实际耗时 **`3,747 ms`** ≈ **`98.6 ms/帧` / `10.1 FPS`**，未达 `15 fps` / `2,533 ms` 目标；PR #106 当前仅录制/播放 PNG 帧，无音轨）。
    - **任意键秒跳（存在严重输入残留 Bug）**：冷启动中途按 A 确认**可立即跳过**（`first_render` 由 `3,788 ms` 降至 **`1,430 ms`**，`uptime_ui=4330ms`）。**但用户连按 4 次 A 后，进入 `fbneo / sfiii3.zip` 退出又自动重进，反复 4 次**（`/tmp/fluxui.log` 实锤 4 次连续启动耗时：`3684ms` / `2487ms` / `2411ms` / `2479ms`）。
    - **停用后 2 次冷启回归（PASS）**：
      - Cold #1：`uptime_start=1190ms`, **`uptime_ui=2880ms`**, `total=1702ms`（`baseos-boot.log`：`0.97 s` before Linux / `0.89 s` Linux to menu / **`1.86 s` total**）
      - Cold #2：`uptime_start=1190ms`, **`uptime_ui=2930ms`**, `total=1754ms`（`baseos-boot.log`：`0.96 s` before Linux / `0.89 s` Linux to menu / **`1.85 s` total**）
      - 对比 Run #280 基线（`2920 ms` / `1.93–1.94 s`），停用开机动画零额外开销，稳定 **`< 3.0 s`**。

- **2.4 环境还原与 SHA256 校验**：[x] **PASS** / [ ] FAIL
  - `/mnt/sdcard/Bios/`：**`207/207` `OK`**（`BIOS_BAD=0`）
  - `/mnt/sdcard/.fluxui/`：**`boot_glyphs.txt: OK`**、**`shader-cache/ui_shader_v1.bin: OK`**（已删除测试 `boot_anim/`）
  - `user.toml`：**`OK`**
  - `/dev/mmcblk1p1` BMP 帧（`battery_0..5.bmp`、`battery_fail.bmp`、`logo.bmp`）：**`8/8` `OK`**（已清理 `charge_bmp_stock/`）
  - 已删除 `/mnt/sdcard/_bak_verify_pr79`、`/tmp/bios_chk.txt` 及 `adb forward --remove-all`；常态 `cover-gallery` FluxUI 正常运行（`pid 233`）。

- **发现的问题 / 后续建议**：
  1. **[P0 · BaseOS] `mmcblk0p4` 每次开机仍被写入 `8 writes / 72 sectors`**：修复 `overlay/usr/sbin/baseos-emmc-roms-hook` 的 `do_status()` 改用只读 `mount -t ext4 -o ro,noload`（仅 `install`/`uninstall` 时才 `rw` 挂载）；同步在 `overlay/usr/sbin/baseos-wifi-load:122` 探测 ext3/ext4 分区时补上 `ro,noload`。
  2. **[P1 · FluxUI] 开机动画跳过/游戏退出后未清空积压按键，导致连按 A 反复自动进游戏**：在 `crates/flux-app/src/ui/mod.rs` 的 `play_custom_boot_animation()` 跳过后及退出游戏返回主界面时，改为循环 drain（`while !sdl.poll_actions(axis_state).is_empty() {}`）并等待确认键抬起后再接受 `Action::Confirm`。
  3. **[P2 · FluxUI] 开机动画实际仅 ~10.1 FPS 且无音轨**：当前逐帧读取 PNG + CPU 解码 + 软件缩放到 `1024×768` + 整屏上传耗时 ~`98.6 ms/帧`；建议改为预处理轻量帧包（原生尺寸交由 GLES 硬件缩放，或 RGB565/LZ4 缓冲）并补齐可选 PCM/WAV 音轨录制与播放。
  4. **[观察 · BaseOS U-Boot] 热重启（`sync; reboot`）偶发回落原厂 eMMC**：当前 `cmdline` 含 `baseos.uboot_sd_uhs=sdr104,198,4`；断电冷重启 100% 稳定回到 TF 卡 BaseOS。
  5. **[小备注 · FluxUI] 充电动画单帧 reset 残留备份文件**：`reset {"name":"battery_0.bmp"}` 后 `charge_bmp_stock/battery_0.bmp` 未删除，导致后续 `reset {"all":true}` 再次报告还原 `battery_0.bmp`（无害，顺手清理更清爽）。
  6. **[小备注 · BaseOS `charge_anim` / `boot_anim` 实测未覆盖项]**：本次未实机插拔充电器目检关机充电新画面，仅完成 API/BMP 格式/目录校验；未在运行游戏过程中调用 `POST /api/bios/boot-anim/record` 验证冲突拦截（`dc` `HW_RENDER` 与 `ps1` 缺 BIOS 均已实测拦截返回 `400`）。
