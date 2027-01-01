#!/usr/bin/env python3
"""Create the RK3562 Pocket AIS A/B GPT on a BaseOS image.

Layout (512-byte sectors, 8 GPT entries at LBA 2..3, U-Boot at LBA 64..32767):

    LBA 0            Protective MBR
    LBA 1            Primary GPT header
    LBA 2..3         Primary GPT entries (8 x 128 bytes = 1024 bytes)
    LBA 64..32767    Rockchip U-Boot (idblock @ 64 + FIT @ 16384, 16 MiB gap)
    p1  boot         FAT32 "BASEOS_BOOT" (64 MiB static assets when boot_fit enabled, or 128 MiB legacy)
    p5  boot_fit     (optional) raw FIT slot A (32 MiB; slot B unallocated right after)
    p2  rootfs       ext4 ro, slot A (immediately after boot / boot_fit A+B region)
    --  (slot B)     unallocated, identical size to slot A (A/B update target)
    p3  userdata     ext4 /data
    p4  BASEOS-AIS   FAT32 user-visible storage (expanded on first boot by gptgrow)
    LBA total-3..-2  Backup GPT entries
    LBA total-1      Backup GPT header

p1..p3 and p5 carry GPT attribute bits 62 (hidden) and 63 (no drive letter) so Windows
and macOS mount only p4 (BASEOS-AIS). p1 additionally sets bit 2 (legacy_boot)
so Rockchip U-Boot (`part list mmc 1 -bootable`) detects BASEOS_BOOT on TF card.

Matches tools/gptslot.c (IDX_BOOT=0, IDX_ROOTFS=1, IDX_AFTER=2, IDX_BOOT_FIT=4) and
tools/gptgrow.c (8 entries, backup at total-3..-1, last_usable=total-4).

Usage:
    mkgpt.py IMAGE TOTAL_SECTORS BOOT_SECTORS SLOT_SECTORS USERDATA_SECTORS [BOOT_FIT_SECTORS]
"""
import struct
import sys
import uuid
import zlib

SECTOR = 512
NUM_ENTRIES = 8
ENTRY_SIZE = 128
FIRST_USABLE_LBA = 32768  # 16 MiB (leaves LBA 64..32767 for RK3562 U-Boot)

# Deterministic GUIDs for reproducible images.
DISK_GUID = uuid.UUID("9f356200-a150-4b05-8a00-000000000000")
MS_BASIC_DATA_GUID = uuid.UUID("ebd0a0a2-b9e5-4433-87c0-68b6b72699c7")
LINUX_FS_GUID = uuid.UUID("0fc63daf-8483-4772-8e79-3d69d8477de4")

PART_GUIDS = {
    "boot": (MS_BASIC_DATA_GUID, uuid.UUID("9f356200-a150-4b05-8a01-000000000001")),
    "rootfs": (LINUX_FS_GUID, uuid.UUID("614e0000-0000-4b53-8000-1d28000054a9")),
    "userdata": (LINUX_FS_GUID, uuid.UUID("9f356200-a150-4b05-8a03-000000000003")),
    "BASEOS-AIS": (MS_BASIC_DATA_GUID, uuid.UUID("9f356200-a150-4b05-8a04-000000000004")),
    "boot_fit": (LINUX_FS_GUID, uuid.UUID("9f356200-a150-4b05-8a05-000000000005")),
}

# Bit 2 "legacy BIOS bootable" (required by Rockchip U-Boot distro_bootcmd).
LEGACY_BOOT_ATTRIBUTE = 0x0000000000000004
# Bit 62 "hidden" + bit 63 "no drive letter".
HIDDEN_ATTRIBUTES = 0xC000000000000000


def die(msg: str) -> None:
    sys.exit(f"mkgpt: {msg}")


def make_entry(name: str, start: int, end: int, attrs: int) -> bytes:
    type_guid, uniq_guid = PART_GUIDS[name]
    entry = bytearray(ENTRY_SIZE)
    entry[0:16] = type_guid.bytes_le
    entry[16:32] = uniq_guid.bytes_le
    struct.pack_into("<QQQ", entry, 32, start, end, attrs)
    encoded = name.encode("utf-16-le")
    entry[56 : 56 + len(encoded)] = encoded
    return bytes(entry)


def make_protective_mbr(total_sectors: int) -> bytes:
    mbr = bytearray(SECTOR)
    part_offset = 446
    mbr[part_offset + 0] = 0x00
    mbr[part_offset + 1] = 0x00
    mbr[part_offset + 2] = 0x02
    mbr[part_offset + 3] = 0x00
    mbr[part_offset + 4] = 0xEE
    mbr[part_offset + 5] = 0xFF
    mbr[part_offset + 6] = 0xFF
    mbr[part_offset + 7] = 0xFF
    struct.pack_into("<II", mbr, part_offset + 8, 1, min(total_sectors - 1, 0xFFFFFFFF))
    mbr[510] = 0x55
    mbr[511] = 0xAA
    return bytes(mbr)


