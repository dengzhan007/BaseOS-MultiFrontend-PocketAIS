# Pocket AIS 全自动实机验收交接单（2026-12-31 · FluxOS #199 + FluxUI #187/#188 合并验收）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` 双仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。凡可通过 `adb` / `ssh` / `evdev` / `curl` / `sysfs` / 日志与文件校验完成的项目必须自主闭环跑完；仅需物理拔线/插拔外设/主观目视或可选单次物理按键的项留在第 3 节，不阻断自动化流水线。
> - **目标代码基线（均已合入 `main` 且 CI 全绿）**：
>   - **`FluxOS`** `main @ 067afc72425e39d3612475d38136562fe2953480`（含 PR #199）
>   - **`FluxUI`** `main @ 8ee718e8335efc0cdff109b92261212f6436549a`（含 PR #187 `2be20600` + PR #188 `8ee718e8`，CI Run #802 `https://github.com/dengzhan007/FluxUI/actions/runs/52910353706` 全绿）
>   - **目标制品**：请下载本交接单合入 `FluxOS main` 后最新完成的 `Build Pocket AIS (RK3562)` `.aisupd` 制品（该次构建同时打包 `FluxOS 067afc72+` 与 `FluxUI 8ee718e8`；注意 **不要**使用旧的 Run #552，因其构建早于 FluxUI #188 合并）。
> - **对照基线**：Run #546（`FluxOS 4d70575b` / slot **`A`** `committed` + `FluxUI c592afc5`；二次冷启 `1261 ms` / `3.00 s`；`waves` 待机 `59.89 FPS`，零 `FluxUI stall:`）。
> - **OTA 槽位**：当前机台在 **slot A（committed）**，本次 OTA 升级将切至 **slot B**。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（OTA 前、OTA 后首启、二次冷启、功能测试后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. **禁止在 `adb` 会话中断开自身 USB 通道**：验证 Web USB-C 模式卡片与 `/api/system/usb-mode` 时，仅允许只读查询、非法值 `400` 校验及对当前 `adb` 模式的幂等调用，严禁切离 `adb` 导致失联。
4. **严禁破坏用户长期数据**：修改 `user.toml` 或热键配置前必须先完整备份；测试产生的临时截图、临时 FAT32 镜像、`/tmp/` 文件必须在收尾阶段全部清理并还原原配置。

## 1. 本次合并验收范围总览（3 个 PR）

1. **`FluxOS` PR #199（`067afc72`）**：修复 Run #546 观察项 2 —— `power-quiesce.sh` 不再硬编码 `for _sector in 0 6`，改为从 FAT32 BPB 偏移 `50`（`0x32`）动态读取 `BPB_BkBootSec` 清理主/备引导扇区 dirty bit（适配 `/dev/mmcblk1p4` `backup_boot_sec=3`）。
2. **`FluxUI` PR #187（`2be20600`）**：修复 Run #546 失败项 1 与观察项 3 ——
   - 游戏运行态热重载热键配置（Web 改键保存后游戏内免重启生效，同时验证默认 `modifier_combo: down` 截图热键触发）；
   - 主界面/概览页补充 `screenshot` 截图热键展示；
   - Web `:8080` 新增 USB-C 模式切换卡片（对接 `/api/system/usb-mode`）。
3. **`FluxUI` PR #188（`8ee718e8`）**：Web 热键工作室完全体 ——
   - Pocket AIS 双视图实机底图（`680×506` WebP 内嵌）+ 18 个像素级实体键热区 + 4:3 屏幕动态 **FluxOS HUD**；
   - 3 套一键预设、4 组紧凑键帽列表、按需编辑弹窗（动态 `ms` 滑块）、实时冲突检测与「一键互换绑定 / 覆盖原绑定」；
   - 后端新增 `POST /api/prefs/hotkeys/capture` 掌机 `evdev` 实机按键录入接口（含单键/修饰键组合识别与超时保护）。

## 2. 全自动化实机验收矩阵（共 5 项，零人工介入跑完）

### 项 1：OTA `A → B` 升级、版本核验与冷启防回退
1. 下载包含 `FluxOS 067afc72+` 与 `FluxUI 8ee718e8` 的最新 `Build Pocket AIS (RK3562)` `.aisupd` 制品，校验 SHA-256。
2. `adb push` 至 `/mnt/sdcard/` → 执行 `baseos-update apply` 完成 **`A → B`** 升级并自动重启。
3. 核验 `baseos-update status`：当前为 **slot `B`** 且 **`committed`**，`/data/fluxui-override/` 为空，常驻前端为 `/opt/fluxui/bin/fluxui`。
4. 执行**二次冷启**，记录 `FluxUI boot_timing` 与 `Startup` 耗时（对照 Run #546 基线 `1261 ms` / `3.00 s`），确认零 `panic` / `error` / `FluxUI stall:`。

### 项 2：`FluxOS` PR #199 — FAT32 `BPB_BkBootSec` 动态读取与脏位清理验收
1. 检查 `/usr/share/baseos/power-quiesce.sh` 已包含从 BPB 偏移 `50` 动态读取 `BPB_BkBootSec` 的逻辑，不再硬编码 `for _sector in 0 6`。
2. 只读检查 `/dev/mmcblk1p4` 的 BPB `backup_boot_sec`（预期 `3`）及只读扇区状态。
3. 在 `/tmp/` 用隔离临时 FAT32 镜像（不触碰真实分区与 `/dev/mmcblk0*`）分别验证 `BkBootSec=6` 与 `BkBootSec=3`（人工置位 `byte65=0x01` 后调用对应清理函数/片段），确认主扇区 `0` 与动态备份扇区脏位均被精确清零；测后删除临时镜像。

