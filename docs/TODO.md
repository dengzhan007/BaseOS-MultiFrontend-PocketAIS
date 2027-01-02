# Pocket AIS FluxOS & FluxUI 唯一待办清单 (`docs/TODO.md`)

> **硬性规定（Single Source of Truth）**：
> - **`dengzhan007/FluxOS/docs/TODO.md` 是 `FluxOS` 与 `FluxUI` 双仓唯一的待办清单**，所有待办的查看、新增、状态勾选与归档**只看且只改本文件**。
> - **禁止在 `dengzhan007/FluxUI/docs/BACKLOG.md` 或其它文档中另起/维护待办**（`FluxUI/docs/BACKLOG.md` 仅保留指向本文件的重定向声明，规则同 `docs/HANDOFF.md`）。
> - 所有更新待办的改动均需在 `dengzhan007/FluxOS` 仓库通过分支与 PR 合入 `main`。

- **校对基线**：2027-01-02 · RK3562 Linux `5.10.226` + `dengzhan007/FluxOS` Run #786（`5f8a7b34`，含 Run #783 内核/脚本 5/5 PASS + U-Boot Run #148 插线看门狗 `fast_skip:49168` 3/3 PASS）+ `dengzhan007/FluxUI` PR #235（`24c0f8b5`，512M 流式 OTA + Web `.aisupd` 上传 + 边缘贴边翻页/循环瞬跳光标）+ `dengzhan007/FluxOS-Extensions` PR #7（Batch 1–5 共 46 核心 + SaveDeck/GBAStation 同步扩展）
- **汇总报告与交接**：详见 [`docs/HANDOFF.md`](HANDOFF.md)（最新 Run #755 验收交接单与回执）、[`docs/HANDOFF_2026-12-31_RUN603.md`](HANDOFF_2026-12-31_RUN603.md)、[`docs/COMPLETION_REPORT_2026-12-31.md`](COMPLETION_REPORT_2026-12-31.md) 与 [`docs/FEATURE_GAP_ANALYSIS_2026-12-31.md`](FEATURE_GAP_ANALYSIS_2026-12-31.md)。
- **战略原则**：留在稳定成熟的 `5.10.226` 底座与 eMMC 只读桥接路线，不做全量 6.12 重写；保持 **`FluxOS` + `FluxUI` 双仓协同构建**（不做物理合单仓），按 ROI 推进底层打磨与体验补全。
- **明确不做（Out of Scope）**：蓝牙支持（原厂 DTB 取证确认 Pocket AIS 无板载蓝牙硬件，已全量移除）、**RK817 关机态（`DEV_OFF`）100ms 短按开机**（Run #755 真机实证 `SYS_CFG3 (0xF4)` bit 7 在 `DEV_OFF` 后由硬件复位回出厂不可改写 OTP 默认 `0x18` = `500ms`，仅 S3 待机支持短按唤醒）、在线刮削器（Scraper）、成就系统（全局 / 单游戏 / RetroAchievements）、Web 端浏览器游玩、物理合并单仓。

---

## 🟡 已做但未验收（已合入或 PR 待合入，待下一轮刷机联合复验）

- [ ] **按住 Back 键进 eMMC 双系统复核（人工，可选）**：软重启 10/10 自动化压测（含 #7 相位重调恢复）与物理断电冷开机均已通过（见 `docs/HANDOFF.md` 11.3–11.4），仅保留按住 Back 键主动进 eMMC 双系统抽测。

---

## ⬜ 未做（待修代码 / 待开发 / 待拍板）

> **当前状态**：原定 P0 / P1 主线功能与 Batch 1–5 扩展生态已全部开发合入并完成真机闭环，当前无阻塞主线项，仅余少量工程小打磨与中远期可选探索。

### P2 · 工程小项收口与可选底层增强
- [ ] **可选底层增强：`CONFIG_WATCHDOG_SYSFS` 与 SPL Falcon Mode**：如需在用户态读取 `/sys/class/watchdog/watchdog0/{identity,timeout}` 可在下次内核改动时顺带打开 `CONFIG_WATCHDOG_SYSFS=y`；SPL Falcon Mode 按需评估。

### P3 · 中远期探索 / 硬件受限项
- [ ] **冷启动下一阶段深挖（可选）**：Batch 1+2 已将冷启动从 `2.47s` 压至 **`1.82s`**（Pre-Linux `0.95s`、`FluxUI uptime_ui=2220ms`、`wp=3ms`）；若需进一步冲击 `1.5s`，剩余可挖空间在 `sdl_open`（`dlopen`）与 SPL Falcon Mode。
- [ ] **5.10 内核 + `mali_kbase` 跑 Vulkan 1.3（Mesa PanVK）**：参考 `pvaibhav/BaseOS` v1.7.1 `docs/13-vulkan.md`（`OursCodeur/mali-panvk` + `VK_KHR_display`），验证 Mali-G52 Bifrost (`g25p0`) 用户态 ICD 与原厂 GLES blob 共存，沿用 `/data/cache` 32 MiB shader cache 上限及启动剩余 `< 24 MiB` 自动清理策略。
- [ ] **（硬件/BL31 阻塞）RK3562 `2.16 / 2.21 GHz` 超频解锁**：`FluxUI` PR #210 已隐藏超频入口并保持 `2.016 GHz`（满频）上限（底层代码保留），待未来出现支持 `>2.016 GHz` 的 RK3562 BL31 固件或内核直写 CRU 时钟驱动后再开放。

---

## ✅ 已做且已实机验收（已完成归档）

### Run #783 / #786 + U-Boot #148（`5f8a7b34`）RK3562 `adb reboot` 红灯黑屏根治 + `dw_wdt` 5.6s 免按键自愈验收批次（2027-01-02，全项 PASS，eMMC `0 0 0 0`）
- [x] **插线 `adb reboot` DWC3/FunctionFS 关机死锁根治与 `dw_wdt` 5.6s 硬件复位实机验收 PASS**（`FluxOS` PR #286 `5e28c8b5`，T0–T4 5/5 PASS）：
  - 根因定位：`dwc3_of_simple_shutdown()` 在 `ewdbd` 仍持 `/dev/usb-ffs/adb/ep*` 时强拆 DWC3 触发死锁，且 `dw_wdt` 默认 30s 在 24 MHz 下实际超时 44.74s。
  - 修复落地：内核 `0013-pocket-ais-dwc3-no-shutdown-depopulate.patch` 跳过关机 `of_platform_depopulate()`、`power-quiesce.sh` 在 `reboot -f` 前先 `killall -KILL ewdbd` + `soft_connect` 断开、DTB `watchdog@ffa60000` 写入 `timeout-sec = <5>;`（24 MHz 实测 **5.599s** 精准触发 CRU 全局复位）。
  - 实机数据：OTA `B → A` 一次通过；**10/10 连续插线 `adb reboot` 全过**（断连 `1.76–2.20s` 均值 `1.94s`，重连 `9.83–12.06s` 均值 `10.63s`，0 次红灯黑屏，`fluxos-boot.log` 启动 `2.03–3.09s`）；eMMC `/sys/block/mmcblk0/stat` 全程严格 `0 0 0 0`。
