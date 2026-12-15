#!/bin/sh
# Read-only hardware & eMMC inspection script for Pocket AIS.
# Run via SSH/ADB on stock AISOS (or dArkOS) and save output for porting verification.
set -u

OUT="/tmp/pocket-ais-probe-$(date +%Y%m%d-%H%M%S).txt"
{
	echo "=== UNAME ==="
	uname -a
	echo "
=== OS-RELEASE ==="
	cat /etc/os-release 2>/dev/null || true
	echo "
=== CMDLINE ==="
	cat /proc/cmdline 2>/dev/null || true
	echo "
=== LSBLK ==="
	lsblk -o NAME,MAJ:MIN,SIZE,FSTYPE,LABEL,MOUNTPOINT 2>/dev/null || cat /proc/partitions
	echo "
=== PARTED / FDISK (READ-ONLY) ==="
	for d in /dev/mmcblk0 /dev/mmcblk1; do
		[ -b "$d" ] && echo "--- $d ---" && (fdisk -l "$d" 2>/dev/null || parted -s "$d" print 2>/dev/null || true)
	done
	echo "
=== EMMC BOOT FILES ==="
	ls -la /flash /boot 2>/dev/null || true
	echo "
=== KERNEL CONFIG (SQUASHFS / LZ4 / COMPAT / THUNDER_BOOT) ==="
	if [ -r /proc/config.gz ]; then
		zcat /proc/config.gz | grep -E 'SQUASHFS|LZ4|COMPAT|THUNDER_BOOT|PANFROST|MALI|RK817|PWM_FAN' || true
	else
		echo "/proc/config.gz not exposed"
	fi
	echo "
=== LOADED MODULES ==="
	lsmod 2>/dev/null || true
	echo "
=== GPU / EGL / VULKAN LIBS ==="
	ls -la /usr/lib/libEGL* /usr/lib/libGLES* /usr/lib/libvulkan* /usr/lib/libmali* 2>/dev/null || true
	ls -la /usr/share/vulkan/icd.d/ 2>/dev/null || true
	echo "
=== DISPLAY / AUDIO / BACKLIGHT / FAN / LEDS ==="
	ls -la /sys/class/drm/ /sys/class/backlight/ /sys/class/leds/ /sys/devices/platform/pwm-fan/hwmon/hwmon*/ 2>/dev/null || true
	aplay -l 2>/dev/null || true
	echo "
=== INPUT DEVICES ==="
	cat /proc/bus/input/devices 2>/dev/null || true
	echo "
=== PORTS / LIBRETRO PATHS ==="
	ls -la /usr/lib/libretro 2>/dev/null | head -n 20 || true
	ls -la /storage/roms/ports /roms/ports 2>/dev/null | head -n 20 || true
} > "$OUT" 2>&1

echo "Saved read-only probe report to: $OUT"
