# Pocket AIS 全自动实机验收交接单（2026-12-31 · Run #546 高价值功能 14 项 + 积压项总验收）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。凡可通过 `adb` / `ssh` / `evdev` / `curl` / `sysfs` / 日志与文件校验完成的项目必须自主闭环跑完；仅需物理拔线/插拔外设/主观目视的极少数项（见第 3 节）不阻断流水线，留在验收报告末尾标注即可。
> - **目标制品（已就绪，可直接下载，无需重编）**：
>   - **GitHub Actions Run #546**：`https://github.com/dengzhan007/FluxOS/actions/runs/52893790659`（5/5 Job 全绿）
>   - **`FluxOS`** `main @ 4d70575b2f3c4ffb5483be0ea9d2bdea3c6240ec`（含 PR #194、#195、#196）
>   - **`FluxUI`** `main @ c592afc50cdb911a99aa8c399a971712dcbca625`（含 PR #172、#173、#179、#180、#182、#183、#184、#185、#186）
>   - 注：若本交接单合入触发了新的仅文档构建，Run #546 二进制内容与代码基线完全一致，直接下载 **Run #546** 的 `.aisupd` 制品即可，无需等待重编。
> - **对照基线**：Run #534（`FluxOS 7e079297` / slot **`B`** `committed` + `FluxUI b4d6f447`；二次冷启 `1245 ms` / `3.28 s`；`waves` 全场景 `59.72–59.89 FPS`，`0` 重帧）。
> - **OTA 槽位**：当前机台在 **slot B（committed）**，本次 OTA 升级将切至 **slot A**。

---

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（OTA 前、OTA 后首启、二次冷启、自动化功能与性能测试后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. **禁止在 `adb` 会话中断开自身 USB 通道**：验证 `P1-6` 手动 USB OTG 模式时，严禁将当前 USB 角色切离 `adb`（仅做只读查询、`baseos-usb-role` 脚本/参数校验、以及对当前 `adb` 模式的幂等调用校验，防止自动化失联）。
4. **严禁破坏用户长期数据**：修改 `user.toml`、快捷键、排序或导入备份前必须先备份原文件；测试产生的临时截图、临时存档、`/tmp/` 压缩包、`/run/fluxui-bench-fps` 必须在收尾阶段全部清理并还原原配置。

---

## 1. 本次待验收范围总览

### A. 高价值缺失功能 14 项（全部已合入 `main` 并打入 Run #546）
- **P0（4 项）**：`P0-1` 低电自动存档 + 安全关机、`P0-2` RTC 休眠超时安全关机、`P0-3` FAT32 Dirty Bit 清理、`P0-4` RK817 `current_now` 充电滞回防抖（`FluxUI` PR #182 + `FluxOS` PR #194）。
- **P1（7 项）**：`P1-1` `R2` 游戏快切器、`P1-2` 多盘热换碟、`P1-3` 存档 Undo + 自动递增槽位（默认关）、`P1-4` 摇杆死区（`0%–25%`，默认 `8%`）与四轴中心校准、`P1-5` 耳机/蓝牙自动切换与分输出记忆音量（首次插耳机 `<= 40%`）、`P1-6` 手动 USB OTG 模式切换、`P1-7` `START` 快捷菜单排序/筛选/随机游戏/游玩统计（`FluxUI` PR #183/#184/#185 + `FluxOS` PR #195）。
- **P2（已选 3 项）**：`P2-2` 无损 PNG 截图（保留 `关闭/逆时针 90°` 竖屏）+ 简易相册 + 掌机/Web 全 15 项快捷键自定义（默认截图 `修饰键 + Down`）、`P2-3` Web `:8080` 一键 `.zip` 备份/恢复（含路径穿越防护与热重载）、`P2-5` TF FAT `authorized_keys` 导入 Dropbear + PortMaster 手感/音量对齐（`FluxOS` PR #194 + `FluxUI` PR #186）。

### B. 前序已合入待实机顺带核验项（4 项）
- `FluxUI` PR #180：Web `:8080` 回退暖色 Unslop 改版（恢复原配色与布局），全量 API 健康检查。
- `FluxUI` PR #179：设置分组标题 18px、去掉 50Hz 无效文案（显示 `开启 (59.7/60.1 Hz)`）、后台 `fluxui-sysinfo` 线程与 `>= 250ms` `FluxUI stall:` 卡顿日志。
- `FluxUI` PR #173：Web `:8080` ES-DE `gamelist.xml` 整合包导入器接口/页面抽检。
- `FluxUI` PR #172：8 个现代 `aarch64` 核心与 `.fxp` Core Mod 打包器（验证 `/api/fxp/installed` & `/api/cores` 健康；若本地已有 `.fxp` 则抽检导入并回滚）。