- [x] **U-Boot 插线 `dw_wdt` 复位免按键自动越过关机充电实机验收 PASS**（`FluxOS` PR #287 `5f8a7b34`，U-Boot Run #148，T0–T2 3/3 PASS）：`0011-pocket-ais-fast-charge-skip.patch` 将 RK817 `on_src=0x10`（硬件/看门狗复位）纳入 `fast_skip`（保留 `0x40` 关机插线充电）；实机刷入 `/dev/mmcblk1`（`seek=64`，回读 SHA-256 `3d967de0...35eb` 100% 一致）后，插线 `printf '1' > /dev/watchdog0` **5.63s** 硬件复位、免按键 **8.29s** 自动重连进 FluxUI，cmdline 命中 `fast_skip:49168`（`0xC010`、`display:-19`），四检查点 eMMC 写计数严格 `0 0 0 0`。

### Run #755（`39224991`）Batch 1 + Batch 2 冷启动提速（`2.47s → 1.82s`）与 RK817 实证批次（2027-01-02，T0/T1/T2/T4/T5 PASS，eMMC `0 0 0 0`）
- [x] **Batch 1 + Batch 2 全链路冷启动优化实机验收 PASS（`-0.65s / -26.3%`）**（`FluxUI` PR #229 `1ff6507f` + `FluxOS` PR #278 `8bfce75c` + PR #279 `39224991` + PR #281 回执）：
  - `FluxUI` 跳过非静态壁纸模式下的默认静态壁纸解码（`wp=3ms`），`uptime_ui` `2520ms → 2220ms`（`-300ms`），`first_render` `14ms → 11ms`；
  - `usr-lib.sqfs` 改为 `-b 262144`（256 KiB LZ4-HC），`baseos-init` 移除 `mount_squashfs_loop()` 冗余 `LOOP_SET_STATUS64`；
  - U-Boot 关闭 `CONFIG_SYS_MALLOC_CLEAR_ON_INIT`、优化 8/4 字节对齐 `memmove` 并透传 `fluxos.sd_phase=45`，Pre-Linux 降至 **`0.95s`**（原 `1.28–1.31s`）；
  - 内核命中 `FluxOS: reused U-Boot SD tuned phase 45 (verified +/-15)`（SD 调优仅 `0.29ms`），`mmc_send_app_op_cond` 改为 4–5ms 轮询，SDIO Wi-Fi 延迟上电至 `3.72s`（`wlan0 UP,LOWER_UP`）；整机冷启 **`2.47s → 1.82s`**（热启最佳 `1.79s`），连续热重启稳定，eMMC 全程 `0 0 0 0`。
- [x] **RK817 `SYS_CFG3 (0xF4)` 关机复位实证与清理**：Run #755 实机证实 `DEV_OFF` 关机后 RK817 硬件将 `0xF4` 复位回出厂 OTP 默认 `0x18`（`500ms`），已清理开机无效的 `short_press_power` 写入并转入 Out of Scope。

### Run #739 / #745 + `FluxOS-Extensions` Batch 3–5 生态与 Web 管理台完结批次（2027-01-02，全项 PASS，eMMC `0 0 0 0`）
- [x] **Web 端多平台 `.zip` & TF 卡目录整合包导入**（`FluxUI` PR #224 + `FluxOS` PR #274 回执）：统一多平台 `.zip` 直传与目录包导入，自动识别多平台并支持批量勾选导入，Run #739 实机验收 PASS。
- [x] **按需安装工具类 `.fxp` 存档同步扩展体系（SaveDeck & GBAStation）**（`FluxUI` PR #226 + `FluxOS-Extensions` PR #4 + `FluxOS` PR #274 回执）：第三方存档同步适配器以 `.fxp` 按需安装运行，不膨胀 `FluxUI` 核心二进制，Run #739 实机验收 PASS。
- [x] **Web BIOS 缺失扫描、统一上传与批量安装核心 + URL 安装器 / GitHub 镜像前缀**（`FluxUI` PR #222/#223/#227/#228 + `FluxOS` PR #275/#277 回执）：支持内置 + 扩展核心 BIOS 扫描、vfat `BIOS`/`Bios` 大小写无关匹配、统一上传与删除、批量核心安装、URL 直装与持久化 GitHub 镜像前缀、`HEAD /favicon.ico` 返回 `200 OK`，Run #739 / #745 实机全过。
- [x] **`FluxOS-Extensions` Batch 3–5 全量核心扩展库与增量 `catalog.json` 发布**（`FluxOS-Extensions` PR #5/#6/#7）：主流与扩展经典核心扩充至 **46 个**（含增量 `catalog.json` 合并与 GitHub Release 自动发布）。
- [x] **默认视觉/LED 体验定型与冷启前期优化**（`FluxUI` PR #220/#221/#223 + `FluxOS` PR #271/#272）：默认 Silk Waves 动态壁纸、摇杆 LED 默认最亮（4 级）+ 硬件呼吸、清除全新刷机/U-Boot 残留 `baseos` 字符串、ROM 库冷启快照缓存与后台刷新、`libmali`/`libSDL2` 预热。

### Run #709（`d6b2223e`）全仓 `baseos` → `fluxos` 命名重构 + U-Boot `boot_fit` 真解验收批次（2027-01-01，T1–T5 5/5 PASS，eMMC `0 0 0 0`）
- [x] **Step 2 · 全仓 `baseos` → `fluxos` 命名重构（Pure OTA #2 零历史兼容软链）+ `bootm` 3 参数真解实机验收 PASS**（`FluxOS` PR #265–#269 `d6b2223e` + `FluxUI` PR #219 `b78ebe0a`）：
  - 根因修复 `lcdyk0517/rk-u-boot` `board_do_bootm()` 对单参 `bootm` 的劫持及 `fit_misc.c` 覆盖 `fdt-1` 问题（`bootm ${kernel_addr_r} - ${kernel_addr_r}` + 清 `GD_FLG_KDTB_READY`），实机确认真从 `p5 boot_fit` 启动新内核（`#1 SMP Fri Jan 1 18:43:26 UTC 2027`）。
  - **T1–T5 5/5 全过**：slot `B` `committed`、`BASEOS_` 残余 `0`；`/etc/baseos-release`、`/usr/share/baseos`、`/data/baseos`、`/run/baseos.conf`、`/run/baseos-led.sock`、`/usr/sbin/baseos-*`、`/usr/bin/baseos-*` 全部清零；`/sys/kernel/fluxos_panel`（`stock=59851 mHz`，`safe_min=55000`/`safe_max=60500`）、`fluxos-led`（`SOCK=/run/fluxos-led.sock`）、`/dev/watchdog0`（`245:0`）全部正常；`FluxUI` Mali-G52 GLES 3.2、刷新率菜单无 `"50"` 字样、FTP/SMB 正常；`/sys/block/mmcblk0/stat` 严格 `0 0 0 0`。

