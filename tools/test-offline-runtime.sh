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

out_tc="$(BASEOS_MOCK_EMMC_BRIDGE=1 "$HERE/overlay/usr/sbin/baseos-launch-toolchain" --dry-run demo.sh)"
echo "$out_tc" | grep -qx "MODE=emmc-bridge"
echo "$out_tc" | grep -qx "RETROHANDLE_DEVICE=pocket-ais"

echo "=== ALL OFFLINE RUNTIME TESTS PASSED ==="
