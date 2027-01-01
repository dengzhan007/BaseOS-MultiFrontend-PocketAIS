#!/bin/sh
# Compose a flashable RK3562 Pocket AIS TF-card image (work/<target>/fluxos-<target>.img).
#
# Runs completely rootless using mke2fs -d, mkfs.vfat, mtools, dd, lz4, mkimage, and tools/mkgpt.py.
# Usage: ./build-image.sh [target]
# Optional:
#   FLUXOS_UBOOT_BIN=/path/to/rk3562-uboot-16m.bin  Override bootloader blob (legacy: BASEOS_UBOOT_BIN)
#   FLUXOS_KERNEL_IMG=/path/to/Image                Override Linux kernel Image (legacy: BASEOS_KERNEL_IMG)
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-pocket-ais}"
eval "$(python3 "$HERE/tools/device_profile.py" shell "$TARGET")"

for cmd in python3 dd truncate mkfs.vfat mcopy mmd mke2fs tar lz4 mkimage; do
  command -v "$cmd" >/dev/null 2>&1 || {
    echo "build-image: required tool missing: $cmd" >&2
    exit 1
  }
done

WORK="$HERE/work/$TARGET"
FW_DIR="$WORK/firmware"
if [ -n "${FLUXOS_UBOOT_BIN:-${BASEOS_UBOOT_BIN:-}}" ]; then
  UBOOT_BIN="${FLUXOS_UBOOT_BIN:-$BASEOS_UBOOT_BIN}"
elif [ -f "$WORK/uboot-standard/rk3562-uboot-16m.bin" ]; then
  UBOOT_BIN="$WORK/uboot-standard/rk3562-uboot-16m.bin"
else
  UBOOT_BIN="$FW_DIR/rk3562-uboot-16m.bin"
fi
if [ -n "${FLUXOS_KERNEL_IMG:-${BASEOS_KERNEL_IMG:-}}" ]; then
  KERNEL_IMG="${FLUXOS_KERNEL_IMG:-$BASEOS_KERNEL_IMG}"
elif [ -f "$WORK/kernel-slim/Image" ]; then
  KERNEL_IMG="$WORK/kernel-slim/Image"
else
  KERNEL_IMG="$FW_DIR/Image"
fi
DTB_IMG="$FW_DIR/$PROFILE_DTB"
if [ "$TARGET" = "pocket-ais" ] && [ -f "$HERE/tools/patch-dtb-overclock.py" ] && command -v dtc >/dev/null 2>&1; then
  OC_DTB="$WORK/$PROFILE_DTB"
  python3 "$HERE/tools/patch-dtb-overclock.py" "$DTB_IMG" "$OC_DTB"
  DTB_IMG="$OC_DTB"
fi
ROOTFS_TAR="$WORK/rootfs.tar"
EXTLINUX="$HERE/boot/extlinux/extlinux.conf"
OUT="$WORK/fluxos-$TARGET.img"

for req in "$UBOOT_BIN" "$KERNEL_IMG" "$DTB_IMG" "$ROOTFS_TAR" "$EXTLINUX"; do
  [ -f "$req" ] || { echo "build-image: missing $req" >&2; exit 1; }
done

echo "Using bootloader blob: $UBOOT_BIN ($(wc -c < "$UBOOT_BIN") bytes)"
echo "Using Linux kernel Image: $KERNEL_IMG ($(wc -c < "$KERNEL_IMG") bytes)"

