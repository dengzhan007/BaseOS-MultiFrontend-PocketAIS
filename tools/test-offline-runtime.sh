#!/bin/sh
# Offline verification suite for Pocket AIS 142-system catalog, eMMC Rocknix
# whitelist guard, and PortMaster / Ruffle / retrohandle_toolchain launchers.
set -eu

HERE="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

echo "=== 1. Validate 142-system RK3562 catalog ==="
python3 - "$HERE/overlay/usr/share/baseos/systems-rk3562.json" <<'EOF'
import json, sys
data = json.load(open(sys.argv[1]))
assert data["target"] == "pocket-ais"
assert data["soc"] == "rk3562"
systems = data["systems"]
assert len(systems) == data["count"] >= 141, f"expected >=141 systems, got {len(systems)}"
names = {s["name"].lower() for s in systems}
for req in ("ports", "flash", "apps", "nes", "snes", "gba", "psx", "psp", "nds", "n64", "dreamcast", "saturn", "arcade", "neogeo", "pico-8"):
    assert req in names, f"missing required system: {req}"
runtimes = {s["runtime"] for s in systems}
for rt in ("retroarch", "portmaster", "ruffle", "toolchain", "standalone"):
    assert rt in runtimes, f"missing runtime category: {rt}"
print(f"Catalog OK: {len(systems)} systems covering {sorted(runtimes)}")
EOF

echo "=== 2. Verify eMMC Rocknix whitelist regex (accept vs reject) ==="
REGEX="$(sed -n "s/.*grep -qiE '\([^']*\)'.*/\1/p" "$HERE/overlay/usr/sbin/baseos-emmc-bridge" | head -n 1)"
[ -n "$REGEX" ] || { echo "failed to extract whitelist regex" >&2; exit 1; }
for good in "NAME=\"AISOS\"" "ID=aisrock" "NAME=AURKNIX" "ID=rocknix" "NAME=JELOS"; do
  printf '%s\n' "$good" | grep -qiE "$REGEX" || { echo "whitelist wrongly rejected: $good" >&2; exit 1; }
done
for bad in "NAME=Batocera" "ID=android" "NAME=Ubuntu" "ID=debian"; do
  if printf '%s\n' "$bad" | grep -qiE "$REGEX"; then
    echo "whitelist wrongly accepted: $bad" >&2
    exit 1
  fi
done
echo "eMMC whitelist OK: accepts AISOS/AisRock/AURKNIX/ROCKNIX/JELOS, rejects Batocera/Android/Ubuntu/Debian"

echo "=== 3. Dry-run launcher bridge tests ==="
mkdir -p "$TMP/Roms/PORTS" "$TMP/Roms/flash" "$TMP/Roms/apps"
printf '#!/bin/sh\necho ok\n' > "$TMP/Roms/PORTS/Celeste.sh"
printf 'FWS' > "$TMP/Roms/flash/demo.swf"
printf '#!/bin/sh\necho app\n' > "$TMP/Roms/apps/demo.sh"
chmod +x "$TMP/Roms/PORTS/Celeste.sh" "$TMP/Roms/apps/demo.sh"

export BASEOS_TF_ROOT="$TMP"
export BASEOS_EMMC_BRIDGE="$HERE/overlay/usr/sbin/baseos-emmc-bridge"

out_pm="$(BASEOS_MOCK_EMMC_BRIDGE=1 "$HERE/overlay/usr/sbin/baseos-launch-portmaster" --dry-run Celeste.sh)"
echo "$out_pm" | grep -qx "MODE=emmc-bridge"
echo "$out_pm" | grep -qx "SCRIPT=/storage/roms/ports/Celeste.sh"

out_pm_fb="$(BASEOS_MOCK_EMMC_BRIDGE=0 "$HERE/overlay/usr/sbin/baseos-launch-portmaster" --dry-run Celeste.sh)"
echo "$out_pm_fb" | grep -qx "MODE=tf-native"

out_swf="$("$HERE/overlay/usr/sbin/baseos-launch-flash" --dry-run demo.swf)"
echo "$out_swf" | grep -qx "MODE=emmc-bridge"
echo "$out_swf" | grep -qx "ARGS=--fullscreen --renderer opengl-es"
if echo "$out_swf" | grep -qE -- '--graphics|--power'; then
  echo "baseos-launch-flash must not emit legacy --graphics/--power flags" >&2
  exit 1
