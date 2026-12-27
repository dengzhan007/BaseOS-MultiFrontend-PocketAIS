#!/usr/bin/env python3
"""Build a BaseOS `.aisupd` system-update payload from a composed RK3562 image.

The payload is the active rootfs slot (p2) of a finished image, gzipped, plus a
manifest (and optionally the boot kernel `uImage.lz4` for p1). Applying it
writes those exact bytes into the *inactive* slot of an installed TF card and
flips the GPT, so the updated device ends up byte-identical to a freshly
flashed one — verified by SHA-256 over the decompressed slot image (and
`uImage.lz4` when present).

Usage: mkupdate.py [--uimage PATH] IMAGE TARGET VERSION BUILD OUTPUT
"""
import argparse
import gzip
import hashlib
import io
import struct
import sys
import tarfile
from pathlib import Path

SECTOR = 512
CHUNK = 4 * 1024 * 1024
ROOTFS_INDEX = 1  # RK3562 4-partition layout: p1=boot, p2=rootfs, p3=userdata, p4=BASEOS


def die(msg: str) -> None:
    sys.exit(f"mkupdate: {msg}")


def rootfs_extent(image: Path) -> tuple[int, int]:
    """Return (start_sector, sector_count) of the `rootfs` partition."""
    with image.open("rb") as handle:
        handle.seek(SECTOR)
        header = handle.read(SECTOR)
        if header[:8] != b"EFI PART":
            die("no primary GPT in the image")
        entries_lba = struct.unpack_from("<Q", header, 72)[0]
        count, size = struct.unpack_from("<II", header, 80)
        handle.seek(entries_lba * SECTOR)
        table = handle.read(count * size)
        entry = table[ROOTFS_INDEX * size : (ROOTFS_INDEX + 1) * size]
    name = entry[56:128].decode("utf-16-le").rstrip("\0")
    if name != "rootfs":
        die(f"partition {ROOTFS_INDEX + 1} is {name!r}, expected 'rootfs'")
    start, end = struct.unpack_from("<QQ", entry, 32)
    return start, end - start + 1


def package_image(
    image: Path,
    target: str,
    version: str,
    build: str,
    uimage: Path | None = None,
) -> tuple[bytes, bytes, bytes | None]:
    start, sectors = rootfs_extent(image)
    size = sectors * SECTOR
    print(f"rootfs slot at LBA {start}, {sectors} sectors ({size} bytes)")

    digest = hashlib.sha256()
    compressed = io.BytesIO()
    stamps = {
        f"BASEOS_VERSION={version}".encode(): False,
        f"BASEOS_BUILD={build}".encode(): False,
    }
    window = max(len(stamp) for stamp in stamps)
    tail = b""

    with image.open("rb") as handle, gzip.GzipFile(
        fileobj=compressed, mode="wb", compresslevel=6, mtime=0
    ) as gz:
        handle.seek(start * SECTOR)
        remaining = size
        while remaining:
            chunk = handle.read(min(CHUNK, remaining))
            if not chunk:
                die("image is shorter than the rootfs partition it declares")
            remaining -= len(chunk)
            digest.update(chunk)
            gz.write(chunk)
            haystack = tail + chunk
            for stamp, seen in stamps.items():
                if not seen and stamp in haystack:
                    stamps[stamp] = True
            tail = chunk[-window:]

    for stamp, seen in stamps.items():
        if not seen:
            die(f"the image does not contain {stamp.decode()} — rebuild the rootfs first")

    uimage_blob: bytes | None = None
    fields: list[tuple[str, object]] = [
        ("format", "baseos-update/1"),
        ("target", target),
        ("version", version),
        ("build", build),
        ("slot-sectors", sectors),
        ("image-size", size),
        ("image-sha256", digest.hexdigest()),
    ]
    if uimage is not None:
        if not uimage.is_file():
            die(f"uImage file not found: {uimage}")
        uimage_blob = uimage.read_bytes()
        if not uimage_blob:
            die(f"uImage file is empty: {uimage}")
        uimage_sha = hashlib.sha256(uimage_blob).hexdigest()
        fields.append(("uimage-size", len(uimage_blob)))
        fields.append(("uimage-sha256", uimage_sha))
        print(f"uImage.lz4: {uimage} ({len(uimage_blob)} bytes, sha256={uimage_sha})")

    manifest = "".join(f"{key}={value}\n" for key, value in fields).encode()
    return manifest, compressed.getvalue(), uimage_blob


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--uimage",
        type=Path,
        default=None,
        help="optional p1 uImage.lz4 kernel image to bundle in the payload",
    )
    parser.add_argument("image", type=Path)
    parser.add_argument("target")
    parser.add_argument("version")
    parser.add_argument("build")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    manifest, payload, uimage_blob = package_image(
        args.image, args.target, args.version, args.build, args.uimage
    )
    members = [("manifest", manifest), ("rootfs.img.gz", payload)]
    if uimage_blob is not None:
        members.append(("uImage.lz4", uimage_blob))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tarfile.open(args.output, "w", format=tarfile.USTAR_FORMAT) as archive:
        for name, blob in members:
            info = tarfile.TarInfo(name)
            info.size = len(blob)
            info.mtime = 0
            info.uid = info.gid = 0
            info.uname = info.gname = "root"
            archive.addfile(info, io.BytesIO(blob))

    metadata = dict(line.split("=", 1) for line in manifest.decode().splitlines())
    print(f"payload:  {args.output} ({args.output.stat().st_size} bytes)")
    print(f"target:   {args.target}")
    print(f"version:  {args.version} ({args.build})")
    print(f"sha256:   {metadata['image-sha256']}    (decompressed whole slot)")
    if "uimage-sha256" in metadata:
        print(f"uimage:   {metadata['uimage-sha256']}    ({metadata['uimage-size']} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
