#!/bin/sh
# Build work/<target>/usr-lib/usr-lib.sqfs (ARM64 shared runtime + Mali-G52 Bifrost)
# plus usr-share-alsa.tar, usr-sbin-wifi.tar, baseos-hwtest, and ld.so.cache
# for AISLPC Pocket AIS (RK3562).
#
# Runs natively on an arm64 Debian/Ubuntu host (such as GitHub Actions
# ubuntu-24.04-arm) without Docker or root privileges.
#
# Usage: ./build-usr-lib.sh [target]
# Optional environment variables:
#   BASEOS_FORCE_USR_LIB=1   Rebuild even when cached stamp matches
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-pocket-ais}"
WORK="$HERE/work/$TARGET"
OUT_DIR="$WORK/usr-lib"
OUT_SQFS="$OUT_DIR/usr-lib.sqfs"
OUT_ALSA="$OUT_DIR/usr-share-alsa.tar"
OUT_WIFI_BINS="$OUT_DIR/usr-sbin-wifi.tar"
OUT_BT_BINS="$OUT_DIR/usr-sbin-bt.tar"
OUT_HWTEST="$OUT_DIR/baseos-hwtest"
OUT_CACHE="$OUT_DIR/ld.so.cache"
STAMP_FILE="$OUT_DIR/.stamp"

LIBMALI_NAME="libmali-bifrost-g52-g29p1.so"
LIBMALI_URL="https://raw.githubusercontent.com/llj503/dArkOS4RK3562/main/rootfs/usr/lib/aarch64-linux-gnu/${LIBMALI_NAME}"
LIBMALI_SHA256="605e3a5caf1be62bb48d97b1168434257355d56db5e3be9b515cfa742c173118"
LIBMALI_FILE="$OUT_DIR/$LIBMALI_NAME"

mkdir -p "$OUT_DIR"

SCRIPT_HASH="$(cat "$0" "$HERE/src/baseos-hwtest.c" | sha256sum | cut -d' ' -f1)"
if [ "${BASEOS_FORCE_USR_LIB:-0}" != "1" ] \
   && [ -s "$OUT_SQFS" ] \
   && [ -s "$OUT_ALSA" ] \
   && [ -s "$OUT_WIFI_BINS" ] \
   && [ -s "$OUT_BT_BINS" ] \
   && [ -x "$OUT_HWTEST" ] \
   && [ -f "$STAMP_FILE" ] \
   && [ "$(cat "$STAMP_FILE")" = "$SCRIPT_HASH" ]; then
  echo "Reusing cached $OUT_SQFS ($(du -h "$OUT_SQFS" | cut -f1))"
  exit 0
fi

for cmd in apt-cache apt-get dpkg-deb mksquashfs readelf python3 curl tar gcc; do
  command -v "$cmd" >/dev/null 2>&1 || {
    echo "build-usr-lib: required tool missing: $cmd" >&2
    exit 1
  }
done

HOST_ARCH="$(dpkg --print-architecture 2>/dev/null || uname -m)"
case "$HOST_ARCH" in
  arm64|aarch64) ;;
  *)
    echo "build-usr-lib: requires native arm64/aarch64 host (got $HOST_ARCH)" >&2
    exit 1
    ;;
esac

# 1. Fetch & verify Mali-G52 Bifrost userspace binary matching dArkOS4RK3562 Linux 5.10.226.
need_mali=1
if [ -s "$LIBMALI_FILE" ]; then
  got_sha="$(sha256sum "$LIBMALI_FILE" | cut -d' ' -f1)"
  if [ "$got_sha" = "$LIBMALI_SHA256" ]; then
    need_mali=0
  else
    echo "build-usr-lib: cached $LIBMALI_NAME checksum mismatch ($got_sha), re-downloading" >&2
    rm -f "$LIBMALI_FILE"
  fi
