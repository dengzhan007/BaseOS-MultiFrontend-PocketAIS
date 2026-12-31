#!/bin/sh
# Build and package a slimmed Pocket AIS RK3562 Linux 5.10.226 kernel (Image + uImage.lz4 + Wi-Fi .ko)
# from pinned lcdyk0517/3562.bsp.5.10 (exact upstream of dArkOS4RK3562 with Pocket AIS play_joystick,
# rumble-gpios, and led-3562) + SDIO AIC8800 driver tree from pinned bmdhacks/kernel_rk3562, using
# the hardware-verified dArkOS4RK3562 base .config merged with kernel/configs/pocket-ais-slim.fragment
# and Pocket AIS fast-boot patches in kernel/patches/.
#
# Output in work/pocket-ais/kernel-slim/:
#   - uImage.lz4      (LZ4 -9 legacy uImage targeting 0x00400000 for U-Boot bootm)
#   - Image           (uncompressed ARM64 Linux kernel)
#   - modules/5.10.226/*.ko (stripped Wi-Fi/HID modules: aic8800_bsp.ko, aic8800_fdrv.ko, rk915.ko)
#   - kernel-slim.config
#   - SHA256SUMS
set -eu

HERE="$(cd "$(dirname "$0")/.." && pwd)"
KERNEL_REPO="${RK3562_KERNEL_REPO:-https://github.com/lcdyk0517/3562.bsp.5.10.git}"
KERNEL_COMMIT="${RK3562_KERNEL_COMMIT:-6d7632cf3cb978630a7573834727c019e77c2d34}"
AIC_SDIO_REPO="${RK3562_AIC_SDIO_REPO:-https://github.com/bmdhacks/kernel_rk3562.git}"
AIC_SDIO_COMMIT="${RK3562_AIC_SDIO_COMMIT:-557e5c28ab406a2c8be3d553328c7d784412da0c}"
REF_IMAGE_URL="${RK3562_REF_IMAGE_URL:-https://raw.githubusercontent.com/llj503/dArkOS4RK3562/main/boot/Image}"

WORK="$HERE/work/kernel-slim"
SRC="$WORK/src"
AIC_SRC="$WORK/aic8800-sdio"
OUT="$HERE/work/pocket-ais/kernel-slim"
REF_IMAGE="$HERE/work/pocket-ais/firmware/Image"
mkdir -p "$WORK" "$OUT/modules/5.10.226" "$HERE/work/pocket-ais/firmware"

# 1. Obtain reference dArkOS4RK3562 Image to extract the exact hardware-verified base .config.
if [ ! -s "$REF_IMAGE" ]; then
  echo "Fetching reference dArkOS4RK3562 Image for base .config extraction..."
  curl -fL --retry 3 --retry-delay 2 -o "${REF_IMAGE}.tmp" "$REF_IMAGE_URL"
  mv "${REF_IMAGE}.tmp" "$REF_IMAGE"
fi
REF_SIZE="$(wc -c < "$REF_IMAGE")"

BASE_CFG="$WORK/base.config"
python3 - "$REF_IMAGE" "$BASE_CFG" <<'PYEOF'
import gzip, sys
data = open(sys.argv[1], "rb").read()
st = data.index(b"IKCFG_ST") + 8
ed = data.index(b"IKCFG_ED", st)
cfg = gzip.decompress(data[st:ed])
open(sys.argv[2], "wb").write(cfg)
print(f"Extracted base .config ({len(cfg)} bytes) from reference Image ({len(data)} bytes)")
PYEOF

# 2. Clone pinned lcdyk0517/3562.bsp.5.10 (Linux 5.10.226).
if [ ! -d "$SRC/.git" ]; then
  echo "Cloning $KERNEL_REPO @ ${KERNEL_COMMIT}..."
  rm -rf "$SRC"
  git init -q "$SRC"
  git -C "$SRC" remote add origin "$KERNEL_REPO"
  git -C "$SRC" fetch --depth 1 origin "$KERNEL_COMMIT"
  git -C "$SRC" checkout -q FETCH_HEAD
else
  # Reset tracked files cleanly before re-applying overlays & patches on incremental builds.
  git -C "$SRC" checkout -q -- .
fi

