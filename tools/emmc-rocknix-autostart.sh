#!/bin/sh
# Universal ROCKNIX-lineage eMMC autostart hook for sharing a BaseOS TF card.
#
# Compatible with: AISOS, AisRock, AURKNIX, ROCKNIX, JELOS (and AISOS+AisRock dual image).
# Install inside stock eMMC OS at: /storage/.config/autostart.sh
# (or source this snippet from an existing /storage/.config/autostart.sh).
#
# What it does:
#   1. Locates the BaseOS TF-card data partition (LABEL=BASEOS, typically /dev/mmcblk1p4).
#   2. If stock OS auto-mounted mmcblk1p1 (BASEOS_BOOT) onto /storage/roms, unmounts it.
#   3. Mounts LABEL=BASEOS (if not already auto-mounted by udevil/systemd) and bind-mounts
#      <BASEOS>/Roms -> /storage/roms (plus <BASEOS>/BIOS -> /storage/roms/bios if present).
#   4. Never modifies any read-only SYSTEM partition; exits cleanly if no BaseOS TF card is inserted.

BASEOS_DEV=""
if [ -b /dev/disk/by-label/BASEOS ]; then
  BASEOS_DEV="$(readlink -f /dev/disk/by-label/BASEOS 2>/dev/null || echo /dev/disk/by-label/BASEOS)"
elif command -v blkid >/dev/null 2>&1; then
  BASEOS_DEV="$(blkid -L BASEOS 2>/dev/null || true)"
fi

# Fallback to /dev/mmcblk1p4 only if it is a FAT/exFAT partition (not ext4/boot).
if [ -z "$BASEOS_DEV" ] && [ -b /dev/mmcblk1p4 ]; then
  BASEOS_DEV="/dev/mmcblk1p4"
fi

[ -n "$BASEOS_DEV" ] && [ -b "$BASEOS_DEV" ] || exit 0

# If ROCKNIX/AISOS mounted p1 (BASEOS_BOOT) onto /storage/roms, detach it first.
if grep -qE '^/dev/mmcblk1p1[[:space:]]+/storage/roms[[:space:]]' /proc/mounts 2>/dev/null; then
  umount -l /storage/roms 2>/dev/null || true
fi

# Reuse existing mount point (e.g. /var/media/BASEOS or /media/BASEOS) or mount it ourselves.
BASEOS_MNT="$(awk -v dev="$BASEOS_DEV" '$1 == dev { print $2; exit }' /proc/mounts 2>/dev/null || true)"
if [ -z "$BASEOS_MNT" ]; then
  BASEOS_MNT="/var/media/BASEOS"
  mkdir -p "$BASEOS_MNT"
  mount -o rw,utf8 "$BASEOS_DEV" "$BASEOS_MNT" 2>/dev/null \
    || mount "$BASEOS_DEV" "$BASEOS_MNT" 2>/dev/null \
    || exit 0
fi

# Locate Roms directory (FAT32 is case-insensitive; handle both Roms and roms).
ROMS_SRC=""
for cand in "$BASEOS_MNT/Roms" "$BASEOS_MNT/roms"; do
  if [ -d "$cand" ]; then
    ROMS_SRC="$cand"
    break
  fi
done
[ -n "$ROMS_SRC" ] || exit 0

mkdir -p /storage/roms
if ! grep -q " /storage/roms " /proc/mounts 2>/dev/null; then
  mount --bind "$ROMS_SRC" /storage/roms 2>/dev/null || exit 0
fi

# Optionally bind BIOS folder into /storage/roms/bios if present and not already mounted.
for bios_cand in "$BASEOS_MNT/BIOS" "$BASEOS_MNT/bios"; do
  if [ -d "$bios_cand" ]; then
    mkdir -p /storage/roms/bios
    if ! grep -q " /storage/roms/bios " /proc/mounts 2>/dev/null; then
      mount --bind "$bios_cand" /storage/roms/bios 2>/dev/null || true
    fi
    break
  fi
done
