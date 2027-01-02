#!/bin/sh
# Assemble work/<target>/rootfs.tar from overlay/, work/tools/, and Wi-Fi firmware.
# Usage: ./build-rootfs.sh [target]
# Optional:
#   FLUXOS_MODULES_DIR=/path/to/modules/5.10.226  Override Wi-Fi kernel modules directory (legacy: BASEOS_MODULES_DIR)
#   FLUXUI_BUNDLE_DIR=/path/to/fluxui             Override unified FluxUI bundle directory
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-pocket-ais}"
eval "$(python3 "$HERE/tools/device_profile.py" shell "$TARGET")"

TOOLS="$HERE/work/tools"
for bin in busybox e2fsck gptgrow gptslot boot-clock baseos-boot-anim baseos-ledd baseos-rk817-pmic \
           baseos-init baseos-udevd fbsplash fluxos-input-wait dropbearmulti curl sftp-server \
           ewdbd avahi-daemon; do
  [ -x "$TOOLS/$bin" ] || {
    echo "build-rootfs: missing $TOOLS/$bin — run ./build-tools.sh first" >&2
    exit 1
  }
done
for asset in ca-certificates.crt boot.ttf boot-cjk.ttc; do
  [ -s "$TOOLS/$asset" ] || {
    echo "build-rootfs: missing $TOOLS/$asset — run ./build-tools.sh first" >&2
    exit 1
  }
done

if [ ! -f "$TOOLS/.stamp" ] || ! "$HERE/tools/tools-stamp.sh" | cmp -s - "$TOOLS/.stamp"; then
  echo "build-rootfs: work/tools is stale — re-run ./build-tools.sh" >&2
  exit 1
fi

FLUXOS_VERSION="$(tr -d ' \n' < "$HERE/VERSION")"
FLUXOS_BUILD="${FLUXOS_BUILD:-${BASEOS_BUILD:-$(git -C "$HERE" describe --always --dirty 2>/dev/null || echo dev)}}"

WORK="$HERE/work/$TARGET"
STAGE="$WORK/rootfs-stage"
rm -rf "$STAGE"
mkdir -p "$STAGE"

# Base FHS directory layout (includes /mnt/boot for read-only rootfs mountpoints).
mkdir -p \
  "$STAGE/bin" "$STAGE/sbin" "$STAGE/lib" "$STAGE/lib/firmware" \
  "$STAGE/etc" "$STAGE/etc/ssl/certs" \
  "$STAGE/opt" \
  "$STAGE/usr/bin" "$STAGE/usr/sbin" "$STAGE/usr/lib" "$STAGE/usr/libexec" \
  "$STAGE/usr/share/fluxos" \
  "$STAGE/dev" "$STAGE/proc" "$STAGE/sys" "$STAGE/tmp" "$STAGE/run" "$STAGE/var/run" \
  "$STAGE/mnt" "$STAGE/mnt/boot" "$STAGE/mnt/sdcard" "$STAGE/mnt/mmc" \
  "$STAGE/mnt/emmc-sys" "$STAGE/mnt/emmc-root" \
  "$STAGE/data" "$STAGE/root" "$STAGE/storage"
chmod 1777 "$STAGE/tmp"
ln -sfn /mnt/sdcard "$STAGE/mnt/SDCARD"

# Copy repo overlay first so custom wrappers (init, poweroff, reboot, systemctl) take precedence.
cp -a "$HERE/overlay/." "$STAGE/"
[ ! -f "$STAGE/usr/sbin/baseos-migrate-bootfit" ] || chmod 0755 "$STAGE/usr/sbin/baseos-migrate-bootfit"

# Pre-create runtime-writable /etc symlinks on the read-only rootfs so DNS (udhcpc
# -> /run/resolv.conf), /etc/hosts, /etc/hostname, and /etc/mtab resolve immediately.
ln -sfn /run/resolv.conf "$STAGE/etc/resolv.conf"
ln -sfn /run/hosts "$STAGE/etc/hosts"
ln -sfn /run/hostname "$STAGE/etc/hostname"
ln -sfn /proc/mounts "$STAGE/etc/mtab"