# 2b. Overlay SDIO AIC8800 driver tree (aic8800_bsp + aic8800_fdrv) from pinned bmdhacks/kernel_rk3562.
# lcdyk0517/3562.bsp.5.10 switched in-tree aic8800_fdrv to USB (aic8800_fdrv_usb) for XF55H/NGP45HT
# and commented out aic8800_bsp; Pocket AIS uses SDIO AIC8800 (verified in PR #22 R1).
if [ ! -d "$AIC_SRC/drivers/net/wireless/aic8800" ]; then
  echo "Fetching SDIO AIC8800 driver tree from $AIC_SDIO_REPO @ ${AIC_SDIO_COMMIT}..."
  rm -rf "$AIC_SRC"
  git init -q "$AIC_SRC"
  git -C "$AIC_SRC" remote add origin "$AIC_SDIO_REPO"
  git -C "$AIC_SRC" config core.sparseCheckout true
  echo "drivers/net/wireless/aic8800/" > "$AIC_SRC/.git/info/sparse-checkout"
  git -C "$AIC_SRC" fetch --depth 1 --filter=blob:none origin "$AIC_SDIO_COMMIT"
  git -C "$AIC_SRC" checkout -q FETCH_HEAD
fi
rm -rf "$SRC/drivers/net/wireless/aic8800"
cp -a "$AIC_SRC/drivers/net/wireless/aic8800" "$SRC/drivers/net/wireless/aic8800"

# 2b-1. Silence verbose AICWFDBG(LOGDEBUG) lines from aic8800_bsp during firmware load
# (keep LOGERROR = 1 so real firmware/SDIO errors still surface in dmesg).
python3 - "$SRC/drivers/net/wireless/aic8800/aic8800_bsp" <<'PYEOF'
import pathlib, re, sys

bsp_dir = pathlib.Path(sys.argv[1])
pat = re.compile(r'(\b(?:int|unsigned\s+int|u32)\s+aicwf_dbg_level(?:_bsp)?\s*=\s*)([^;]+)(;)')
patched = 0
for path in sorted(bsp_dir.rglob("*.[ch]")):
    text = path.read_text(encoding="utf-8", errors="replace")
    def repl(m):
        global patched
        patched += 1
        print(f"Silenced {path.relative_to(bsp_dir)}: {m.group(0)} -> {m.group(1)}1 /* LOGERROR */{m.group(3)}")
        return f"{m.group(1)}1 /* LOGERROR */{m.group(3)}"
    new_text = pat.sub(repl, text)
    if new_text != text:
        path.write_text(new_text, encoding="utf-8")

if patched == 0:
    print("ERROR: failed to locate aicwf_dbg_level definition in aic8800_bsp:", file=sys.stderr)
    for path in sorted(bsp_dir.rglob("*.[ch]")):
        for lineno, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if "AICWFDBG" in line or "dbg_level" in line or "LOGDEBUG" in line:
                print(f"  {path.relative_to(bsp_dir)}:{lineno}: {line}", file=sys.stderr)
    sys.exit(1)
PYEOF

# 2b-2. Fix RK3562 soft-reboot accidental fallback to internal eMMC (mmc0):
# On Pocket AIS, TF card (mmc1 / sdmmc0) runs at 1.8V UHS-I SDR104 during Linux runtime.
# A warm reboot (SYS_RESTART -> CRU SoC reset) does NOT power-cycle the RK817 PMIC:
#   - If vcc_sd (GPIO0_A5) is not discharged >=180ms, the TF card stays latched in 1.8V mode;
#   - If vqmmc (vccio_sd, RK817 LDO_REG5) stays at 1.8V/disabled, RK3562 BootROM fails 3.3V
#     TF card probe and falls back to internal eMMC (mmc0).
# Patch mmc_sd_shutdown() (SD card only, NEVER eMMC) to discharge vcc_sd for 180ms after
# _mmc_sd_suspend() and, on SYSTEM_RESTART, restore vqmmc=3.3V + vmmc enabled (20ms settle).
python3 - "$SRC/drivers/mmc/core/sd.c" <<'PYEOF'
import pathlib, re, sys

sd_c = pathlib.Path(sys.argv[1])
text = sd_c.read_text(encoding="utf-8", errors="replace")

# Ensure required headers are included.
for inc in ("#include <linux/delay.h>", "#include <linux/regulator/consumer.h>"):
    if inc not in text:
        anchor = "#include <linux/err.h>"
        if anchor not in text:
            sys.exit(f"ERROR: cannot find {anchor} in {sd_c}")
        text = text.replace(anchor, anchor + "\n" + inc, 1)