# 5-entry RK3562 A/B GPT geometry (512-byte sectors, reusing the 128 MiB boot window):
#   LBA 64..32767      U-Boot (16 MiB gap)
#   p1  boot            64 MiB static read-only FAT32 ("BASEOS_BOOT": logo/charge BMP + legacy fallback)
#   p5  boot_fit        32 MiB raw FIT (slot A; slot B 32 MiB unallocated right after, synced with rootfs)
#   p2  rootfs         256 MiB ext4 ro (slot A, LBA 294912 — identical to legacy layout)
#   --  (slot B)       256 MiB unallocated (A/B update target)
#   p3  userdata       256 MiB ext4 (/data)
#   p4  BASEOS-AIS      64 MiB FAT32 initial (expanded on first boot by gptgrow)
BOOT_START=32768
BOOT_SECTORS=$((64 * 2048))
BOOT_FIT_SECTORS=$((32 * 2048))
SLOT_SECTORS=$((256 * 2048))
USERDATA_SECTORS=$((256 * 2048))
STORAGE_INIT_SECTORS=$((64 * 2048))

BOOT_FIT_A_START=$((BOOT_START + BOOT_SECTORS))
SLOT_A_START=$((BOOT_START + BOOT_SECTORS + 2 * BOOT_FIT_SECTORS))
USERDATA_START=$((SLOT_A_START + 2 * SLOT_SECTORS))
STORAGE_START=$((USERDATA_START + USERDATA_SECTORS))
TOTAL_SECTORS=$((STORAGE_START + STORAGE_INIT_SECTORS + 2048))
STORAGE_SECTORS=$((TOTAL_SECTORS - 4 - STORAGE_START + 1))

TMP="$WORK/.img-tmp"
rm -rf "$TMP"
mkdir -p "$TMP"
trap 'rm -rf "$TMP"' EXIT

# Compress ARM64 Linux Image with standard independent-block LZ4 frame (matching U-Boot ulz4fn)
# and wrap as a legacy uImage targeting 0x00400000 (non-overlapping with kernel_addr_r=0x04000000).
UIMAGE_LZ4="$WORK/uImage.lz4"
lz4 -9 -f --no-frame-crc "$KERNEL_IMG" "$TMP/Image.lz4" >/dev/null
mkimage -A arm64 -O linux -T kernel -C lz4 \
  -a 0x00400000 -e 0x00400000 -n "FluxOS-RK3562" \
  -d "$TMP/Image.lz4" "$UIMAGE_LZ4" >/dev/null
echo "Packaged LZ4 kernel: $(wc -c < "$KERNEL_IMG") B Image -> $(wc -c < "$UIMAGE_LZ4") B uImage.lz4"

# Package A/B raw FIT image (boot.fit) bundling LZ4 kernel + patched DTB (dw-wdt + OC OPPs)
# for p5 boot_fit so OTA never needs to mount or rewrite FAT32 p1.
BOOT_FIT="$WORK/boot.fit"
cat > "$TMP/boot.its" <<FIT_EOF
/dts-v1/;
/ {
    description = "FluxOS Pocket AIS RK3562 FIT (LZ4 kernel + DTB)";
    #address-cells = <1>;
    images {
        kernel-1 {
            description = "FluxOS RK3562 Linux 5.10.226 (LZ4)";
            data = /incbin/("$TMP/Image.lz4");
            type = "kernel";
            arch = "arm64";
            os = "linux";
            compression = "lz4";
            load = <0x00400000>;
            entry = <0x00400000>;
        };
        fdt-1 {
            description = "Pocket AIS RK3562 DTB";
            data = /incbin/("$DTB_IMG");
            type = "flat_dt";
            arch = "arm64";
            compression = "none";
            load = <0x08300000>;
        };
    };
    configurations {
        default = "conf-1";
        conf-1 {
            description = "Pocket AIS RK3562";
            kernel = "kernel-1";
            fdt = "fdt-1";
        };
    };
};
FIT_EOF
mkimage -f "$TMP/boot.its" "$BOOT_FIT" >/dev/null
echo "Packaged raw A/B FIT: $(wc -c < "$BOOT_FIT") B boot.fit"

# Generate FluxUI Editorial Dark power-off charging BMP frames and bootlogo for U-Boot distro logo.
CHARGE_BMP_DIR="$WORK/charge-bmp"
rm -rf "$CHARGE_BMP_DIR"
python3 "$HERE/tools/gen_charge_bmp.py" --out-dir "$CHARGE_BMP_DIR"

