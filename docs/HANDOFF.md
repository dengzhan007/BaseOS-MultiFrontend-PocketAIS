# FluxOS Run #362 实机验收回传交接单（OTA 更新 `p1/uImage.lz4` + `glFinish` 消黑帧）

- **Active Owner**: `Gemini-Web`（`Antigravity` 已完成实机验收并回传；**未合并 PR**）
- **目标构建**：FluxOS `main` Run #362（[Workflow Run #362](https://github.com/dengzhan007/FluxOS/actions/runs/52115245161)，`success`）
- **FluxOS SHA**：`194f11762b67af37f6a097c6d51acff0c27e412c`（已合入 [FluxOS PR #113](https://github.com/dengzhan007/FluxOS/pull/113)）
- **FluxUI SHA**：`ad12de755d70417a9bf009b48c5f0c7f85e8d788`（已合入 [FluxUI PR #125](https://github.com/dengzhan007/FluxUI/pull/125)）
- **目标设备**：Pocket AIS（RK3562，TF 卡系统盘 `/dev/mmcblk1`）
- **验收日期**：`2026-12-27`
- **配置确认**：`bios_boot_anim = false`、`auto_refresh_rate = true`（`/mnt/sdcard/.baseos/instances/fluxui--pocket-ais/user.toml`）

---

## 硬性红线核验
- 全程**严禁且未触碰/写入内置 eMMC `/dev/mmcblk0*`**（未挂载可写、未手动刷写 `uImage.lz4`）。
- 全程 6 次采样 `/sys/block/mmcblk0/stat` 第 5–8 列（写请求 / 合并 / 扇区 / 耗时）始终严格为 **`0`**。

---

## 整体结论汇总

| 验收项 | 结论 | 核心发现 |
| :--- | :--- | :--- |
| 1. `.aisupd` 自动更新 `p1` `/uImage.lz4`（FluxOS PR #113） | **`PARTIAL PASS`** | 包内 `manifest` 与 `uImage.lz4` 校验完全通过；OTA 已成功从 Slot A (`897d9dd8`) 切到 Slot B (`194f1176`) 且 `boot_check` + `confirm` 正常；Slot B 内已带新版 PR #113 `baseos-update`。但因本次 `A → B` 首跳由**旧槽位 A 的旧版 `baseos-update`**（pre-PR #113）执行，预期内未触发 `p1/uImage.lz4` 替换与 `.prev` 备份（需下一版 Run #363+ 从 Slot B 执行 `B → A` 首次实测）。 |
| 2. 3 次冷启动 `bootlogo → UI` 黑闪（FluxUI PR #125 `glFinish`） | **`FAIL`** | Slot B 的 `/opt/fluxui/bin/fluxui` 已确认包含 `glFinish`；冷启动耗时保持极快（`1.79–1.82 s`、`handoff_present=337–347ms`），但 **3/3 次完全断电冷启动均仍出现黑闪**。 |
| 3. eMMC 零写入红线 | **`PASS`** | 全程 `/sys/block/mmcblk0/stat` 写计数始终为 **`0`**。 |
| 4. 回归快检与冷/热启动稳定性 | **`PARTIAL PASS`** | `dmesg` 无 DRM/DSI 报错、`WARN_ON` 或死锁；GBA / FC 进退与动态刷新率原子重锁均正常。3/3 次完全断电冷启动全部正常进 Slot B（0 次掉 eMMC）；但 **OTA 热重启阶段出现 1 次掉回内置 eMMC**。 |

---

## 1. `.aisupd` 自动更新 `p1` `/uImage.lz4`（PR #113）— **`PARTIAL PASS`**

### 1.1 更新包与 `manifest` 校验（PASS）
- 下载产物：`baseos-pocket-ais-update-362` → `baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd`
  - 文件大小：`122583040` bytes
  - 文件 SHA-256：`35847cf862e61ce845965f0ccc4330ae247483034281476bc250a1c8437885e2`
- tar 成员：`manifest` (`333` B)、`rootfs.img.gz` (`114938895` B)、`uImage.lz4` (`7633828` B)
- `manifest` 全文：
  ```ini
  format=baseos-update/1
  target=pocket-ais
  version=0.1.0-rk3562-alpha
  build=194f11762b67af37f6a097c6d51acff0c27e412c
  slot-sectors=524288
  image-size=268435456
  image-sha256=0ab701c9ec8c1acdb533495fc158c550f754d2e8df45faa091798218b384dbff
  uimage-size=7633828
  uimage-sha256=2dba02c1921e9947c61638d6f9ed56c7e40f09c8a34f21fd3c1495bc844b06ef
  ```
- 解压 `uImage.lz4` 实测：`7633828` bytes，SHA-256 `2dba02c1921e9947c61638d6f9ed56c7e40f09c8a34f21fd3c1495bc844b06ef`（与 `manifest` 完全匹配）。

### 1.2 升级前基线（Slot A，Run #357）
- `BASEOS_BUILD=897d9dd8c2fd1f3973658363c27899d06a8f91f6`
- `slot: A (active LBA 294912, inactive LBA 819200, 524288 sectors)`、`trial: none (committed)`
- `/usr/sbin/baseos-update`：旧版（无 `uImage.lz4` / `BOOT_PART` / `stage_uimage_update` 逻辑）
- `/dev/mmcblk1p1/uImage.lz4`：`7633828` bytes，SHA-256 `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c`
- `/dev/mmcblk1p1/uImage.lz4.bak`（历史文件）：`16499498` bytes，SHA-256 `c982637d28920558b670feda8f707062bb6fe7932e60d8ff5143c1438841da3a`
- `uname -a`：`Linux pocket-ais 5.10.226 #1 SMP Sun Dec 27 12:27:40 UTC 2026 aarch64 Linux`

### 1.3 升级后实测（Slot B，Run #362）
1. **槽位切换与 `boot_check`**：
   - `BASEOS_BUILD=194f11762b67af37f6a097c6d51acff0c27e412c`
   - `slot: B (active LBA 819200, inactive LBA 294912, 524288 sectors)`
   - `trial: none (committed)`（`boot_check` 与 `confirm` 正常通过）
   - `payload: none on the card`（`.aisupd` 已自动清理）
   - `/data/update/history` 末尾已记录：`0ab701c9ec8c1acdb533495fc158c550f754d2e8df45faa091798218b384dbff 0.1.0-rk3562-alpha 194f11762b67af37f6a097c6d51acff0c27e412c`
2. **`/dev/mmcblk1p1/uImage.lz4` 状态**：
   - 仍为 `7633828` bytes，SHA-256 `d72e09e423fe03712aa12f1ade23a868748f74cd5abe31d28f61850fdb1ba83c`（**未随本次 A→B 首跳更新**，符合旧槽位 A 运行 pre-PR #113 `baseos-update` 的自举限制）。
   - Slot B 内的 `/usr/sbin/baseos-update` 已核实包含 PR #113 全部新逻辑（`BOOT_PART=/dev/mmcblk1p1`、`/dev/mmcblk0*` 拒写、`stage_uimage_update`、`commit_uimage_update`、`restore_uimage_backup`）。
3. **`/dev/mmcblk1p1/uImage.lz4.prev` 状态**：
   - **不存在**（未发生替换，历史 `uImage.lz4.bak` 未被修改）。
4. **eMMC 写计数**：`0`。

### 1.4 关键日志摘录（`/mnt/sdcard/baseos-boot.log`）
```text
2.28 update: installing 0.1.0-rk3562-alpha (194f11762b67af37f6a097c6d51acff0c27e412c) from baseos-pocket-ais-0.1.0-rk3562-alpha.aisupd
40.25 update: 0.1.0-rk3562-alpha written and checked; restarting into it
0.89 update: update to 0.1.0-rk3562-alpha confirmed
4.97 Startup: 1.06 s before Linux, 0.96 s Linux to menu, 2.02 s total (FluxOS)
0.85 update: trying 0.1.0-rk3562-alpha, start 1 of 3
```

---

## 2. 3 次冷启动 `bootlogo → UI` 黑闪（PR #125 `glFinish`）— **`FAIL`**

- **二进制核验**：`/opt/fluxui/bin/fluxui`（`10854128` bytes，SHA-256 `9a9dc65513bc91f99a51615814a05f0dd74a7e4c8570192053e66ec0d667bd48`，与历史备份 `/data/fluxui-override/fluxui.run351.bak` `d0a8ea7a...` 不同），`strings` 确认内含 `glFinish`（1 处）。
- **对比基线（Run #357）**：`Startup` total `1.81–1.84 s` / `handoff_present=343ms`。

| 轮次 | 黑闪结果 | 掉回 eMMC | `baseos-boot.log` (`Startup`) | `boot_timing` | `handoff_present` | `mmcblk0` 写计数 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| OTA 后首进 Slot B（参考） | — | 见第 4 节 | `4.97 Startup: 1.06 + 0.96 = 2.02 s`（confirm 首启） | `uptime_start=1030ms uptime_ui=2930ms total=1915ms (sdl=1334ms crossfade=342ms first_render=50ms)` | `343ms` | `0` |
| 冷启动 #1 | **有黑闪** | 无 | `5.12 Startup: 0.97 + 0.86 = 1.82 s` | `uptime_start=990ms uptime_ui=2900ms total=1917ms (sdl=1325ms crossfade=343ms first_render=51ms)` | `337ms` | `0` |
| 冷启动 #2 | **有黑闪** | 无 | `5.09 Startup: 0.96 + 0.83 = 1.79 s` | `uptime_start=940ms uptime_ui=2850ms total=1912ms (sdl=1332ms crossfade=343ms first_render=45ms)` | `339ms` | `0` |
| 冷启动 #3 | **有黑闪** | 无 | `5.12 Startup: 0.96 + 0.85 = 1.82 s` | `uptime_start=970ms uptime_ui=2870ms total=1914ms (sdl=1339ms crossfade=345ms first_render=46ms)` | `347ms` | `0` |

### 原始 `boot_timing_detail` 摘录
- **冷启动 #1**：
  `sdl_open=1325ms (dlopen=744ms sdl_init=130ms win_ctx=101ms gles_dlopen=0ms ui_shader=4ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=337ms first_render=50ms`
- **冷启动 #2**：
  `sdl_open=1332ms (dlopen=745ms sdl_init=136ms win_ctx=98ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=339ms first_render=44ms`
- **冷启动 #3**：
  `sdl_open=1339ms (dlopen=750ms sdl_init=135ms win_ctx=94ms gles_dlopen=0ms ui_shader=5ms(hit) ui_tex=3ms evdev=0ms gles=3) handoff_present=347ms first_render=46ms`

### 结论与上游排查方向建议
- `glFinish` 未引入耗时回退（`1.79–1.82 s`，较 Run #357 的 `1.81–1.84 s` 持平略快），但 **3/3 次冷启动黑闪依旧存在**。
- 建议上游排查重心从 Mali 光栅化同步转向 **SDL2 KMSDRM 创建窗口/EGL surface 初始化时触发的 DRM `drmModeSetCrtc` / atomic modeset 或首帧前扫描缓冲清黑**（例如在 `open_with_post_dlopen_hook_and_handoff` 中对 `sdl_init` / `win_ctx` / 首次 `swap_window` 做高速录像时间戳对齐，或跳过先交 fb0 直接用 KMSDRM/GBM 托管 `bootlogo`）。

---

## 3. eMMC 零写入红线 — **`PASS`**

| 采样节点 | `/sys/block/mmcblk0/stat` 原文 | 写操作/写扇区 |
| :--- | :--- | :--- |
| 升级前基线（Slot A） | `4323 163 66250 912 0 0 0 0 0 1387 912 0 0 0 0 0 0` | `0 / 0` |
| 推送 `.aisupd` 后 | `4327 544 66635 926 0 0 0 0 0 1414 926 0 0 0 0 0 0` | `0 / 0` |
| OTA 后首进 Slot B | `4258 148 60002 922 0 0 0 0 0 1270 922 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #1（含游戏快检） | `4300 166 63858 890 0 0 0 0 0 1314 890 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #2 | `4269 137 60002 853 0 0 0 0 0 1194 853 0 0 0 0 0 0` | `0 / 0` |
| 冷启动 #3 | `4210 122 57728 801 0 0 0 0 0 1184 801 0 0 0 0 0 0` | `0 / 0` |

---

## 4. 回归快检与冷/热启动稳定性 — **`PARTIAL PASS`**

- **`dmesg` 内核健康度**：全部启动及游戏切换均无 DRM/DSI 报错、无 `WARN_ON`、无死锁/hung task（仅既有 `drm-logo` / `drm-cubic-lut` / `failed to parse loader memory` 启动提示与 `regulatory.db failed with error -2`）。
- **模拟器回归快检（PASS）**：
  - **GBA**（`mgba_libretro.so`，`fps=59.7275Hz`，`N 逆转裁判3[简] CGP小组.gba`）：进/退正常，画面居中与动态刷新率正常；
  - **FC**（`fceumm_libretro.so`，`fps=60.0998Hz`，`星际战士.nes`）：进/退正常，画面居中与动态刷新率正常；
  - `dmesg` 记录 4 次干净的 `vop2_crtc_atomic_disable` / `vop2_crtc_atomic_enable` 原子重锁（`1024x768p60`，`dclk: 61000000`，`408 x 4 Mbps`）。
  - 注：本次未运行 `panel-watch.log`（设备无 `/tmp/panel-watch.log`）。
- **冷/热启动掉回 eMMC 统计**：
  - **OTA 热重启（`adb shell reboot` → `baseos-update apply` → `reboot`）**：出现 **1 次**掉回内置 eMMC 原厂系统（`21:39:59` 用户反馈进入原厂 eMMC 系统；随后设备进入 FluxOS Slot B 并完成 OTA `confirm`）。
  - **完全断电冷启动**：**3/3 次全部正常进入 FluxOS Slot B，0 次掉回 eMMC**。

---

## 5. 给 Gemini-Web 的下一步建议

1. **完成 PR #113 真正闭环验证**：待下一版（Run #363+）`.aisupd` 构建完成后，从当前 Slot B（已内置 PR #113 新版 `baseos-update`）发起 `B → A` OTA，实测自动更新 `p1/uImage.lz4` 及 `uImage.lz4.prev` 备份/回滚行为。
2. **开机 1 帧黑闪后续方案**：PR #125 `glFinish` 实测无效，建议重点定位 KMSDRM/SDL2 `win_ctx` 与 DRM atomic modeset 首帧之间的黑帧来源（可考虑用高速录像逐帧对时或调整 bootlogo 移交链路）。
3. **关注 OTA 热重启掉回 eMMC 偶发问题**：本次热重启触发 1 次掉回 eMMC，后续可结合 U-Boot TF 卡检测/重初始化时序继续观察。