fi
if [ "$need_mali" -eq 1 ]; then
  echo "Fetching $LIBMALI_NAME from dArkOS4RK3562..."
  curl -fsSL --retry 3 --retry-delay 2 -o "$LIBMALI_FILE.tmp" "$LIBMALI_URL"
  got_sha="$(sha256sum "$LIBMALI_FILE.tmp" | cut -d' ' -f1)"
  if [ "$got_sha" != "$LIBMALI_SHA256" ]; then
    rm -f "$LIBMALI_FILE.tmp"
    echo "build-usr-lib: SHA-256 mismatch for $LIBMALI_NAME (got $got_sha)" >&2
    exit 1
  fi
  mv "$LIBMALI_FILE.tmp" "$LIBMALI_FILE"
fi

TMP="$WORK/.usr-lib-tmp"
rm -rf "$TMP"
mkdir -p "$TMP/debs" "$TMP/extract" "$TMP/fakeroot/etc" "$TMP/fakeroot/usr/lib/aarch64-linux-gnu"
trap 'rm -rf "$TMP"' EXIT

# 2. Resolve ARM64 runtime library packages (Ubuntu 24.04 t64 & Debian/Ubuntu compatible).
PKG_LIST="$TMP/packages.txt"
python3 - "$PKG_LIST" <<'PYEOF'
import subprocess
import sys

out_path = sys.argv[1]

# Each entry is (required, [candidate_pkg_names...])
SEED_GROUPS = [
    # Core C/C++ runtime
    (True, ["libc6"]),
    (True, ["libstdc++6"]),
    (True, ["libgcc-s1"]),
    (True, ["libatomic1"]),
    (True, ["libgomp1"]),
    # DRM / input / udev / wayland client
    (True, ["libdrm2"]),
    (True, ["libudev1"]),
    (True, ["libinput10"]),
    (True, ["libevdev2"]),
    (True, ["libmtdev1t64", "libmtdev1"]),
    (True, ["libxkbcommon0"]),
    (True, ["libwayland-client0"]),
    (True, ["libwayland-cursor0"]),
    (True, ["libwayland-server0"]),
    (True, ["libwayland-egl1"]),
    # SDL2 stack
    (True, ["libsdl2-2.0-0"]),
    (True, ["libsdl2-image-2.0-0"]),
    (True, ["libsdl2-ttf-2.0-0"]),
    (True, ["libsdl2-mixer-2.0-0"]),
    # Audio
    (True, ["libasound2t64", "libasound2"]),
    (True, ["libasound2-data"]),
    (True, ["libsamplerate0"]),
    (True, ["libflac12t64", "libflac12", "libflac8"]),
    (True, ["libogg0"]),
    (True, ["libvorbis0a"]),
    (True, ["libvorbisfile3"]),
    (True, ["libopus0"]),
    (True, ["libopusfile0"]),
    (True, ["libmpg123-0t64", "libmpg123-0"]),
    (False, ["libmodplug1"]),
    (False, ["libopenal1"]),
    # Fonts & images
    (True, ["libfreetype6"]),
    (True, ["libfontconfig1"]),
    (True, ["libharfbuzz0b"]),
    (True, ["libpng16-16t64", "libpng16-16"]),
    (True, ["libjpeg-turbo8", "libjpeg62-turbo"]),
    (True, ["libwebp7"]),
    (True, ["libwebpdemux2"]),
    (True, ["libtiff6", "libtiff5"]),
    # Compression / data / crypto / network
    (True, ["zlib1g"]),
    (True, ["libbz2-1.0"]),
    (True, ["liblzma5"]),
    (True, ["libzstd1"]),
    (True, ["liblz4-1"]),
    (True, ["libexpat1"]),
    (True, ["libxml2"]),
    (True, ["libsqlite3-0"]),
    (True, ["libffi8"]),
    (True, ["libpcre2-8-0"]),
    (True, ["libglib2.0-0t64", "libglib2.0-0"]),
    (True, ["libdbus-1-3"]),
    (True, ["libssl3t64", "libssl3"]),
    (True, ["libcurl4t64", "libcurl4"]),
    (False, ["libzip4t64", "libzip4"]),
    (False, ["libminizip1t64", "libminizip1"]),
    (True, ["libncursesw6"]),
    (True, ["libtinfo6"]),
    # Wi-Fi userspace (wpa_supplicant, wpa_cli, iw) & ALSA tools (amixer, aplay)
    (True, ["wpasupplicant"]),
    (True, ["iw"]),
    (True, ["alsa-utils"]),
    # Bluetooth userspace (D-Bus system daemon + system.conf + BlueZ bluetoothd/bluetoothctl/hciattach/btattach)
    (True, ["dbus-daemon"]),
    (True, ["dbus-system-bus-common", "dbus"]),
    (False, ["dbus-bin"]),
    (True, ["bluez"]),
    (False, ["rfkill"]),
]

