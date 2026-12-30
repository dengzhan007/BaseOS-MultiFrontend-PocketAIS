# 03. 原厂 AISOS 无法识别 FluxOS TF 卡根因与兼容方案

> **排查基线**：2026-12-30 · Pocket AIS (`RK3562`) · `FluxOS` Run #518（slot `A`, `45220ae3`） · 内置 eMMC 只读取证（`/sys/block/mmcblk0/stat` 写计数第 5–8 列全程严格 `0 0 0 0`，未修改 eMMC 任何数据）。

## 1. 结论摘要

**FluxOS 的 4 分区纯 GPT 分区表本身可被原厂 AISOS 内核正常枚举，无需改动 MBR 形式；原厂 AISOS 无法识别游戏与存档由 4 层叠加原因造成，其中主因是原厂配置硬编码了 `system.gamesdevice=/dev/mmcblk1p1`：**

1. **【主因】原厂 AISOS 硬编码挂载 `mmcblk1p1`（跳过了自动寻卡 `find_games()`）**
   - `/dev/mmcblk0p4/.config/system/configs/system.cfg` 实测值：
     ```ini
     system.automount=1
     system.gamesdevice=/dev/mmcblk1p1
     system.merged.device=external
     system.merged.storage=0
     ```
   - `/run/emmc-sys/usr/bin/automount`（L264–269）逻辑：
     ```sh
     if [ -e "${GAMES_DEVICE}" ]; then
       mount_games ${GAMES_DEVICE}
     else
       find_games
     fi
     ```
   - 在 FluxOS 布局下，`/dev/mmcblk1p1` **存在**，它是 **128 MiB FAT32 `BASEOS_BOOT`**（`PARTNAME=boot`，含 `uImage.lz4`、`rk3562-ais.dtb`、`extlinux.conf`、`logo.bmp`）。
   - Linux / udev 不遵循 Windows GPT 属性位 62/63（`HIDDEN_ATTRIBUTES = 0xC000000000000000`）；且 `99-automount.rules` 仅排除 `ID_FS_LABEL=="EFI|BOOT|Recovery|RECOVERY|SETTINGS|boot|root0|share0"`，未排除 `BASEOS_BOOT`（即便排除，`automount` 仍会按 `system.gamesdevice=/dev/mmcblk1p1` 直接挂载 `p1`）。
   - 因此原厂 AISOS 把 **128 MiB 启动分区 `p1`** 挂到了 `/storage/games-external`，并 bind 到了 `/storage/roms`。

2. **【次因】即使绕过 `p1`，目录层级与 AISOS 预期也不一致**
   - 若 `find_games()` 运行，它会扫描 `mmcblk[0-9] sd[a-z] nvme[0-9]`、按 `sort -r` 倒序排列（`mmcblk1p4` 排在前面）、跳过 `SIZE <= 8388608` 与带 `boot0` 的 eMMC，因此理论上可以选中 `13.5 GiB` 的 `p4`（`BASEOS-AIS`）。
   - 但 `system.merged.storage=0` 时，`mount_games()` 会直接 `mount --bind /storage/games-external /storage/roms`；而 FluxOS 把游戏放在 `/mnt/sdcard/Roms/<SYSTEM>`（如 `Roms/GBA`、`Roms/FC`、`Roms/SFC`、`Roms/MD`、`Roms/PS1`），原厂 `system-dirs.conf` 期望 `/storage/roms/{gba,nes,snes,megadrive,psx,bios,savestates,...}` 直接位于根目录。
   - 另注：若用户手动打开 `system.merged.storage=1`，`/usr/bin/automount` 会错误地为 `vfat` 写入 `/storage/.ms_supported` 并尝试以 `vfat` 作为 `overlayfs` 的 `upperdir`（Linux 内核拒绝 `vfat` 作为 `overlayfs` 上层目录）。

3. **【次因】现有 `00-baseos-roms.sh` 共用脚本缺少存档（`Saves` / `savestates`）共享**
   - 实机检测 `baseos-emmc-roms-hook status` 为 `installed`，`mmcblk0p4/.config/autostart/00-baseos-roms.sh`（及兼容的 `.config/autostart.sh`）已能通过 `tmpfs` 小写 + 别名视图将 `LABEL=BASEOS-AIS` 下的 `Roms/` 与 `BIOS/` 挂入 `/storage/roms`。
   - 但原厂 RetroArch 配置（`mmcblk0p4/.config/retroarch/retroarch.cfg`）实测为：
     ```ini
     savefile_directory = "~/.config/retroarch/saves"
     savestate_directory = "~/.config/retroarch/states"
     sort_savefiles_by_content_enable = "false"
     sort_savefiles_enable = "false"
     sort_savestates_by_content_enable = "false"
     sort_savestates_enable = "false"
     ```
   - 实机 `tools/emmc-rocknix-autostart.sh` 与 `overlay/usr/sbin/baseos-emmc-roms-hook` 均**未绑定或映射 `Saves/` 与 `savestates/`**；且 FluxOS 将存档按平台子目录存放于 `/mnt/sdcard/Saves/<system>/`（如 `fc`/`sfc`/`md`/`ps1`/`gba`/`dc`/`ss`），与原厂扁平目录 `~/.config/retroarch/saves/` 不兼容，不能简单 `mount --bind`。