fi

mkdir -p "$TMP/Roms/applyCenter/.ruffle-flash" "$TMP/Saves/flash/controls"
printf '#!/bin/sh\necho mock-ruffle\n' > "$TMP/Roms/applyCenter/.ruffle-flash/ruffle"
chmod +x "$TMP/Roms/applyCenter/.ruffle-flash/ruffle"
printf 'ttf' > "$TMP/Roms/applyCenter/.ruffle-flash/MiSans-Normal.ttf"
out_swf_native="$("$HERE/overlay/usr/sbin/baseos-launch-flash" --dry-run demo.swf)"
echo "$out_swf_native" | grep -qx "MODE=tf-native"
echo "$out_swf_native" | grep -qx "BIN=$TMP/Roms/applyCenter/.ruffle-flash/ruffle"
echo "$out_swf_native" | grep -qx "ARGS=--fullscreen --renderer opengl-es"

out_tc="$(BASEOS_MOCK_EMMC_BRIDGE=1 "$HERE/overlay/usr/sbin/baseos-launch-toolchain" --dry-run demo.sh)"
echo "$out_tc" | grep -qx "MODE=emmc-bridge"
echo "$out_tc" | grep -qx "RETROHANDLE_DEVICE=pocket-ais"

echo "=== ALL OFFLINE RUNTIME TESTS PASSED ==="

echo "=== 4. Verify FLUXOS-AIS label consistency & strict matching ==="
grep -q '"FLUXOS-AIS"' "$HERE/tools/mkgpt.py"
grep -q 'mkfs.vfat -F 32 -n FLUXOS-AIS ' "$HERE/build-image.sh"
grep -q 'FLUXOS_LABEL="FLUXOS-AIS"' "$HERE/tools/emmc-rocknix-autostart.sh"
if grep -q '/dev/mmcblk1p4' "$HERE/tools/emmc-rocknix-autostart.sh"; then
  echo "emmc-rocknix-autostart.sh must not fall back to generic /dev/mmcblk1p4" >&2
  exit 1
fi
echo "FLUXOS-AIS label consistency OK"

echo "=== 5. Verify baseos-emmc-roms-hook lifecycle (prompt / install / idempotent / uninstall) ==="
HOOK="$HERE/overlay/usr/sbin/baseos-emmc-roms-hook"
chmod +x "$HOOK"
MOCK_STORAGE="$TMP/mock-emmc-storage"
MOCK_DATA="$TMP/mock-data"
mkdir -p "$MOCK_STORAGE/.config" "$MOCK_DATA"
printf '#!/bin/sh\necho user-custom-line\n' > "$MOCK_STORAGE/.config/autostart.sh"

export BASEOS_MOCK_EMMC_STORAGE_DIR="$MOCK_STORAGE"
export BASEOS_MOCK_EMMC_SUPPORTED=1
export BASEOS_DATA_DIR="$MOCK_DATA"

"$HOOK" explain | grep -q '\[安装\]'
"$HOOK" explain | grep -q '\[不安装\]'
test "$("$HOOK" status)" = "not-installed"

# First-boot skip must leave autostart.sh untouched
"$HOOK" prompt-first-boot --choice no >/dev/null
test "$(cat "$MOCK_DATA/emmc-roms-hook.prompted")" = "skipped"
test "$("$HOOK" status)" = "not-installed"
grep -qx 'echo user-custom-line' "$MOCK_STORAGE/.config/autostart.sh"

# Install from diagnostics toggle
"$HOOK" install >/dev/null
test "$("$HOOK" status)" = "installed"
test -f "$MOCK_STORAGE/.config/autostart.sh.baseos-bak"
grep -qx 'echo user-custom-line' "$MOCK_STORAGE/.config/autostart.sh"
grep -q 'BASEOS-AIS' "$MOCK_STORAGE/.config/autostart.sh"
grep -q '/storage/overlays/flux-bezels-ra' "$MOCK_STORAGE/.config/autostart/00-baseos-roms.sh"
grep -q 'overlay0_overlay' "$MOCK_STORAGE/.config/autostart/00-baseos-roms.sh"
grep -q '/storage/overlays/flux-bezels-ra' "$HERE/tools/emmc-rocknix-autostart.sh"
grep -q 'overlay0_overlay' "$HERE/tools/emmc-rocknix-autostart.sh"
sh -n "$MOCK_STORAGE/.config/autostart/00-baseos-roms.sh"
sh -n "$HERE/tools/emmc-rocknix-autostart.sh"

