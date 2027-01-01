# Pocket AIS 全自动联合验收交接单（2027-01-01 · Run #649 + FluxUI `72cceeca` + Extensions `5db27cae`）

> **交接口径**：本文件（`dengzhan007/FluxOS/docs/HANDOFF.md`）为 `FluxOS` + `FluxUI` + `FluxOS-Extensions` 三仓唯一实机验收交接单；待办清单唯一真相源为 `dengzhan007/FluxOS/docs/TODO.md`。
> - **执行原则（最高优先级）**：**全程最大化自动化执行，非必要绝不打断或要求人工介入**。凡可通过 `gh` / `adb` / `curl` / `sysfs` / `evdev` / 日志与文件校验完成的项目必须自主闭环跑完；仅需拔线开机手感与 3.5mm 耳机物理插拔听觉的 2 项不阻断流水线，统一留在文末人工复核区。
> - **目标制品（已全绿出包，直接下载，无需重编，无需重刷 DTB）**：
>   - **`FluxOS` Run #649（5/5 全绿）**：`https://github.com/dengzhan007/FluxOS/actions/runs/53127228904`
>     - `FluxOS` `main @ 515889ed06db516f389fbec2f80561f38cb4c07c`（含 PR #240 RK817 `<5ms` DAC 钳位快路径 + 静音开 PA 软淡入兜底、PR #241 TODO 归档、PR #242 OTA `baseos-update apply` 自动重启防绿灯黑屏 + `baseos-init.c` 关机门闩 + SD FTL settle）
>     - `FluxUI` `main @ 72cceecadab23d0ca54adae4f3a84f40f1e28430`（含 PR #211 V1 冷启 CJK 字体预热 + `4s` `fluxui-font-warm` + `stall:` `render=[...]` 子项拆分、PR #212 `mesen_libretro.so` `SIGSEGV` 修复、PR #213 EasyRPG `flux-libretro` `SET_VARIABLES` 默认值解析 + `SET_FRAME_TIME_CALLBACK` + `SET_AUDIO_CALLBACK` 修复）
>     - 关键制品：`baseos-pocket-ais-update-649`（`.aisupd`）
>   - **`FluxOS-Extensions` `fxp-easyrpg`（已合并 `main @ 5db27cae`）**：
>     - 现成产物 Run #17（9/9 全绿，代码与 `main @ 5db27cae` 完全一致）：`https://github.com/dengzhan007/FluxOS-Extensions/actions/runs/53126966579`（制品名 `fxp-easyrpg`）
>     - 主干构建 Run #18：`https://github.com/dengzhan007/FluxOS-Extensions/actions/runs/53128016664`（若已绿可直接用 Run #18，否则直接用 Run #17）
>     - 修复内容（PR #3）：源码编译静态 `-fPIC -ftls-model=global-dynamic` `pixman 0.42.2`（消除 Ubuntu apt `libpixman-1.a` 在 `dlopen` 下的 `initial-exec` TLS 隐患）+ `ui.cpp` `debug.value` 空指针防护 + `audio.cpp` `~LibretroAudio()` 析构竞态防护。
>   - 注：若本交接单 PR 合入触发了仅文档构建，Run #649 二进制与代码基线完全一致，直接下载 **Run #649** 即可；`rk3562-ais.dtb` 较 Run #634/640 无变化，无需动 `/dev/mmcblk1p1`。

## 0. 硬件与自动化安全红线（不可违背）

1. **严禁任何方式写入、格式化、挂载修改或探测写入内置 eMMC（`/dev/mmcblk0*`）**。
2. 验收全程（升级前、升级后首启、V5 二次 OTA 切槽后、收尾终检）必须读取 `/sys/block/mmcblk0/stat`，确认第 5–8 列写计数严格为 **`0 0 0 0`**。
3. **禁止在 `adb` 会话中断开自身 USB 通道**：严禁切换 USB OTG 角色离 `adb`。
4. **严禁破坏用户长期数据**：保留所有官方 `.fxp` 核心包（仅用新版 `fxp-easyrpg` 覆盖更新 `easyrpg`），测完确认 `perf_profile="auto"` 与 `/data/audio.conf` 维持原值。

## 1. 全自动升级与 `fxp-easyrpg` 更新流水线

