# Pocket AIS 夜间 Swarm 协作报告（2026-12-30）

> **基线**：`FluxOS main @ 8451321`（Run #518 / slot `A` `committed`）+ `FluxUI main @ d2914e4e`（PR #170）。
> **安全红线**：全程 **0 PR 自动合并**；内置 eMMC `/dev/mmcblk0*` 写计数第 5–8 列全程严格 **`0 0 0 0`**；所有 `FluxUI` / `FluxOS` PR 均经独立 `verifier` 复核并实现 **100% 绿灯 CI**。

---

## 1. 待审阅与合并的全部 PR（共 9 个，均未合并）

### `dengzhan007/FluxUI`（5 个）

| PR | 分支 / Commit | 主题 | CI Run（状态） | 关键说明 |
| --- | --- | --- | --- | --- |
| [#171](https://github.com/dengzhan007/FluxUI/pull/171) | `fix/async-cover-pending-no-flash` (`05c342ea`) | 异步封面解码期间消除横版卡带闪现 + 邻近封面优先预解码 | [52767241269](https://github.com/dengzhan007/FluxUI/actions/runs/52767241269) — **2/2 PASS** | **已真机实测 PASS**（36 张未缓存 `600×800` PNG，详见第 2 节） |
| [#172](https://github.com/dengzhan007/FluxUI/pull/172) | `feat/core-pack-modern-cores` (`3750bf3a`) | 现代 `aarch64` 核心扩展包 + `.fxp` Core Mod 打包器 | [52770013128](https://github.com/dengzhan007/FluxUI/actions/runs/52770013128)（16/16）+ [52770012897](https://github.com/dengzhan007/FluxUI/actions/runs/52770012897)（2/2）— **18/18 PASS** | 8 个现代核心（`arq_gba`、`gpsp`、`mgba`、`snes9x`、`genesis_plus_gx`、`pcsx_rearmed`、`gambatte`、`mame2003_plus`）+ 保留既有 6 个 override 核心，`GLIBC ≤ 2.39`；`modern` `.fxp` 71.5 MB / 16.4 MB，`override` `.fxp` 129.0 MB / 38.5 MB；6/6 打包单测通过 |
| [#173](https://github.com/dengzhan007/FluxUI/pull/173) | `feat/web-esde-importer` (`a2120c08`) | Web 管理台 ES-DE `gamelist.xml` 整合包导入器与媒体映射 | [52770548453](https://github.com/dengzhan007/FluxUI/actions/runs/52770548453) — **2/2 PASS** | 4 个文件均在 `crates/flux-web/`（复用 `roxmltree 0.20`，零重型 C 依赖）；防目录穿越/符号链接逃逸、`overwrite=false` 默认、原子 `.fluxtmp`+rename；53/53 `flux-web` 测试通过 |
| [#174](https://github.com/dengzhan007/FluxUI/pull/174) | `feat/theme-unslop` (`895abd67`) | 内置 **Atelier Unslop** 主题（`id = "unslop"`，基于 `heydamir/unslop`） | [52773684799](https://github.com/dengzhan007/FluxUI/actions/runs/52773684799) — **2/2 PASS** | 6 个文件 `+865/-0`（纯 LF、零删除）；暖色中性阶梯、4px 栅格、嵌套圆角 `16=4+12`、CJK 字体排版、单 `EaseOut` 曲线、`ambient_glow=0.0`/`shader=none`；署名 Damir Sokolovsky (`@heydamir`, CC BY 4.0)；3/3 新单测通过，0 新警告 |
| [#175](https://github.com/dengzhan007/FluxUI/pull/175) | `fix/overnight-code-review-fixes` (`d872937c`) | Phase 2 全仓代码审查、安全加固、**清零全部警告**与 Flash 平台目录接线 | [52774888279](https://github.com/dengzhan007/FluxUI/actions/runs/52774888279) — **2/2 PASS** | 19 个文件 `+124/-174`（纯 LF）；**CI 全日志验证 `WARN_COUNT=0`**（消除全部 19 条 host 测试警告 + 31 条 `aarch64` 编译警告）；详见第 4 节 |

### `dengzhan007/FluxOS`（4 个 + 本交接 PR）

| PR | 分支 / Commit | 主题 | CI Run（状态） | 关键说明 |
| --- | --- | --- | --- | --- |
| [#185](https://github.com/dengzhan007/FluxOS/pull/185) | `docs/todo-sync-run518-pr170` (`2adc7b0c`) | 同步 `docs/TODO.md` 至 Run #518 / FluxUI PR #170（补归档 Run #454 已通过项） | [52765246883](https://github.com/dengzhan007/FluxOS/actions/runs/52765246883) — **5/5 PASS** | 仅改 `docs/TODO.md`（与本交接 PR 的 `docs/TODO.md` 有重叠，见 `docs/HANDOFF.md` 合并顺序说明） |
| [#186](https://github.com/dengzhan007/FluxOS/pull/186) | `refactor/decouple-legacy-baseos-packaging` (`04669add`) | 解耦旧多前端 `FluxUI/packaging/baseos/` 打包外壳 | [52769783493](https://github.com/dengzhan007/FluxOS/actions/runs/52769783493) — **5/5 PASS** | 5 个文件 `+87/-57`；保留 `/opt/fluxui/bin/fluxui`、`platforms.toml`、`/data/fluxui-override/fluxui`、`libflux_drm_handoff.so`、`/data/flux-drm-handoff.mode` 与全部 eMMC 防护 |
| [#187](https://github.com/dengzhan007/FluxOS/pull/187) | `fix/aisos-tf-card-compat` (`b5464edd`) | 原厂 AISOS 无法识别 FluxOS TF 卡根因分析与兼容方案文档 | [52770241120](https://github.com/dengzhan007/FluxOS/actions/runs/52770241120) — **5/5 PASS** | 仅文档（`docs/03-aisos-tf-compatibility.md`，`+110/-0`）；避免破坏性重分区，推荐方案 A；详见第 3 节 |
| [#188](https://github.com/dengzhan007/FluxOS/pull/188) | `fix/overnight-code-review-fixes` (`bf5e2c9c`) | Phase 2 全仓代码审查修复、eMMC 防护加固与 Ruffle `0.8.6` 原生启动器 | [52773613732](https://github.com/dengzhan007/FluxOS/actions/runs/52773613732) — **5/5 PASS** | 26 个文件 `+448/-142`（纯 LF）；`baseos-launch-flash` 接入原生 KMSDRM Ruffle `0.8.6`；确认 `frontend-session` L309–311 仍保留 `baseos-led restore`；详见第 4 节 |

---

## 2. 真机硬件验收摘要（Pocket AIS / Run #518 slot `A`）

### A. `FluxUI` PR #171 异步封面实测（`/data/fluxui-override/fluxui`，已清理恢复）
- **制品**：CI Run `52767241269` `fluxui/bin/fluxui`（`11,444,016` B），验证进程 `PID=13508`、`EXE=/data/fluxui-override/fluxui`、`fluxui-cover` 线程 `13530` 启动即就绪（`7u/0s`）。
- **Pass 1 — 冷态 40× `DOWN`（36 张未缓存 `600×800` PNG）**（`gpu=300MHz`、`cpu=1416MHz`、`48.4°C`）：
  - `fluxui-cover` ticks：`7u/0s -> 117u/5s`（**`+110u / +5s`** 成功从主线程卸载解码）；
  - `fluxui` 主线程：`22u/9s -> 213u/21s`（`+191u / +12s`）；`fluxui-raster-{1,2,3}`：`+21/+2`、`+24/+0`、`+24/+1`；
  - 19 个性能窗口（380 帧）：**`57.8–62.6 FPS`**（`total=15.97–17.30ms`、`render=0.00–6.54ms`、`wall=331–352ms`），**18/19 窗口 ≥ 59.8 FPS**。
- **Pass 2 — 暖态 40× `UP`（36 张已缓存 `600×800` PNG）**（`gpu=300MHz`、`cpu=1200MHz`、`49.0°C`）：
  - `fluxui-cover` ticks：`117u/5s -> 117u/5s`（**`+0u / +0s`**，100% 缓存命中）；
  - 18 个性能窗口（360 帧）：**`60.2–61.0 FPS`**（`total=16.38–16.61ms`、`render=0.00–6.03ms`、`wall=333–334ms`）。
- **稳定性与清理**：零崩溃，日志零 `panic`/`error`/`warn`/`segfault`；已彻底清除 override、测试 ROM/封面、基准脚本与临时开关，恢复 `user.toml` 与 `/opt/fluxui/bin/fluxui`。

### B. Ruffle Flash `ruffle-pocketais-0.8.6.zip` 原生实测
- **部署路径**：`/mnt/sdcard/Roms/applyCenter/`（`Ruffle Flash.app`、`.ruffle-flash/{ruffle,launcher.py,...}`，未动原 `Appstore.app`）与 `/mnt/sdcard/Roms/flash/`（`Bloxorz-翻滚方块.swf`、`Leaf-GPU-Probe.zip`）。
- **依赖结论**：`sdl2test-rocknix 0.8.6`（`ruffle_core v0.7.1@89a7049+leaf-frontend`，`EM_AARCH64`，`19,750,936` B），全部动态库（SDL2 / ALSA / DRM / GBM / EGL / GLESv2）在 FluxOS **原生解析成功**，**无需 `baseos-emmc-bridge` 或 Wayland**。
- **原生 KMSDRM + Mali-G52 GLES 3.2 实测结果**：
  - `Leaf-GPU-Probe.zip`（`640×480 @ 24 FPS`，SWF v8，`--diagnostic-seconds 5`）：`PROBE_RC=0`，4 窗口 **`24 / 24 / 25 / 24 FPS`**，稳态 `max_loop_ms=3.02–4.03ms`，`pressure=false`，正常退出落盘。
  - `Bloxorz-翻滚方块.swf`（`550×300 @ 36 FPS`，SWF v8，`--diagnostic-seconds 8`）：`BLOX_RC=0`，7 窗口 **`35 / 36 / 37 / 36 / 36 / 37 / 36 FPS`**，5/6 稳态窗口 `loops_over_16ms=0`，CPAL ALSA + `symphonia_bundle_mp3` 音频正常，`rk3562-joystick` 自动映射，`pressure=false`，正常退出落盘。
- **已落地的对接代码**：`FluxOS` PR [#188](https://github.com/dengzhan007/FluxOS/pull/188) 已更新 `overlay/usr/sbin/baseos-launch-flash`（默认 `/mnt/sdcard/Roms/applyCenter/.ruffle-flash/ruffle` + `--fullscreen --renderer opengl-es`，不注入 AISOS `SDL_GAMECONTROLLERCONFIG`）；`FluxUI` PR [#175](https://github.com/dengzhan007/FluxUI/pull/175) 已更新 `config/platforms.toml` `[flash]`（`extensions = ["swf", "zip"]`、`runner = "direct"`、`core = "/usr/sbin/baseos-launch-flash"`）。
- **遗留待查**：原生 KMSDRM 下 `leaf-shortcuts physical_menu_observer=false`，`HOME` 键 `evdev` 退出组合键待合入刷机后实机确认。

---

## 3. 原厂 AISOS 无法识别 FluxOS TF 卡根因（`FluxOS` PR #187）

详见 [`docs/03-aisos-tf-compatibility.md`](03-aisos-tf-compatibility.md)（PR #187，纯只读取证，eMMC `0 0 0 0`）：

1. **主因**：原厂 AISOS `/dev/mmcblk0p4/.config/system/configs/system.cfg` 硬编码 `system.gamesdevice=/dev/mmcblk1p1`。因 FluxOS `p1`（`BASEOS_BOOT`，128 MiB FAT32）存在，且 Linux/udev 忽略 Windows GPT 隐藏位（bits 62/63）、`99-automount.rules` 未排除 `BASEOS_BOOT`，`/usr/bin/automount`（L264–269）直接跳过 `find_games()`，误将 `p1` 挂至 `/storage/games-external` → `/storage/roms`。
2. **次因（路径层级 & `overlayfs` 陷阱）**：即使 `find_games()` 选中 `p4`（`BASEOS-AIS`），`system.merged.storage=0` 会把分区根目录直接 bind 到 `/storage/roms`（`Roms/GBA` 与期望 `gba` 不符）；若打开 `system.merged.storage=1`，脚本会误给 `vfat` 标记 `.ms_supported`，导致 `overlayfs upperdir` 在 FAT32 上失败。
3. **存档缺口**：机台已装 `00-baseos-roms.sh`（`baseos-emmc-roms-hook`）已用 `tmpfs` 小写+别名映射了 `Roms/*` 与 `BIOS/`，但**未映射 `Saves/` 与 `savestates/`**；原厂 RetroArch 默认扁平 `~/.config/retroarch/saves`（`sort_savefiles_enable="false"`），与 FluxOS 分平台 `/mnt/sdcard/Saves/<system>/` 结构不兼容。
4. **目录漂移**：`overlay/usr/sbin/expand-storage` 首启创建 `Games/`，而 `build-image.sh` 与 `00-baseos-roms.sh` 使用 `Roms/`。
5. **为何不改 `mkgpt.py` 重排分区**：`p4 → p1` 属破坏性重分区（强耦合 U-Boot `sysboot mmc 1:1`、`extlinux.conf` `root=/dev/mmcblk1p2`、`gptslot.c` `IDX_BOOT=0/1/2`、`gptgrow.c` 扩容尾分区及存量 TF 卡）。推荐**方案 A**：保留 4 分区 GPT，后续 PR 统一 `expand-storage` 为 `Roms/` 并在 `00-baseos-roms.sh` / `baseos-emmc-roms-hook` 中补齐 `Games/` 兼容与存档映射。

---

## 4. Phase 2 双仓代码审查与修复汇总

### A. `FluxUI` PR [#175](https://github.com/dengzhan007/FluxUI/pull/175)（CI `52774888279` — `WARN_COUNT=0`）
- **安全与健壮性修复**：
  - `flux-web/src/services.rs`：`libc::kill(pid, SIGTERM)` 前增加 `if pid > 0` 防护。
  - `flux-web/src/ops.rs`：`sanitize_zip_rel_path` 拒绝 Windows 盘符前缀；`extract_portmaster_zip` / `apply_ota_zip` 增加符号链接拒绝（`is_zip_symlink`）与真实解压字节上限（`take(remaining + 1)`，防伪造 header 的 Zip Bomb）；`download_file_to` 强制 `http(s)://` 并加 `--`；`read_log_tail` / `build_logs_zip` 限制 `.take(...)`。
  - `flux-web/src/collection.rs` / `fxp.rs` / `bios_pack.rs`：解压字节上限、`pack.json` 与 `fluxui-collection.json` 2 MiB 上限、开机动画帧 16 MiB 上限。
- **警告清零**：清理全部 **19 条** host 测试警告与 **31 条** `aarch64` 交叉编译警告，CI 全日志 `WARN_COUNT=0`。
- **硬件不变量核对**：`flux-led` 非阻塞 `UnixDatagram`、`evdev` 64-bit ioctl/`O_CLOEXEC`/`EVIOCGABS`、`dirty_frames = 2`、`canvas.rs` `mmap` 去重、`netplay.rs` `from_raw_fd`、`charge_anim.rs` 拒写 `mmcblk0` 均完好；`flux-web/src/lib.rs` 与 `flux-core/src/launcher.rs` 生产路径零 `.unwrap()`/`.expect()`/`panic!()`。
- **暂缓跟进项（PR #175 body）**：`Mp4PreviewPlayer::drop` 接入时先 `kill` 再 `join`；`ftp.rs` 并发线程上限与 `accept_pasv` 停机检查；`apply_ota_zip` `bin/fluxui.bak` 原子写；`services.rs` 改按校验 PID 停止 `smbd` 及默认密码提示；`canvas_mt.rs` `Drop` 守卫递减 `state.remaining`；Ruffle `HOME` 键退出组合。

### B. `FluxOS` PR [#188](https://github.com/dengzhan007/FluxOS/pull/188)（CI `52773613732` — 5/5 PASS）
- **eMMC 防护加固**：`tools/gptgrow.c`、`tools/gptslot.c`（`realpath()` + `mmcblk0[!0-9]*`）、`baseos-usb-storage`、`baseos-partdev`、`expand-storage`、`baseos-emmc-spl-install`（`--restore` 尺寸校验）、`baseos-emmc-bridge`（`awk` 精确挂载匹配）。
- **C 代码修复**：`gptgrow.c`（`total < 8`、`entries_lba` 边界、MBR `pwrite` 返回值、`rd32` 强转、`fd` 关闭）、`gptslot.c`（LBA 边界、`backup_hdr_lba >= 3`、加法防溢出）、`baseos-init.c`（仅 `expand-storage` 返回 0 时写 `storage-expanded` 标记、记录 `/data` remount 失败）、`baseos-boot-anim.c` 与 `fbsplash.c`（fb 几何/`map_len` 校验、OOM 保护、位移边界、`FT_PIXEL_MODE_GRAY`/负 `pitch` 防护、`FT_Done_FreeType` 泄漏修复）、`baseos-control-center-input.h`（`int64_t` 防溢出）、`baseos-hwtest.c`（`psnd_pcm_close` 空指针检查与写重试上限）。
- **Shell 脚本修复**：`baseos-wifi-load`（`mktemp -d` + trap + `nosuid,nodev,noexec`）、`etc/init.d/dev`（块设备 `--shadow-only` 挂载 + Dropbear host key 原子生成）、`usb-gadget-adb`（`sleep 2` 后及重绑前二次检查关机/UMS/no-adb）、`baseos-update`（64 位小写 hex `EV_SHA` 校验、1 MiB 对齐、数值 `attempts`）、`baseos-selftest`、`baseos-wifi-connect`、`baseos-startup-sound`、`baseos-ntp`、`baseos-launch-portmaster`（保留子目录）、`baseos-refresh`（数值校验）、`fetch-rk3562-firmware.sh` 与 `build-usr-lib.sh`（`set -e` 循环陷阱）。
- **确认项**：`overlay/usr/sbin/frontend-session` L309–311 仍保留异常退出调用 `/usr/sbin/baseos-led restore`。
- **暂缓跟进项（PR #188 body）**：`baseos-ledd.c:1116` socket `0666` 权限核验；`baseos-udevd.c:469` netlink `nl_pid == 0` 校验；`baseos-control-center.c` 退役 UI 截断与重复调用；`baseos-hwtest.c:156` 部分 `dlsym` 空检查；`baseos-init.c` 测试路径与 `EINTR` 重试；`baseos-led`/`baseos-fan`/`baseos-rk817-audio` 配置校验；`baseos-launch-toolchain:54` 路径映射；`expand-storage:62` `Games/` vs `Roms/`（归入 AISOS 方案 A）；`baseos-emmc-spl-install` 备份路径与 `baseos-emmc-bridge` `BIOS`/`Bios` 大小写；`baseos-update` 临时 manifest 路径；`build-tools.sh` `dropbear`/`boot.ttf` SHA-256 锁定。

---

## 5. 内置 eMMC 安全证明（`/sys/block/mmcblk0/stat`，第 5–8 列严格 `0 0 0 0`）

| 阶段 | `/sys/block/mmcblk0/stat` 原文输出 | 第 5–8 列写计数 |
| --- | --- | --- |
| Phase 1 初始 | `4382 475 73038 940 0 0 0 0 0 1404 940 0 0 0 0 0 0` | **`0 0 0 0`** |
| Task 1 清理后 | `4546 684 88064 1064 0 0 0 0 0 1614 1064 0 0 0 0 0 0` | **`0 0 0 0`** |
| Task 2 & `fluxui` 恢复后 | `4752 946 134664 1347 0 0 0 0 0 2194 1347 0 0 0 0 0 0` | **`0 0 0 0`** |
| AISOS `ro,noload` 只读取证后 | `4775 1045 136090 1360 0 0 0 0 0 2230 1360 0 0 0 0 0 0` | **`0 0 0 0`** |
| **Phase 3 最终只读健康检查** | `4775 1045 136090 1360 0 0 0 0 0 2230 1360 0 0 0 0 0 0` | **`0 0 0 0`** |

Phase 3 终检附加确认：
- `fluxui` 运行自 `/opt/fluxui/bin/fluxui`（`PID=15760`）；
- `/data/fluxui-override/` 为空；
- `/run/fluxui-bench-fps`、`/mnt/sdcard/Roms/GBA/__covtest_*`、`/mnt/sdcard/Roms/GBA/Imgs/__covtest_*`、`/tmp/cov_scroll.sh`、`/tmp/run_cov_bench.sh`、`/tmp/user.toml.covbak` 均不存在。