# Idempotent second install must not duplicate block
"$HOOK" install >/dev/null
count="$(grep -c '# >>> BASEOS-AIS-TF-ROMS >>>' "$MOCK_STORAGE/.config/autostart.sh")"
test "$count" -eq 1

# Uninstall must remove only the tagged block and keep original user lines
"$HOOK" uninstall >/dev/null
test "$("$HOOK" status)" = "not-installed"
grep -qx 'echo user-custom-line' "$MOCK_STORAGE/.config/autostart.sh"
if grep -q 'BASEOS-AIS-TF-ROMS' "$MOCK_STORAGE/.config/autostart.sh"; then
  echo "uninstall left stale hook lines behind" >&2
  exit 1
fi
echo "baseos-emmc-roms-hook lifecycle OK"

echo "=== 6. Verify baseos-usb-storage safety & triggers ==="
UMS="$HERE/overlay/usr/sbin/baseos-usb-storage"
chmod +x "$UMS"
# Must hard-refuse internal eMMC
! "$UMS" --start --dry-run /dev/mmcblk0
! "$UMS" --start --dry-run /dev/mmcblk0p1
# Must accept TF card BASEOS-AIS partition
out_ums="$("$UMS" --start --dry-run /dev/mmcblk1p4)"
echo "$out_ums" | grep -qx "DEVICE=/dev/mmcblk1p4"
# Must detect fluxos.usb_storage=1 (and legacy baseos.usb_storage=1) from cmdline
printf 'root=/dev/mmcblk1p2 fluxos.usb_storage=1 quiet\n' > "$TMP/fake-cmdline"
BASEOS_CMDLINE_FILE="$TMP/fake-cmdline" BASEOS_USB_NEXT_BOOT_FLAG="$TMP/no-flag" "$UMS" --should-enter
# Must detect /data/usb-storage-next-boot flag
printf 'root=/dev/mmcblk1p2 quiet\n' > "$TMP/fake-cmdline-normal"
: > "$TMP/next-boot-flag"
BASEOS_CMDLINE_FILE="$TMP/fake-cmdline-normal" BASEOS_USB_NEXT_BOOT_FLAG="$TMP/next-boot-flag" "$UMS" --should-enter
# Must NOT trigger on normal boot
! BASEOS_CMDLINE_FILE="$TMP/fake-cmdline-normal" BASEOS_USB_NEXT_BOOT_FLAG="$TMP/no-flag" "$UMS" --should-enter
echo "baseos-usb-storage tests OK"