### 项 3：`FluxUI` PR #187 — 游戏内热键热重载、截图组合键回归与 Web USB-C 卡片
1. **Web USB-C 模式卡片**：
   - `curl -sS http://127.0.0.1:8080/` 校验页面包含 USB-C 模式卡片 DOM 与 `/api/system/usb-mode` 交互逻辑；
   - `GET /api/system/usb-mode` 返回 `200 OK`（`mode="adb"`），`POST {"mode":"invalid"}` 返回 `400`；幂等 `POST {"mode":"adb"}` 返回 `200 OK` 且 ADB 不掉线。
2. **概览页截图热键**：校验主界面/概览热键数据或渲染代码已包含 `screenshot` 条目。
3. **默认组合键截图回归 + 游戏内热键免重启热重载**：
   - `GET /api/prefs` 备份完整配置。
   - 通过 `evdev` 启动一款轻量游戏（如 `FC` / `SFC` 现有 ROM），在游戏运行态测试默认截图热键 `modifier_combo: down`（向 `/dev/input/event4` 注入 `SELECT+DOWN` 或 `HOME+DOWN`），校验在 `/mnt/sdcard/Screenshots/<platform>/` 生成有效 PNG（前 8 字节 `89 50 4e 47 0d 0a 1a 0a`），且释放 `HOME` 后**不再**误触发 `SuspendHome` 退出游戏。
   - **不退出游戏**，通过 `PUT /api/prefs` 将 `hotkeys.screenshot` 临时改绑为另一触发（例如 `short_press: l3` 或 `modifier_combo: b`），等待热重载生效后再次经 `evdev` 注入新热键，确认游戏内免重启即成功生成第二张有效 PNG 截图。
   - 退出游戏，删除测试截图文件，用备份配置 `PUT /api/prefs` 还原。

### 项 4：`FluxUI` PR #188 — Web 热键工作室（双视图 + FluxOS HUD）与 `evdev` 录入接口
1. **前端结构与双视图资产校验（`GET /`）**：
   - 校验返回 HTML 同时包含：`id="hotkey-studio"`、`id="hks-pad-svg"`、`id="hks-screen-hud"`、`data:image/webp;base64,`、全部 18 个实体键热区（`data-btn="l1/l2/r1/r2/l3/r3/up/down/left/right/back/home/a/b/x/y/select/start"`），以及保留的硬件 DOM ID（`hw-dpad`、`hw-trigger-digital`、`hk-tap-ms`、`hk-back-ms`）。
   - 若本机环境具备无头浏览器/Playwright，顺带打开 `http://<device>:8080/` 切至热键页签校验：零 Console Error、悬停机身键与右侧动作行时 `#hks-screen-hud` 动态切换、点击动作行弹出编辑器、`long_press`/`double_tap` 动态显隐时长滑块、制造冲突出现「一键互换绑定 / 覆盖原绑定」（不保存退出）。
2. **`POST /api/prefs/hotkeys/capture` 全自动闭环验收**：
   - **超时非阻塞校验（无需人工）**：发送 `POST http://127.0.0.1:8080/api/prefs/hotkeys/capture`，请求体 `{"timeout_ms": 600}`（无人按键），确认 HTTP `200 OK`、耗时 `~0.6s–1.2s` 返回，且实机返回 `status: "timeout"`（证明 `/dev/input/event*` 打开成功且不阻塞其他请求；若返回 `unavailable` 需排查权限）。
   - **自动 `evdev` 注入录入校验（无需人工）**：并发发起 `POST /api/prefs/hotkeys/capture`（`{"timeout_ms": 3000}`），200ms 后向 `/dev/input/event4` 分别注入：
     1. 单键（如 `R2` 或 `Y`）→ 校验返回 `ok: true`、`button` 匹配；
     2. 组合键（按住 `SELECT` 再按 `R1` 后松开）→ 校验返回 `ok: true`、`button: "r1"`、`suggested_kind: "modifier_combo"`。

### 项 5：收尾清理、eMMC 终检与同步更新文档 PR
1. 清理全部测试临时文件（测试截图、临时 FAT32 镜像、`/tmp/` 临时脚本），确认原 `user.toml` 与热键已完整还原，`fluxui` 正常常驻且日志零 `panic` / `error`。
2. 终检 `/sys/block/mmcblk0/stat`，确认全程所有检查点第 5–8 列严格 **`0 0 0 0`**。
3. 在 `dengzhan007/FluxOS` 开分支提交 PR，同时更新：
   - 本文件第 4 节：填入完整实测数据、逐项 PASS/FAIL 结论与 eMMC 写计数记录；
   - `dengzhan007/FluxOS/docs/TODO.md`：将本次验收通过项勾选归档。

## 3. 留待后续人工抽空复核项（不阻断本次自动化验收）

1. S3 深度休眠拔线过夜功耗与唤醒恢复。
2. 3.5mm 耳机物理插拔 + 蓝牙实机听感与 `<= 40%` 限幅体感。
3. 主观目视复核：Web 热键工作室双视图实机图 + FluxOS 屏幕动态 HUD 视觉效果、Level-2 18px 标题观感、Ruffle Flash 物理 `HOME` 键实机退出。

## 4. 本次自动化验收回执（待 Antigravity 填入）

- **总结论**：待填
- **实测版本**：
  - GitHub Actions Run `#___`（`.aisupd` SHA-256：`___`）
  - `FluxOS main @ ___`（slot **`B`** `committed`）
  - `FluxUI main @ 8ee718e8`
- **逐项实测明细**：待填（项 1 ~ 项 5 PASS/FAIL 与关键原始输出）
- **eMMC `/sys/block/mmcblk0/stat` 全程写计数**：待填（需全程 `0 0 0 0`）
- **遗留问题与跟进建议**：待填