BOOTLOGO_DIR="$WORK/bootlogo"
rm -rf "$BOOTLOGO_DIR"
python3 "$HERE/tools/gen_bootlogo.py" --out-dir "$BOOTLOGO_DIR"

echo "Creating sparse image ($TOTAL_SECTORS sectors = $((TOTAL_SECTORS / 2048)) MiB)..."
rm -f "$OUT"
truncate -s $((TOTAL_SECTORS * 512)) "$OUT"

# 1. Write Rockchip RK3562 U-Boot (idblock @ LBA 64 + FIT @ LBA 16384).
dd if="$UBOOT_BIN" of="$OUT" bs=512 seek=64 conv=notrunc status=none

# 2. Write protective MBR + Primary & Backup GPT (LBA 0..3 and total-3..total-1).
python3 "$HERE/tools/mkgpt.py" "$OUT" \
  "$TOTAL_SECTORS" "$BOOT_SECTORS" "$SLOT_SECTORS" "$USERDATA_SECTORS" "$BOOT_FIT_SECTORS"

# Clear FAT32 dirty/surface-scan flags (offset 0x41 in primary + backup boot sectors)
# so Windows/macOS never pops up "scan and fix" prompts on a freshly flashed TF card (P0-3).
clear_fat32_dirty_bit() {
  python3 - "$1" <<'PY'
import sys
path = sys.argv[1]
with open(path, "r+b") as f:
    for sector in (0, 6):
        base = sector * 512
        f.seek(base)
        buf = f.read(512)
        if len(buf) == 512 and buf[82:87] == b"FAT32" and buf[510:512] == b"\x55\xaa":
            val = buf[65] & ~0x03
            if val != buf[65]:
                f.seek(base + 65)
                f.write(bytes([val]))
PY
}

# 3. Populate p1: FAT32 boot partition ("BASEOS_BOOT", 4 KiB clusters for faster U-Boot fatload).
BOOT_IMG="$TMP/boot.vfat"
truncate -s $((BOOT_SECTORS * 512)) "$BOOT_IMG"
mkfs.vfat -F 32 -s 8 -n BASEOS_BOOT "$BOOT_IMG" >/dev/null
export MTOOLS_SKIP_CHECK=1
mmd -i "$BOOT_IMG" ::/extlinux
mcopy -i "$BOOT_IMG" "$UIMAGE_LZ4" ::/uImage.lz4
mcopy -i "$BOOT_IMG" "$DTB_IMG" "::/$PROFILE_DTB"
mcopy -i "$BOOT_IMG" "$EXTLINUX" ::/extlinux/extlinux.conf
if [ -f "$BOOTLOGO_DIR/logo.bmp" ]; then
  mcopy -i "$BOOT_IMG" "$BOOTLOGO_DIR/logo.bmp" ::/logo.bmp
fi
for bmp in battery_0.bmp battery_1.bmp battery_2.bmp battery_3.bmp battery_4.bmp battery_5.bmp battery_fail.bmp; do
  if [ -f "$CHARGE_BMP_DIR/$bmp" ]; then
    mcopy -i "$BOOT_IMG" "$CHARGE_BMP_DIR/$bmp" "::/$bmp"
  elif [ -f "$FW_DIR/$bmp" ]; then
    mcopy -i "$BOOT_IMG" "$FW_DIR/$bmp" "::/$bmp"
  fi
done
clear_fat32_dirty_bit "$BOOT_IMG"
dd if="$BOOT_IMG" of="$OUT" bs=512 seek="$BOOT_START" conv=notrunc status=none

# 3b. Populate p5: raw A/B boot_fit (slot A).
dd if="$BOOT_FIT" of="$OUT" bs=512 seek="$BOOT_FIT_A_START" conv=notrunc status=none