echo "=== 7. Verify unified single-OS FluxUI staging & direct-boot wiring ==="
FETCH_FLUXUI="$HERE/tools/fetch-fluxui.sh"
chmod +x "$FETCH_FLUXUI"
MOCK_FLUX="$TMP/mock-fluxui"
MOCK_WORK="$TMP/mock-work"
mkdir -p "$MOCK_FLUX/bin" "$MOCK_FLUX/config" "$MOCK_FLUX/lib" "$MOCK_FLUX/assets" "$MOCK_FLUX/profiles"
printf 'ELF' > "$MOCK_FLUX/bin/fluxui"
printf 'platforms = []\n' > "$MOCK_FLUX/config/platforms.toml"
printf 'SO' > "$MOCK_FLUX/lib/libflux_drm_handoff.so"
# Legacy multi-frontend wrappers (if present in an older bundle) must not be required or staged.
printf '#!/bin/sh\necho legacy\n' > "$MOCK_FLUX/launch.sh"
printf 'package_api=1\n' > "$MOCK_FLUX/baseos-frontend.conf"
printf 'profile_api=1\n' > "$MOCK_FLUX/profiles/pocket-ais.conf"
BASEOS_WORK_DIR="$MOCK_WORK" FLUXUI_BUNDLE_DIR="$MOCK_FLUX" "$FETCH_FLUXUI" pocket-ais >/dev/null
test -x "$MOCK_WORK/pocket-ais/fluxui/bin/fluxui"
test -f "$MOCK_WORK/pocket-ais/fluxui/config/platforms.toml"
test -f "$MOCK_WORK/pocket-ais/fluxui/lib/libflux_drm_handoff.so"
test ! -e "$MOCK_WORK/pocket-ais/fluxui/launch.sh"
test ! -e "$MOCK_WORK/pocket-ais/fluxui/baseos-frontend.conf"
test ! -e "$MOCK_WORK/pocket-ais/fluxui/profiles"
# Verify a bundle without any legacy wrapper files stages cleanly.
MOCK_FLUX_CLEAN="$TMP/mock-fluxui-clean"
mkdir -p "$MOCK_FLUX_CLEAN/bin" "$MOCK_FLUX_CLEAN/config"
printf 'ELF' > "$MOCK_FLUX_CLEAN/bin/fluxui"
printf 'platforms = []\n' > "$MOCK_FLUX_CLEAN/config/platforms.toml"
BASEOS_WORK_DIR="$MOCK_WORK" FLUXUI_BUNDLE_DIR="$MOCK_FLUX_CLEAN" "$FETCH_FLUXUI" pocket-ais >/dev/null
test -x "$MOCK_WORK/pocket-ais/fluxui/bin/fluxui"
test -f "$MOCK_WORK/pocket-ais/fluxui/config/platforms.toml"
# Verify missing platforms.toml is rejected.
MOCK_FLUX_BAD="$TMP/mock-fluxui-bad"
mkdir -p "$MOCK_FLUX_BAD/bin"
printf 'ELF' > "$MOCK_FLUX_BAD/bin/fluxui"
! BASEOS_WORK_DIR="$MOCK_WORK" FLUXUI_BUNDLE_DIR="$MOCK_FLUX_BAD" "$FETCH_FLUXUI" pocket-ais >/dev/null 2>&1
grep -q '/opt/fluxui/bin/fluxui' "$HERE/overlay/usr/sbin/frontend-session"
grep -q '/opt/fluxui/config/platforms.toml' "$HERE/overlay/usr/sbin/frontend-session"
grep -q '/data/fluxui-override/fluxui' "$HERE/overlay/usr/sbin/frontend-session"
grep -q 'BASEOS_UNIFIED_FLUXUI' "$HERE/build-rootfs.sh"
if grep -qE 'packaging/baseos|cp .*launch\.sh|chmod .*launch\.sh|baseos-frontend\.conf|pocket-ais\.conf' "$HERE/.github/workflows/build-pocket-ais.yml"; then
  echo "build-pocket-ais.yml still references legacy packaging/baseos wrapper" >&2
  exit 1
fi
if grep -qE '/opt/fluxui/launch\.sh|baseos-frontend\.conf|pocket-ais\.conf' "$HERE/overlay/usr/sbin/frontend-session"; then
  echo "frontend-session still references legacy multi-frontend wrapper" >&2
  exit 1
fi
for legacy in baseos-frontend-discovery baseos-frontend-manager baseos-frontend-compat baseos-frontend-paths boot-selector-held; do
  if grep -q "$legacy" "$HERE/overlay/usr/sbin/frontend-session"; then
    echo "frontend-session still references retired multi-frontend script: $legacy" >&2
    exit 1
  fi
  grep -q "$legacy" "$HERE/build-rootfs.sh"
done
echo "unified single-OS FluxUI staging & direct-boot wiring OK"

echo "=== 8. Verify baseos-partdev PARTLABEL resolution & eMMC isolation ==="
PARTDEV="$HERE/overlay/usr/sbin/baseos-partdev"
chmod +x "$PARTDEV"
MOCK_SYS="$TMP/mock-sys-block"
mkdir -p "$MOCK_SYS/mmcblk0p1" "$MOCK_SYS/mmcblk1p1" "$MOCK_SYS/mmcblk1p3" "$MOCK_SYS/mmcblk1p4"
printf 'DEVNAME=mmcblk0p1\nPARTNAME=BASEOS-AIS\n' > "$MOCK_SYS/mmcblk0p1/uevent"
printf 'DEVNAME=mmcblk1p1\nPARTNAME=BASEOS-AIS\n' > "$MOCK_SYS/mmcblk1p1/uevent"
printf 'DEVNAME=mmcblk1p3\nPARTNAME=userdata\n' > "$MOCK_SYS/mmcblk1p3/uevent"
printf 'DEVNAME=mmcblk1p4\nPARTNAME=boot\n' > "$MOCK_SYS/mmcblk1p4/uevent"
test "$(BASEOS_SYS_BLOCK="$MOCK_SYS" "$PARTDEV" BASEOS-AIS /dev/mmcblk1p4)" = "/dev/mmcblk1p1"
test "$(BASEOS_SYS_BLOCK="$MOCK_SYS" "$PARTDEV" userdata /dev/mmcblk1p3)" = "/dev/mmcblk1p3"
test "$(BASEOS_SYS_BLOCK="$MOCK_SYS" "$PARTDEV" boot /dev/mmcblk1p1)" = "/dev/mmcblk1p4"
test "$(BASEOS_SYS_BLOCK="$MOCK_SYS" "$PARTDEV" nonexistent /dev/mmcblk1p4)" = "/dev/mmcblk1p4"
if BASEOS_SYS_BLOCK="$MOCK_SYS" "$PARTDEV" nonexistent /dev/mmcblk0p1 >/dev/null 2>&1; then
  echo "baseos-partdev must refuse /dev/mmcblk0* fallback" >&2
  exit 1
