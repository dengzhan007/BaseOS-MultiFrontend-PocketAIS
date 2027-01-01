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

## 3. 人工复核项（不阻断自动流水线，交接给用户 1 分钟确认）

1. **V1 拔线冷启手感**：拔掉 USB 线冷启动，进桌面后立刻切平台、选游戏、长按电源键打开电源菜单，确认完全顺滑、不再发涩卡顿。
2. **V2 耳机插拔无爆音**：播放音频时物理插拔 3.5mm 耳机 4 次，确认零爆音、零断音、无音量飙升。

## 4. Antigravity 验收回执区（执行完毕后填写并提交 PR 或回报用户）

> **当前持球方**：**`Antigravity`**（等待下载 Run #649 `.aisupd` + Run #17/18 `fxp-easyrpg` 并完成 V1–V5 联合实机验收）

| 验收项 | 结果 (PASS/FAIL/BLOCKED) | 关键实测数据 / 日志摘录 |
| :--- | :--- | :--- |
| 升级 (`Run #649 .aisupd`) & eMMC `0 0 0 0` | 待验收 | |
| V1 · 冷启 CJK 字体预热 & 电源菜单零 stall (`FluxUI` #211) | 待验收 | |
| V2 · RK817 `<5ms` DAC 钳位快路径固件内置 (`FluxOS` #240) | 待验收 | |
| V3 · eMMC `mesen_libretro.so` 60 帧零 `SIGSEGV` (`FluxUI` #212) | 待验收 | |
| V4 · 新版 `easyrpg_libretro.so` 双端零 `SIGSEGV` (`FluxUI` #213 + `Extensions` #3) | 待验收 | |
| V5 · OTA `baseos-update apply` 新系统二次切槽自动重启无绿灯黑屏 (`FluxOS` #242) | 待验收 | |
| 终检还原 & eMMC `0 0 0 0` | 待验收 | |
