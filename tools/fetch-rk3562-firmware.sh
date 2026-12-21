#!/bin/sh
# Fetch verified RK3562 Pocket AIS boot firmware (U-Boot, Linux 5.10 Image,
# rk3562-ais.dtb, battery_*.bmp) from llj503/dArkOS4RK3562, plus RK915 and
# AIC8800 SDIO Wi-Fi firmware blobs into work/<target>/firmware/.
#
# Usage: ./tools/fetch-rk3562-firmware.sh [target]
# Optional:
#   BASEOS_FW_DIR=/path/to/local/firmware   Copy local boot firmware instead of downloading
#   RK3562_SKIP_WIFI_FW=1                   Skip downloading Wi-Fi firmware blobs
set -eu

HERE="$(cd "$(dirname "$0")/.." && pwd)"
TARGET="${1:-pocket-ais}"
eval "$(python3 "$HERE/tools/device_profile.py" shell "$TARGET")"

FW_DIR="$HERE/work/$TARGET/firmware"
WIFI_DIR="$FW_DIR/wifi"
MOD_DIR="$FW_DIR/modules/5.10.226"
mkdir -p "$FW_DIR" "$WIFI_DIR/aic8800" "$MOD_DIR"

REF_REPO="${RK3562_FW_REPO:-https://raw.githubusercontent.com/llj503/dArkOS4RK3562/main}"
AURKNIX_RAW="${RK3562_AURKNIX_RAW:-https://raw.githubusercontent.com/lcdyk0517/distribution_aurknix/next}"
AIC8800_COMMIT="${RK3562_AIC8800_COMMIT:-faf08007fb25ed0372245e710b3577516d20dc17}"
AIC8800_URL="${RK3562_AIC8800_URL:-https://github.com/AveyondFly/aic8800-fw/archive/${AIC8800_COMMIT}.tar.gz}"

UBOOT_FILE="rk3562-uboot-16m.bin"
KERNEL_FILE="Image"
DTB_FILE="${PROFILE_DTB:-rk3562-ais.dtb}"

fetch_url() {
  url="$1"
  dest="$2"
  label="$3"

  if [ -s "$dest" ]; then
    echo "reusing cached $label ($(wc -c < "$dest") bytes)"
    return 0
  fi

  echo "fetching $url ..."
  curl -fL --retry 3 --retry-delay 2 -o "$dest.tmp" "$url"
  mv "$dest.tmp" "$dest"
  echo "fetched $label ($(wc -c < "$dest") bytes)"
}

fetch_one() {
  name="$1"
  remote_path="$2"
  dest="$FW_DIR/$name"

  if [ -n "${BASEOS_FW_DIR:-}" ] && [ -f "$BASEOS_FW_DIR/$name" ]; then
    cp "$BASEOS_FW_DIR/$name" "$dest"
    echo "copied local $name"
    return 0
  fi

  fetch_url "$REF_REPO/$remote_path" "$dest" "$name"
}

fetch_one "$UBOOT_FILE" "uboot/$UBOOT_FILE"
fetch_one "$KERNEL_FILE" "boot/$KERNEL_FILE"
fetch_one "$DTB_FILE" "boot/$DTB_FILE"
for bmp in battery_0.bmp battery_1.bmp battery_2.bmp battery_3.bmp battery_4.bmp battery_5.bmp battery_fail.bmp; do
  fetch_one "$bmp" "boot/$bmp"
done

# Fetch RK915 + AIC8800 SDIO Wi-Fi firmware blobs (used by AISLPC RK3562 handhelds).
if [ "${RK3562_SKIP_WIFI_FW:-0}" != "1" ]; then
  RK915_BASE="$AURKNIX_RAW/projects/ROCKNIX/packages/linux-firmware/rk915-firmware/firmware"
  fetch_url "$RK915_BASE/rk915_fw.bin" "$WIFI_DIR/rk915_fw.bin" "wifi/rk915_fw.bin"
  fetch_url "$RK915_BASE/rk915_patch.bin" "$WIFI_DIR/rk915_patch.bin" "wifi/rk915_patch.bin"

  if [ -z "$(find "$WIFI_DIR/aic8800" -maxdepth 1 -type f -name '*.bin' 2>/dev/null)" ]; then
    AIC_TAR="$FW_DIR/aic8800-fw-${AIC8800_COMMIT}.tar.gz"
    fetch_url "$AIC8800_URL" "$AIC_TAR" "aic8800-fw.tar.gz"
    AIC_TMP="$FW_DIR/.aic8800-tmp"
    rm -rf "$AIC_TMP"
    mkdir -p "$AIC_TMP"
    tar -xzf "$AIC_TAR" -C "$AIC_TMP"
    find "$AIC_TMP" -type f \( -name '*.bin' -o -name '*.txt' \) -exec cp -f {} "$WIFI_DIR/aic8800/" \;
    rm -rf "$AIC_TMP" "$AIC_TAR"
    echo "staged $(find "$WIFI_DIR/aic8800" -type f | wc -l | tr -d ' ') AIC8800 firmware files"
  else
    echo "reusing cached wifi/aic8800 ($(find "$WIFI_DIR/aic8800" -type f | wc -l | tr -d ' ') files)"
  fi

  # Fetch matching Linux 5.10.226 Wi-Fi kernel modules from dArkOS4RK3562.
  fetch_url "$REF_REPO/rootfs/usr/lib/modules/5.10.226/kernel/drivers/net/wireless/rockchip_wlan/rk915/rk915.ko" \
    "$MOD_DIR/rk915.ko" "modules/5.10.226/rk915.ko"
  fetch_url "$REF_REPO/rootfs/usr/lib/modules/5.10.226/extra/aic8800-usb/aic_load_fw_usb.ko" \
    "$MOD_DIR/aic_load_fw_usb.ko" "modules/5.10.226/aic_load_fw_usb.ko"
  fetch_url "$REF_REPO/rootfs/usr/lib/modules/5.10.226/extra/aic8800-usb/aic8800_fdrv_usb.ko" \
    "$MOD_DIR/aic8800_fdrv_usb.ko" "modules/5.10.226/aic8800_fdrv_usb.ko"
fi

# Sanity checks: U-Boot must fit inside the 16 MiB pre-partition gap (LBA 64..32767 = 16,744,448 B).
UBOOT_SIZE="$(wc -c < "$FW_DIR/$UBOOT_FILE")"
MAX_UBOOT_SIZE=$(( (32768 - 64) * 512 ))
if [ "$UBOOT_SIZE" -eq 0 ] || [ "$UBOOT_SIZE" -gt "$MAX_UBOOT_SIZE" ]; then
  echo "fetch-rk3562-firmware: unexpected $UBOOT_FILE size: $UBOOT_SIZE (max $MAX_UBOOT_SIZE)" >&2
  exit 1
fi

# Record SHA-256 manifest for reproducibility.
(
  cd "$FW_DIR"
  if command -v sha256sum >/dev/null 2>&1; then
    HASH_CMD="sha256sum"
  else
    HASH_CMD="shasum -a 256"
  fi
  $HASH_CMD "$UBOOT_FILE" "$KERNEL_FILE" "$DTB_FILE" > SHA256SUMS
  if [ -f "wifi/rk915_fw.bin" ] && [ -f "wifi/rk915_patch.bin" ]; then
    $HASH_CMD wifi/rk915_fw.bin wifi/rk915_patch.bin >> SHA256SUMS
  fi
  for ko in modules/5.10.226/*.ko; do
    [ -f "$ko" ] && $HASH_CMD "$ko" >> SHA256SUMS
  done
)
cat "$FW_DIR/SHA256SUMS"
