#!/bin/sh
# Universal ROCKNIX-lineage eMMC autostart hook for sharing a Pocket AIS BaseOS TF card.
#
# Install path on AISOS / ROCKNIX: /storage/.config/autostart/00-baseos-roms.sh (chmod +x)
# (Legacy JELOS/LibreELEC images can also call it from /storage/.config/autostart.sh.)
#
# Compatible with: AISOS, AisRock, AURKNIX, ROCKNIX, JELOS (and AISOS+AisRock dual image).
# Strict label match: ONLY activates when a TF card with LABEL=BASEOS-AIS is inserted.
# Swapping to any other TF card (or removing the TF card) exits cleanly with zero effect.

# Run asynchronously detached from autostart stdio so slow mounts or stock OS
# differences (e.g. AISOS vs AisRock) can NEVER block or abort eMMC boot.
(
# Atomic single-run guard if a distro invokes both autostart/* and autostart.sh.
mkdir /run/baseos-roms-hook.lock 2>/dev/null || exit 0
if awk '$2 == "/storage/roms" && $3 == "tmpfs" { found=1 } END { exit !found }' /proc/mounts 2>/dev/null; then
  exit 0
fi

FLUXOS_LABEL="FLUXOS"
BASEOS_DEV=""
_tries=0
while [ "$_tries" -lt 6 ]; do
  if [ -b "/dev/disk/by-label/$FLUXOS_LABEL" ]; then
    BASEOS_DEV="$(readlink -f "/dev/disk/by-label/$FLUXOS_LABEL" 2>/dev/null || echo "/dev/disk/by-label/$FLUXOS_LABEL")"
  elif [ -b "/dev/disk/by-label/FLUXOS-AIS" ]; then
    BASEOS_DEV="$(readlink -f "/dev/disk/by-label/FLUXOS-AIS" 2>/dev/null || echo "/dev/disk/by-label/FLUXOS-AIS")"
  elif [ -b "/dev/disk/by-label/BASEOS-AIS" ]; then
    BASEOS_DEV="$(readlink -f "/dev/disk/by-label/BASEOS-AIS" 2>/dev/null || echo "/dev/disk/by-label/BASEOS-AIS")"
  elif command -v blkid >/dev/null 2>&1; then
    BASEOS_DEV="$(blkid -L "$FLUXOS_LABEL" 2>/dev/null || blkid -L FLUXOS-AIS 2>/dev/null || blkid -L BASEOS-AIS 2>/dev/null || true)"
  fi
  [ -n "$BASEOS_DEV" ] && [ -b "$BASEOS_DEV" ] && break
  _tries=$((_tries + 1))
  sleep 0.5 2>/dev/null || sleep 1
done

# Strictly require LABEL=BASEOS-AIS (never fall back to generic partition numbers).
[ -n "$BASEOS_DEV" ] && [ -b "$BASEOS_DEV" ] || exit 0

# Reuse existing mount point (e.g. /storage/games-external from AISOS automount) or mount it.
BASEOS_MNT="$(awk -v dev="$BASEOS_DEV" '$1 == dev && $2 != "/storage/roms" { print $2; exit }' /proc/mounts 2>/dev/null || true)"
if [ -z "$BASEOS_MNT" ]; then
  BASEOS_MNT="/var/media/$FLUXOS_LABEL"
  mkdir -p "$BASEOS_MNT"
  mount -o rw,utf8 "$BASEOS_DEV" "$BASEOS_MNT" 2>/dev/null \
    || mount "$BASEOS_DEV" "$BASEOS_MNT" 2>/dev/null \
    || exit 0
fi

# Locate Roms directory (handle both canonical Roms/ and legacy expand-storage Games/).
ROMS_SRC=""
for cand in "$BASEOS_MNT/Roms" "$BASEOS_MNT/roms" "$BASEOS_MNT/Games" "$BASEOS_MNT/games"; do
  if [ -d "$cand" ]; then
    ROMS_SRC="$cand"
    break
  fi
done
[ -n "$ROMS_SRC" ] || exit 0

# Detach AISOS/ROCKNIX automount's bind or overlay on /storage/roms and expose a
# clean tmpfs view so case-sensitive frontends (RGBox / ES) match every platform
# without creating empty directories on the TF card.
if grep -q " /storage/roms " /proc/mounts 2>/dev/null; then
  umount -l /storage/roms 2>/dev/null || true
fi

mkdir -p /storage/roms
# AISOS RGBox::is_sd_card_exist() requires either /tmp/.roms_exist or
# `df /storage/roms` total size > 8 MB (and check_sd_card_space() calls statvfs).
# tmpfs only allocates RAM for actual directory entries (~few KB).
mount -t tmpfs -o size=64M,mode=0755 tmpfs /storage/roms 2>/dev/null || exit 0
: > /tmp/.roms_exist 2>/dev/null || true

bind_dir() {
  _src="$1"
  _dst="/storage/roms/$2"
  [ -d "$_src" ] || return 0
  if grep -q " $_dst " /proc/mounts 2>/dev/null; then
    [ -n "$(ls -A "$_dst" 2>/dev/null)" ] && return 0
    umount -l "$_dst" 2>/dev/null || true
  fi
  mkdir -p "$_dst"
  mount --bind "$_src" "$_dst" 2>/dev/null || true
}

for d in "$ROMS_SRC"/*; do
  [ -d "$d" ] || continue
  name="${d##*/}"
  low="$(printf '%s' "$name" | tr 'A-Z' 'a-z')"
  bind_dir "$d" "$low"
  case "$low" in
    fc) bind_dir "$d" nes ;;
    sfc) bind_dir "$d" snes ;;
    md) bind_dir "$d" megadrive ;;
    ps|ps1) bind_dir "$d" psx ;;
    dc) bind_dir "$d" dreamcast ;;
    gg) bind_dir "$d" gamegear ;;
    pce) bind_dir "$d" pcengine ;;
    pcecd) bind_dir "$d" pcenginecd ;;
    ss) bind_dir "$d" saturn ;;
    sms) bind_dir "$d" mastersystem ;;
    ws) bind_dir "$d" wonderswan ;;
    wsc) bind_dir "$d" wonderswancolor ;;
    pico|pico8) bind_dir "$d" pico-8 ;;
    a2600) bind_dir "$d" atari2600 ;;
    a7800) bind_dir "$d" atari7800 ;;
    lynx) bind_dir "$d" atarilynx ;;
  esac