---

## 2. 全自动化实机验收矩阵（共 6 项，零人工介入跑完）

### 项 1：OTA `B → A` 升级、二次冷启、线程与着色器缓存核验
1. 下载 Run #546（`52893790659`）的 `.aisupd` 制品（若 `gh run download` 慢或卡住，直接用 `curl` 调 GitHub artifact API 下载），校验 SHA-256。
2. `adb push` 至 `/mnt/sdcard/` → 执行 `baseos-update apply` 完成 **`B → A`** 升级并自动重启。
3. 核验 `baseos-update status`：
   - 当前为 **slot `A`** 且 **`committed`**，版本 commit 为 `4d70575b`（或对应更新版本）。
   - `/data/fluxui-override/` 为空，常驻前端为 `/opt/fluxui/bin/fluxui`。
4. 执行**二次冷启**，记录 `FluxUI boot_timing` 与 `boot-first-frame`（对照 Run #534 基线 **`1245 ms` / `3.28 s`**），验证着色器磁盘缓存 `cache=hit`。
5. 核验 `/proc/<fluxui_pid>/task/*/comm`：
   - 确认 `fluxui-raster-1..3`、`fluxui-fan-ctrl`、`fluxui-web`、`fluxui-ftp` 及 **PR #179 新增的 `fluxui-sysinfo`** 均存在。
   - 顺带核对 Run #534 观察 1：`fluxui-cover` 线程在浏览列表触发封面解码前后是否存在或属于按需/匿名线程。

### 项 2：`waves` 60 FPS 性能防回退 + PR #179 刷新率/卡顿日志核验
1. 保持 `dynamic_bg_shader = "waves"`、`wallpaper_dim = 0.30`、`perf_profile = "auto"`，启用 `/run/fluxui-bench-fps` 采集完整 `FluxUI perf (20f):` 日志（重启/杀进程前先完整保存日志）。
2. 自动化跑 4 组关键场景（与 Run #534 基线对照）：
   - 静态待机（20s）：目标 **≥ 59.5 FPS**
   - `GBA` / `md` / `ps1` `DOWN/UP` 滚动：目标 **≥ 59.5 FPS**，重帧 `0`
   - `RIGHT/LEFT` 切平台：目标 **≥ 59.5 FPS**，重帧 `0` 或极低
3. 检查完整 `fluxui` 日志：
   - 确认零 `panic` / `error`；
   - 检索 `FluxUI stall:`，确认日常浏览无 `>= 250ms` 卡顿（若出现则记录完整阶段耗时）。
   - 检查 PR #179 `safe_min_mhz=55000` 自动刷新率逻辑（无 50Hz 无效文案，日志或二进制字符串确认 `59.7/60.1 Hz`）。

### 项 3：P0 底层电源、存储与充电防抖自动化核验（`P0-1` ~ `P0-4`）
1. **`P0-3` FAT32 Dirty Bit 清理**：
   - 检查关机/卸载脚本中 FAT32 Dirty Bit 清理逻辑已就位；
   - 在二次冷启后的正常启动态，只读检查 `/dev/mmcblk1p4` FAT32 卷标/脏位（如 `fsck.fat -n` 或读取 FAT[1] bit `0x08000000` / 引导扇区 dirty flag），确认无脏位告警。
2. **`P0-4` RK817 `current_now` 充电滞回防抖**：
   - 连续 15 秒每秒采样 `/sys/class/power_supply/*/{status,current_now,capacity}` 与 `GET /api/status`，确认充电状态稳定无来回抖动，且电量/充电字段解析正常。
3. **`P0-1` 低电自动保存关机 & `P0-2` RTC 休眠超时关机（非破坏式配置与接口闭环）**：
   - 检查 `user.toml` / `GET /api/prefs` 中休眠超时关机配置字段（`0 / 30m / 1h / 2h / 4h`）读写与持久化正常（测后还原）。
   - 检查 `/sys/class/rtc/rtc0/wakealarm` 可写可读（写入 `+60` 后立即清 `0` 验证内核 RTC 闹钟通道可用，不真正等待关机）。
   - 检查低电量保护配置/阈值状态正常，不人为放空电池。