4. **【顺带发现】首启扩容脚本 `expand-storage` 与 `build-image.sh` 目录命名漂移**
   - `build-image.sh` 初始创建 `Roms/ Roms/PORTS/ BIOS/ Saves/ Frontends/ Themes/`；
   - `overlay/usr/sbin/expand-storage` 首启重新格式化 `p4`（若存在 `mkfs.exfat` 则用 exFAT，否则 FAT32）后创建的是 `Frontends/ Games/ Games/Ports/ Saves/ Bios/ Cheats/ Overlays/ Shaders/`，与 `emmc-rocknix-autostart.sh` / `baseos-emmc-roms-hook` 仅探测 `Roms`/`roms` 不一致（实机当前 `p4` 为 `vfat` + `Roms/`）。

---

## 2. 为什么不能直接在 `tools/mkgpt.py` 把 `p4` 挪到 `p1`？

当前 FluxOS 布局（`/dev/mmcblk1`，512 B 扇区，`DISK_GUID = 9f356200-a150-4b05-8a00-000000000000`）：

| 分区 | `PARTNAME` | 大小 / 文件系统 | `LABEL` | GPT 属性 |
| --- | --- | --- | --- | --- |
| `p1` | `boot` | 128 MiB FAT32 | `BASEOS_BOOT` | `0xC000000000000004`（hidden + no-automount + legacy_boot） |
| `p2` | `rootfs` | 256 MiB ext4 ro（A/B 滑窗） | `rootfs` | `0xC000000000000000` |
| — | *(slot B)* | 256 MiB 未分配 | — | — |
| `p3` | `userdata` | 256 MiB ext4 rw | `userdata` | `0xC000000000000000` |
| `p4` | `BASEOS-AIS` | 剩余全部（实机 13.5 GiB）FAT32 | `BASEOS-AIS` | `0x0` |

将 `BASEOS-AIS` 改为 `p1` 属于**破坏性重分区（breaking repartition）**，会同时打破以下硬编码契约：
- `uboot/patches/0001-pocket-ais-back-key-emmc-dualboot.patch`：`sysboot mmc 1:1 any ${scriptaddr} /extlinux/extlinux.conf`
- `boot/extlinux/extlinux.conf`：`APPEND root=/dev/mmcblk1p2 ...`
- `tools/gptslot.c`：`IDX_BOOT = 0`、`IDX_ROOTFS = 1`、`IDX_AFTER = 2`（严格校验 `boot` → `rootfs` → 双槽 → `userdata` 连续几何）
- `tools/gptgrow.c`：固定扩容**最后一个**非空 GPT 分区（`last`）
- 存量已刷写 TF 卡无法无损就地迁移，且 `.github/workflows/build-pocket-ais.yml` 与 `baseos-update` 均依赖该 A/B 几何。

同时，仅给 `p4` 改卷标为 `AISROMS`（`automount` L14 `blkid | grep "AISROMS"` 会优先选中它）虽然能绕过 `system.gamesdevice=/dev/mmcblk1p1`，但：
- 仍无法解决 `Roms/GBA` vs 根目录 `gba` 的层级差异，也无法解决 `Saves/<system>/` vs 扁平 `~/.config/retroarch/saves/` 的存档目录差异；
- 会破坏 `FluxOS` 自身、`tools/test-offline-runtime.sh`、`baseos-emmc-roms-hook` 及存量 TF 卡对 `LABEL=BASEOS-AIS` 的严格匹配契约；
- 若用户误把 `system.merged.storage=1` 打开，`vfat` 仍会踩 `overlayfs upperdir` 失败陷阱。

---

## 3. 可选修复方案对比

| 方案 | 做法 | 游戏共用 | 存档共用 | 破坏性 / 风险 | 建议 |
| --- | --- | --- | --- | --- | --- |
| **方案 A：保持 4 分区 GPT，完善 `00-baseos-roms.sh` / `baseos-emmc-roms-hook`（推荐短期）** | 1) 保留 `mkgpt.py` 与 `LABEL=BASEOS-AIS`；<br>2) 在 `00-baseos-roms.sh` 中同时兼容 `Roms/` 与 `Games/`；<br>3) 在按需确认安装时，针对 AISOS RetroArch（可通过 `autostart` 阶段按 `savefile_directory` / 独立 `retroarch` 配置覆盖或 `sort_savefiles_enable="true"` + 绑定 `Saves/`，或将 `Saves/<sys>` 按平台符号链接/同步）补齐**存档与即时存档共用**；<br>4) 统一 `expand-storage` 与 `build-image.sh` 的目录名（`Roms/`） | ✅ 完整（含别名映射，不污染 TF 卡） | ✅ 可在确认后对齐 `Saves/<sys>` 与 `savestates/` | **零破坏**，不改分区表、不动存量卡、eMMC 仍默认零写入（仅用户确认后写可写 `STORAGE`） | **推荐优先落地** |
| **方案 B：用户确认后清理原厂 `system.cfg` 中 `system.gamesdevice`** | 在方案 A 基础上，可选提供将 `system.gamesdevice=/dev/mmcblk1p1` 置空（允许 `find_games()`）且确保 `system.merged.storage=0` | ⚠️ 仅解决不误挂 `p1`，仍需方案 A 的 `tmpfs` 层级映射 | ❌ 单独使用无法解决 | 低，但多写一次原厂 `system.cfg` 且无独立收益 | 不单独推荐 |
| **方案 C：长期重分区（`p1 = BASEOS-AIS / AISROMS`）** | 配合 `docs/TODO.md` P3「切换 `boot_fit` 独立分区」一起重新规划分区号，修改 U-Boot、`extlinux.conf`、`gptslot.c`、`gptgrow.c`、`mkgpt.py` | ⚠️ 仍需处理 `Roms/` vs 根目录层级及 `vfat` + `overlayfs` | ❌ 仍需单独处理存档目录结构 | **高（破坏性）**，需要用户重刷 TF 卡 | 暂不执行，仅作 P3 评估参考 |

