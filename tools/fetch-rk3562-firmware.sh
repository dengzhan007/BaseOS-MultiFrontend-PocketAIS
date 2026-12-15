#!/bin/sh
# Fetch verified RK3562 Pocket AIS boot firmware (U-Boot, Linux 5.10 Image,
# and rk3562-ais.dtb) from llj503/dArkOS4RK3562 into work/<target>/firmware/.
#
# Usage: ./tools/fetch-rk3562-firmware.sh [target]
# Optional: set BASEOS_FW_DIR=/path/to/local/firmware to copy local files instead.
set -eu

HERE="$(cd "$(dirname "$0")/.." && pwd)"
TARGET="${1:-pocket-ais}"
eval "$(python3 "$HERE/tools/device_profile.py" shell "$TARGET")"

FW_DIR="$HERE/work/$TARGET/firmware"
mkdir -p "$FW_DIR"

REF_REPO="${RK3562_FW_REPO:-https://raw.githubusercontent.com/llj503/dArkOS4RK3562/main}"
UBOOT_FILE="rk3562-uboot-16m.bin"
KERNEL_FILE="Image"
DTB_FILE="${PROFILE_DTB:-rk3562-ais.dtb}"

fetch_one() {
  name="$1"
  remote_path="$2"
  dest="$FW_DIR/$name"

  if [ -n "${BASEOS_FW_DIR:-}" ] && [ -f "$BASEOS_FW_DIR/$name" ]; then
    cp "$BASEOS_FW_DIR/$name" "$dest"
    echo "copied local $name"
    return 0
  fi

  if [ -s "$dest" ]; then
    echo "reusing cached $name ($(wc -c < "$dest") bytes)"
    return 0
  fi

  url="$REF_REPO/$remote_path"
  echo "fetching $url ..."
  curl -fL --retry 3 --retry-delay 2 -o "$dest.tmp" "$url"
  mv "$dest.tmp" "$dest"
  echo "fetched $name ($(wc -c < "$dest") bytes)"
}

fetch_one "$UBOOT_FILE" "uboot/$UBOOT_FILE"
fetch_one "$KERNEL_FILE" "boot/$KERNEL_FILE"
fetch_one "$DTB_FILE" "boot/$DTB_FILE"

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
    sha256sum "$UBOOT_FILE" "$KERNEL_FILE" "$DTB_FILE" > SHA256SUMS
  else
    shasum -a 256 "$UBOOT_FILE" "$KERNEL_FILE" "$DTB_FILE" > SHA256SUMS
  fi
)
cat "$FW_DIR/SHA256SUMS"
