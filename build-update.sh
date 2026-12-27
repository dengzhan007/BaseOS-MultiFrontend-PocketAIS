#!/bin/sh
# Build the .aisupd A/B system-update payload from a composed RK3562 image.
# Usage: ./build-update.sh [target]
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-pocket-ais}"
WORK="$HERE/work/$TARGET"
IMAGE="$WORK/baseos-$TARGET.img"
[ -f "$IMAGE" ] || { echo "missing $IMAGE (run ./build-image.sh $TARGET)" >&2; exit 1; }

BASEOS_VERSION="$(tr -d ' \n' < "$HERE/VERSION")"
BASEOS_BUILD="${BASEOS_BUILD:-$(git -C "$HERE" describe --always --dirty 2>/dev/null || echo dev)}"
OUT="$WORK/baseos-$TARGET-$BASEOS_VERSION.aisupd"

UIMAGE="$WORK/uImage.lz4"
if [ -f "$UIMAGE" ]; then
	python3 "$HERE/tools/mkupdate.py" --uimage "$UIMAGE" "$IMAGE" "$TARGET" "$BASEOS_VERSION" "$BASEOS_BUILD" "$OUT"
else
	python3 "$HERE/tools/mkupdate.py" "$IMAGE" "$TARGET" "$BASEOS_VERSION" "$BASEOS_BUILD" "$OUT"
fi
echo "Copy $(basename "$OUT") to the root of the BASEOS partition and reboot."
