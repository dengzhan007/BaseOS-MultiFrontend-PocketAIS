#!/bin/sh
# Build full release artifacts for AISLPC Pocket AIS (RK3562):
#   work/<target>/fluxos-<target>-<version>.img.zip   (flash once to TF card)
#   work/<target>/fluxos-<target>-<version>.aisupd    (A/B in-place update)
#
# Usage: ./build-all.sh [target ...]
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
TARGETS="$*"
[ -n "$TARGETS" ] || TARGETS="$(python3 "$HERE/tools/device_profile.py" list)"

VERSION="$(tr -d ' \n' < "$HERE/VERSION")"
[ -n "$VERSION" ] || { echo "VERSION is empty" >&2; exit 1; }
command -v zip >/dev/null 2>&1 || { echo "zip is required to package images" >&2; exit 1; }

# Pin FLUXOS_BUILD (and legacy BASEOS_BUILD) once across rootfs and update packaging so both match.
export FLUXOS_BUILD="${FLUXOS_BUILD:-${BASEOS_BUILD:-$(git -C "$HERE" describe --always --dirty 2>/dev/null || echo dev)}}"
export BASEOS_BUILD="$FLUXOS_BUILD"

# Build shared static aarch64 tools if missing or stale.
TOOLS="$HERE/work/tools"
NEED_TOOLS=0
for bin in busybox e2fsck gptgrow gptslot boot-clock baseos-boot-anim fbsplash baseos-control-center; do
  [ -x "$TOOLS/$bin" ] || NEED_TOOLS=1
done
if [ "$NEED_TOOLS" -eq 1 ] || [ ! -f "$TOOLS/.stamp" ] || ! "$HERE/tools/tools-stamp.sh" | cmp -s - "$TOOLS/.stamp"; then
  "$HERE/build-tools.sh"
else
  echo "Reusing shared tools in $TOOLS"
fi

for target in $TARGETS; do
  echo
  echo "=============================== $target ($VERSION / $FLUXOS_BUILD)"
  "$HERE/tools/fetch-rk3562-firmware.sh" "$target"
  if [ "${FLUXOS_SKIP_USR_LIB:-${BASEOS_SKIP_USR_LIB:-0}}" != "1" ]; then
    "$HERE/build-usr-lib.sh" "$target"
  fi
  "$HERE/build-rootfs.sh" "$target"
  "$HERE/build-image.sh" "$target"
  "$HERE/build-update.sh" "$target"

  work="$HERE/work/$target"
  archive="$work/fluxos-$target-$VERSION.img.zip"
  rm -f "$archive"
  zip -q -j -X "$archive" "$work/fluxos-$target.img"
  echo "packaged $(basename "$archive")"
done

echo
echo "=== release artifacts for $VERSION ==="
for target in $TARGETS; do
  work="$HERE/work/$target"
  for artifact in "fluxos-$target-$VERSION.img.zip" "fluxos-$target-$VERSION.aisupd"; do
    [ -f "$work/$artifact" ] || continue
    printf "  %-48s %s\n" "$artifact" "$(du -h "$work/$artifact" | cut -f1)"
  done
done

echo
echo "=== SHA-256 ==="
for target in $TARGETS; do
  work="$HERE/work/$target"
  for artifact in "fluxos-$target-$VERSION.img.zip" "fluxos-$target-$VERSION.aisupd"; do
    path="$work/$artifact"
    [ -f "$path" ] || continue
    if command -v sha256sum >/dev/null 2>&1; then
      sum="$(sha256sum "$path" | cut -d' ' -f1)"
    else
      sum="$(shasum -a 256 "$path" | cut -d' ' -f1)"
    fi
    printf "  %s  %s\n" "$sum" "$artifact"
  done
done