### Run #682（`2c2703da`）联合复验批次（2027-01-01，3/3 OTA PASS + `melondsds` PASS，eMMC `0 0 0 0`）
- [x] **R3 · OTA `baseos-update apply` 免覆写同校验 `uImage.lz4` 3/3 自动重启全过 + `led-3562` 红灯真解查明**（`FluxOS` PR #254 + PR #257 `2c2703da` + PR #259 回执）：升入 Run #682（`A → B` `13.1s`）、新槽 T1（`B → A` `9.7s`）与 T2（`A → B` `10.4s`）三次 OTA 切槽 **3/3 全一次自动重启通过**（对比 Run #669+#675 覆写 `uImage.lz4` 时 `2/5` PASS），`/mnt/sdcard/baseos-boot.log` 两次确认命中 `uImage.lz4 on /dev/mmcblk1p1 already matches ...; skipping boot partition write`；T0 实测查明 `battery_threshold` 上限 `100`（`101` 返回 `EINVAL`）并验证 3 行真解（`battery_threshold=0` 解锁后写 `red=1` / `green=0` 立即 `red=255 green=0`），已同步修入 `power-quiesce.sh`。全程及终检 `mmcblk0/stat` 严格 `0 0 0 0`。

### Run #691（`54b81ec5`）原位 5 分区裸 `boot_fit` + `dw_wdt` 实机验收批次（2027-01-02，6/6 PASS，eMMC `0 0 0 0`）
- [x] **原位 5 分区 GPT 迁移与裸 A/B `boot_fit` (`p5`) 零 FAT32 `p1` 写入 OTA 验收 PASS**（`FluxOS` PR #261 `54b81ec5` + U-Boot Run #118 + PR #263 回执）：旧 4 分区模式升入 Run #691（`B → A` `117.3s` / `10.2s`）后刷入带 `0014-pocket-ais-boot-fit.patch` 的 U-Boot（回读 SHA `40104580...f31a6` 一致），通过 `baseos-migrate-bootfit` 原位无损迁移为 `p1` 64 MiB 静态只读 FAT32 + `p5` 32 MiB×2 裸 `boot_fit`（`p2`/`p3`/`p4` 零偏移，`Roms` 26 / `Saves` 22 / `/data/audio.conf` 完好，`gptgrow` 返回 `p4 already fills disk` `RC=1`）。裸 `boot_fit` (`blk_dread`) 使 Linux 前冷启耗时由 **`2.17s` 降至 `1.28–1.31s`**（T3 整机进菜单 **`2.47s`**）。T2/T3 连续两次 5 分区双向 OTA（`A → B` `113.3s` / `10.1s`、`B → A` `58.9s` / `10.1s`）同步翻转 `p2`+`p5`，全程零 `mount_boot_rw`/`uImage.lz4` 写入，eMMC 写计数严格 **`0 0 0 0`**。
- [x] **RK3562 `dw_wdt` (`/dev/watchdog0`) 硬件看门狗与 `power-quiesce.sh` 3 行红灯真解核验 PASS**（`FluxOS` PR #260 + PR #261 + PR #263 回执）：`/dev/watchdog0`（`245:0`）与 `platform/ffa60000.watchdog`（`DRIVER=dw_wdt`、`snps,dw-wdt`、`status=okay`）就绪；`power-quiesce.sh` L112/259 写入 `battery_threshold=0` 解锁 `led-3562`、L122/264 仅在重启路径上膛 `/dev/watchdog0`（关机路径绝不触发）。（注：5.10 内核未编 `CONFIG_WATCHDOG_SYSFS`，无 sysfs 属性文件但不影响上膛。）
- [x] **`melondsds_libretro.so` 真实商业 `.nds` ROM（CRC16 `0xCF56`）实机出帧验收 PASS**（`FluxOS-Extensions` Run #18 `5db27cae` + `FluxOS` PR #259 回执）：使用卡上 `/mnt/sdcard/Roms/NDS/马力欧卡丁车DS.nds`（CRC16 `0xCF56`）配合 `/mnt/sdcard/Bios/`，60 帧与 240 帧均 `EXIT=0`、零 segfault，`frame 179` 稳定输出 `256x384` `20` 色 `REAL_OUTPUT`；至此 Batch 1/2 全部计划内 `.fxp` 扩展核心 100% 实机闭环。

### Run #669（`9f4a6905`）+ U-Boot #115 + FluxUI PR #216（`94c47743`）联测批次（2027-01-01，V1/V3 PASS，eMMC `0 0 0 0`）
- [x] **V1 · `FluxUI` PR #216 `O(1)` 128 字冷启预热 + `250ms` 字体顺序预读零卡顿验收 PASS**（`FluxUI` PR #216 `94c47743` + `FluxOS` PR #253 回执）：`boot_glyphs.txt` 收紧至 **`237 B / 79` 个 UTF-8 汉字**（`<= 128`）；干净冷启窗口（`uptime=5.88s–13.64s`）高频注入 `5× R1 + 6× Down + 1.8s + 5× L1`，`boot_timing` `uptime_start=1170ms` / `uptime_ui=2520ms` / `first_render=14ms`，全程 **`FluxUI stall: = 0`**，确保后续 ROM 库持续扩张时冷启严格 `O(1)` 不回退。
- [x] **V3 · U-Boot Run #115 `; reset` 刷入、`dw_wdt` 探查与 eMMC 零写入验收 PASS**（`FluxOS` PR #251 `9f4a6905` + PR #253 回执）：仅向 `/dev/mmcblk1`（`seek=64`）刷入 `rk3562-uboot-16m.bin` 回读 SHA-256 100% 一致；普通 `adb reboot`（含 `A → A`）3/3 全过（`13.0s` / `15.4s`）；探明内核已编译 `CONFIG_WATCHDOG=y` + `CONFIG_DW_WATCHDOG=y`（仅 DTB 未使能节点）；全程及终检 `mmcblk0/stat` 严格 `0 0 0 0`。

### Run #662（`594e783e`）+ FluxUI PR #215（`d4786962`）终验批次（2027-01-01，R1/R2 PASS，eMMC `0 0 0 0`）
- [x] **R1 · V1 冷启全平台标题预热 + `1.5s` 字体顺序预读零卡顿验收 PASS**（`FluxUI` PR #214 `4511bb9d` + PR #215 `d4786962` + `FluxOS` PR #250 回执）：`boot_glyphs.txt` 从 `45 B (15 字)` 扩至 `300 B (100 字)`；干净冷启高频 `5× R1 + 6× Down + 5× L1`（`uptime=6.92s–14.52s`）全程 **零 `FluxUI stall:`**、`first_render=14ms`、`DMC=798MHz`，`mmcblk1` 读耗时由 `17,602 ms` 降至 `10,442 ms`；用户拔线冷启实测确认「不卡了，很完美」。（后续 `O(1)` 128 字上限 + `250ms` 预读由 `FluxUI` PR #216 跟进。）
- [x] **R2 · RK817 内核侧 DAC `[0, 252]` 钳位开机与运行期严格零告警验收 PASS**（`FluxOS` PR #245 `59cc9130` + PR #248 `594e783e` + PR #250 回执）：连续 3 次开机及 `vol 45 → vol 38` 后 `dmesg | grep -c 'rk817_dac_vol_put'` 均严格为 **`0`**（彻底清零 Run #656 的 5 条告警），全程 eMMC `0 0 0 0`。