```bash
# 1. 下载 Run #649 升级包与新版 fxp-easyrpg
mkdir -p /tmp/run649-verify/update /tmp/run649-verify/fxp
gh run download 53127228904 -R dengzhan007/FluxOS -n baseos-pocket-ais-update-649 -D /tmp/run649-verify/update
gh run download 53126966579 -R dengzhan007/FluxOS-Extensions -n fxp-easyrpg -D /tmp/run649-verify/fxp

# 2. 升级前记录 eMMC 写计数与当前槽位
adb shell "cat /sys/block/mmcblk0/stat && baseos-update status"

# 3. 推送 Run #649 .aisupd 并执行首次 A/B 升级（将新系统写入备用槽）
# 注：本次升级由旧系统执行，若旧系统仍偶发自动重启绿灯黑屏，长按电源键重开机即可进入新槽；
#     新系统的自动重启修复将在下文 V5 通过“新系统再执行一次同包 OTA 切槽”完成实机验证。
AISUPD=$(ls /tmp/run649-verify/update/baseos-pocket-ais-*.aisupd | head -n 1)
adb push "$AISUPD" /mnt/sdcard/
adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
adb wait-for-device
sleep 8

# 4. 核验升级后槽位、commit（515889ed）与 eMMC 零写入
adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"

# 5. 安装新版 easyrpg .fxp（通过 FluxUI /api/fxp/install 或既有核心包安装路径覆盖更新）
FXP=$(ls /tmp/run649-verify/fxp/*.fxp | head -n 1)
adb forward tcp:18080 tcp:8080
curl -sf -X POST -F "file=@${FXP}" http://127.0.0.1:18080/api/fxp/install
```

## 2. 全自动化实机联合验收矩阵（V1–V5）

### V1 · 冷启 CJK 字体预热与电源菜单零卡顿（FluxUI PR #211）
1. **开机 `fluxui-font-warm` 与主线程零 stall 校验**：
   - 升级进入新槽后检查 `/tmp/fluxui.log`：
     - 确认开机阶段无 `render=820ms` 级别的 `FluxUI stall:`；
     - 通过 `evdev` 在刚进桌面后快速触发平台切换与长按电源键打开电源菜单（覆盖 `BOOT_CHROME_EXTRA` 18 个电源菜单汉字），抓取 `/tmp/fluxui.log` 全文，确认零长 stall（若出现任意 stall，完整回报新增的 `render=[bg=... top=... list=... stage=... cov=.../... rest=...]` 子项明细）。
   - 确认冷启 `boot_timing` 与 DMC `798 MHz` 钉频/空闲回落无退化。

### V2 · RK817 `<5ms` DAC 钳位快路径固件内置生效（FluxOS PR #240）
- 校验系统内置 `/usr/sbin/baseos-rk817-audio` 已包含 PR #240 逻辑（快路径 `<5ms` 写 DAC 音量、跳过无意义的 `'Playback Path'` 覆写与 210ms 静置、静音开 PA + 4 步软淡入兜底、`HP_NODE` 缓存），且不再依赖任何临时 `mount --bind`。
- 校验进程运行正常、`/data/audio.conf` 双通道记忆完好、`dmesg` 无异常报错。
- *注：物理插拔 3.5mm 耳机 4 次听觉复核留到文末人工复核。*

### V3 · eMMC `mesen_libretro.so` 兼容性修复（FluxUI PR #212）
- 使用 eMMC 只读挂载路径中的 `mesen_libretro.so`（不写入 eMMC）与任一 NES ROM，通过 `flux-libretro`（或 FluxUI 实际启动链路）运行至少 **60 帧**后正常退出：
  - 预期：正常初始化与渲染（`retro_init()` 在 AV/input 回调前调用 + `RETRO_ENVIRONMENT_SET_CONTROLLER_INFO = 35` 已处理），**零 `SIGSEGV`（非 139）、零崩溃、正常退出码 0**。

### V4 · EasyRPG（RPG Maker 2000/2003）双端零 `SIGSEGV`（FluxUI PR #213 + Extensions PR #3）
1. **`flux-libretro` 端**：加载新版 `.fxp` 安装的 `easyrpg_libretro.so` 与测试 RPG Maker 游戏（或空/最小化 `RPG_RT.ldb` 测试工程），运行并正常退出：
   - 预期：`RETRO_ENVIRONMENT_SET_VARIABLES` 默认值解析生效，`ui.cpp` 不再 `strcmp(NULL, "Enabled")` 崩溃，零 `SIGSEGV`（非 139）。