# Mesa/GL/EGL/GBM/Vulkan MUST be excluded so libmali owns EGL/GLES/GBM.
# Non-library OS/desktop bloat is also pruned to keep usr-lib.sqfs compact.
PRUNE_EXACT = {
    "base-files", "base-passwd", "bash", "dash", "coreutils", "dpkg",
    "debconf", "debconf-2.0", "perl", "perl-base", "tzdata", "locales",
    "systemd", "udev", "ca-certificates", "openssl",
    "libasound2-plugins", "xkb-data", "iso-codes", "shared-mime-info",
    "media-types", "sensible-utils", "ucf", "adduser", "passwd",
    "init-system-helpers", "lsb-base", "ncurses-base", "ncurses-bin",
    "libegl-mesa0", "libegl1", "libgles2", "libgles1", "libgl1",
    "libgl1-mesa-dri", "libglx-mesa0", "libglx0", "libglapi-mesa",
    "libgbm1", "libglvnd0", "libopengl0", "libvulkan1",
    "mesa-vulkan-drivers", "libopenal-data", "fontconfig-config",
    "libwacom-common", "libwacom-bin", "libglib2.0-data",
}

PRUNE_PREFIXES = (
    "perl-modules", "python3", "fonts-", "adwaita-", "hicolor-", "xdg-",
    "pulseaudio", "pipewire", "wireplumber", "fluid-soundfont",
    "timgm6mb-soundfont", "soundfont-", "libllvm", "libclang", "libclc",
    "libz3-", "libqt5", "libqt6", "libgtk", "mesa-", "libgl1-", "libegl-",
    "libgles", "libvulkan", "gcc-", "libsemanage",
)

def is_pruned(pkg: str) -> bool:
    pkg = pkg.split(":")[0]
    if pkg in PRUNE_EXACT:
        return True
    return any(pkg.startswith(p) for p in PRUNE_PREFIXES)