done

# Optionally bind BIOS folder into /storage/roms/bios if present.
for bios_cand in "$BASEOS_MNT/BIOS" "$BASEOS_MNT/Bios" "$BASEOS_MNT/bios"; do
  if [ -d "$bios_cand" ]; then
    bind_dir "$bios_cand" bios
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

# Optionally expose TF-card Bezels/ as a subfolder without shadowing stock overlays,
# plus a tmpfs RetroArch-ready view (/storage/overlays/flux-bezels-ra) with
# auto-generated .cfg + symlinks for every PNG (supports integer/<sys>/, fit/<sys>/,
# and legacy <sys>/ without writing to TF card or eMMC).
for bezels_cand in "$BASEOS_MNT/Bezels" "$BASEOS_MNT/bezels"; do
  if [ -d "$bezels_cand" ]; then
    mkdir -p /storage/overlays/flux-bezels 2>/dev/null || true
    if ! grep -q " /storage/overlays/flux-bezels " /proc/mounts 2>/dev/null; then
      mount --bind "$bezels_cand" /storage/overlays/flux-bezels 2>/dev/null || true
    fi
    mkdir -p /storage/overlays/flux-bezels-ra 2>/dev/null || true
    if ! grep -q " /storage/overlays/flux-bezels-ra " /proc/mounts 2>/dev/null \
      && mount -t tmpfs -o size=2M,mode=0755 tmpfs /storage/overlays/flux-bezels-ra 2>/dev/null; then
      find "$bezels_cand" -type f \( -name '*.png' -o -name '*.PNG' \) 2>/dev/null | while IFS= read -r _png; do
        _rel="${_png#"$bezels_cand"/}"
        _dir="$(dirname "$_rel")"
        _base="$(basename "$_rel")"
        _stem="${_base%.*}"
        _out="/storage/overlays/flux-bezels-ra"
        [ "$_dir" != "." ] && _out="$_out/$_dir"
        mkdir -p "$_out" 2>/dev/null || continue
        ln -sf "/storage/overlays/flux-bezels/$_rel" "$_out/$_base" 2>/dev/null || true
        if [ -f "${_png%.*}.cfg" ]; then
          ln -sf "/storage/overlays/flux-bezels/${_rel%.*}.cfg" "$_out/$_stem.cfg" 2>/dev/null || true
        else
          printf 'overlays = 1\noverlay0_overlay = "%s"\noverlay0_full_screen = true\noverlay0_descs = 0\n' "$_base" > "$_out/$_stem.cfg" 2>/dev/null || true
        fi
      done
    fi
    break
  fi
