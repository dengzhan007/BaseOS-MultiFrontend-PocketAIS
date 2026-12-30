#!/bin/sh
# Stage a prebuilt FluxUI Pocket AIS bundle into work/<target>/fluxui/ for
# unified single-system rootfs packaging (/opt/fluxui/).
#
# Usage: ./tools/fetch-fluxui.sh [target]
# Environment overrides:
#   FLUXUI_BUNDLE_DIR=/path/to/fluxui             Copy from an extracted bundle directory
#   FLUXUI_BUNDLE_ZIP=/path/to/fluxui-pocket-ais.zip  Extract from a local zip archive
#   FLUXUI_RELEASE_URL=https://.../fluxui.zip     Download and extract from a release URL
#   BASEOS_WORK_DIR=/path/to/work                 Override work directory root (for tests)
#   BASEOS_ALLOW_MISSING_FLUXUI=1                 Exit 0 with notice if no bundle is supplied
set -eu

HERE="$(cd "$(dirname "$0")/.." && pwd)"
TARGET="${1:-pocket-ais}"
WORK_ROOT="${BASEOS_WORK_DIR:-$HERE/work}"
DEST="$WORK_ROOT/$TARGET/fluxui"

validate_bundle() {
  dir="$1"
  [ -f "$dir/bin/fluxui" ] && [ -f "$dir/config/platforms.toml" ]
}

stage_from_dir() {
  src="$1"
  if ! validate_bundle "$src"; then
    echo "fetch-fluxui: invalid FluxUI bundle directory (missing bin/fluxui or config/platforms.toml): $src" >&2
    exit 1
  fi
  rm -rf "$DEST"
  mkdir -p "$DEST"
  cp -a "$src/." "$DEST/"
  # Strip legacy multi-frontend wrapper files if staging from an older FluxUI ref.
  rm -rf "$DEST/launch.sh" "$DEST/baseos-frontend.conf" "$DEST/profiles"
  chmod 0755 "$DEST/bin/fluxui"
  [ ! -f "$DEST/bin/linksave" ] || chmod 0755 "$DEST/bin/linksave"
  echo "staged FluxUI bundle into $DEST ($(du -sh "$DEST" | cut -f1))"
}

stage_from_zip() {
  zip_path="$1"
  [ -s "$zip_path" ] || {
    echo "fetch-fluxui: zip not found or empty: $zip_path" >&2
    exit 1
  }
  command -v unzip >/dev/null 2>&1 || {
    echo "fetch-fluxui: unzip is required to extract $zip_path" >&2
    exit 1
  }
  tmp_dir="$(mktemp -d)"
  trap 'rm -rf "$tmp_dir"' EXIT
  unzip -q "$zip_path" -d "$tmp_dir"
  if validate_bundle "$tmp_dir/fluxui"; then
    stage_from_dir "$tmp_dir/fluxui"
  elif validate_bundle "$tmp_dir"; then
    stage_from_dir "$tmp_dir"
  else
    echo "fetch-fluxui: zip does not contain fluxui/bin/fluxui + config/platforms.toml: $zip_path" >&2
    exit 1
  fi
  rm -rf "$tmp_dir"
  trap - EXIT
}

if [ -n "${FLUXUI_BUNDLE_DIR:-}" ]; then
  stage_from_dir "$FLUXUI_BUNDLE_DIR"
  exit 0
fi

if [ -n "${FLUXUI_BUNDLE_ZIP:-}" ]; then
  stage_from_zip "$FLUXUI_BUNDLE_ZIP"
  exit 0
fi

if validate_bundle "$DEST"; then
  echo "reusing staged FluxUI bundle in $DEST ($(du -sh "$DEST" | cut -f1))"
  exit 0
fi

if [ -n "${FLUXUI_RELEASE_URL:-}" ]; then
  tmp_zip="$(mktemp)"
  trap 'rm -f "$tmp_zip"' EXIT
  echo "downloading FluxUI bundle from $FLUXUI_RELEASE_URL"
  curl -fsSL -o "$tmp_zip" "$FLUXUI_RELEASE_URL"
  stage_from_zip "$tmp_zip"
  rm -f "$tmp_zip"
  trap - EXIT
  exit 0
fi

if [ "${BASEOS_ALLOW_MISSING_FLUXUI:-0}" = "1" ]; then
  echo "fetch-fluxui: no FluxUI bundle supplied (BASEOS_ALLOW_MISSING_FLUXUI=1); skipping /opt/fluxui staging"
  exit 0
fi

echo "fetch-fluxui: no FluxUI bundle found. Set FLUXUI_BUNDLE_DIR, FLUXUI_BUNDLE_ZIP, FLUXUI_RELEASE_URL, or BASEOS_ALLOW_MISSING_FLUXUI=1." >&2
exit 1