_exists_cache = {}
def pkg_exists(pkg: str) -> bool:
    if pkg in _exists_cache:
        return _exists_cache[pkg]
    r = subprocess.run(
        ["apt-cache", "show", pkg],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    ok = (r.returncode == 0)
    _exists_cache[pkg] = ok
    return ok

seeds = []
for required, candidates in SEED_GROUPS:
    chosen = None
    for cand in candidates:
        if pkg_exists(cand):
            chosen = cand
            break
    if chosen is None:
        if required:
            print(f"::error::build-usr-lib missing required package: {candidates}")
            sys.exit(f"build-usr-lib: none of required packages found: {candidates}")
        continue
    seeds.append(chosen)

resolved = set()
queue = list(seeds)

while queue:
    pkg = queue.pop(0)
    pkg = pkg.split(":")[0]
    if pkg in resolved or is_pruned(pkg):
        continue
    if not pkg_exists(pkg):
        continue
    resolved.add(pkg)

    proc = subprocess.run(
        [
            "apt-cache", "depends",
            "--no-recommends", "--no-suggests",
            "--no-conflicts", "--no-breaks",
            "--no-replaces", "--no-enhances",
            pkg,
        ],
        capture_output=True,
        text=True,
        check=True,
    )
    # Group '|' alternatives so we only pull the first non-pruned concrete candidate.
    alt_group = []
    def flush_group():
        if not alt_group:
            return
        for cand in alt_group:
            c = cand.split(":")[0]
            if c.startswith("<"):
                continue
            if is_pruned(c):
                return  # alternative satisfied by pruned/Mali/OS component
            if pkg_exists(c):
                if c not in resolved:
                    queue.append(c)
                return

    for line in proc.stdout.splitlines():
        s = line.strip()
        if s.startswith("|Depends:") or s.startswith("|PreDepends:"):
            target = s.split(":", 1)[1].strip()
            alt_group.append(target)
        elif s.startswith("Depends:") or s.startswith("PreDepends:"):
            target = s.split(":", 1)[1].strip()
            alt_group.append(target)
            flush_group()
            alt_group = []
        else:
            if alt_group:
                flush_group()
                alt_group = []
    if alt_group:
        flush_group()

with open(out_path, "w") as f:
    for p in sorted(resolved):
        f.write(p + "\n")

print(f"Resolved {len(resolved)} arm64 runtime packages.")
PYEOF

# 3. Download and extract all resolved .deb packages rootlessly.
echo "Downloading $(wc -l < "$PKG_LIST") arm64 packages..."
(
  cd "$TMP/debs"
  xargs -r apt-get download < "$PKG_LIST" >/dev/null
)

for deb in "$TMP/debs"/*.deb; do
  [ -f "$deb" ] || continue
  dpkg-deb -x "$deb" "$TMP/extract"
done

# 4. Copy multiarch shared libraries into stage/aarch64-linux-gnu.
STAGE="$TMP/fakeroot/usr/lib"
MLIB="$STAGE/aarch64-linux-gnu"
for src in "$TMP/extract/lib/aarch64-linux-gnu" "$TMP/extract/usr/lib/aarch64-linux-gnu"; do
  [ -d "$src" ] || continue
  cp -a "$src/." "$MLIB/"
done

# Save /usr/share/alsa (from libasound2-data) for rootfs installation.
if [ -d "$TMP/extract/usr/share/alsa" ]; then
  tar --sort=name --mtime="@0" --owner=0 --group=0 --numeric-owner \
    -cf "$OUT_ALSA" -C "$TMP/extract/usr/share" alsa
else
  echo "::error::build-usr-lib missing /usr/share/alsa from libasound2-data"
  echo "build-usr-lib: missing /usr/share/alsa from libasound2-data" >&2
  exit 1
fi

# Save Wi-Fi userspace binaries (wpa_supplicant, wpa_cli, wpa_passphrase, iw) for rootfs.
WIFI_STAGE="$TMP/wifi-bins"
mkdir -p "$WIFI_STAGE/sbin" "$WIFI_STAGE/bin"
for bin in wpa_supplicant wpa_cli iw; do
  found=""
  for dir in "$TMP/extract/sbin" "$TMP/extract/usr/sbin" "$TMP/extract/bin" "$TMP/extract/usr/bin"; do
    if [ -f "$dir/$bin" ]; then
      found="$dir/$bin"
      break
    fi
  done
  if [ -z "$found" ]; then
    echo "::error::build-usr-lib missing Wi-Fi binary: $bin"
    echo "build-usr-lib: missing Wi-Fi binary: $bin" >&2
    exit 1
  fi
  install -m 0755 "$found" "$WIFI_STAGE/sbin/$bin"
done
for dir in "$TMP/extract/usr/bin" "$TMP/extract/bin" "$TMP/extract/sbin" "$TMP/extract/usr/sbin"; do
  if [ -f "$dir/wpa_passphrase" ]; then
    install -m 0755 "$dir/wpa_passphrase" "$WIFI_STAGE/bin/wpa_passphrase"
    break
  fi
done
# Save ALSA userspace binaries (amixer, aplay) for RK817 routing & playback.
for bin in amixer aplay; do
  found=""
  for dir in "$TMP/extract/usr/bin" "$TMP/extract/bin" "$TMP/extract/usr/sbin" "$TMP/extract/sbin"; do
    if [ -f "$dir/$bin" ]; then
      found="$dir/$bin"
      break
    fi
  done
  if [ -z "$found" ]; then
    echo "::error::build-usr-lib missing ALSA binary: $bin"
    echo "build-usr-lib: missing ALSA binary: $bin" >&2
    exit 1
  fi
  install -m 0755 "$found" "$WIFI_STAGE/bin/$bin"
done
tar --sort=name --mtime="@0" --owner=0 --group=0 --numeric-owner \
  -cf "$OUT_WIFI_BINS" -C "$WIFI_STAGE" .

# Save Bluetooth & D-Bus userspace binaries and system bus configs for rootfs.
BT_STAGE="$TMP/bt-bins"
mkdir -p "$BT_STAGE/usr/bin" "$BT_STAGE/usr/sbin" "$BT_STAGE/usr/libexec/bluetooth" \
  "$BT_STAGE/usr/share/dbus-1/system.d" "$BT_STAGE/etc/dbus-1/system.d" "$BT_STAGE/etc/bluetooth"
for bin in dbus-daemon bluetoothctl; do
  found=""
  for dir in "$TMP/extract/usr/bin" "$TMP/extract/bin" "$TMP/extract/usr/sbin" "$TMP/extract/sbin"; do
    if [ -f "$dir/$bin" ]; then
      found="$dir/$bin"
      break
    fi
  done
  if [ -z "$found" ]; then
    echo "::error::build-usr-lib missing Bluetooth/D-Bus binary: $bin"
    echo "build-usr-lib: missing Bluetooth/D-Bus binary: $bin" >&2
    exit 1
  fi
  install -m 0755 "$found" "$BT_STAGE/usr/bin/$bin"
done
for bin in dbus-uuidgen btattach hciattach hciconfig btmgmt rfkill; do
  for dir in "$TMP/extract/usr/bin" "$TMP/extract/bin" "$TMP/extract/usr/sbin" "$TMP/extract/sbin"; do
    if [ -f "$dir/$bin" ]; then
      install -m 0755 "$dir/$bin" "$BT_STAGE/usr/bin/$bin"
      break
    fi
  done
done
BTD_BIN=""
for cand in \
  "$TMP/extract/usr/libexec/bluetooth/bluetoothd" \
  "$TMP/extract/usr/lib/bluetooth/bluetoothd" \
  "$TMP/extract/usr/sbin/bluetoothd"; do
  if [ -f "$cand" ]; then
    BTD_BIN="$cand"
    break
  fi
done
if [ -z "$BTD_BIN" ]; then
  echo "::error::build-usr-lib missing bluetoothd binary"
  echo "build-usr-lib: missing bluetoothd binary" >&2
  exit 1
fi
install -m 0755 "$BTD_BIN" "$BT_STAGE/usr/libexec/bluetooth/bluetoothd"
for cfg in "$TMP/extract/usr/share/dbus-1/system.conf" "$TMP/extract/etc/dbus-1/system.conf"; do
  if [ -f "$cfg" ]; then
    install -m 0644 "$cfg" "$BT_STAGE/usr/share/dbus-1/system.conf"
    ln -sf /usr/share/dbus-1/system.conf "$BT_STAGE/etc/dbus-1/system.conf"
    break
  fi
done
if [ ! -s "$BT_STAGE/usr/share/dbus-1/system.conf" ]; then
  echo "::error::build-usr-lib missing /usr/share/dbus-1/system.conf (check dbus-system-bus-common)"
  echo "build-usr-lib: missing /usr/share/dbus-1/system.conf" >&2
  exit 1
fi
for d in "$TMP/extract/usr/share/dbus-1/system.d" "$TMP/extract/etc/dbus-1/system.d"; do
  [ -d "$d" ] && cp -a "$d/." "$BT_STAGE/usr/share/dbus-1/system.d/" 2>/dev/null || true
done
if [ ! -s "$BT_STAGE/usr/share/dbus-1/system.d/bluetooth.conf" ]; then
  echo "::error::build-usr-lib missing /usr/share/dbus-1/system.d/bluetooth.conf from bluez"
  echo "build-usr-lib: missing /usr/share/dbus-1/system.d/bluetooth.conf" >&2
  exit 1
fi
if [ -f "$TMP/extract/etc/bluetooth/main.conf" ]; then
  install -m 0644 "$TMP/extract/etc/bluetooth/main.conf" "$BT_STAGE/etc/bluetooth/main.conf"
fi
tar --sort=name --mtime="@0" --owner=0 --group=0 --numeric-owner \
  -cf "$OUT_BT_BINS" -C "$BT_STAGE" .

# Compile lightweight dynamic ARM64 GPU/ALSA hardware self-test binary.
gcc -O2 -Wall -Wextra -o "$OUT_HWTEST" "$HERE/src/baseos-hwtest.c" -ldl -lm

# 5. Strip Mesa GL/EGL/GBM and non-runtime dev/tool files (keep real libwayland-egl1 for SDL2).
rm -rf \
  "$MLIB"/libEGL* "$MLIB"/libGLES* "$MLIB"/libGL.so* "$MLIB"/libGLX* \
  "$MLIB"/libGLdispatch* "$MLIB"/libOpenGL* "$MLIB"/libgbm* \
  "$MLIB"/libglapi* \
  "$MLIB"/pkgconfig "$MLIB"/cmake "$MLIB"/systemd "$MLIB"/udev \
  "$MLIB"/dri "$MLIB"/vdpau "$MLIB"/va "$MLIB"/gstreamer-* \
  "$MLIB"/perl* "$MLIB"/python*
find "$MLIB" -type f \( -name '*.a' -o -name '*.la' \) -delete

# 6. Install Mali-G52 Bifrost g29p1 binary and full EGL/GLES/GBM symlink layout
#    (matching llj503/dArkOS4RK3562/scripts/sync_image.sh).
install -m 0644 "$LIBMALI_FILE" "$MLIB/$LIBMALI_NAME"
ln -sf "$LIBMALI_NAME" "$MLIB/libMali.so"
ln -sf "$LIBMALI_NAME" "$MLIB/libmali.so"
ln -sf "$LIBMALI_NAME" "$MLIB/libmali.so.1"
for sym in \
  libEGL.so libEGL.so.1 libEGL.so.1.1.0 \
  libGLES_CM.so libGLES_CM.so.1 \
  libGLESv1_CM.so libGLESv1_CM.so.1 libGLESv1_CM.so.1.1.0 \
  libGLESv2.so libGLESv2.so.2 libGLESv2.so.2.0.0 libGLESv2.so.2.1.0 \
  libGLESv3.so libGLESv3.so.3 \
  libgbm.so libgbm.so.1 libgbm.so.1.0.0 \
  libOpenCL.so libMaliOpenCL.so; do
  ln -sf libMali.so "$MLIB/$sym"
done

# Top-level /usr/lib compatibility symlinks.
ln -sf aarch64-linux-gnu/ld-linux-aarch64.so.1 "$STAGE/ld-linux-aarch64.so.1"
for sym in libEGL.so libEGL.so.1 libGLESv2.so libGLESv2.so.2 libgbm.so libgbm.so.1 libmali.so libmali.so.1; do
  ln -sf "aarch64-linux-gnu/$sym" "$STAGE/$sym"
done

# 7. Verify ELF DT_NEEDED closure across all staged shared libraries.
python3 - "$MLIB" <<'PYEOF'
import os
import re
import subprocess
import sys

mlib = sys.argv[1]
needed_re = re.compile(r"\(NEEDED\)\s+Shared library:\s+\[([^\]]+)\]")

# Collect all present library filenames/symlinks in aarch64-linux-gnu.
present = set()
for entry in os.listdir(mlib):
    full = os.path.join(mlib, entry)
    if os.path.exists(full):
        present.add(entry)

# Also check subdirectories like pulseaudio/ or alsa-lib/ if any.
for entry in os.listdir(mlib):
    full = os.path.join(mlib, entry)
    if os.path.isdir(full) and not os.path.islink(full):
        for sub in os.listdir(full):
            if os.path.exists(os.path.join(full, sub)):
                present.add(sub)

# Verify key libraries exist.
required_libs = [
    "ld-linux-aarch64.so.1",
    "libc.so.6",
    "libm.so.6",
    "libstdc++.so.6",
    "libdrm.so.2",
    "libmali.so.1",
    "libEGL.so.1",
    "libGLESv2.so.2",
    "libgbm.so.1",
    "libwayland-egl.so.1",
    "libSDL2-2.0.so.0",
    "libSDL2_image-2.0.so.0",
    "libSDL2_ttf-2.0.so.0",
    "libSDL2_mixer-2.0.so.0",
    "libasound.so.2",
    "libfreetype.so.6",
    "libcurl.so.4",
    "libssl.so.3",
]
missing_req = [lib for lib in required_libs if lib not in present]
if missing_req:
    print(f"::error::build-usr-lib missing required libs: {', '.join(missing_req)}")
    sys.exit(f"build-usr-lib: missing required libraries: {', '.join(missing_req)}")

# Check DT_NEEDED for every ELF .so directly in aarch64-linux-gnu.
missing = {}
checked = 0
for entry in sorted(os.listdir(mlib)):
    full = os.path.join(mlib, entry)
    if os.path.islink(full) or not os.path.isfile(full):
        continue
    if ".so" not in entry:
        continue
    with open(full, "rb") as f:
        if f.read(4) != b"\x7fELF":
            continue
    checked += 1
    out = subprocess.check_output(["readelf", "-d", full], text=True, errors="replace")
    for m in needed_re.finditer(out):
        dep = m.group(1)
        if dep not in present:
            missing.setdefault(dep, []).append(entry)

if missing:
    summary = "; ".join(f"{dep} ({','.join(users[:2])})" for dep, users in sorted(missing.items())[:12])
    print(f"::error::build-usr-lib unresolved DT_NEEDED: {summary}")
    print("build-usr-lib: UNRESOLVED DT_NEEDED dependencies:", file=sys.stderr)
    for dep, users in sorted(missing.items()):
        print(f"  {dep}  (needed by: {', '.join(users[:5])})", file=sys.stderr)
    sys.exit(1)

print(f"ELF DT_NEEDED closure OK: checked {checked} shared libraries, 0 unresolved.")
PYEOF

# Native arm64 dynamic-linker smoke check on critical frontend libraries.
LD_SO="$MLIB/ld-linux-aarch64.so.1"
LIB_PATH="$MLIB"
for d in "$MLIB"/*/; do
  if [ -d "$d" ]; then
    LIB_PATH="$LIB_PATH:${d%/}"
  fi
done
for so in libmali.so.1 libSDL2-2.0.so.0 libSDL2_image-2.0.so.0 libSDL2_ttf-2.0.so.0 libSDL2_mixer-2.0.so.0 libasound.so.2 libfreetype.so.6 libcurl.so.4 libssl.so.3; do
  if "$LD_SO" --inhibit-cache --library-path "$LIB_PATH" --list "$MLIB/$so" | grep -q "not found"; then
    miss="$("$LD_SO" --inhibit-cache --library-path "$LIB_PATH" --list "$MLIB/$so" | grep "not found" | tr '\n' ';')"
    echo "::error::build-usr-lib ld.so missing for $so: $miss"
    echo "build-usr-lib: ld-linux-aarch64.so.1 reported missing dep for $so:" >&2
    "$LD_SO" --inhibit-cache --library-path "$LIB_PATH" --list "$MLIB/$so" >&2
    exit 1
  fi
done
for bin in "$WIFI_STAGE/sbin/wpa_supplicant" "$WIFI_STAGE/sbin/iw" "$WIFI_STAGE/bin/amixer" "$WIFI_STAGE/bin/aplay" "$BT_STAGE/usr/bin/dbus-daemon" "$BT_STAGE/usr/libexec/bluetooth/bluetoothd" "$BT_STAGE/usr/bin/bluetoothctl" "$OUT_HWTEST"; do
  if "$LD_SO" --inhibit-cache --library-path "$LIB_PATH" --list "$bin" | grep -q "not found"; then
    miss="$("$LD_SO" --inhibit-cache --library-path "$LIB_PATH" --list "$bin" | grep "not found" | tr '\n' ';')"
    echo "::error::build-usr-lib ld.so missing for $(basename "$bin"): $miss"
    echo "build-usr-lib: ld-linux-aarch64.so.1 reported missing dep for $bin:" >&2
    "$LD_SO" --inhibit-cache --library-path "$LIB_PATH" --list "$bin" >&2
    exit 1
  fi
done
echo "Native ld-linux-aarch64.so.1 --list check OK for all core libraries and Wi-Fi/hwtest binaries."

# 8. Generate /etc/ld.so.cache if chroot/ldconfig is permitted (sudo or userns).
FAKEROOT="$TMP/fakeroot"
cat > "$FAKEROOT/etc/ld.so.conf" <<'EOF'
/usr/lib/aarch64-linux-gnu
/usr/lib
EOF
rm -f "$OUT_CACHE"
if [ -x /sbin/ldconfig ]; then
  if sudo -n true 2>/dev/null; then
    sudo /sbin/ldconfig -r "$FAKEROOT" -C /etc/ld.so.cache 2>/dev/null || true
    [ -s "$FAKEROOT/etc/ld.so.cache" ] && sudo cp "$FAKEROOT/etc/ld.so.cache" "$OUT_CACHE" && sudo chown "$(id -u):$(id -g)" "$OUT_CACHE" || true
  elif command -v unshare >/dev/null 2>&1; then
    unshare -r /sbin/ldconfig -r "$FAKEROOT" -C /etc/ld.so.cache 2>/dev/null || true
    [ -s "$FAKEROOT/etc/ld.so.cache" ] && cp "$FAKEROOT/etc/ld.so.cache" "$OUT_CACHE" || true
  fi
fi
if [ -s "$OUT_CACHE" ]; then
  echo "Generated ld.so.cache ($(wc -c < "$OUT_CACHE") bytes)"
else
  echo "Note: ld.so.cache skipped (default multiarch search path will be used at runtime)"
fi

# 9. Pack deterministic LZ4-HC compressed squashfs image with boot-order -sort
#    so early-boot shared libraries sit contiguously at the front for fast
#    sequential readahead and minimal CPU decompression overhead during dlopen.
SORT_FILE="$TMP/sqfs-sort.txt"
: > "$SORT_FILE"
_prio=-1000
# Keep FluxUI's actual cold-boot dlopen working set strictly at the front so
# sequential readahead covers ld.so/libc/libdrm/libmali/libSDL2 and its direct
# deps before secondary libs (SDL2_image/ttf/mixer, freetype, harfbuzz, image
# codecs) that are not opened during FluxUI cold boot.
for _lib in \
  ld-linux-aarch64.so.1 \
  libc.so.6 \
  libm.so.6 \
  libgcc_s.so.1 \
  libstdc++.so.6 \
  libdrm.so.2 \
  "$LIBMALI_NAME" \
  libSDL2-2.0.so.0 \
  libwayland-client.so.0 \
  libwayland-egl.so.1 \
  libwayland-cursor.so.0 \
  libxkbcommon.so.0 \
  libudev.so.1 \
  libdbus-1.so.3 \
  libasound.so.2 \
  libinput.so.10 \
  libevdev.so.2 \
  libz.so.1 \
  libSDL2_image-2.0.so.0 \
  libSDL2_ttf-2.0.so.0 \
  libSDL2_mixer-2.0.so.0 \
  libfreetype.so.6 \
  libharfbuzz.so.0 \
  libpng16.so.16 \
  libjpeg.so.8 \
  libwebp.so.7; do
  if [ -e "$MLIB/$_lib" ]; then
    _real="$(realpath -m --relative-to="$STAGE" "$MLIB/$_lib" 2>/dev/null || echo "aarch64-linux-gnu/$_lib")"
    printf '%s %d\n' "$_real" "$_prio" >> "$SORT_FILE"
    _prio=$((_prio + 10))
  fi
done
echo "Packing $OUT_SQFS (uncompressed $(du -sh "$STAGE" | cut -f1), $(wc -l < "$SORT_FILE") boot-sorted libs)..."
mksquashfs "$STAGE" "$OUT_SQFS.tmp" \
  -comp lz4 -Xhc -sort "$SORT_FILE" -noappend -all-root -no-progress >/dev/null
mv "$OUT_SQFS.tmp" "$OUT_SQFS"

SQFS_MB="$(du -m "$OUT_SQFS" | cut -f1)"
echo "Built $OUT_SQFS (${SQFS_MB} MiB)"
if [ "$SQFS_MB" -gt 140 ]; then
  echo "::error::build-usr-lib usr-lib.sqfs (${SQFS_MB} MiB) exceeds 140 MiB budget"
  echo "build-usr-lib: $OUT_SQFS (${SQFS_MB} MiB) exceeds 140 MiB safety budget for 256 MiB rootfs slot" >&2
  exit 1
fi

printf '%s\n' "$SCRIPT_HASH" > "$STAMP_FILE"
