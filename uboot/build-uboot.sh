#!/bin/sh
# Build and package Pocket AIS RK3562 U-Boot & SPL from pinned lcdyk0517/rk-u-boot
# and rockchip-linux/rkbin sources.
#
# Produces flashable Rockchip boot artifacts in work/pocket-ais/uboot-<mode>/:
#   - rk3562-uboot-16m.bin   (full LBA 64..32767 pre-partition blob: redundant idblock + 4 MiB FIT)
#   - idblock.img            (DDR v1.10 + freshly compiled SPL, <= 512 KiB)
#   - uboot.img              (4 MiB dual-copy FIT: BL31 v1.23 + OP-TEE BL32 v1.10 + U-Boot + DTB)
#   - rk3562-download-loader.bin (MaskROM download loader for RKDevTool)
#   - u-boot-nodtb.bin, u-boot.dtb, u-boot-spl.bin, uboot-<mode>.config, SHA256SUMS
#
# Usage:
#   ./uboot/build-uboot.sh standard   # Stage 1: stripped U-Boot + Back/HOME shortcuts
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
RKBIN_COMMIT="${RK3562_RKBIN_COMMIT:-3e288fe814e059dd06833495f845cab04ac20a5c}"
RKBIN_SHA256="${RK3562_RKBIN_SHA256:-db37f808d90033293e401b5db890aff37e2418a6af14bdfcd8e93ab98397edd8}"
RKBIN_URL="${RK3562_RKBIN_URL:-https://github.com/rockchip-linux/rkbin/archive/${RKBIN_COMMIT}.tar.gz}"
CROSS_COMPILE="${CROSS_COMPILE:-aarch64-linux-gnu-}"
DTB_URL="${RK3562_DTB_URL:-https://raw.githubusercontent.com/llj503/dArkOS4RK3562/main/boot/rk3562-ais.dtb}"

WORK="$HERE/work/uboot-$MODE"
SRC="$WORK/src"
RKBIN_CACHE="$HERE/work/rkbin-${RKBIN_COMMIT}.tar.gz"
RKBIN="$WORK/rkbin"
OUT="$HERE/work/pocket-ais/uboot-$MODE"
rm -rf "$WORK" "$OUT"
mkdir -p "$WORK" "$OUT" "$HERE/work"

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
git -C "$SRC" apply --check "$HERE/uboot/patches/0004-pocket-ais-fast-charge-detect.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0004-pocket-ais-fast-charge-detect.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0005-pocket-ais-uboot-stage-timestamps.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0005-pocket-ais-uboot-stage-timestamps.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0006-pocket-ais-rk3562-sdmmc-50mhz-clock.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0006-pocket-ais-rk3562-sdmmc-50mhz-clock.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0007-pocket-ais-efi-gpt-cache-by-dev.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0007-pocket-ais-efi-gpt-cache-by-dev.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0008-pocket-ais-early-power-led.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0008-pocket-ais-early-power-led.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0009-pocket-ais-fast-lz4-bootm.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0009-pocket-ais-fast-lz4-bootm.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0010-pocket-ais-fast-cold-boot.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0010-pocket-ais-fast-cold-boot.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0011-pocket-ais-fast-charge-skip.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0011-pocket-ais-fast-charge-skip.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0012-pocket-ais-sdmmc-uhs-sdr104.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0012-pocket-ais-sdmmc-uhs-sdr104.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0013-pocket-ais-no-accidental-emmc-fallback.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0013-pocket-ais-no-accidental-emmc-fallback.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0014-pocket-ais-boot-fit.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0014-pocket-ais-boot-fit.patch"
git -C "$SRC" apply --check "$HERE/uboot/patches/0015-pocket-ais-fast-memmove-and-sd-phase-handoff.patch"
git -C "$SRC" apply "$HERE/uboot/patches/0015-pocket-ais-fast-memmove-and-sd-phase-handoff.patch"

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
grep -E '^(CONFIG_SPL_KERNEL_BOOT|CONFIG_SPL_AB|CONFIG_SPL_GZIP|CONFIG_LZ4|CONFIG_DM_CHARGE_DISPLAY|CONFIG_BOOTDELAY|# CONFIG_DEBUG_UART|# CONFIG_DM_ETH|# CONFIG_MTD|# CONFIG_USB_STORAGE)' "$SRC/.config" || true

echo "Building U-Boot & SPL (ARCH=arm CROSS_COMPILE=$CROSS_COMPILE)..."
NPROC="$(nproc 2>/dev/null || echo 4)"
# shellcheck disable=SC2086
make -C "$SRC" -j"$NPROC" $MAKE_COMMON HOSTCC="gcc -fcommon" u-boot-nodtb.bin u-boot.dtb spl/u-boot-spl.bin

# Fetch & verify pinned rockchip-linux/rkbin (DDR v1.10-64f5be0109, BL31 v1.23, BL32 v1.10).
if [ ! -s "$RKBIN_CACHE" ]; then
  echo "Fetching pinned rkbin (${RKBIN_COMMIT})..."
  curl -fL --retry 3 --retry-delay 2 -o "${RKBIN_CACHE}.tmp" "$RKBIN_URL"
  mv "${RKBIN_CACHE}.tmp" "$RKBIN_CACHE"