# Promote /usr/share/baseos -> /usr/share/fluxos and keep compat symlink for FluxUI/legacy callers.
if [ -d "$STAGE/usr/share/baseos" ] && [ ! -L "$STAGE/usr/share/baseos" ]; then
  cp -a "$STAGE/usr/share/baseos/." "$STAGE/usr/share/fluxos/"
  rm -rf "$STAGE/usr/share/baseos"
fi
# Single-OS architecture (PaperPlaneOS-style): strip retired multi-frontend
# discovery/selector/compat scripts from the staged rootfs.
rm -f \
  "$STAGE/usr/sbin/baseos-frontend-discovery" \
  "$STAGE/usr/sbin/baseos-frontend-manager" \
  "$STAGE/usr/sbin/baseos-frontend-compat" \
  "$STAGE/usr/sbin/baseos-frontend-paths" \
  "$STAGE/usr/sbin/boot-selector-held" \
  "$STAGE/usr/sbin/fluxos-bt-load"

# Install compiled static aarch64 binaries and UI fonts.
install -m 0755 "$TOOLS/busybox" "$STAGE/bin/busybox"
ln -sf /bin/busybox "$STAGE/usr/bin/busybox"
install -m 0755 "$TOOLS/boot-clock" "$STAGE/usr/bin/boot-clock"
install -m 0755 "$TOOLS/fbsplash" "$STAGE/usr/bin/fbsplash"
install -m 0644 "$TOOLS/boot.ttf" "$STAGE/usr/share/fluxos/boot.ttf"
install -m 0644 "$TOOLS/boot-cjk.ttc" "$STAGE/usr/share/fluxos/boot-cjk.ttc"

# Generate FluxOS Editorial Dark bootlogo & USB Mass Storage BMP assets.
BOOTLOGO_DIR="$WORK/bootlogo"
if [ ! -s "$BOOTLOGO_DIR/logo.bmp" ] || [ ! -s "$BOOTLOGO_DIR/usb_storage.bmp" ] || \
   [ "$HERE/tools/gen_bootlogo.py" -nt "$BOOTLOGO_DIR/logo.bmp" ] || \
   [ "$HERE/tools/gen_bootlogo.py" -nt "$BOOTLOGO_DIR/usb_storage.bmp" ]; then
  python3 "$HERE/tools/gen_bootlogo.py" --out-dir "$BOOTLOGO_DIR"
fi
if [ -s "$BOOTLOGO_DIR/logo.bmp" ]; then
  install -m 0644 "$BOOTLOGO_DIR/logo.bmp" "$STAGE/usr/share/fluxos/logo.bmp"
fi
if [ -s "$BOOTLOGO_DIR/usb_storage.bmp" ]; then
  install -m 0644 "$BOOTLOGO_DIR/usb_storage.bmp" "$STAGE/usr/share/fluxos/usb_storage.bmp"
fi

# Stage unified single-system FluxOS bundle into /opt/fluxui/ when present.
FLUXUI_SRC="${FLUXUI_BUNDLE_DIR:-$WORK/fluxui}"
BASEOS_UNIFIED_FLUXUI=0
if [ -f "$FLUXUI_SRC/bin/fluxui" ] && [ -f "$FLUXUI_SRC/config/platforms.toml" ]; then
  mkdir -p "$STAGE/opt/fluxui"
  cp -a "$FLUXUI_SRC/." "$STAGE/opt/fluxui/"
  rm -rf "$STAGE/opt/fluxui/launch.sh" "$STAGE/opt/fluxui/baseos-frontend.conf" "$STAGE/opt/fluxui/profiles"
  chmod 0755 "$STAGE/opt/fluxui/bin/fluxui"
  [ ! -f "$STAGE/opt/fluxui/bin/linksave" ] || chmod 0755 "$STAGE/opt/fluxui/bin/linksave"
  BASEOS_UNIFIED_FLUXUI=1
  echo "Bundled unified FluxOS into /opt/fluxui ($(du -sh "$STAGE/opt/fluxui" | cut -f1))"
