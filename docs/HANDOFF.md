# Antigravity Real-Hardware Verification Handoff — BaseOS PR #59 + FluxUI PR #88

## 1. Scope & Goal
Two changes have been verified green in CI and merged to `main`:
1. **BaseOS PR #59** (`ecdec2659696df62b2ec75b2b6eb9b284925ce62`): Fixes the `+1000 ms` warm-reboot SDR104 tuning stall (`sdr104,198,1004` → expected `sdr104,198,~4–6`) by extending `dwmci_data_transfer()`'s 1 ms tuning timeout in `drivers/mmc/dw_mmc.c` from eMMC CMD21 to also cover SD CMD19 (`MMC_SEND_TUNING_BLOCK`).
2. **FluxUI PR #88** (`dac4572ae1d245ea676c78f62e05cd8157c908ff`): Adds lightweight startup timing probes (`FluxUI boot_timing: ...`) recording `/proc/uptime` at `main()` entry and first visible UI frame, plus per-stage millisecond breakdown (`pre_ui`, `fb0`, `sdl`, `canvas`, `state`, `assets`, `audio`, `sys_web`, `first_render`, `crossfade`, `first_present`) to explain and optimize the ~7 s wall-clock power-button-to-UI time.

## 2. Safety Guardrails (Mandatory)
- **NEVER write to `/dev/mmcblk0` (eMMC).** All U-Boot flashing and binary updates must target the TF card (`/dev/mmcblk1` / TF rootfs) only.
- Record SHA256 of both downloaded artifacts before flashing/deploying, and keep a backup of the previous `fluxui` binary.
- Do not modify source code or recompile locally unless an unexpected blocker occurs; use the CI artifacts below.

## 3. Artifacts to Deploy
1. **RK3562 U-Boot (`rk3562-uboot-16m.bin`)**:
   - Repo: `dengzhan007/BaseOS-MultiFrontend-PocketAIS` (`main` @ `ecdec2659696df62b2ec75b2b6eb9b284925ce62`)
   - Workflow Run: **#104** (`51734441492`, `Build RK3562 U-Boot & SPL (Standard + Falcon)`, status: `success`)
   - URL: https://github.com/dengzhan007/BaseOS-MultiFrontend-PocketAIS/actions/runs/51734441492
   - Flash to TF card (`/dev/mmcblk1`) using the exact verified procedure from PR #58.
2. **FluxUI (`fluxui` aarch64 binary)**:
   - Repo: `dengzhan007/FluxUI` (`main` @ `dac4572ae1d245ea676c78f62e05cd8157c908ff`)
   - Workflow Run: **#535** (`51734775945`, `CI` — wait for completion if still running)
   - URL: https://github.com/dengzhan007/FluxUI/actions/runs/51734775945
   - Deploy the `fluxui` binary to the device (preserving executable permissions and restarting/rebooting cleanly).

## 4. Verification Checklist (Real Hardware)

### 4.1 Warm Reboot — CMD19 Tuning Stall Fix (2–3 runs)
Trigger warm reboot (`reboot`) 2–3 times and record for each run:
- `/proc/cmdline`: `baseos.uboot_sd_uhs`, `uboot_ts`, `uboot_abs_bi` (if present)
- `systemd-analyze` (`Startup = kernel + userspace`)
- `journalctl -u fluxui -b | grep boot_timing`
- **Pass criteria**: `baseos.uboot_sd_uhs=sdr104,198,<10` (no `+1000 ms` stall), `chg->kern` ~`146–160 ms`, `Startup` ~`1.88–2.00 s`.

### 4.2 Unplugged Cold Boot — Full Power-to-UI Timeline (2–3 runs)
Power off completely, unplug USB, cold boot from power button 2–3 times (reconnecting ADB only after UI is visible) and record for each run:
- `/proc/cmdline`: `baseos.uboot_sd_uhs`, `uboot_ts`, `uboot_abs_bi` (or any SPL/TPL hardware timer value in `dmesg`)
- `systemd-analyze` (`Startup = kernel + userspace`)
- `systemd-analyze critical-chain fluxui.service` and `systemd-analyze blame | head -n 15` (at least 1 representative cold boot)
- `journalctl -u fluxui -b | grep boot_timing` (exact verbatim line for every run)

### 4.3 Stability Sanity
- `dmesg | grep -iE 'mmc1|error|timeout|crc'` (confirm `SDR104 SDHC`, zero I/O or decompression errors)
- Verify boot-to-UI crossfade, FluxUI display/audio/joystick, and zero writes to `/dev/mmcblk0`.

## 5. Antigravity Verification Report (Fill In & Push PR)
- **Artifact SHA256**:
  - `rk3562-uboot-16m.bin`: `<TBD>`
  - `fluxui`: `<TBD>`
- **Warm Reboot Results (Runs 1–3)**: `<TBD>`
- **Unplugged Cold Boot Results (Runs 1–3)**: `<TBD>`
- **`FluxUI boot_timing` Lines (Verbatim)**: `<TBD>`
- **`systemd-analyze critical-chain fluxui.service` & Top `blame`**: `<TBD>`
- **Stability & eMMC Safety Confirmation**: `<TBD>`