fi
echo "baseos-partdev tests OK"

echo "=== 9. Verify eMMC zero-write blkid/noload guard & BT removal ==="
for s in "$HERE/overlay/usr/sbin/baseos-emmc-roms-hook" "$HERE/overlay/usr/sbin/baseos-wifi-load" "$HERE/overlay/usr/sbin/baseos-emmc-bridge"; do
  if grep -q 'blkid -s TYPE -o value' "$s"; then
    echo "$s must not use BusyBox-incompatible 'blkid -s TYPE -o value'" >&2
    exit 1
  fi
  grep -q 'ro,noload' "$s"
done
grep -q 'fluxos-bt-load' "$HERE/build-rootfs.sh"
if grep -q 'fluxos-bt-load' "$HERE/src/baseos-init.c"; then
  echo "src/baseos-init.c must not invoke fluxos-bt-load" >&2
  exit 1
fi
grep -q '# CONFIG_BT is not set' "$HERE/kernel/configs/pocket-ais-slim.fragment"
sh -n "$HERE/overlay/usr/sbin/baseos-emmc-roms-hook"
sh -n "$HERE/overlay/usr/sbin/baseos-wifi-load"
sh -n "$HERE/overlay/usr/sbin/systemctl"
sh -n "$HERE/overlay/usr/sbin/baseos-rk817-audio"
echo "eMMC noload & BT removal checks OK"

echo "=== 10. Verify pure FluxOS naming & OTA #2 cutover ==="
! grep -q 'ln -sfn fluxos "$STAGE/usr/share/baseos"' "$HERE/build-rootfs.sh"
! grep -q 'ln -sf fluxos-release "$STAGE/etc/baseos-release"' "$HERE/build-rootfs.sh"
grep -q 'FLUXOS_VERSION=' "$HERE/build-rootfs.sh"
! grep -q 'BASEOS_VERSION=' "$HERE/build-rootfs.sh"
grep -q 'OUT="$WORK/fluxos-$TARGET.img"' "$HERE/build-image.sh"
grep -q 'FLUXOS_PACKAGE_DIR=/opt/fluxui' "$HERE/overlay/usr/sbin/frontend-session"
grep -q '::sysinit:/usr/sbin/fluxos-init' "$HERE/overlay/etc/inittab"
grep -q '("format", "fluxos-update/1")' "$HERE/tools/mkupdate.py"
grep -q 'ev_format" != "fluxos-update/1"' "$HERE/overlay/usr/sbin/baseos-update"
grep -q 'pidof fluxos-ledd' "$HERE/overlay/usr/sbin/baseos-led"
! grep -q 'pidof baseos-ledd' "$HERE/overlay/usr/sbin/baseos-led"
test "$(BASEOS_SYS_BLOCK="$MOCK_SYS" "$PARTDEV" FLUXOS-AIS /dev/mmcblk1p4)" = "/dev/mmcblk1p1"
grep -q '/run/fluxos-led.sock' "$HERE/src/baseos-ledd.c"
! grep -q '/run/baseos-led.sock' "$HERE/src/baseos-ledd.c"
grep -q 'FLUXOS_INSTANCE_DIR=' "$HERE/overlay/usr/sbin/frontend-session"
grep -q 'kobject_create_and_add("fluxos_panel"' "$HERE/kernel/patches/0004-pocket-ais-baseos-panel-refresh.patch"
echo "Pure FluxOS OTA #2 checks OK"