fi

install -m 0755 "$TOOLS/curl" "$STAGE/usr/bin/curl"
install -m 0644 "$TOOLS/ca-certificates.crt" "$STAGE/etc/ssl/certs/ca-certificates.crt"
install -m 0755 "$TOOLS/e2fsck" "$STAGE/usr/sbin/e2fsck"
install -m 0755 "$TOOLS/gptgrow" "$STAGE/usr/sbin/gptgrow"
install -m 0755 "$TOOLS/gptslot" "$STAGE/usr/sbin/gptslot"
install -m 0755 "$TOOLS/baseos-boot-anim" "$STAGE/usr/sbin/baseos-boot-anim"
install -m 0755 "$TOOLS/baseos-ledd" "$STAGE/usr/sbin/baseos-ledd"
install -m 0755 "$TOOLS/baseos-rk817-pmic" "$STAGE/usr/sbin/baseos-rk817-pmic"
install -m 0755 "$TOOLS/baseos-init" "$STAGE/usr/sbin/baseos-init"
install -m 0755 "$TOOLS/baseos-udevd" "$STAGE/usr/sbin/baseos-udevd"
install -m 0755 "$TOOLS/fluxos-input-wait" "$STAGE/usr/sbin/fluxos-input-wait"
install -m 0755 "$TOOLS/dropbearmulti" "$STAGE/usr/sbin/dropbearmulti"
for n in dropbear dropbearkey dbclient scp; do
  ln -sf dropbearmulti "$STAGE/usr/sbin/$n"
done
ln -sf ../sbin/dropbearmulti "$STAGE/usr/bin/scp"
install -m 0755 "$TOOLS/sftp-server" "$STAGE/usr/libexec/sftp-server"
install -m 0755 "$TOOLS/ewdbd" "$STAGE/usr/sbin/ewdbd"
for t in bugreportz getprop input logcat screencap; do
  ln -sf ../sbin/ewdbd "$STAGE/usr/bin/ewdb-$t"
done
cat > "$STAGE/etc/ewdbd.conf" <<EOF
# Generated by build-rootfs.sh; do not edit in the image.
# Override persistently at /data/ewdb/ewdbd.conf.

[device]
name = fluxos
model = $PROFILE_MODEL
device = $PROFILE_TARGET
state = /data/ewdb
usb = ffs:/dev/usb-ffs/adb
serial_file = /sys/kernel/config/usb_gadget/g1/strings/0x409/serialnumber
shell = /bin/sh

[props]
ro.product.manufacturer = AISLPC
ro.build.version.release = $FLUXOS_VERSION
ro.build.version.sdk = 0

[commands]
getprop = ewdbd getprop
logcat = ewdbd logcat
input = ewdbd input
screencap = ewdbd screencap
bugreportz = ewdbd bugreportz

[bugreport]
fluxos-release = cat /etc/fluxos-release
uname = uname -a
cmdline = cat /proc/cmdline
dmesg = dmesg
ps = ps
mounts = cat /proc/mounts
df = df -h
meminfo = cat /proc/meminfo
modules = cat /proc/modules
input = cat /proc/bus/input/devices
EOF
install -m 0755 "$TOOLS/avahi-daemon" "$STAGE/usr/sbin/avahi-daemon"