### 项 4：P1 掌机交互、存档与硬件控制自动化核验（`P1-1` ~ `P1-7`）
1. **`P1-1` `R2` 游戏快切器 + `P1-3` 存档 Undo / 自动递增槽位**：
   - 通过 `evdev` 启动一款轻量游戏（如 GBA / MD / GB 任意现有 ROM），运行 3–5 秒后触发一次即时存档并再次覆盖存档（或通过菜单/热键验证），核验存档目录生成 `.undo` 备份文件；确认 `auto_increment_save_slot` 默认为 `false`（经 `/api/prefs` 验证开关读写并还原）。
   - 正常退出游戏，确认生成 `.resume.state` 与 `.resume.state.png` 缩略图。
   - 回到主界面按 **`R2`** 唤起游戏快切器卡片轮播，`LEFT/RIGHT` 切换后按 **`A`** 确认可秒续拉起该游戏，随后退出并清理测试产生的临时即时存档/undo（若该游戏原本无存档）。
2. **`P1-2` 游戏内多盘热换碟**：
   - 检查 `/mnt/sdcard/Roms/ps1/`（或其它光盘目录）是否存在 `.m3u`；若存在则用 `evdev` 启动后打开游戏内菜单验证换盘项渲染与退出无崩溃；若无 `.m3u`，验证 `fluxui` / `flux-libretro` 中多盘接口接线与菜单项逻辑存在且常规游戏进出零回归。
3. **`P1-4` 摇杆死区与四轴中心校准**：
   - 通过 `GET /api/prefs` 验证摇杆死区默认值为 **`8`**（范围 `0–25`），测试修改为 `12` 并还原为 `8`。
   - 通过 `evdev` 进入设置 → 硬件与系统 → 摇杆与扳机校准界面，确认打开与 `B` 退出零崩溃。
4. **`P1-5` 音频自动切换与分通道记忆音量**：
   - 通过 `GET /api/prefs` 与 `user.toml` 核验扬声器 / 耳机 / 蓝牙独立音量字段与首次插耳机 `<= 40%` 上限配置结构正常；核验当前 ALSA 输出与音量读写正常。
5. **`P1-6` 手动 USB OTG 模式切换（保活 ADB！）**：
   - 核验 `/usr/sbin/baseos-usb-role` 存在、可执行且状态查询正常；
   - `curl` 调用 `GET http://127.0.0.1:8080/api/system/usb-mode` 确认返回 `200 OK` 及当前模式（`adb`）；
   - **仅允许对当前 `adb` 模式做幂等测试或只读校验，严禁在自动验收期间切到 UMS/Host 导致 ADB 断连**。
6. **`P1-7` `START` 快捷菜单排序/筛选、随机游戏与统计**：
   - 在游戏列表页经 `evdev` 按 `START`，依次循环测试排序/筛选（`A-Z` / `最近游玩` / `游玩最久` / `仅未玩` / `仅收藏`）、打开游玩统计弹窗、验证随机选游戏入口不崩溃；结束后恢复原排序/筛选。

### 项 5：P2 截图、相册、全快捷键、Web `:8080` 与备份、SSH/PortMaster 自动化核验（`P2-2`/`P2-3`/`P2-5` + PR #180/#173/#172）
1. **PR #180 Web `:8080` 原配色/布局回退与全量 API 巡检**：
   - `curl -sS http://127.0.0.1:8080/` 返回 `200 OK`，确认不再包含暖色 Unslop Web 改版残留，且包含截图相册、快捷键自定义、备份恢复、USB 模式、ES-DE 导入（PR #173）相关入口。
   - 批量 `GET` 探测全部只读 API（含旧 29 个 + 新增 `/api/system/usb-mode`、快捷键/截图相关端点），确认全部返回 `200 OK`、JSON 合法、零 500。
2. **`P2-2` 游戏内无损 PNG 截图 + 简易相册 + 全 15 项快捷键自定义**：
   - 在游戏运行态经 `evdev` 注入默认截图热键（`修饰键 + Down`），确认在 `/mnt/sdcard/Screenshots/<platform>/` 下生成 `<stem>_<ts>.png`，校验文件非空且前 8 字节为合法 PNG 文件头（`89 50 4E 47 0D 0A 1A 0A`）。
   - 退出游戏，经 `evdev` 进入 `游戏与画面 -> 游戏截图相册`，确认可正常打开浏览、无 panic/error，随后退出相册并删除该测试截图文件。
   - 通过 Web `:8080` API 读取全部 **15 项快捷键**（含 `screenshot`），测试修改其中 1 项并保存、重新读取验证持久化生效，随后**还原原快捷键**。
   - 确认竖屏旋转选项仍仅为 `关闭 / 逆时针 90°`（无多余 270°/顺时针项）。