### Run #649（`515889ed`）+ Extensions Run #17（`5db27cae`）联合实机验收批次（2027-01-01，V2–V5 PASS，eMMC `0 0 0 0`）
- [x] **V2 · RK817 `<5ms` DAC 快路径与外放/耳机音频验收 PASS**（`FluxOS` PR #240 `593968bd` + `PR #244` 回执）：`/usr/sbin/baseos-rk817-audio -> fluxos-rk817-audio` 软链对齐，用户实机确认「音频很好」；顺带发现的 5 条 `rk817_dac_vol_put: Volume out of range [0, 252]` 告警已由 `FluxOS` PR #245 跟进清理。
- [x] **V3 · `mesen_libretro.so` 在 `flux-libretro` 下段错误修复验收 PASS**（`FluxUI` PR #212 `d8108f18`）：调整 `retro_init()` 初始化顺序并补齐 `SET_CONTROLLER_INFO (35)` 后，实机稳定出满 60 帧（`frame 59 size=256x240 non_black=26516`，`EXIT=0`）。
- [x] **V4 · `easyrpg_libretro.so` `.fxp` 三重段错误修复验收 PASS**（`FluxUI` PR #213 `72cceeca` + `FluxOS-Extensions` PR #3 `5db27cae` / Run #17）：`ld-linux-aarch64.so.1 --list` 零缺库，`flux-libretro` 实机出帧 `320x240` / `258` 色 `REAL_OUTPUT` `EXIT=0`，RetroArch `1.22.2` 与 `dmesg` 全程 `no-segfault`。
- [x] **V5 · OTA `baseos-update apply` 新系统 `B → A` 自动重启防绿灯黑屏验收 PASS**（`FluxOS` PR #242 `515889ed`）：新系统基线实测 `V5_APPLY_EXIT=0`、`ELAPSED=116.73s`、`RECONNECTED_AFTER=9.27s`，零绿灯黑屏，`trial: none (committed)`，全程 eMMC `0 0 0 0`。

### Run #640（`2775aa4c`）+ PR #237–#240 + FluxUI PR #209–#210 联合实机验收批次（2027-01-01，eMMC `0 0 0 0`）
- [x] **拔出/插入 3.5mm 耳机外放爆音与切换断音彻底修复（8/8 实机 PASS）**（`FluxOS` PR #237 + PR #240）：移除冗余 `'Playback Path'` 写入导致的硬件 DAC 瞬时拉升与 `210ms` 断音，改为 `<5ms` DAC 瞬时钳位快路径 + 静音 4 步软斜坡兜底 + `25ms` 轮询；实机 4 轮（8/8 次）插拔零爆音、零断音、零音量跳变。
- [x] **DMC `798 MHz` 锁频防菜单/开机抖动、「满频」更名与超频 UI 隐藏（Run #640 V1/V4 PASS）**（`FluxUI` PR #209/#210 + `FluxOS` PR #238）：`baseos-init` 早期 + `MenuAnim` 固定 `798 MHz`、`MenuDynamic` `≥528 MHz`、`boot-dvfs` 串行化，150s 总频切降至 `21` 次且零 `Request 780000000` 报错，空闲 35s 正常回落；最高性能档更名「满频」，掌机与 Web 端隐藏超频开关（`OVERCLOCK_UI_ENABLED = false`），实机上限 `2016000 kHz`、SoC `51.2°C`、eMMC `0 0 0 0`。（离电冷启首按缺字卡顿已由 `FluxUI` PR #211 跟进待复验。）
- [x] **核心扩展生态 Batch 2（4 个 TF 核心 `.fxp` 化）与 Web 平台默认核心 / `.fxp` `guide` 优先级验收 PASS（Run #640 V3）**（`FluxOS-Extensions` Batch 2 + `FluxUI` PR #209）：`/mnt/sdcard/Cores` 散落的 `mupen64plus_next`、`fbneo`、`ppsspp_libretro`、`yabasanshiro` 正式收编为 `.fxp`；`/api/cores` 返回 100% 一致，`.fxp` `guide` 优先级与 Web 平台默认核心切换均实机生效。

### Run #630 + Run #843 + 扩展中心 & 14 核心实机冒烟验收批次（2027-01-01，eMMC `0 0 0 0`）
- [x] **Run #630（`e56b913b` Slot A `committed`）+ Run #843（`7294ce79`）双层对齐与冷启零回退 PASS**：`/opt/fluxui/bin/fluxui` SHA-256（`2eae4d8c...`）一致、`/data/fluxui-override/` 为空；三次冷启稳态 `0.95s` Linux-to-menu / `2.15s` 总耗时（`FluxUI total = 1317–1322ms`、`DynamicBgShader = 3ms cache=hit`），零 `stall`/`panic`/`error`，全程 8+ 检查点 eMMC `0 0 0 0`。
- [x] **双通道音频独立音量记忆、空 `VOLUME_HP` 防静音与「关于 FluxOS」/动态壁纸衔接验收 PASS**（`FluxOS` PR #230/#232/#233 + `FluxUI` PR #202/#203）：`VOLUME_HP` 为空上限 `56%` 不再静音、SPK/HP 独立记忆与 `do_watch` `sleep 2` 正常；人工实机确认「关于 FluxOS」排版与动态壁纸衔接良好（同时发现的拔耳机爆音与刚开机首按轻卡顿已拆出独立修复 PR）。
- [x] **Web `:8080` 统一「扩展中心」与 `FluxOS-Extensions` PR #1（Run #11 `success`）4 个 `.fxp` 全链路部署验收 PASS**（`FluxUI` PR #204 + `FluxOS-Extensions` PR #1 `e9878ff9` 已合入）：`10/10` Web API `HTTP 200`、7 个 `<script>` 零语法错；4 个 `.fxp` 仅装 TF 卡、全部 `ELF64 AArch64` + 基础库 `NEEDED` 校验通过，卸载重装及 `easyrpg` overlay 平台自动注册/清理正常。
- [x] **14 核心自制/开源 ROM 实机冒烟验收完成（eMMC 9/10 PASS + `.fxp` `gpsp`/`arq_gba` PASS）**：`.fxp` `gpsp`（~1500 FPS）与 `arq_gba`（~435 FPS）100% 实机出帧通过；eMMC `mgba`、`dosbox_pure`、`fake08`、`scummvm`、`sameboy`、`swanstation`、`beetle_pce_fast`、`beetle_wswan`、`picodrive` 全部 PASS；`melondsds` FreeBIOS 正常待标准 Logo 开源 `.nds` 复测；`easyrpg` 与 `mesen`（`flux-libretro`）已登记为独立 P1 修复项。

### S3 深度休眠与本机 128 核心盘点（2027-01-01，实机 PASS，eMMC `0 0 0 0`）
- [x] **S3 深度休眠待机与离电功耗实测 PASS**（`FluxOS` `0866f111`，`mem_sleep = s2idle [deep]`）：拔电跨度 `4h 17m 50s` 两次进出 S3 `success=2 / fail=0`（唤醒源 `IRQ 69, rk817`），内核唤醒 `0.530s–0.776s`、VOP2→DSI 恢复 `~0.480s`、TF 卡 `198 MHz` SDR104 重调谐与 Wi-Fi `aic8800D80` `~2.4s–2.6s` 自动重连正常；离电耗电首次 `100% → 98%`、第二次 `98% → 98%`（零掉电），音频/输入/ADB 均健康，eMMC 写入严格 `0 0 0 0`。
- [x] **本机 128 个 Libretro 核心版本只读盘点完成**：核清 eMMC 64 位（119）、eMMC 32 位（3）与 TF 卡（6）全量核心；确认 `easyrpg`、`arq_gba` 双端缺失、`gpsp`/`desmume` 混装 32 位 ARM、`melondsds` eMMC 版历史不可用，据此将 `FluxOS-Extensions` 首批默认 CI 矩阵精简为 4 个 P0 核心（`easyrpg`、`gpsp`、`arq_gba`、`melondsds`），其余 4 个（`mgba`、`dosbox_pure`、`fake08`、`scummvm`）保留配方改为手动按需构建。