# 4. Populate p2: read-only ext4 rootfs (slot A, no journal needed on ro mount).
ROOTFS_DIR="$TMP/rootfs"
mkdir -p "$ROOTFS_DIR"
tar -xf "$ROOTFS_TAR" -C "$ROOTFS_DIR"
ROOTFS_IMG="$TMP/rootfs.ext4"
mke2fs -q -t ext4 -L rootfs -d "$ROOTFS_DIR" \
  -O ^has_journal,^metadata_csum_seed,^orphan_file \
  "$ROOTFS_IMG" "${SLOT_SECTORS}s"
dd if="$ROOTFS_IMG" of="$OUT" bs=512 seek="$SLOT_A_START" conv=notrunc status=none

# 5. Populate p3: ext4 userdata (/data).
DATA_DIR="$TMP/userdata"
mkdir -p "$DATA_DIR/baseos"
: > "$DATA_DIR/baseos/selftest-seeded"
USERDATA_IMG="$TMP/userdata.ext4"
mke2fs -q -t ext4 -L userdata -d "$DATA_DIR" \
  -O ^metadata_csum_seed,^orphan_file \
  "$USERDATA_IMG" "${USERDATA_SECTORS}s"
dd if="$USERDATA_IMG" of="$OUT" bs=512 seek="$USERDATA_START" conv=notrunc status=none

# 6. Populate p4: FAT32 BASEOS-AIS (desktop-visible storage, expanded on first boot).
STORAGE_IMG="$TMP/fluxos-storage.vfat"
truncate -s $((STORAGE_SECTORS * 512)) "$STORAGE_IMG"
mkfs.vfat -F 32 -n BASEOS-AIS "$STORAGE_IMG" >/dev/null
for d in Roms Roms/PORTS BIOS Saves Frontends Themes; do
  mmd -i "$STORAGE_IMG" "::/$d"
done
cat > "$TMP/README.txt" <<'EOF'
FluxOS for AISLPC Pocket AIS (RK3562)
=====================================
- Place ROMs under Roms/<system>/ and PortMaster ports under Roms/PORTS/
- Place BIOS files under BIOS/
- Place frontend packages under Frontends/
- Hold Back key at power-on to boot stock OS on internal eMMC
- Hold HOME key while plugging USB-C to enter exclusive USB Mass Storage mode
EOF
mcopy -i "$STORAGE_IMG" "$TMP/README.txt" ::/README.txt
cat > "$TMP/wifi.conf.example" <<'EOF'
# Rename this file to wifi.conf on the root of BASEOS-AIS to auto-connect Wi-Fi.
SSID=YourWiFiName
PSK=YourWiFiPassword
EOF
mcopy -i "$STORAGE_IMG" "$TMP/wifi.conf.example" ::/wifi.conf.example
if [ -d "$HERE/overlay/usr/share/baseos/selftest-frontend" ]; then
  mmd -i "$STORAGE_IMG" ::/Frontends/BaseOS-SelfTest ::/Frontends/BaseOS-SelfTest/profiles
  mcopy -i "$STORAGE_IMG" "$HERE/overlay/usr/share/baseos/selftest-frontend/baseos-frontend.conf" ::/Frontends/BaseOS-SelfTest/baseos-frontend.conf
  mcopy -i "$STORAGE_IMG" "$HERE/overlay/usr/share/baseos/selftest-frontend/launch.sh" ::/Frontends/BaseOS-SelfTest/launch.sh
  mcopy -i "$STORAGE_IMG" "$HERE/overlay/usr/share/baseos/selftest-frontend/profiles/default.conf" ::/Frontends/BaseOS-SelfTest/profiles/default.conf
fi
clear_fat32_dirty_bit "$STORAGE_IMG"
dd if="$STORAGE_IMG" of="$OUT" bs=512 seek="$STORAGE_START" conv=notrunc status=none

echo "composed $OUT ($(du -h "$OUT" | cut -f1))"