done

# Optionally expose TF-card Saves/ into /storage/roms/{saves,savestates} (with platform
# aliases matching Roms/) and /storage/.config/retroarch/saves/TF-Saves without modifying
# stock eMMC saves or retroarch.cfg.
for saves_cand in "$BASEOS_MNT/Saves" "$BASEOS_MNT/saves"; do
  if [ -d "$saves_cand" ]; then
    for sd in "$saves_cand"/*; do
      [ -d "$sd" ] || continue
      sname="${sd##*/}"
      slow="$(printf '%s' "$sname" | tr 'A-Z' 'a-z')"
      bind_dir "$sd" "saves/$slow"
      bind_dir "$sd" "savestates/$slow"
      case "$slow" in
        fc) bind_dir "$sd" "saves/nes"; bind_dir "$sd" "savestates/nes" ;;
        sfc) bind_dir "$sd" "saves/snes"; bind_dir "$sd" "savestates/snes" ;;
        md) bind_dir "$sd" "saves/megadrive"; bind_dir "$sd" "savestates/megadrive" ;;
        ps|ps1) bind_dir "$sd" "saves/psx"; bind_dir "$sd" "savestates/psx" ;;
        dc) bind_dir "$sd" "saves/dreamcast"; bind_dir "$sd" "savestates/dreamcast" ;;
        gg) bind_dir "$sd" "saves/gamegear"; bind_dir "$sd" "savestates/gamegear" ;;
        pce) bind_dir "$sd" "saves/pcengine"; bind_dir "$sd" "savestates/pcengine" ;;
        pcecd) bind_dir "$sd" "saves/pcenginecd"; bind_dir "$sd" "savestates/pcenginecd" ;;
        ss) bind_dir "$sd" "saves/saturn"; bind_dir "$sd" "savestates/saturn" ;;
        sms) bind_dir "$sd" "saves/mastersystem"; bind_dir "$sd" "savestates/mastersystem" ;;
        ws) bind_dir "$sd" "saves/wonderswan"; bind_dir "$sd" "savestates/wonderswan" ;;
        wsc) bind_dir "$sd" "saves/wonderswancolor"; bind_dir "$sd" "savestates/wonderswancolor" ;;
        pico|pico8) bind_dir "$sd" "saves/pico-8"; bind_dir "$sd" "savestates/pico-8" ;;
        a2600) bind_dir "$sd" "saves/atari2600"; bind_dir "$sd" "savestates/atari2600" ;;
        a7800) bind_dir "$sd" "saves/atari7800"; bind_dir "$sd" "savestates/atari7800" ;;
        lynx) bind_dir "$sd" "saves/atarilynx"; bind_dir "$sd" "savestates/atarilynx" ;;
      esac
    done
    mkdir -p /storage/.config/retroarch/saves/TF-Saves 2>/dev/null || true
    if ! grep -q " /storage/.config/retroarch/saves/TF-Saves " /proc/mounts 2>/dev/null; then
      mount --bind "$saves_cand" /storage/.config/retroarch/saves/TF-Saves 2>/dev/null || true
    fi
    break
  fi
done
) </dev/null >/tmp/baseos-roms-hook.log 2>&1 &