3. **`P2-3` Web `:8080` 一键 `.zip` 备份与恢复（含安全回归）**：
   - `curl -sS "http://127.0.0.1:8080/api/backup/export?include_states=0" -o /tmp/test_backup_nostates.zip` → 用 `unzip -t` 与 `unzip -l` 验证为合法 `.zip`，含 `Config/` 且不含即时存档。
   - `curl -sS "http://127.0.0.1:8080/api/backup/export?include_states=1" -o /tmp/test_backup_full.zip` → 验证为合法 `.zip`。
   - **路径穿越安全测试**：构造包含 `../evil_traversal.txt` 的恶意 `.zip` 上传至 `POST /api/backup/import`，确认服务端返回 `4xx` 拒绝，且上层目录未写入 `evil_traversal.txt`。
   - **正常恢复与热重载测试**：将刚才导出的 `/tmp/test_backup_nostates.zip` 上传至 `POST /api/backup/import`，确认返回 `200 OK`、热重载成功且 `fluxui` 无崩溃。测后删除 `/tmp/test_backup_*.zip` 及恶意测试包。
4. **`P2-5` TF FAT `authorized_keys` 自动导入 Dropbear + PortMaster 对齐**：
   - 核验开机脚本中 `/mnt/sdcard/authorized_keys` → Dropbear 公钥导入逻辑存在且权限设置正确（`0600`）；若 `/mnt/sdcard/authorized_keys` 当前不存在，可检查日志/干跑校验或在不破坏原文件前提下验证脚本语法与路径。
   - 核验 PortMaster 启动脚本/配置中音量与操控对齐改动已落盘且可执行。
5. **PR #173（ES-DE `gamelist.xml` 导入器）与 PR #172（`.fxp` 现代核心）**：
   - 核验 Web `:8080` ES-DE 导入接口存在且对非法/空输入返回合理校验码（不污染真实 ROM 库）。
   - 核验 `/api/fxp/installed` 与 `/api/cores` 返回正常。

### 项 6：收尾清理、eMMC 终检与同步更新文档 PR
1. 清理全部临时文件（`/run/fluxui-bench-fps`、`/tmp/test_backup_*.zip`、测试截图、临时脚本），恢复备份的 `user.toml` 与原排序/快捷键配置，确认 `fluxui` 正常常驻且日志零 `error`/`panic`。
2. 终检 `/sys/block/mmcblk0/stat`，确认全程所有检查点第 5–8 列严格 **`0 0 0 0`**。
3. 在 `dengzhan007/FluxOS` 开分支提交 PR，同时更新：
   - 本文件第 4 节：填入完整原始数据、Run #534 性能对照表、逐项 PASS/FAIL 结论与 eMMC 写计数记录；
   - `dengzhan007/FluxOS/docs/TODO.md`：将本次全部自动化验收通过的条目勾选/归档，仅保留未通过或纯物理人工项。

---

## 3. 留待后续人工抽空复核项（不阻断本次自动化验收）

以下 3 项涉及物理拔线、外设插拔或主观视觉，**自动化阶段无需等待人工介入，直接跳过并在报告末尾顺带列出即可**：
1. **S3 深度休眠过夜功耗**：拔掉 USB-C 实测 2h+/过夜掉电率与唤醒后 Wi-Fi/音频/摇杆灯恢复。
2. **3.5mm 耳机物理插拔 + 蓝牙实机听感**：验证物理插拔切换、首次 `<= 40%` 限幅体感与双通道音量记忆。
3. **主观目视与物理键复核**：Level-2 设置分组标题 18px 观感、Atelier Unslop 掌机主题视觉评估、Ruffle Flash 物理 `HOME` 键实机退出。

---

## 4. 本次自动化验收回执（待 Antigravity 执行完成后填写）

- **总结论**：待填写
- **实测版本**：待填写（Run #546 / `FluxOS` SHA / `FluxUI` SHA / `.aisupd` SHA-256）
- **项 1 ～ 项 6 实测明细与对比表**：待填写
- **eMMC `/sys/block/mmcblk0/stat` 全程记录**：待填写
- **发现的问题 / 失败项复现步骤**：待填写