# Stage RK915 + AIC8800 SDIO Wi-Fi firmware blobs when fetched.
WIFI_FW="$WORK/firmware/wifi"
if [ -d "$WIFI_FW" ]; then
  for f in "$WIFI_FW"/rk915_*.bin; do
    [ -f "$f" ] || continue
    install -m 0644 "$f" "$STAGE/lib/firmware/$(basename "$f")"
  done
  if [ -d "$WIFI_FW/aic8800" ] && [ -n "$(find "$WIFI_FW/aic8800" -maxdepth 1 -type f 2>/dev/null)" ]; then
    mkdir -p "$STAGE/lib/firmware/aic8800"
    cp -f "$WIFI_FW"/aic8800/* "$STAGE/lib/firmware/aic8800/"
    chmod 0644 "$STAGE/lib/firmware/aic8800/"*
    ln -sf aic8800 "$STAGE/lib/firmware/aic8800DC"
    ln -sf aic8800 "$STAGE/lib/firmware/aic8800D80"
  fi
fi

# Stage Linux 5.10.226 Wi-Fi kernel modules (prefer Stage 3B slim kernel modules when built).
if [ -n "${FLUXOS_MODULES_DIR:-${BASEOS_MODULES_DIR:-}}" ]; then
  MOD_SRC="${FLUXOS_MODULES_DIR:-$BASEOS_MODULES_DIR}"
elif [ -d "$WORK/kernel-slim/modules/5.10.226" ]; then
  MOD_SRC="$WORK/kernel-slim/modules/5.10.226"
else
  MOD_SRC="$WORK/firmware/modules/5.10.226"
fi
if [ -d "$MOD_SRC" ]; then
  echo "Using Linux 5.10.226 modules from: $MOD_SRC"
  mkdir -p "$STAGE/lib/modules/5.10.226"
  for ko in "$MOD_SRC"/*.ko; do
    [ -f "$ko" ] || continue
    dst="$STAGE/lib/modules/5.10.226/$(basename "$ko")"
    install -m 0644 "$ko" "$dst"
    if command -v strip >/dev/null 2>&1; then
      strip --strip-debug "$dst" 2>/dev/null || true
    fi
  done
fi

# Stage ARM64 shared runtime (usr-lib.sqfs), dynamic linker compat symlink,
# ld.so.conf/cache, and /usr/share/alsa when built by build-usr-lib.sh.
USR_LIB_DIR="$WORK/usr-lib"
if [ -s "$USR_LIB_DIR/usr-lib.sqfs" ]; then
  install -m 0644 "$USR_LIB_DIR/usr-lib.sqfs" "$STAGE/usr/share/fluxos/usr-lib.sqfs"
  ln -sf /usr/lib/aarch64-linux-gnu/ld-linux-aarch64.so.1 "$STAGE/lib/ld-linux-aarch64.so.1"
  cat > "$STAGE/etc/ld.so.conf" <<'EOF'
/usr/lib/aarch64-linux-gnu
/usr/lib
EOF
  if [ -s "$USR_LIB_DIR/ld.so.cache" ]; then
    install -m 0644 "$USR_LIB_DIR/ld.so.cache" "$STAGE/etc/ld.so.cache"
  fi
  if [ -s "$USR_LIB_DIR/usr-share-alsa.tar" ]; then
    mkdir -p "$STAGE/usr/share"
    tar -xf "$USR_LIB_DIR/usr-share-alsa.tar" -C "$STAGE/usr/share"
  fi
  if [ -s "$USR_LIB_DIR/usr-sbin-wifi.tar" ]; then
    tar -xf "$USR_LIB_DIR/usr-sbin-wifi.tar" -C "$STAGE/usr"
  fi
fi

# Populate BusyBox applet symlinks without clobbering overlay scripts.
link_bb() {
  dir="$1"; shift
  for applet in "$@"; do
    [ -e "$STAGE$dir/$applet" ] || ln -s /bin/busybox "$STAGE$dir/$applet"
  done
}

link_bb /bin \
  sh ash base64 cat chgrp chmod chown cp date dd df dmesg echo egrep false fgrep \
  grep gunzip gzip hostname ionice kill ln ls mkdir mknod mktemp more mount mountpoint mv nice pidof \
  ping ps pwd rm rmdir sed sh sleep stat stty su sync tar touch true umount uname \
  usleep vi watch zcat

link_bb /sbin \
  blkid blockdev devmem fdisk fsck getty halt hwclock ifconfig init insmod ip klogd \
  losetup lsmod mdev mkfs.vfat mkswap modprobe pivot_root rmmod route swapoff \
  swapon switch_root sysctl syslogd udhcpc
ln -sf /usr/sbin/fluxos-poweroff "$STAGE/sbin/poweroff"
ln -sf /usr/sbin/fluxos-reboot "$STAGE/sbin/reboot"

link_bb /usr/bin \
  awk basename chvt clear cmp cut dirname du env expr find free head hexdump id \
  flock killall less logger md5sum mkfifo nohup nproc od pgrep pkill printf readlink realpath renice reset seq setsid \
  sha256sum sort strings tail tee test time timeout top tr tty uniq uptime wc which xargs yes

link_bb /usr/sbin \
  chroot crond ntpd rdate

# Write /etc/fluxos-release (pure FluxOS).
cat > "$STAGE/etc/fluxos-release" <<EOF
PRETTY_NAME="FluxOS $FLUXOS_VERSION ($PROFILE_MODEL)"
FLUXOS_VERSION=$FLUXOS_VERSION
FLUXOS_BUILD=$FLUXOS_BUILD
FLUXOS_TARGET=$PROFILE_TARGET
FLUXOS_MODEL="$PROFILE_MODEL"
FLUXOS_MODEL_STRING=$PROFILE_MODEL_STRING
FLUXOS_SOC=$PROFILE_SOC
FLUXOS_DTB=$PROFILE_DTB
FLUXOS_TF_DEVICE=$PROFILE_TF_DEVICE
FLUXOS_EMMC_DEVICE=$PROFILE_EMMC_DEVICE
FLUXOS_BOOTLOGO_WIDTH=$PROFILE_BOOTLOGO_WIDTH
FLUXOS_BOOTLOGO_HEIGHT=$PROFILE_BOOTLOGO_HEIGHT
FLUXOS_PANEL_ROTATION_CCW=$PROFILE_PANEL_ROTATION_CCW
FLUXOS_WIFI=$PROFILE_WIFI
FLUXOS_FAN=$PROFILE_FAN
FLUXOS_HDMI=$PROFILE_HDMI
FLUXOS_UNIFIED_FLUXUI=$BASEOS_UNIFIED_FLUXUI
EOF

# Drop obsolete bring-up self-test scripts/frontend from release rootfs.
rm -rf "$STAGE/usr/share/fluxos/selftest-frontend" \
       "$STAGE/usr/share/baseos/selftest-frontend" \
       "$STAGE/usr/sbin/baseos-selftest" \
       "$STAGE/usr/sbin/baseos-seed-selftest" \
       "$STAGE/usr/sbin/fluxos-selftest" \
       "$STAGE/usr/sbin/fluxos-seed-selftest"

# Unify runtime tool naming: promote /usr/sbin/baseos-* and /usr/bin/baseos-*
# to canonical fluxos-* filenames and keep baseos-* symlinks for compatibility.
for dir in "$STAGE/usr/sbin" "$STAGE/usr/bin"; do
  [ -d "$dir" ] || continue
  for src in "$dir"/baseos-*; do
    [ -e "$src" ] || [ -L "$src" ] || continue
    base="$(basename "$src")"
    flux="fluxos-${base#baseos-}"
    if [ ! -e "$dir/$flux" ]; then
      mv "$src" "$dir/$flux"
    else
      rm -f "$src"
    fi
  done
done

# Ensure executable bits on all overlay scripts.
find "$STAGE/etc/init.d" "$STAGE/usr/sbin" "$STAGE/usr/bin" "$STAGE/usr/share/udhcpc" \
  -maxdepth 2 -type f -exec chmod 0755 {} + 2>/dev/null || true
chmod 0755 "$STAGE/init"

# Pack deterministic rootfs.tar.
mkdir -p "$WORK"
tar --sort=name --mtime="@0" --owner=0 --group=0 --numeric-owner \
  -cf "$WORK/rootfs.tar" -C "$STAGE" .
rm -rf "$STAGE"

echo "assembled $WORK/rootfs.tar ($(du -h "$WORK/rootfs.tar" | cut -f1))"