### FluxOS Run #618 + U-Boot Run #112 + FluxUI Run #832 联合实机验收批次（2026-12-31，T1–T6 自动化 PASS，eMMC `0 0 0 0`）
- [x] **物理断电冷开机复核（人工，2027-01-01）**：用户实机确认「开机没问题」，软重启 10/10 与断电冷开机均稳定进入 TF 卡 FluxOS。
- [x] **T1 · 双层刷入、去蓝牙彻底清理与零冷启回退**（`FluxOS` PR #228 `c3f61d9c` + `FluxUI` PR #200 `2ceafac6`）：OTA `B → A` `committed`、U-Boot Run #112 `rk3562-uboot-16m.bin` 仅写 TF 卡 `/dev/mmcblk1`（`seek=64`，回读 SHA-256 一致），`/opt/fluxui/bin/fluxui` 与 Run #832 一致且 `/data/fluxui-override/` 为空；`lsmod` 仅剩 `aic8800_fdrv`/`aic8800_bsp`，蓝牙服务/文件/配置已清空（含遗留空目录 `/data/bluetooth/`），Wi-Fi `ping` `0%` 丢包、`aicwf_dbg_level=1`。
- [x] **T2 · 软重启 10/10 自动化压测 PASS**：10 次 `adb shell reboot` 100% 进 TF 卡 FluxOS（含 #7 `sdr104,198,338` 相位重调后稳态恢复未误入 eMMC），`boot-frontend-exec = 0.93–1.00s`、`boot-first-frame = 2.46–2.52s`，全程 eMMC `0 0 0 0`。（5 次物理断电冷启 + Back 键进 eMMC 留待人工补充。）
- [x] **T3 · FluxUI 四项界面与交互自动化验证 PASS**：二进制含新「关于 FluxOS」/设置分组/云存档未配置/START 三段分组文案且零 `volume_bt`/`bluetooth`；实机 `evdev` 遍历全流程零 `stall:`/零 `panic`/零真实错误（视觉排版可选人工复核）。
- [x] **T4 · 去蓝牙版音频脚本与 `/api/prefs` 独立音量持久化 PASS（P1-A 自动化部分）**：`baseos-rk817-audio` 零蓝牙分支、`PATH=SPK`、`volume_bt` 移除、`volume_speaker`/`volume_headphone` 读写落盘 `user.toml` 正常（物理插拔 3.5mm 耳机留待人工确认）。
- [x] **T5 · Ruffle Flash（`.swf`）运行与退出热键全项 PASS（P1-C）**：`Bloxorz-翻滚方块.swf` 实机 `Mali-G52 GLES3.2` + `CPAL 44100Hz` 运行正常；短/长按 `HOME`（1.5s）不干扰，短按 `BACK`（0.4s）不误退，**`SELECT + START`（0.5s）**与**长按 `BACK`（1.6s）**均干净退出返回 FluxUI 且零残留进程。

### FluxOS Run #610 V2 实机复验批次（2026-12-31，eMMC 0 0 0 0 PASS）
- [x] **P0 · 修复 eMMC `mmcblk0p4` 只读探测漏传 `noload`**（`FluxOS` PR #225 / Run #610 V2）：改用 `sed` 解析 `blkid` `TYPE` 并强制 `ro,noload`，实机多轮复验 `/sys/block/mmcblk0/stat` 第 5–8 列严格保持 `0 0 0 0`；并经原厂 DTB 取证确认 Pocket AIS 无板载蓝牙硬件，蓝牙需求转入 Out of Scope 彻底移除。

### FluxOS Run #605 + FluxUI Run #828 实机验收批次（2026-12-31，T1–T5 PASS）
- [x] **T1 · OTA `B → A` 与模块化蓝牙零冷启动回退**（`FluxOS` PR #223 `2b8cab9b` / Run #605 slot `A` `committed`）：内核维持 `7.3M`，稳态冷启 `/run/boot-frontend-exec = 0.98s`、`/run/boot-first-frame = 2.54s`（优于 Run #589 基线 `1.00s` / `2.56s`），蓝牙内核模块全部首帧后异步加载。
- [x] **T2 · 全仓 `baseos-*` → `fluxos-*` 命名统一（`P1-E`）**（`FluxOS` PR #223 + `FluxUI` PR #199）：`/etc/fluxos-release` + `/etc/baseos-release` 软链、8 组 `/usr/sbin/fluxos-*` 实体与 `baseos-*` 兼容软链及 `fluxos-bt-load` 全部实机 PASS。
- [x] **T4 · 彻底移除 `Atelier Unslop` 内置主题（`P1-B`）**（`FluxUI` PR #198）：`strings /opt/fluxui/bin/fluxui | grep -ci unslop` 为 `0`，`/api/themes` 列表已清理完毕。

### 人工实机测试复核批次（2026-12-31）
- [x] **原厂 AISOS + AisRock 双系统 TF 卡共用脚本与遮罩自动 `.cfg` 真机复核（人工）**：通过设置安装游戏库兼容脚本后，eMMC 原厂双系统均正常识别 TF 卡游戏与 `/storage/overlays/flux-bezels-ra/` 自动生成的遮罩 `.cfg`。
- [x] **`.m3u` + `.chd` 多盘热换碟实盘测试（`P1-2`，人工）**：实机验证 `.m3u` + `.chd` 多盘加载与热换碟均正常。

### FluxOS Run #589 + FluxUI Run #820 合并实机验收批次（2026-12-31，4/4 PASS，eMMC `0 0 0 0`）
- [x] **T1 · OTA `A → B`、`aic8800_bsp` `LOGDEBUG` 全量清零与制品对齐**（`FluxOS` PR #218 `2d4b887d`，Run #589 slot `B` `committed`）：`/opt/fluxui/bin/fluxui` SHA-256 与 Run #820 完全一致（`104183f4...`）、`/data/fluxui-override/` 为空；`dmesg | grep -c 'AICWFDBG(LOGDEBUG)'` 从 `5` 降至 **`0`**（`aic8800_bsp` 与 `aic8800_fdrv` 均清零），`aicwf_dbg_level=1`，`wlan0` `192.168.10.110/24` `ping` 网关 `0%` 丢包。
- [x] **T2 · 开机 SMB 竞态修复与 `lan_ip` 动态刷新**（`FluxOS` PR #217 + `FluxUI` PR #196 `c5a532ca`）：二次冷启未调任何 `POST /api/system/services`，直查 `GET /api/system/services` 返回 `smb.running == true`、无 `error` 字段、`smb.url == "\\\\192.168.10.110\\FluxOS"`，`GET /api/status` 返回 `lan_ip == "192.168.10.110"`；`smbd` 监听 `445`（`nc_rc=0`），`/usr/sbin/baseos-emmc-bridge` 确认含 `LOCK_DIR=/run/emmc-bridge.lock`（第三次冷启同样自动就绪）。
- [x] **T3 · 音频后端异步化消除退出卡顿与软休眠唤醒**（`FluxUI` PR #197 `c5a532ca`，Run #820）：二次冷启 `total=1341ms` / `uptime_ui=2560ms` / `boot-first-frame=2.56s`，`fluxui-audio-ct`（`fluxui-audio-ctl`）线程在线；无 BGM 连续进出 `SFC`（`Snes9x 2010`）与 `FBNEO`（`sfiii3.zip`），运行态 PCM `RUNNING (owner_pid: 282)`、退出静置 4s 自动 `closed`，全量日志 **零 `FluxUI stall:`**（消除 Run #581 同路径 `220ms` 音频阻塞）、零 `panic`/`fatal`/`ALSA`/`SDL` 报错；`sleep_timeout_secs=15` 软休眠唤醒正常并还原为 `180`。
- [x] **T4 · 收尾清理与 eMMC 终检**：清理全部测试临时文件、确认 `user.toml` 未污染、`fluxui` 与 `smbd` 正常常驻，7 个检查点 `/sys/block/mmcblk0/stat` 第 5–8 列全程严格 `0 0 0 0`。

