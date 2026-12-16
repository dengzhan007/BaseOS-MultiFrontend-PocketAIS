#!/bin/sh
# Assemble work/<target>/rootfs.tar from overlay/, work/tools/, and Wi-Fi firmware.
# Usage: ./build-rootfs.sh [target]
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-pocket-ais}"
eval "$(python3 "$HERE/tools/device_profile.py" shell "$TARGET")"

TOOLS="$HERE/work/tools"
for bin in busybox e2fsck gptgrow gptslot boot-clock baseos-boot-anim baseos-ledd \
           fbsplash baseos-control-center dropbearmulti curl sftp-server \
           adbd avahi-daemon; do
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

BASEOS_VERSION="$(tr -d ' \n' < "$HERE/VERSION")"
BASEOS_BUILD="${BASEOS_BUILD:-$(git -C "$HERE" describe --always --dirty 2>/dev/null || echo dev)}"

WORK="$HERE/work/$TARGET"
STAGE="$WORK/rootfs-stage"
rm -rf "$STAGE"
mkdir -p "$STAGE"

# Base FHS directory layout.
mkdir -p \
  "$STAGE/bin" "$STAGE/sbin" "$STAGE/lib" "$STAGE/lib/firmware" \
  "$STAGE/etc" "$STAGE/etc/ssl/certs" \
  "$STAGE/usr/bin" "$STAGE/usr/sbin" "$STAGE/usr/lib" "$STAGE/usr/libexec" \
  "$STAGE/usr/share/baseos" \
  "$STAGE/dev" "$STAGE/proc" "$STAGE/sys" "$STAGE/tmp" "$STAGE/run" "$STAGE/var/run" \
  "$STAGE/mnt" "$STAGE/mnt/sdcard" "$STAGE/mnt/mmc" "$STAGE/mnt/emmc-sys" "$STAGE/mnt/emmc-root" \
  "$STAGE/data" "$STAGE/root" "$STAGE/storage"
chmod 1777 "$STAGE/tmp"

# Copy repo overlay first so custom wrappers (init, poweroff, reboot, systemctl) take precedence.
cp -a "$HERE/overlay/." "$STAGE/"

# Install compiled static aarch64 binaries and UI fonts.
install -m 0755 "$TOOLS/busybox" "$STAGE/bin/busybox"
ln -sf /bin/busybox "$STAGE/usr/bin/busybox"
install -m 0755 "$TOOLS/boot-clock" "$STAGE/usr/bin/boot-clock"
install -m 0755 "$TOOLS/fbsplash" "$STAGE/usr/bin/fbsplash"
install -m 0644 "$TOOLS/boot.ttf" "$STAGE/usr/share/baseos/boot.ttf"
install -m 0644 "$TOOLS/boot-cjk.ttc" "$STAGE/usr/share/baseos/boot-cjk.ttc"
install -m 0755 "$TOOLS/curl" "$STAGE/usr/bin/curl"
install -m 0644 "$TOOLS/ca-certificates.crt" "$STAGE/etc/ssl/certs/ca-certificates.crt"
install -m 0755 "$TOOLS/e2fsck" "$STAGE/usr/sbin/e2fsck"
install -m 0755 "$TOOLS/gptgrow" "$STAGE/usr/sbin/gptgrow"
install -m 0755 "$TOOLS/gptslot" "$STAGE/usr/sbin/gptslot"
install -m 0755 "$TOOLS/baseos-boot-anim" "$STAGE/usr/sbin/baseos-boot-anim"
install -m 0755 "$TOOLS/baseos-ledd" "$STAGE/usr/sbin/baseos-ledd"
install -m 0755 "$TOOLS/baseos-control-center" "$STAGE/usr/sbin/baseos-control-center"
install -m 0755 "$TOOLS/dropbearmulti" "$STAGE/usr/sbin/dropbearmulti"
for n in dropbear dropbearkey dbclient scp; do
  ln -sf dropbearmulti "$STAGE/usr/sbin/$n"
done
ln -sf ../sbin/dropbearmulti "$STAGE/usr/bin/scp"
install -m 0755 "$TOOLS/sftp-server" "$STAGE/usr/libexec/sftp-server"
install -m 0755 "$TOOLS/adbd" "$STAGE/usr/sbin/adbd"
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

# Stage Linux 5.10.226 Wi-Fi kernel modules (strip debug symbols to save ~10 MiB).
MOD_SRC="$WORK/firmware/modules/5.10.226"
if [ -d "$MOD_SRC" ]; then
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
  install -m 0644 "$USR_LIB_DIR/usr-lib.sqfs" "$STAGE/usr/share/baseos/usr-lib.sqfs"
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
  if [ -x "$USR_LIB_DIR/baseos-hwtest" ]; then
    install -m 0755 "$USR_LIB_DIR/baseos-hwtest" "$STAGE/usr/sbin/baseos-hwtest"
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
ln -sf /usr/sbin/baseos-poweroff "$STAGE/sbin/poweroff"
ln -sf /usr/sbin/baseos-reboot "$STAGE/sbin/reboot"

link_bb /usr/bin \
  awk basename chvt clear cmp cut dirname du env expr find free head hexdump id \
  flock killall less logger md5sum mkfifo nohup nproc od pgrep pkill printf readlink realpath renice reset seq setsid \
  sha256sum sort strings tail tee test time timeout top tr tty uniq uptime wc which xargs yes

link_bb /usr/sbin \
  chroot crond i2cdetect i2cdump i2cget i2cset ntpd rdate

# Write /etc/baseos-release (checked by mkupdate.py and runtime scripts).
cat > "$STAGE/etc/baseos-release" <<EOF
BASEOS_VERSION=$BASEOS_VERSION
BASEOS_BUILD=$BASEOS_BUILD
BASEOS_TARGET=$PROFILE_TARGET
BASEOS_MODEL="$PROFILE_MODEL"
BASEOS_MODEL_STRING=$PROFILE_MODEL_STRING
BASEOS_SOC=$PROFILE_SOC
BASEOS_DTB=$PROFILE_DTB
BASEOS_TF_DEVICE=$PROFILE_TF_DEVICE
BASEOS_EMMC_DEVICE=$PROFILE_EMMC_DEVICE
BASEOS_BOOTLOGO_WIDTH=$PROFILE_BOOTLOGO_WIDTH
BASEOS_BOOTLOGO_HEIGHT=$PROFILE_BOOTLOGO_HEIGHT
BASEOS_PANEL_ROTATION_CCW=$PROFILE_PANEL_ROTATION_CCW
BASEOS_WIFI=$PROFILE_WIFI
BASEOS_FAN=$PROFILE_FAN
BASEOS_HDMI=$PROFILE_HDMI
EOF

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