fi
echo "$RKBIN_SHA256  $RKBIN_CACHE" | sha256sum -c -
tar -xzf "$RKBIN_CACHE" -C "$WORK"
mv "$WORK/rkbin-${RKBIN_COMMIT}" "$RKBIN"

LOADER_INI="$RKBIN/RKBOOT/RK3562MINIALL.ini"
TRUST_INI="$RKBIN/RKTRUST/RK3562TRUST.ini"

# Allow explicit DDR override; otherwise keep rkbin's RK3562MINIALL.ini default (v1.10).
if [ -n "${RK3562_DDR_BIN:-}" ] && [ -f "$RK3562_DDR_BIN" ]; then
  mkdir -p "$RKBIN/bin/custom"
  cp -f "$RK3562_DDR_BIN" "$RKBIN/bin/custom/rk3562_ddr.bin"
  sed -i 's|bin/rk35/rk3562_ddr_[^[:space:]]*\.bin|bin/custom/rk3562_ddr.bin|g' "$LOADER_INI"
fi

# Seed .cc so make.sh (invoked by scripts/fit.sh) uses our CROSS_COMPILE instead of ../prebuilts/.
printf '%s\n' "$CROSS_COMPILE" > "$SRC/.cc"

echo "Packaging idblock.img, MaskROM loader & 4 MiB dual-copy FIT uboot.img..."
(
  cd "$SRC"
  ./scripts/fit.sh --ini-trust "$TRUST_INI" --ini-loader "$LOADER_INI" --spl-new --chip RK3562
)

IDBLOCK=""
for cand in "$RKBIN/idblock.img" "$SRC/idblock.img"; do
  if [ -s "$cand" ]; then
    IDBLOCK="$cand"
    break
  fi
done
LOADER_BIN="$(find "$SRC" "$RKBIN" -maxdepth 1 -type f -name 'rk3562*loader*.bin' -print -quit)"
[ -n "$IDBLOCK" ] || { echo "build-uboot: idblock.img was not generated" >&2; exit 1; }
[ -s "$LOADER_BIN" ] || { echo "build-uboot: rk3562 loader binary was not generated" >&2; exit 1; }
[ -s "$SRC/uboot.img" ] || { echo "build-uboot: uboot.img was not generated" >&2; exit 1; }

IDBLOCK_SIZE="$(wc -c < "$IDBLOCK")"
if [ "$IDBLOCK_SIZE" -gt $((512 * 1024)) ]; then
  echo "build-uboot: idblock.img exceeds 512 KiB redundant slot ($IDBLOCK_SIZE bytes)" >&2
  exit 1
fi

UBOOT_IMG_SIZE="$(wc -c < "$SRC/uboot.img")"
if [ "$UBOOT_IMG_SIZE" -ne $((4 * 1024 * 1024)) ]; then
  echo "build-uboot: unexpected uboot.img size: $UBOOT_IMG_SIZE (expected 4194304)" >&2
  exit 1
fi

# Verify BL31 and OP-TEE are present in the generated FIT.
"$SRC/tools/dumpimage" -l "$SRC/uboot.img" > "$OUT/uboot-fit.txt"
grep -q 'ARM Trusted Firmware' "$OUT/uboot-fit.txt" || { echo "build-uboot: BL31 missing from FIT" >&2; exit 1; }
grep -q 'OP-TEE' "$OUT/uboot-fit.txt" || { echo "build-uboot: OP-TEE missing from FIT" >&2; exit 1; }

# Assemble the 16 MiB pre-partition blob (disk LBA 64..32767 = 16,744,448 bytes):
#   blob sector 0     -> disk LBA 64    (primary idblock.img)
#   blob sector 1024  -> disk LBA 1088  (redundant idblock.img, +512 KiB)
#   blob sector 16320 -> disk LBA 16384 (4 MiB uboot.img FIT @ 8 MiB)
UBOOT_16M="$OUT/rk3562-uboot-16m.bin"
truncate -s $((16 * 1024 * 1024 - 64 * 512)) "$UBOOT_16M"
dd if="$IDBLOCK" of="$UBOOT_16M" bs=512 seek=0 conv=notrunc status=none
dd if="$IDBLOCK" of="$UBOOT_16M" bs=512 seek=1024 conv=notrunc status=none
dd if="$SRC/uboot.img" of="$UBOOT_16M" bs=512 seek=16320 conv=notrunc status=none

cp "$IDBLOCK" "$OUT/idblock.img"
cp "$LOADER_BIN" "$OUT/rk3562-download-loader.bin"
cp "$SRC/uboot.img" "$OUT/uboot.img"
cp "$SRC/u-boot-nodtb.bin" "$OUT/"
cp "$SRC/u-boot.dtb" "$OUT/"
cp "$SRC/spl/u-boot-spl.bin" "$OUT/"
cp "$SRC/.config" "$OUT/uboot-$MODE.config"

(
  cd "$OUT"
  sha256sum rk3562-uboot-16m.bin idblock.img uboot.img rk3562-download-loader.bin \
            u-boot-nodtb.bin u-boot.dtb u-boot-spl.bin > SHA256SUMS
)
echo "Built & packaged U-Boot ($MODE) artifacts in $OUT:"
ls -lh "$OUT"
cat "$OUT/SHA256SUMS"