def make_gpt_header(
    current_lba: int,
    other_lba: int,
    first_usable: int,
    last_usable: int,
    entries_lba: int,
    table_crc: int,
) -> bytes:
    hdr = bytearray(SECTOR)
    hdr[0:8] = b"EFI PART"
    struct.pack_into("<I", hdr, 8, 0x00010000)
    struct.pack_into("<I", hdr, 12, 92)
    struct.pack_into("<I", hdr, 16, 0)
    struct.pack_into("<I", hdr, 20, 0)
    struct.pack_into("<QQ", hdr, 24, current_lba, other_lba)
    struct.pack_into("<QQ", hdr, 40, first_usable, last_usable)
    hdr[56:72] = DISK_GUID.bytes_le
    struct.pack_into("<Q", hdr, 72, entries_lba)
    struct.pack_into("<III", hdr, 80, NUM_ENTRIES, ENTRY_SIZE, table_crc)
    crc = zlib.crc32(bytes(hdr[:92])) & 0xFFFFFFFF
    struct.pack_into("<I", hdr, 16, crc)
    return bytes(hdr)


def main() -> int:
    if len(sys.argv) not in (6, 7):
        die(
            "usage: mkgpt.py IMAGE TOTAL_SECTORS BOOT_SECTORS SLOT_SECTORS "
            "USERDATA_SECTORS [BOOT_FIT_SECTORS]"
        )

    img_path = sys.argv[1]
    total = int(sys.argv[2])
    boot_sectors = int(sys.argv[3])
    slot_sectors = int(sys.argv[4])
    userdata_sectors = int(sys.argv[5])
    boot_fit_sectors = int(sys.argv[6]) if len(sys.argv) == 7 else 0

    last_usable = total - 4
    boot_start = FIRST_USABLE_LBA
    boot_end = boot_start + boot_sectors - 1
    boot_fit_a_start = boot_end + 1
    boot_fit_a_end = boot_fit_a_start + boot_fit_sectors - 1
    boot_fit_b_start = boot_fit_a_start + boot_fit_sectors
    slot_a_start = boot_end + 1 + 2 * boot_fit_sectors
    slot_a_end = slot_a_start + slot_sectors - 1
    slot_b_start = slot_a_start + slot_sectors
    userdata_start = slot_a_start + 2 * slot_sectors
    userdata_end = userdata_start + userdata_sectors - 1
    baseos_start = userdata_end + 1
    baseos_end = last_usable

    if baseos_start >= baseos_end:
        die("image too small for requested partition sizes")

    partitions = [
        ("boot", boot_start, boot_end, HIDDEN_ATTRIBUTES | LEGACY_BOOT_ATTRIBUTE),
        ("rootfs", slot_a_start, slot_a_end, HIDDEN_ATTRIBUTES),
        ("userdata", userdata_start, userdata_end, HIDDEN_ATTRIBUTES),
        ("BASEOS-AIS", baseos_start, baseos_end, 0),
    ]
    if boot_fit_sectors > 0:
        partitions.append(("boot_fit", boot_fit_a_start, boot_fit_a_end, HIDDEN_ATTRIBUTES))

    entries = [make_entry(n, s, e, a) for (n, s, e, a) in partitions]
    while len(entries) < NUM_ENTRIES:
        entries.append(bytes(ENTRY_SIZE))

    table = b"".join(entries)
    assert len(table) == 2 * SECTOR
    table_crc = zlib.crc32(table) & 0xFFFFFFFF
    backup_entries_lba = total - 3
    backup_hdr_lba = total - 1

    with open(img_path, "r+b") as f:
        f.seek(0)
        f.write(make_protective_mbr(total))
        f.seek(1 * SECTOR)
        f.write(make_gpt_header(1, backup_hdr_lba, FIRST_USABLE_LBA, last_usable, 2, table_crc))
        f.seek(2 * SECTOR)
        f.write(table)
        f.seek(backup_entries_lba * SECTOR)
        f.write(table)
        f.seek(backup_hdr_lba * SECTOR)
        f.write(
            make_gpt_header(
                backup_hdr_lba, 1, FIRST_USABLE_LBA, last_usable, backup_entries_lba, table_crc
            )
        )

    for idx, (name, start, end, _) in enumerate(partitions, start=1):
        print(f"p{idx} {name:<10} start={start:>9} end={end:>9} sectors={end - start + 1:>9}")
    if boot_fit_sectors > 0:
        print(
            f"-- {'(fit B)':<10} start={boot_fit_b_start:>9} "
            f"end={boot_fit_b_start + boot_fit_sectors - 1:>9} sectors={boot_fit_sectors:>9} unallocated"
        )
    print(
        f"-- {'(slot B)':<10} start={slot_b_start:>9} "
        f"end={slot_b_start + slot_sectors - 1:>9} sectors={slot_sectors:>9} unallocated"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