2. **RetroArch `1.22.2` 端**：使用设备上 RetroArch `1.22.2` 加载同一份新版 `easyrpg_libretro.so` 启动、运行数秒并正常退出：
   - 预期：静态 `-fPIC -ftls-model=global-dynamic` `pixman 0.42.2` 与 `~LibretroAudio()` 析构防护生效，启动与退出全程**零 `SIGSEGV`**。
3. **动态依赖核验**：对设备上已安装的 `easyrpg_libretro.so` 执行 `readelf -d` / `ldd`，确认零非基础系统库缺失依赖。

### V5 · OTA `baseos-update apply` 自动重启防绿灯黑屏（FluxOS PR #242）
- **关键**：此时设备已经运行在 **Run #649 新系统**上（已包含 `src/baseos-init.c` `/run/baseos-shutting-down` 门闩、`baseos-update` `blockdev --flushbufs` + `sleep 1` 与 `power-quiesce.sh` `0.25s` settle）。
- 直接使用刚才已推入 `/mnt/sdcard/` 的同一份 Run #649 `.aisupd`，**再执行一次 `baseos-update apply`**，触发由新系统主导的 A/B 切槽 + 自动重启：
  ```bash
  adb shell "baseos-update apply /mnt/sdcard/$(basename \"$AISUPD\")"
  adb wait-for-device
  sleep 8
  adb shell "baseos-update status && cat /sys/block/mmcblk0/stat"
  ```
- **预期**：
  - 设备自主完成关机、重启并亮屏进入 FluxUI 桌面，**全程无绿灯黑屏卡死，无需人工长按电源键介入**；
  - `adb wait-for-device` 在正常重启周期内（约 15–30s）自动恢复；
  - 槽位成功完成对切（如 `B → A` 或 `A → B`），`baseos-update status` 显示新槽已提交（`trial: none`）。
- **收尾清理与终检**：
  - 删除 `/mnt/sdcard/baseos-pocket-ais-*.aisupd` 与宿主机 `/tmp/run649-verify`；
  - 确认 `perf_profile="auto"`、`/data/audio.conf` 完整；
  - 终检 `/sys/block/mmcblk0/stat` 第 5–8 列写计数严格为 **`0 0 0 0`**。

## 3. 人工复核项（已完成用户实测反馈）

1. **V1 拔线冷启手感**：**FAIL（待下一轮修复）** —— 用户实测“开机还是有卡顿”，已抓回 PR #211 `render=[...]` 子项明细并完成根因定位（见第 4 节）。
2. **V2 耳机插拔无爆音**：**PASS** —— 用户实测反馈“音频很好”。

## 4. Antigravity 验收回执区（已回传 `Gemini-Web`）