### FluxOS Run #581 + FluxUI Run #816 合并实机验收批次（2026-12-31，3/3 PASS，eMMC `0 0 0 0`）
- [x] **T1 · OTA `B → A`、制品对齐与 `aic8800_fdrv` 静音核验**（`FluxOS` PR #213 `c65e5c2`，Run #581 slot `A` `committed`）：`/opt/fluxui/bin/fluxui` SHA-256 与 Run #816 一致（`0db67f0f...`）、`/data/fluxui-override/` 为空；`aicwf_dbg_level=1`、`aic8800_fdrv` 零 `AICWFDBG(LOGDEBUG)`（`dmesg` 从 `135` 降至 `5` 条 `aic8800_bsp` BT 补丁日志）；`wlan0` `192.168.10.110/24` `ping` 网关 `0%` 丢包。
- [x] **T2 · 动态壁纸全转场无缝衔接与热键诊断日志清理**（`FluxUI` PR #195 + PR #194 `7f255a34`，Run #816）：二次冷启 `total=1350ms` / `uptime_ui=2510ms` / `0.96s Linux to menu`，`DynamicBgShader` 在首帧淡入期间 `3ms (cache=hit)` 就绪且全程仅加载 `1` 次；实测 `GBC` 正常退出、`FBNEO`（`sfiii3`）`HOME` 挂起回 UI 与有效截图（`88,408 B`）、`SFC` 正常退出及 `sleep_timeout_secs=15` 软休眠唤醒均 PASS（零 `panic`/`fatal`/`GL error`）；`FluxUI hotkeys:` 临时诊断行清零（`0`），`FluxUI ingame: hotkeys` 单行汇总正常（`3`）。
- [x] **T3 · 原系统遮罩自动 `.cfg` 脚本隔离与干跑验证**（`FluxOS` PR #214 `31fd16e1`，Run #581）：`sh -n` 通过，隔离 `install` → `status` → `uninstall` 全生命周期通过（`autostart.sh` 完整还原）；干跑验证 `integer/gba/gba.png`、`fit/gb/gb.png`、`ps1/ps1.png` 自动生成合法 `.cfg` + 软链，`fit/sfc/custom.cfg` 保持软链未覆盖，源目录零污染，eMMC 全程 `0 0 0 0`（真机双系统实测仍留待人工）。

### FluxOS Run #573 + FluxUI Run #812 合并验收与 T3 根因定位批次（2026-12-31，4/4 PASS，eMMC `0 0 0 0`）
- [x] **T1 · 崩溃现场留存（`pstore` / `panic` sysctl）与 `aic8800_fdrv` 调试参数核验**（`FluxOS` PR #208 `62f14677`，Run #573 slot `B` `committed`）：`/sys/fs/pstore` 自动挂载，`/etc/init.d/dev` 转存逻辑就位，`kernel.panic_on_oops=1`、`kernel.panic_on_rcu_stall=1`、`kernel.panic=5` 全部生效；查明 `/sys/module/aic8800_fdrv/parameters/aicwf_dbg_level` 默认 `1039`（`0x40f`）可运行时静音。
- [x] **T2 · AISOS `RGBox` TF 卡兼容挂钩隔离验证**（`FluxOS` PR #210 `2ea1e101`，Run #573）：`baseos-emmc-roms-hook` 语法与 `/storage/roms` `size=64M` + `/tmp/.roms_exist` 隔离全生命周期（`install` → `status` → `uninstall`）通过，eMMC 全程 `0 0 0 0`（真机双系统实测留待人工）。
- [x] **T3 · `P2-2` 方向键热键不触发根因定位与结案（非 FluxUI Bug）**（`FluxUI` PR #193 `8a02620a` + `FluxOS` PR #212 `1b6e1ea0`）：原始 `event4` 抓包证实内核 `rk3562-joystick`（16 ms GPIO 轮询）在 `0–8.6 ms` 内将软件向 `/dev/input/event4` 注入的 `BTN_DPAD_DOWN`/`LEFT`/`RIGHT` 重置回 `0`；持续维持 `BTN_DPAD_DOWN=1` 时 FluxUI `5/5` 稳定触发 `cmds=[Screenshot]` 并写出有效 PNG（`384×224`、`88,381 B`）。后续自动化测试改用 `/dev/uinput`，临时诊断日志已清理。
- [x] **T4 · `sleep_timeout_secs = 180` 静置入睡与 `FluxUI idle: timer reset` 诊断验证**（`FluxUI` PR #192 `9af449e6`，Run #812）：实测 `186 s` 准时进入 soft sleep（背光 `0`、ADB 在线），空闲窗口 `0` 次计时器重置，308–318s 延迟未复现。

### FluxOS Run #565 + FluxUI Run #808 合并实机验收与 AISOS 取证批次（2026-12-31，5/6 PASS，eMMC `0 0 0 0`）
- [x] **T1 · OTA `B → A`、`baseos-ledd.sock` `0660`、`build-tools.sh` SHA-256 与 `baseos-emmc-roms-hook` 异步隔离验证**（`FluxOS` PR #205 `28d760c5` + PR #206 `b2699504`，Run #565 slot `A` `committed`）：`baseos-led.sock` 实测 `srw-rw----`（`660`）；`baseos-emmc-roms-hook` 隔离目录 `install` → 幂等二次 `install` → `status` → `uninstall` 全生命周期通过，eMMC 全程 `0 0 0 0`。
- [x] **T2 · 开机动态壁纸即刻呈现 + 后台延迟初始化防卡顿**（`FluxUI` PR #191 `e780438d`，Run #808）：二次冷启 `boot-first-frame = 3.45s` / `boot_timing = 1289ms`，`DynamicBgShader`（`3ms`）与 `OverlayShader`（`1ms`）在淡入前即命中缓存并就绪，零启动卡顿与零报错。
- [x] **T4 & T5 · Web UI `GET /` 零 400/404 噪声、路径穿越 `403`、GLES2 `GL_UNPACK_ALIGNMENT=4` 与 `packaging/baseos/` 退役**（`FluxUI` PR #190 `b54c2b44`，Run #808）：`/favicon.ico` `200 OK`，`?optional=1` 静音探活 `200/204`，`../../etc` 严格 `403`；无头 Chromium `FAILED_4XX_5XX: 0`、`CONSOLE_ERRORS: 0`；制品包已移除 `launch.sh`。
- [x] **T6 · AISOS（`RGBox`）“找不到 TF 卡”只读取证**（`FluxOS` PR #209 `1f93bbbb`，eMMC `0 0 0 0`）：反汇编 `/usr/bin/RGBox` 确认 `is_sd_card_exist()` 检查 `/tmp/.roms_exist` 或 `df '/storage/roms' > 8 MB`，直接定位到旧脚本 `tmpfs size=4M` 触发门槛。