fn_match = re.search(r'\bstatic\s+int\s+mmc_sd_shutdown\s*\(\s*struct\s+mmc_host\s*\*\s*(\w+)\s*\)\s*\{', text)
if not fn_match:
    sys.exit(f"ERROR: failed to locate mmc_sd_shutdown() in {sd_c}")

host_var = fn_match.group(1)
body_start = fn_match.end()
depth = 1
i = body_start
while i < len(text) and depth > 0:
    if text[i] == "{":
        depth += 1
    elif text[i] == "}":
        depth -= 1
    i += 1
if depth != 0:
    sys.exit(f"ERROR: unmatched braces in mmc_sd_shutdown() in {sd_c}")

fn_body = text[body_start:i - 1]
ret_matches = list(re.finditer(r'([ \t]*)return\b[^;]*;', fn_body))
if not ret_matches:
    sys.exit(f"ERROR: no return statement found in mmc_sd_shutdown() in {sd_c}")

last_ret = ret_matches[-1]
indent = last_ret.group(1) or "\t"
inject = (
    f"{indent}/* FluxOS Pocket AIS: full 180ms vcc_sd discharge + 3.3V restore on warm reboot */\n"
    f"{indent}msleep(180);\n"
    f"{indent}if (system_state == SYSTEM_RESTART) {{\n"
    f"{indent}\tif (!IS_ERR_OR_NULL({host_var}->supply.vqmmc)) {{\n"
    f"{indent}\t\tif (regulator_set_voltage({host_var}->supply.vqmmc, 3300000, 3300000) < 0)\n"
    f"{indent}\t\t\t;\n"
    f"{indent}\t\tif (!regulator_is_enabled({host_var}->supply.vqmmc)) {{\n"
    f"{indent}\t\t\tif (regulator_enable({host_var}->supply.vqmmc) < 0)\n"
    f"{indent}\t\t\t\t;\n"
    f"{indent}\t\t}}\n"
    f"{indent}\t}}\n"
    f"{indent}\tif (!IS_ERR_OR_NULL({host_var}->supply.vmmc)) {{\n"
    f"{indent}\t\tif (!regulator_is_enabled({host_var}->supply.vmmc)) {{\n"
    f"{indent}\t\t\tif (regulator_enable({host_var}->supply.vmmc) < 0)\n"
    f"{indent}\t\t\t\t;\n"
    f"{indent}\t\t}}\n"
    f"{indent}\t}}\n"
    f"{indent}\tmsleep(20);\n"
    f"{indent}}}\n"
)

new_body = fn_body[:last_ret.start()] + inject + fn_body[last_ret.start():]
new_text = text[:body_start] + new_body + text[i - 1:]
sd_c.write_text(new_text, encoding="utf-8")
print(f"Patched {sd_c}: mmc_sd_shutdown() 180ms discharge + SYSTEM_RESTART 3.3V restore")
PYEOF

# 2c. Apply Pocket AIS kernel patches (Stage 4A+ fast-boot & async probe).
if [ -d "$HERE/kernel/patches" ]; then
  for p in "$HERE/kernel/patches/"*.patch; do
    [ -f "$p" ] || continue
    echo "Applying kernel patch: $(basename "$p")"
    git -C "$SRC" apply --whitespace=nowarn "$p"
  done
fi

# 3. Configure kernel: base .config + pocket-ais-slim.fragment -> olddefconfig.
HOST_ARCH="$(uname -m)"
if [ "$HOST_ARCH" = "aarch64" ] || [ "$HOST_ARCH" = "arm64" ]; then
  CROSS_ARG=""
  STRIP_BIN="strip"
else
  CROSS_COMPILE="${CROSS_COMPILE:-aarch64-linux-gnu-}"
  CROSS_ARG="CROSS_COMPILE=$CROSS_COMPILE"
  STRIP_BIN="${CROSS_COMPILE}strip"
fi

cp -f "$BASE_CFG" "$SRC/.config"
(
  cd "$SRC"
  ARCH=arm64 ./scripts/kconfig/merge_config.sh -m .config \
    "$HERE/kernel/configs/pocket-ais-slim.fragment"
)
# shellcheck disable=SC2086
make -C "$SRC" ARCH=arm64 $CROSS_ARG olddefconfig

