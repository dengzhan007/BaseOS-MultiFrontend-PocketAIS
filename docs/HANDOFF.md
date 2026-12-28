# FluxOS Run #411 真机 OTA 验收交接单（`0004` 单次 VPLL 锁定刷新率 + `0010` `rk817` `dsoc`/`rsoc` 对齐）

- **Active Owner**: `Antigravity`（仅执行本地下载、adb/OTA 升级与真机验收回传；**严禁本地编译、严禁直接推送 `main`、严禁自行 merge PR**）
- **目标构建**：FluxOS `main` commit `1cb0cd34d8746537b05c1a734f37228bc23a8058`（PR #135 squash 合并）
  - **Build Pocket AIS (RK3562)**：Run #411（`run_id=52245690967`，`https://github.com/dengzhan007/FluxOS/actions/runs/52245690967`，交接时状态 `queued`，需待 `success` 后再下载 `.aisupd`）
  - **Build RK3562 Slim Kernel (5.10.226)**：Run #35（`run_id=52245690886`，`https://github.com/dengzhan007/FluxOS/actions/runs/52245690886`，交接时状态 `in_progress`）
- **升级前基线**：Run #407（`2c64aa1a656d9530ed041c2c9242d7c81988b7fb`，Slot `B`）：
  - `led-3562`（`0011`）：已 **PASS**（绑定 `battery`，绿灯常亮、红灯熄灭）。
  - `rk817`：冷启持久保持 `47%`，硬件库仑计健康（`remain_cap=3670996` / `FCC=3675` / `rsoc=99891` / `voltage=4264mV`），但 `dsoc=47100` 滞后；`POWER_SUPPLY_CHARGE_COUNTER=1` 为 `charge_count`（充放电次数），不是 `pre_cap`。
- **交接日期**：`2026-12-27`

## 硬性约束
- **绝对禁止触碰/写入内置 eMMC `/dev/mmcblk0*`**；OTA 前、首启后、冷启后每次均需检查 `/sys/block/mmcblk0/stat` 第 5–8 列严格为 **`0 / 0 / 0 / 0`**。
- 全程零本地编译、零代码改动；只回传原始日志与肉眼现象到本交接单并开 PR（勿合并）。

## 本次 PR #135 变更摘要
1. **`0004-pocket-ais-baseos-panel-refresh.patch`**：`vop2_crtc_atomic_enable()` 直接把 `baseos_panel_refresh_dclk_hz(crtc, adjusted_mode->crtc_clock * 1000)` 传给 `rockchip_drm_dclk_set_rate()`（仅 `vp->id == 0`），移除启用后二次 `clk_set_rate(g_panel.vpll, target)`，使 `pll_vpll` 仅锁定一次；新增 `target_dclk_hz` 并在 `baseos_panel_refresh_bind()` 初始化。
2. **`0010-pocket-ais-rk817-bat-dsoc-unit-fix.patch`**：当 `!battery->is_halt && battery->fcc > 0 && pre_cap > 5` 且 `abs(rsoc_est - pre_soc) >= 25000` 时，保守对齐滞后的 `dsoc` 到健康库仑计 `rsoc`（不改 `charge_count` 和健康 `pre_cap`）。
3. **`docs/TODO.md`**：归档已完成项（FluxUI PR #135、`led-3562` `0011`、冷启动 `skip1`、`baseos_panel` 基础框架）。

## 真机验收清单

### 1. OTA 升级与基础确认
- 等待 Run #411（`52245690967`）`completed/success` 后下载最新 `.aisupd`，校验 SHA-256 并推卡 OTA。
- 确认 `BASEOS_BUILD=1cb0cd34d8746537b05c1a734f37228bc23a8058`，`slot` 已切换且 `trial: none (committed)`。
- 检查 `/sys/block/mmcblk0/stat` 第 5–8 列为 `0 0 0 0`。

### 2. `0004` 实时刷新率单次 VPLL 锁定验收（重点：是否不再画面偏移）
- 读取 `/sys/kernel/baseos_panel/info`、`stock_mhz`、`safe_min_mhz`、`safe_max_mhz` 记录基线。
- 分别切换至少 2 个非默认安全刷新率档位（例如 `safe_min_mhz`、中间档或 `60000` 左右），每次记录：
  - `dmesg | grep -i baseos_panel`（确认无异常报错/死锁）
  - 肉眼确认**画面是否出现水平/垂直偏移、撕裂、闪烁或花屏**
  - 等待自动回退或写 `reset=1` 回退到 `stock_mhz`，确认画面恢复正常。
- 复测一次 `reboot` / 休眠唤醒后默认刷新率是否正常。

### 3. `0010` `rk817` `dsoc`/`rsoc` 对齐验收
- 首启采集 `dmesg | grep -iE 'rk817|dsoc|rsoc|align'` 与 `/sys/class/power_supply/battery/uevent`。
- 确认是否命中 `dsoc/rsoc align` 日志，以及 `POWER_SUPPLY_CAPACITY` 是否不再长期卡在 `47%`（与当前 `VOLTAGE_NOW` / `rsoc` 一致）。
- 若未命中或仍异常，临时开 `dbg_level=1` 抓单周期后**立即恢复 `0`**。
- 关机断电 `>= 60s` 真冷启复查一次 `CAPACITY`、`VOLTAGE_NOW`、`led-3562` 绿灯常亮与 `/sys/block/mmcblk0/stat` 5–8 列为 `0 0 0 0`。

## 回传要求
将上述原始输出、肉眼观察结论（尤其 `0004` 各刷新率下画面是否偏移）更新到本文件并提 PR，由 `Gemini-Web` 审阅。
