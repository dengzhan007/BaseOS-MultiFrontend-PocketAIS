#!/bin/sh
# Build the .aisupd A/B system-update payload from a composed RK3562 image.
# Usage: ./build-update.sh [target]
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-pocket-ais}"
WORK="$HERE/work/$TARGET"
IMAGE="$WORK/fluxos-$TARGET.img"
[ -f "$IMAGE" ] || IMAGE="$WORK/baseos-$TARGET.img"
[ -f "$IMAGE" ] || { echo "missing $IMAGE (run ./build-image.sh $TARGET)" >&2; exit 1; }

FLUXOS_VERSION="$(tr -d ' \n' < "$HERE/VERSION")"
FLUXOS_BUILD="${FLUXOS_BUILD:-${BASEOS_BUILD:-$(git -C "$HERE" describe --always --dirty 2>/dev/null || echo dev)}}"
OUT="$WORK/fluxos-$TARGET-$FLUXOS_VERSION.aisupd"

UIMAGE="$WORK/uImage.lz4"
BOOTFIT="$WORK/boot.fit"
set --
[ -f "$UIMAGE" ] && set -- "$@" --uimage "$UIMAGE"
[ -f "$BOOTFIT" ] && set -- "$@" --bootfit "$BOOTFIT"
python3 "$HERE/tools/mkupdate.py" "$@" "$IMAGE" "$TARGET" "$FLUXOS_VERSION" "$FLUXOS_BUILD" "$OUT"
echo "Copy $(basename "$OUT") to the root of the TF card data partition (BASEOS-AIS) and reboot."
