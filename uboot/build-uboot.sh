#!/bin/sh
# Build Pocket AIS RK3562 U-Boot & SPL from pinned lcdyk0517/rk-u-boot source.
#
# Usage:
#   ./uboot/build-uboot.sh standard   # Stage 1: stripped U-Boot + Back-key eMMC dual-boot
#   ./uboot/build-uboot.sh falcon     # Stage 2: Falcon Mode SPL (CONFIG_SPL_KERNEL_BOOT=y)
set -eu

HERE="$(cd "$(dirname "$0")/.." && pwd)"
MODE="${1:-standard}"
case "$MODE" in
  standard|falcon) ;;
  *) echo "usage: $0 standard|falcon" >&2; exit 2 ;;
esac

UBOOT_REPO="${RK3562_UBOOT_REPO:-https://github.com/lcdyk0517/rk-u-boot.git}"
UBOOT_BRANCH="${RK3562_UBOOT_BRANCH:-rk3562}"
UBOOT_COMMIT="${RK3562_UBOOT_COMMIT:-698ce1a00a5530d6a9c12715231c8c1c0e08e591}"
CROSS_COMPILE="${CROSS_COMPILE:-aarch64-linux-gnu-}"
DTB_URL="${RK3562_DTB_URL:-https://raw.githubusercontent.com/llj503/dArkOS4RK3562/main/boot/rk3562-ais.dtb}"

WORK="$HERE/work/uboot-$MODE"
SRC="$WORK/src"
OUT="$HERE/work/pocket-ais/uboot-$MODE"
rm -rf "$WORK" "$OUT"
mkdir -p "$WORK" "$OUT"

echo "Cloning $UBOOT_REPO ($UBOOT_BRANCH @ ${UBOOT_COMMIT})..."
git init -q "$SRC"
git -C "$SRC" remote add origin "$UBOOT_REPO"
git -C "$SRC" fetch --depth 1 origin "$UBOOT_COMMIT"
git -C "$SRC" checkout -q FETCH_HEAD

echo "Applying Pocket AIS patches ($MODE)..."
git -C "$SRC" apply --check "$HERE/uboot/patches/0001-pocket-ais-back-key-emmc-dualboot.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0001-pocket-ais-back-key-emmc-dualboot.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0003-pocket-ais-home-key-usb-storage.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0003-pocket-ais-home-key-usb-storage.patch"

if [ "$MODE" = "falcon" ]; then
  git -C "$SRC" apply --check "$HERE/uboot/patches/0002-pocket-ais-spl-falcon-back-key-fallback.patch"
  git -C "$SRC" apply "$HERE/uboot/patches/0002-pocket-ais-spl-falcon-back-key-fallback.patch"
fi

# Provide embedded early charge DTB expected by rk3562_pocket_ais_defconfig.
if [ ! -f "$SRC/dts/rk3562-charge.dtb" ]; then
  if [ -f "$HERE/work/pocket-ais/firmware/rk3562-ais.dtb" ]; then
    cp "$HERE/work/pocket-ais/firmware/rk3562-ais.dtb" "$SRC/dts/rk3562-charge.dtb"
  else
    curl -fL --retry 3 -o "$SRC/dts/rk3562-charge.dtb" "$DTB_URL"
  fi
fi

# When building standalone without board-data control_dtb generation, map
# DEFAULT_DEVICE_TREE to the in-tree rk3562-evb control DTS.
EXTRA_FRAG="$WORK/standalone.fragment"
: > "$EXTRA_FRAG"
if [ ! -f "$SRC/arch/arm/dts/rk3562-pocket-ais.dts" ]; then
  echo 'CONFIG_DEFAULT_DEVICE_TREE="rk3562-evb"' >> "$EXTRA_FRAG"
fi

MAKE_COMMON="ARCH=arm CROSS_COMPILE=$CROSS_COMPILE KCFLAGS=-Wno-error"

echo "Configuring rk3562_pocket_ais_defconfig + $MODE fragment..."
# shellcheck disable=SC2086
make -C "$SRC" $MAKE_COMMON HOSTCC="gcc -fcommon" rk3562_pocket_ais_defconfig

if [ "$MODE" = "falcon" ]; then
  (
    cd "$SRC"
    ARCH=arm CROSS_COMPILE="$CROSS_COMPILE" \
      ./scripts/kconfig/merge_config.sh -m .config \
      "$HERE/uboot/configs/pocket-ais-standard.fragment" \
      "$HERE/uboot/configs/pocket-ais-falcon.fragment" \
      "$EXTRA_FRAG"
  )
else
  (
    cd "$SRC"
    ARCH=arm CROSS_COMPILE="$CROSS_COMPILE" \
      ./scripts/kconfig/merge_config.sh -m .config \
      "$HERE/uboot/configs/pocket-ais-standard.fragment" \
      "$EXTRA_FRAG"
  )
fi
# shellcheck disable=SC2086
make -C "$SRC" $MAKE_COMMON HOSTCC="gcc -fcommon" olddefconfig

echo "Verifying key Kconfig symbols..."
grep -E '^(CONFIG_SPL_KERNEL_BOOT|CONFIG_SPL_AB|CONFIG_SPL_GZIP|CONFIG_DM_CHARGE_DISPLAY|CONFIG_BOOTDELAY|# CONFIG_DEBUG_UART)' "$SRC/.config" || true

echo "Building U-Boot & SPL (ARCH=arm CROSS_COMPILE=$CROSS_COMPILE)..."
NPROC="$(nproc 2>/dev/null || echo 4)"
# shellcheck disable=SC2086
make -C "$SRC" -j"$NPROC" $MAKE_COMMON HOSTCC="gcc -fcommon" u-boot-nodtb.bin u-boot.dtb spl/u-boot-spl.bin

cp "$SRC/u-boot-nodtb.bin" "$OUT/"
cp "$SRC/u-boot.dtb" "$OUT/"
cp "$SRC/spl/u-boot-spl.bin" "$OUT/"
cp "$SRC/.config" "$OUT/uboot-$MODE.config"

(
  cd "$OUT"
  sha256sum u-boot-nodtb.bin u-boot.dtb u-boot-spl.bin > SHA256SUMS
)
echo "Built U-Boot ($MODE) artifacts in $OUT:"
ls -lh "$OUT"
cat "$OUT/SHA256SUMS"