# 4. Guardrail verification: ensure critical Pocket AIS drivers & filesystems remain enabled.
echo "Verifying critical Pocket AIS Kconfig symbols..."
for sym in \
  "CONFIG_CPU_RK3562=y" \
  "CONFIG_CLK_RK3562=y" \
  "CONFIG_MALI_BIFROST=y" \
  "CONFIG_DRM_FBDEV_EMULATION=y" \
  "CONFIG_JOYSTICK_RK3562=y" \
  "CONFIG_LED_3562=y" \
  "CONFIG_DEBUG_FS=y" \
  "CONFIG_BATTERY_RK817=y" \
  "CONFIG_CHARGER_RK817=y" \
  "CONFIG_SND_SOC_RK817=y" \
  "CONFIG_BACKLIGHT_PWM=y" \
  "CONFIG_USB_DWC3=y" \
  "CONFIG_USB_CONFIGFS_F_FS=y" \
  "CONFIG_USB_CONFIGFS_MASS_STORAGE=y" \
  "CONFIG_EXT4_FS=y" \
  "CONFIG_VFAT_FS=y" \
  "CONFIG_EXFAT_FS=y" \
  "CONFIG_SQUASHFS=y" \
  "CONFIG_SQUASHFS_ZLIB=y" \
  "CONFIG_SQUASHFS_LZO=y" \
  "CONFIG_SQUASHFS_LZ4=y" \
  "CONFIG_OVERLAY_FS=y" \
  "CONFIG_AIC_WLAN_SUPPORT=m" \
  "CONFIG_AIC8800_WLAN_SUPPORT=m" \
  "CONFIG_RK915=m"; do
  grep -qx "$sym" "$SRC/.config" || {
    echo "build-kernel: REQUIRED symbol missing after olddefconfig: $sym" >&2
    exit 1
  }
done
echo "All required Pocket AIS Kconfig symbols verified!"

# 5. Build Image and modules.
NPROC="$(nproc 2>/dev/null || echo 4)"
echo "Building Linux 5.10.226 Image & modules (-j$NPROC)..."
# shellcheck disable=SC2086
make -C "$SRC" -j"$NPROC" ARCH=arm64 $CROSS_ARG \
  KCFLAGS="-Wno-error" \
  Image modules

# 6. Package uImage.lz4 (identical format to build-image.sh).
cp -f "$SRC/arch/arm64/boot/Image" "$OUT/Image"
cp -f "$SRC/.config" "$OUT/kernel-slim.config"
lz4 -9 -f --no-frame-crc "$OUT/Image" "$WORK/Image.lz4" >/dev/null
mkimage -A arm64 -O linux -T kernel -C lz4 \
  -a 0x00400000 -e 0x00400000 -n "BaseOS-RK3562" \
  -d "$WORK/Image.lz4" "$OUT/uImage.lz4" >/dev/null

# Collect stripped Wi-Fi & USB HID .ko modules and verify SDIO AIC8800 modules exist.
rm -f "$OUT/modules/5.10.226/"*.ko
find "$SRC/drivers/net/wireless" "$SRC/drivers/hid" -type f \( -name '*.ko' \) 2>/dev/null | while read -r ko; do
  case "$(basename "$ko")" in
    aic8800_bsp.ko|aic8800_fdrv.ko|rk915.ko|hid-sony.ko|hid-nintendo.ko)
      dst="$OUT/modules/5.10.226/$(basename "$ko")"
      cp -f "$ko" "$dst"
      "$STRIP_BIN" --strip-debug "$dst" 2>/dev/null || true
      ;;
  esac
done
for req_ko in aic8800_bsp.ko aic8800_fdrv.ko rk915.ko; do
  [ -s "$OUT/modules/5.10.226/$req_ko" ] || {
    echo "build-kernel: REQUIRED Wi-Fi module missing: $req_ko" >&2
    exit 1
  }
done

NEW_IMG_SIZE="$(wc -c < "$OUT/Image")"
NEW_UIMG_SIZE="$(wc -c < "$OUT/uImage.lz4")"
(
  cd "$OUT"
  sha256sum uImage.lz4 Image modules/5.10.226/*.ko > SHA256SUMS
)

echo "============================================================"
echo "Pocket AIS Slim Kernel Build Complete:"
echo "  Reference Image : $REF_SIZE bytes"
echo "  Slimmed Image   : $NEW_IMG_SIZE bytes"
echo "  Slimmed uImage.lz4 : $NEW_UIMG_SIZE bytes"
echo "============================================================"
ls -lh "$OUT" "$OUT/modules/5.10.226"
cat "$OUT/SHA256SUMS"