### FluxUI PR #189（Run #804）定向实机复验批次（2026-12-31，4/4 PASS，eMMC `0 0 0 0`）
- [x] **Hotkey Studio 掌机双视图 WebP 花屏/乱色块修复**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：替换为校验通过的 `crates/flux-web/src/assets/pocket_ais_dual.b64`（`9524` base64 字符 / `7142 B` / `680×506`），无头 Chromium 实测渲染清晰无 VP8 宏块噪点，`18/18` 热区正常，Console 零报错。
- [x] **`POST /api/prefs/hotkeys/capture` 工作线程非阻塞与并发互斥**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：`2000ms` 录入窗口内连续 3 次 `GET /api/status` 耗时 `39.2 / 30.6 / 28.3 ms`（均 `< 50ms`）；并发第 2 次 `capture` `3.2 ms` 内返回 `status:"busy"`；超时后 RAII 守卫正常释放。
- [x] **满电连接 USB 禁入 S3 深度休眠回归修复**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：`is_external_power_or_charging_in()` 与充电图标滞回解耦；实机 `usb/online=1`、`Full/100%`、`current_now` 低至 `-79000 / -24000 µA` 静置 `111.09s`（`sleep_timeout_secs=60`）仅走软休眠，ADB 零断连、`dmesg` 零 `PM: suspend entry (deep)`。
- [x] **`#usb-mode-card` 降级提示路径校正**（`FluxUI` PR #189 `a2a7cf02`，Run #804）：`GET /` 已更新为 `/usr/sbin/baseos-usb-role`（1 次），旧路径 `/usr/share/baseos/usb-mode.sh` 清零。

### Run #552 + FluxUI #802 合并端到端验收批次（2026-12-31，eMMC `0 0 0 0`）
- [x] **`P0-3` `power-quiesce.sh` 动态读取 FAT32 `BPB_BkBootSec`（`0x32`）**（`FluxOS` PR #199 `067afc72`，Run #552 slot `B` `committed`）：实机 TF 只读 `mmcblk1p1=6` / `mmcblk1p4=3`，隔离镜像 `real.img`（`BkBootSec=3`）、`bk6`、`bk3`/`bk9`（`sentinel_sec6=0x5a` 未误动）与 `bk0`（回退 `6`）全数 PASS。
- [x] **游戏内热键免重启热重载 + 概览页截图项 + Web USB-C 模式卡片**（`FluxUI` PR #187 `2be20600`）：`Snes9x 2010` 运行态 `PUT /api/prefs` 实测 `seq=9/10` 热重载且 PID `921` 未变；概览 14 行含 `游戏内截图`；Web `#usb-mode-card` 与 `/api/system/usb-mode`（`mode:"adb", supported:true`、非法 `POST` 返回 `400`）PASS。
- [x] **Web 热键工作室 & `POST /api/prefs/hotkeys/capture` 实机 `evdev` 录入**（`FluxUI` PR #188 `8ee718e8`，Run #802）：双视图 WebP 合图、`18/18` `data-btn` 热区、动态 `#hks-screen-hud` 悬停刷新、编辑器 `long_press`/`double_tap` 滑块、冲突一键互换/覆盖提示均浏览器 0 JS error 通过；`600ms` 自动超时返回 `status:"timeout"`；人工补测成功捕获 `SELECT + L2` 霍尔扳机组合键（`ok:true, suggested_kind:"modifier_combo"`）。（后续非阻塞并发与 WebP 修复已在 PR #189 / Run #804 闭环。）

### Run #546 自动化验收批次（2026-12-31，eMMC 全程 `0 0 0 0`）
- [x] **Run #546 整机 OTA (`B → A`) 与二次冷启 / 60 FPS 回归**（`FluxOS` `4d70575b` + `FluxUI` `c592afc5`）：slot `A` `committed`，eMMC 6 个检查点严格 `0 0 0 0`，二次冷启 `1261ms` / `3.00s`，着色器缓存全命中（`ui_shader=6ms`、`DynamicBgShader=13ms`、`OverlayShader=6ms`）；`waves` 199 稳态窗待机均 `59.89 FPS`、活跃均 `59.45 FPS`（零 `panic`/`error`/`stall:`）。
- [x] **高价值功能补全 P0（4/4 自动化通过）**（`FluxUI` PR #182 + `FluxOS` PR #194）：`P0-1` 低电保护逻辑就位；`P0-2` `sleep_to_poweroff_mins` 持久化与 `/sys/class/rtc/rtc0/wakealarm` 读写清零 PASS；`P0-3` FAT32 Dirty Bit 清理脚本与 `mmcblk1p1` `0x00` 核验 PASS；`P0-4` 15s RK817 `current_now` 采样零抖动 PASS。
- [x] **高价值功能补全 P1（7/7 自动化通过）**（`FluxUI` PR #183–#185 + `FluxOS` PR #195）：`P1-1` `R2` 游戏快切器秒续 `FCEUmm` PASS；`P1-2` 多盘换碟接口源码接线验证 PASS（无实盘 `.m3u`）；`P1-3` 双次快存生成 `.state0.undo`/`.state0.png.undo` 与 `auto_increment_save_slot=false` PASS；`P1-4` `stick_deadzone_pct=8` 读写与校准 UI PASS；`P1-5` RK817 音频节点与分输出音量字段 PASS；`P1-6` `baseos-usb-role` 只读与 `/api/system/usb-mode` `200`/`400` PASS；`P1-7` `START` 快捷菜单排序/筛选交互 PASS。
- [x] **高价值功能补全 P2（`P2-3` / `P2-5` 自动化通过）**（`FluxOS` PR #194 + `FluxUI` PR #186）：`P2-3` Web `:8080` `.zip` 导出（`include_states=0/1` `testzip()=None`）、路径穿越 `400` 拦截与恢复 `200` 热重载 PASS；`P2-5` `/etc/init.d/dev` TF FAT `authorized_keys` 导入 Dropbear（`0600`）与 `baseos-launch-portmaster` 音量/手柄对齐 PASS。
- [x] **PR #180 / PR #179 / PR #173 / PR #172 自动化核验**：Web `:8080` 回退原配色无暖色残留、**24/24 GET API `200 OK`**；`fluxui-sysinfo` 线程与 `(59.7/60.1 Hz)` 文案就位、零 `FluxUI stall:`；ES-DE `/api/esde/{preview,import}` 参数校验 `400`；`/api/fxp/installed` & `/api/cores` `200 OK`。
- [x] **核对独立 `fluxui-cover` 线程命名**（Run #534 观察 1 结案）：已确认 `crates/flux-app/src/ui/state.rs:4596` 按需懒启动 `fluxui-cover`（仅在需要解码封面图像时创建）。

