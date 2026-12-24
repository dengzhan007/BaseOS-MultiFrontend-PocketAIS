# HANDOFF · 单系统一体打包架构（PR: `feat/unified-fluxui-os`）

- **Active Owner**: `Antigravity`（等待 CI 绿灯后验证一体镜像构建体积、`/opt/fluxui` 直启与 `/data/fluxui-override/fluxui` 热更新覆盖，然后交回 `Gemini-Web`）
- **Branch**: `feat/unified-fluxui-os`（基于 `v1.0-multifrontend-baseline` / `f52b7c1e`）
- **Safety Boundary**: **严禁向内置 eMMC `/dev/mmcblk0` 执行任何写操作；禁止直推 `main`；未经用户明确确认禁止合并 PR。**

## 1. 架构变更摘要（双仓独立维护 + 一体镜像打包）

1. **独立仓库维护不变**：`BaseOS-MultiFrontend-PocketAIS` 与 `FluxUI` 继续分仓维护，多前端基线已永久保留在双仓 tag `v1.0-multifrontend-baseline`。
2. **`tools/fetch-fluxui.sh` + `build-rootfs.sh`**：
   - 新增 `tools/fetch-fluxui.sh`，支持通过 `FLUXUI_BUNDLE_DIR`、`FLUXUI_BUNDLE_ZIP` 或 `FLUXUI_RELEASE_URL` 将预编译 `FluxUI` 套件暂存至 `work/<target>/fluxui/`。
   - `build-rootfs.sh` 在检测到 `work/<target>/fluxui/{launch.sh,bin/fluxui}` 时，直接打包进 rootfs `/opt/fluxui/`，并在 `/etc/baseos-release` 写入 `BASEOS_UNIFIED_FLUXUI=1`。
3. **`overlay/usr/sbin/frontend-session` 直启 + 热更新机制**：
   - 当 `/opt/fluxui/launch.sh` 存在且未强制多前端（`BASEOS_FORCE_MULTIFRONTEND!=1`）时，**跳过 `Frontends/` 扫描、pathmap 绑定与 `frontend-select` 选择器**，直接拉起 `/opt/fluxui/launch.sh`（插卡即开箱直进 FluxUI，且进一步压缩冷启时间）。
   - **热更新覆盖通道**：若 `/data/fluxui-override/fluxui` 存在且可执行，自动导出 `FLUXUI_BIN_OVERRIDE=/data/fluxui-override/fluxui`；配合 FluxUI `launch.sh` 可实现秒级 `adb push` 调试与 Web OTA 单二进制升级，无需重刷 rootfs。
   - **安全与兜底保留**：独占 UMS 模式（`/run/usb-storage-device`）、`/dev/mali0` 等待、`boot-clock` 打点、崩溃回退 `baseos-control-center --diagnostics` 全部原样保留。
4. **`.github/workflows/build-pocket-ais.yml`**：
   - 新增并行 job `build-fluxui`（自动拉取 `dengzhan007/FluxUI`，支持 `workflow_dispatch` 指定 `fluxui_ref` 分支/tag），与 U-Boot / 精简内核并行构建后自动合入 `build-pocket-ais` 的 `/opt/fluxui/`。
   - 顺带将 `bootlogo/logo.bmp` 补入 `baseos-pocket-ais-uboot-boot` 产物包。
5. **`tools/test-offline-runtime.sh`**：
   - 新增第 7 项离线校验，覆盖 `fetch-fluxui.sh` 与 `/opt/fluxui/launch.sh` + `/data/fluxui-override/fluxui` 接线。

## 2. CI 与真机验证清单（交由 `Antigravity` 执行）

1. **检查 GitHub Actions CI**：
   - 确认 `offline-tests`、`build-uboot-standard`、`build-kernel-slim`、`build-fluxui`、`build-pocket-ais` 五个 job 全部绿灯。
   - 确认 `rootfs.tar` 与 `p2`（`256 MiB` A/B 槽）装入 `/opt/fluxui/` 后空间充裕（无 `ENOSPC`）。
2. **真机部署验证（通过 `.aisupd` 或 TF 镜像）**：
   - 确认 `/etc/baseos-release` 含 `BASEOS_UNIFIED_FLUXUI=1`，`/opt/fluxui/bin/fluxui` 与 `/opt/fluxui/launch.sh` 就绪。
   - 在**空 `Frontends/` 目录**下冷启：确认无需 `Frontends/fluxui` 即可直进 FluxUI，记录冷启 `Startup:` 耗时（`adb shell 'cat /run/boot-clock-handoff; tail -n 10 /mnt/sdcard/baseos-boot.log'`）。
   - 验证 `/data/fluxui-override/fluxui` 热更新通道生效，退出/删除后回落 `/opt/fluxui/bin/fluxui`。
   - 确认 UMS 独占模式（按住 `HOME` 插 USB）仍正常工作。
3. 回填验证报告至本文件下方，并将 `Active Owner` 交回 `Gemini-Web`。