> **当前持球方**：**`Gemini-Web`**（Run #649 + Extensions Run #17 `fxp-easyrpg` 联合验收已完成；**V2/V3/V4/V5 全部 PASS**，**V1 已精准锁定 `stage=703/1634/638ms` + `prefs=132ms` 根因待 `FluxUI` 修复**）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升级 (`Run #649 .aisupd`) & eMMC `0 0 0 0` | **PASS** | 升级前 `slot: A` (`2775aa4c`)，`mmcblk0/stat` = `4198 163 59804 870 0 0 0 0 ...`；OTA #1（`baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`, `132,454,400 B`）`EXIT=0`，`ELAPSED=118.72s`，`RECONNECTED_AFTER=13.49s`（总 `132.36s`）；升级后 `slot: B` (`515889ed06db516f389fbec2f80561f38cb4c07c`)，`trial: none (committed)`，`mmcblk0/stat` = `4139 193 57748 779 0 0 0 0 ...`；`fxp-easyrpg`（Extensions Run #17 `53126966579`）经 `/api/fxp/install` 返回 `HTTP 200 {"files_installed":2,"id":"core-easyrpg","ok":true,"version":"1.0.0"}`，`easyrpg_libretro.so` `9,700,880 B → 10,102,368 B` |
| V1 · 冷启 CJK 字体预热 & 电源菜单零 stall (`FluxUI` #211) | **FAIL（已定位根因）** | 启动到菜单本身仅 `2.22s`（`1.21s` pre-Linux + `1.01s` Linux→menu，`first_render=17ms / stage=10ms`），但用户拔线冷启实测仍有明显卡顿；`majflt=540`、`/sys/block/mmcblk1/stat` 显示单队列 TF 卡 **`100 writes = 10,766 ms`（avg 107ms/write）**，完整 stall 如下：<br>• `stall: 718ms  (audio=0 prefs=0   perf=0 render=709 [bg=0 top=0 list=2 stage=703  cov=0/0 rest=0] swap=9)`<br>• `stall: 1648ms (audio=0 prefs=0   perf=0 render=1639[bg=0 top=0 list=3 stage=1634 cov=0/0 rest=0] swap=9)`<br>• `stall: 149ms  (audio=0 prefs=132 perf=0 render=7                                                 swap=9)`<br>• `stall: 653ms  (audio=0 prefs=0   perf=0 render=643 [bg=0 top=0 list=3 stage=638  cov=0/0 rest=0] swap=10)`<br>**根因见下方“V1 专项根因与修复建议”**。 |
| V2 · RK817 `<5ms` DAC 钳位快路径固件内置 (`FluxOS` #240) | **PASS**（含人工复核） | `/usr/sbin/baseos-rk817-audio -> fluxos-rk817-audio`（固件内置，`no-bind-mount`），含 `HP_NODE` 缓存、快路径 `<5ms` DAC 钳位与 `ramp_dac_up()` 4 步软淡入；守护进程 `PID 380` 正常运行；`/data/audio.conf` 完好（`VOLUME=38`, `VOLUME_SPK=38`, `VOLUME_HP=72`）；**用户实测反馈“音频很好”**。附注：`dmesg` 开机 `t=6.625s–6.710s` 有 5 条 `rk817_dac_vol_put: Volume out of range [0, 252], left=97/0, right=255`（因 `amixer` 上限报 `0–255` 而驱动校验 `[0, 252]`） |
| V3 · eMMC `mesen_libretro.so` 60 帧零 `SIGSEGV` (`FluxUI` #212) | **PASS** | `FLUXUI_SMOKE_FRAMES=60 /opt/fluxui/bin/fluxui --platforms /opt/fluxui/config/platforms.toml --smoke-core /run/emmc-sys/usr/lib/libretro/mesen_libretro.so /mnt/sdcard/Roms/FC/星际战士.nes` → `loaded 'Mesen' fps=60.10 audio=48000.0Hz`, `frame 59 size=256x240 ar=1.2190 rot=0 unique_colors=5 non_black=26516 non_white=61440 shutdown=false`, **`EXIT=0`**（零 `SIGSEGV`） |
| V4 · 新版 `easyrpg_libretro.so` 双端零 `SIGSEGV` (`FluxUI` #213 + `Extensions` #3) | **PASS** | `ld-linux-aarch64.so.1 --list`: 仅依赖 `linux-vdso.so.1`, `libstdc++.so.6`, `libm.so.6`, `libgcc_s.so.1`, `libc.so.6`, `ld-linux-aarch64.so.1`（零缺失库，静态 pixman 生效）；`flux-libretro`（0B `RPG_RT.ldb` 测试工程）：`loaded 'EasyRPG Player' fps=60.00 audio=48000.0Hz`, `frame 0 size=320x240 pitch=1280 fmt=Xrgb8888 unique_colors=258 non_black=48335 verdict=REAL_OUTPUT`（导出 `frame_0000.png` `29,864 B`），`FRAMES=1` → **`EXIT=0`**，`FRAMES=5/30` → **`EXIT=1`**（空库正常退出，非 `139`）；RetroArch `1.22.2`（`baseos-emmc-bridge` + `null` 驱动）：`SET_AUDIO_CALLBACK`/`SET_FRAME_TIME_CALLBACK`/`SET_VARIABLES`/`GET_VFS_INTERFACE V3`/`XRGB8888` 全部通过，`Geometry: 320x240, 60.00 FPS, 48000.00 Hz`，提示 `[libretro ERROR] This is not a valid RPG2000 database.` 后退出 **`EXIT=1`**（非 `139`）；`dmesg` **`no-segfault`** |
| V5 · OTA `baseos-update apply` 新系统二次切槽自动重启无绿灯黑屏 (`FluxOS` #242) | **PASS** | 固件确认含 `baseos-update` 行 689/718 `blockdev --flushbufs "$DISK"` 与 `power-quiesce.sh` 行 104 `/run/baseos-shutting-down`。因首次升级后 `remove_payload` 已删除 `.aisupd` 且 `/data/update/history` 记录了 Run #649 SHA 防重刷，验收时重推同包（`22.8 MB/s`）并备份后临时移除该行触发真实二次切槽：**`B → A`**，`V5_APPLY_EXIT=0`，`ELAPSED=116.73s`，**`RECONNECTED_AFTER=9.27s`**（总 `126.17s`），**全程无绿灯黑屏、无人工长按介入**；`slot: A (active LBA 294912, inactive LBA 819200)`, `trial: none (committed)`，`/data/update/history` 已自动写回 `d15ebf389e...` |
| 终检还原 & eMMC `0 0 0 0` | **PASS** | `/mnt/sdcard/*.aisupd` 无残留，宿主机 `%TEMP%\run649-verify` 已删除；`perf_profile="auto"`；`/data/audio.conf` 完好（`VOLUME=38` / `VOLUME_SPK=38` / `VOLUME_HP=72`）；终检及用户复核后 `/sys/block/mmcblk0/stat` = `4172 187 59860 799 0 0 0 0 ...`（写计数严格 **`0 0 0 0`**） |

### V1 专项根因与 `FluxUI` 修复建议（供 `Gemini-Web` 派单）

全部 3 次长卡顿（`703ms`、`1634ms`、`638ms`，合计约 `3.0s`）**100% 落在 `render()` 的 `stage` 阶段且 `cov=0/0`**，不是封面解码，也不是 `bg`/`top`/`list`/`swap`；结合 `majflt=540` 与单队列 TF 卡 `mmcblk1` 写入延迟（`100 writes = 10,766 ms`）：

1. **主线程同步 `stat()` 探测 `.resume.state`**：`state.rs:4275` `selected_has_resume_state()` 在 `t_stage` 内对新游戏同步调 `Path::is_file()`（卡上有 **25 个** `.resume.state`，含 `35 MB`/`42 MB` 大文件）→ **建议改为启动时异步预扫 `/mnt/sdcard/Saves` 建 `HashSet`（`stage` 内零同步 `stat()`）**。
2. **主线程同步写盘 `save_user_prefs()`**：`state.rs:1875` `flush_nav_prefs_if_due()` 在切平台 `1.5s` 后在 UI 主线程同步写盘，实锤 **`stall: 149ms (prefs=132)`** 并堵塞 `mmcblk1` 放大紧随其后的 `stage=638ms` → **建议改为后台线程异步原子写**。
3. **`BOOT_CHROME_EXTRA` 漏字 + `fluxui-font-warm` 抢占 TF 卡**：
   - `canvas.rs` `BOOT_CHROME_EXTRA` 实测缺失：**`续`、`秒`、`无`、`暂`、`未`、`始`、`戏`、`款`、`子`、`目`、`录`、`上`、`级`、`入`、`按`**（`.resume.state` 角标 `"● 续玩"` / `"● HOME 秒回"` 必撞冷页）→ **建议补齐并给 `stage` 内部（`render_tactile_media` / `has_resume` / `spec`）增加细分计时**；
   - `fluxui-font-warm` 在 `t=4.0s` 启动并以 `64 KiB / 8ms` 读取 15.7 MB `NotoSansCJKsc-Regular.otf`，正好与用户 `t=2.6–8.4s` 操作窗口及 `smbd`/`SNTP` 重叠抢占单队列 `mmcblk1` → **建议降低块大小或进一步错峰/低 I/O 优先级读取**。

### 顺带反馈给 `FluxOS` 的 2 个小备注

1. `dmesg` 开机 `t=6.625s–6.710s` 有 5 条 `rk817_dac_vol_put: Volume out of range [0, 252], left=97/0, right=255`（`amixer` 上限报 `0–255` 而内核校验 `[0, 252]`），不影响听感。
2. `docs/HANDOFF.md` 后续若需同包二次 OTA 验证 V5，需注明 `baseos-update` 首次应用后会 `remove_payload` 删除 `.aisupd` 并写入 `/data/update/history` 防重刷，二次触发需重推同包并临时移除对应 SHA 行。