### Run #534 自动化验收批次（2026-12-31，5/5 PASS，eMMC `0 0 0 0`）
- [x] **Run #534 整机 OTA (`A → B`) 与 60 FPS 全场景回归**（`FluxOS` PR #190/#191 `5abdeeaa` + `FluxUI` PR #178 `b4d6f447`）：slot `B` `committed`，eMMC 8 个检查点严格 `0 0 0 0`，二次冷启 `1245ms` / `3.28s`，`dynamic_bg_composite_v1.bin` 缓存命中 `26ms`，`waves` 9 阶段稳定 `59.72–59.89 FPS`（`0` 重帧）。
- [x] **异步封面防闪现与邻项预取**（`FluxUI` PR #171 `83f29937`）：冷态 40× `DOWN` 跨 36 张未缓存 PNG `57.8–62.6 FPS`、暖态 `60.2–61.0 FPS`，零卡壳闪现。
- [x] **内置 Atelier Unslop 掌机主题 `id="unslop"`**（`FluxUI` PR #174 `e3e4d6bf`）：Run #534 验证 `first_render=10ms`、`60.4–61.1 FPS`、0 报错。
- [x] **掌机设置菜单 6 分类 IA 重构、`L1/R1` 切换、三级摇杆灯效、`风扇模式` & `时光回溯`、`START` 快捷弹窗**（`FluxUI` PR #176 `a983698c` + PR #178 `b4d6f447`）：`BACK -> sys_menu` `40.54ms`，交互 `60.2–61.1 FPS`。
- [x] **Phase 2 代码审查、安全加固、0 Rust 警告、eMMC 防护加固与 Ruffle `0.8.6` 原生 KMSDRM 整合**（`FluxUI` PR #175 `058eee50` + `FluxOS` PR #188 `e1f2b33f`）：`baseos-launch-flash --dry-run` `MODE=tf-native`，`Bloxorz` 原生 KMSDRM + ALSA 与 `SELECT+DPAD` / `HOME+Vol` 防误触 PASS。
- [x] **`FluxOS` 解耦旧 `packaging/baseos/` 外壳**（`FluxOS` PR #186 `0a7a50ee`）与 **原厂 AISOS TF 兼容只读根因文档**（`FluxOS` PR #187 `4c2c132d`）及 **2026-12-31 汇总报告归档**（`FluxOS` PR #189 `11e52fb7`）。
- [x] *（已回退记录）* `FluxUI` PR #177（Web `:8080` warm Unslop 改版）因实机配色偏暖，已于 `FluxUI` PR #180（`72e6f988`）完整回退。

### Run #518 & 夜间真机实测已完成（2026-12-30）
- [x] **Run #518 全场景 60 FPS 基线收官（`FluxUI` PR #170 `d2914e4e` + `FluxOS` PR #184 `45220ae3`）**：slot `A` `committed`，eMMC `0 0 0 0`，二次冷启 `1239ms` / `3.25s`；光盘平台 `ps1 59.89` / `ss 59.90` / `dc 59.90 FPS`、Phase B `59.88 FPS`（重帧 `24 → 0`）、手工快滚 ALL `59.87` / active `59.79 FPS`，视觉与防误触抽检 PASS。
- [x] **Run #514 全按键防误触与 60 FPS 管线重构**（`FluxUI` PR #169 `16edc777` + `FluxOS` PR #182 `eb013dd5`）：`SELECT` 20/20、`HOME` 12/12、`POWER + VOLDN` PASS；冷启 `1242ms` / `3.29s`。
- [x] **Run #510 4 核并行光栅化与零克隆浏览**（`FluxUI` PR #168 `72b36fc0` + `FluxOS` PR #180 `429b0b6c`）：二次冷启 `1269ms`，eMMC `0 0 0 0`。
- [x] **Run #497 / #502 动态背景 GPU 暗化、过渡帧一致、`/run/fluxui-bench-fps` 与 `.seeded-community-v5`**（`FluxUI` PR #165/#166 + `FluxOS` PR #173/#175/#176）。
- [x] **Run #484 / #491 双套遮罩与交互修复**（`FluxUI` PR #161–#164 + `FluxOS` PR #172）：双目录自动匹配（`Bezels/integer/` + `Bezels/fit/`）与精选 `1024×768` 社区遮罩。
- [x] **Run #454 历史已实机通过项补归档（源自 PR #185）**：`PARTLABEL=` 去硬编码与 UMS（PR #153）、`160ms` crossfade 与 SD 卡 150ms 关机放电（PR #150，`2.06/2.03/2.01s`）、局内存档 CRC32 哈希保护（`FluxUI` PR #135）、`baseos_panel` 单次 VPLL 锁频（PR #135/#137，`safe_min_mhz=55000`）、`rk817` `dsoc`/`rsoc` 冷启核验、短休眠唤醒恢复（`IRQ 69 rk817`）、呼吸灯节奏/7 色强调色/`ports` 冰白彩虹灯及三端 `HOME + Vol+/-`。

### 历史已完成（2026-12-28 ～ 2026-12-29 & FluxUI M1–M18）
- [x] **全要素主题一期～三期（动效/弹窗、图标/音效/九宫格、60 FPS `highp` 动态背景）、USB 手动软休眠 `bri 4` 慢呼吸与诊断页移除**（`FluxUI` PR #159/#160 + `FluxOS` PR #162，Run #465 & Run #469 真机验收 PASS）。
- [x] **呼吸灯节奏、切平台波谷换色、默认 `2500ms` 开机呼吸灯、7 色校色与 `HOME + 音量键` 调亮度**（`FluxOS` PR #147–#149 + `FluxUI` PR #140–#148）。
- [x] **SD 卡关机掉电放电修复**（`FluxOS` PR #150 `c21b41fa`）。
- [x] **冷启动优化专项（Wave 1–4 实机收官）**（`FluxOS` PR #141/#144/#145 + `FluxUI` PR #136–#138）：`FluxUI total` `2016ms → 1334–1338ms`（Run #518 进一步优化至 `1239ms`）。
- [x] **局内存档哈希保护**（`FluxUI` PR #135）与 **电源灯 `led-3562` 绑定 `battery`**（`FluxOS` PR #133）。
- [x] **冷启动 Bootlogo 交接与平滑淡入**、**`baseos_panel` 实时刷新率基础框架**、**独占 USB 大容量存储模式**、**霍尔线性扳机探测与 UI 闭环**、**单一系统架构与品牌统一**。
- [x] **FluxUI M1–M18 全量里程碑**：GLES2 KMSDRM 异步双缓冲、`evdev` 全按键、直启 `flux-libretro`、`.zip` 解压、Core Mod/`.fxp`、Wayland 沙箱、PortMaster GUI、首批 6 个兼容核心、`SmartInteger`/`LcdGrid`/`Scanline`/FourPass/动态反射边框、CPU OPP/`devfreq`/PWM 风扇/护眼蓝光/色彩校正、Fast-Resume/搜索/改键连发/攻略阅读器/倒带快进/LAN Netplay/WebDAV/LinkSave/BGM/充电与 BIOS 动画、`:8080` Web 管理台/SMB/FTP/SSH/Web OTA/天马 G 导入/Lua 5.4 Mod 沙箱。