---

## 4. 关键取证记录（只读）

- **TF 卡 `/dev/mmcblk1`**（15.19 GB，GPT + protective MBR，`NUM_ENTRIES=8`，usable `32768..30375932`）：
  - `p1` `32768..294911`（128 MiB）：`PARTNAME=boot`，`LABEL="BASEOS_BOOT"`，`vfat`（`FA10-A0D9`）
  - `p2` `294912..819199`（256 MiB）：`PARTNAME=rootfs`，`LABEL="rootfs"`，`ext4`
  - `p3` `1343488..1867775`（256 MiB）：`PARTNAME=userdata`，`LABEL="userdata"`，`ext4`
  - `p4` `1867776..30375932`（13.5 GiB）：`PARTNAME=BASEOS-AIS`，`LABEL="BASEOS-AIS"`，`vfat`（`6B22-8131`）
- **原厂 eMMC `/dev/mmcblk0`**（3.87 GB）：`p1` 4M、`p2` 4M、`p3` 2G `AISROCK` (`vfat`)、`p4` 1.3G `STORAGE` (`ext4`)、`p5` 442M `RNROMS` (`ext4`)。
- **`/run/emmc-sys/usr/lib/udev/rules.d/99-automount.rules`**：匹配 `KERNEL=="mmc*"`, `DEVTYPE=="partition|disk"`, `ID_FS_USAGE=="filesystem"`，排除 `EFI|BOOT|Recovery|RECOVERY|SETTINGS|boot|root0|share0`，触发 `systemctl restart rocknix-automount.service`。
- **`/run/emmc-sys/usr/bin/automount`**：
  - L10–18：读取 `system.automount` / `system.gamesdevice`；若 `blkid | grep "AISROMS"` 命中则覆盖 `GAMES_DEVICE`。
  - L20–27：挂载 `LABEL="rnroms"` 至 `/media/RNROMS`。
  - L260–269：若 `[ -e "${GAMES_DEVICE}" ]` 直接 `mount_games ${GAMES_DEVICE}`，否则才 `find_games`。
- **`/run/emmc-sys/usr/bin/autostart`**：先启动 `rocknix-automount`，再执行 `/storage/.config/autostart/*`，随后拉起 `${UI_SERVICE}`。
- **TF 卡现有 `/mnt/sdcard/Saves`**：按小写平台名分目录（`dc`, `dc-flycast2021`, `fbneo`, `fc`, `gb`, `gba`, `gbc`, `gg`, `mame`, `md`, `n64`, `nds`, `neogeo`, `ngp`, `pce`, `pcecd`, `ps1`, `psp`, `retroarch`, `segacd`, `sfc`, `ss`）。
- **安全证明**：全程 `/sys/block/mmcblk0/stat` 第 5–8 列严格保持 `0 0 0 0`（末次读后快照：`4775 1045 136090 1360 0 0 0 0 0 2230 1360 0 0 0 0 0 0`）。

## 5. 后续 PR 建议（方案 A 拆解）

1. 统一 `overlay/usr/sbin/expand-storage` 与 `build-image.sh` 的默认目录集合为 `Roms/`、`Roms/PORTS/`、`BIOS/`、`Saves/` 等（并在 `emmc-rocknix-autostart.sh` / `baseos-emmc-roms-hook` 兼容 `Games/` 旧目录）。
2. 为 `tools/emmc-rocknix-autostart.sh` 与 `overlay/usr/sbin/baseos-emmc-roms-hook` 增加**可选且可干净卸载**的存档共享逻辑（优先验证原厂 AISOS RetroArch 开启 `sort_savefiles_enable` / `sort_savestates_enable` + 别名目录映射时的读写一致性，以及不覆盖用户已有存档的备份/恢复策略）。
3. 本次不修改 `tools/mkgpt.py`、`build-image.sh`、`tools/gptslot.c`、`tools/gptgrow.c` 或任何 eMMC 写路径。
