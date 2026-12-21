#!/bin/sh
# Universal ROCKNIX-lineage eMMC autostart hook for sharing a Pocket AIS BaseOS TF card.
#
# Compatible with: AISOS, AisRock, AURKNIX, ROCKNIX, JELOS (and AISOS+AisRock dual image).
# Strict label match: ONLY activates when a TF card with LABEL=BASEOS-AIS is inserted.
# Swapping to any other TF card (or removing the TF card) exits cleanly with zero effect.

BASEOS_LABEL="BASEOS-AIS"
BASEOS_DEV=""
if [ -b "/dev/disk/by-label/$BASEOS_LABEL" ]; then
  BASEOS_DEV="$(readlink -f "/dev/disk/by-label/$BASEOS_LABEL" 2>/dev/null || echo "/dev/disk/by-label/$BASEOS_LABEL")"
elif command -v blkid >/dev/null 2>&1; then
  BASEOS_DEV="$(blkid -L "$BASEOS_LABEL" 2>/dev/null || true)"
fi

# Strictly require LABEL=BASEOS-AIS (never fall back to generic partition numbers).
[ -n "$BASEOS_DEV" ] && [ -b "$BASEOS_DEV" ] || exit 0

# Reuse existing mount point (e.g. /storage/games-external from AISOS automount) or mount it.
BASEOS_MNT="$(awk -v dev="$BASEOS_DEV" '$1 == dev && $2 != "/storage/roms" { print $2; exit }' /proc/mounts 2>/dev/null || true)"
if [ -z "$BASEOS_MNT" ]; then
  BASEOS_MNT="/var/media/$BASEOS_LABEL"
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

# Detach AISOS/ROCKNIX automount's bind or overlay on /storage/roms before binding BaseOS Roms/.
if grep -q " /storage/roms " /proc/mounts 2>/dev/null; then
  umount -l /storage/roms 2>/dev/null || true
fi

mkdir -p /storage/roms
mount --bind "$ROMS_SRC" /storage/roms 2>/dev/null || exit 0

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

# Optionally expose TF-card Cheats/ as a subfolder without shadowing stock built-in cheat DB.
for cheats_cand in "$BASEOS_MNT/Cheats" "$BASEOS_MNT/cheats"; do
  if [ -d "$cheats_cand" ]; then
    mkdir -p /storage/database/cht/TF-Cheats 2>/dev/null || true
    if ! grep -q " /storage/database/cht/TF-Cheats " /proc/mounts 2>/dev/null; then
      mount --bind "$cheats_cand" /storage/database/cht/TF-Cheats 2>/dev/null || true
    fi
    break
  fi
done

# Optionally expose TF-card Bezels/ as a subfolder without shadowing stock overlays.
for bezels_cand in "$BASEOS_MNT/Bezels" "$BASEOS_MNT/bezels"; do
  if [ -d "$bezels_cand" ]; then
    mkdir -p /storage/overlays/flux-bezels 2>/dev/null || true
    if ! grep -q " /storage/overlays/flux-bezels " /proc/mounts 2>/dev/null; then
      mount --bind "$bezels_cand" /storage/overlays/flux-bezels 2>/dev/null || true
    fi
    break
  fi
done
