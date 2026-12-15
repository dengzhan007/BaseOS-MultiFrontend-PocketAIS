#!/bin/sh
# Build static aarch64 userspace tools for BaseOS-MultiFrontend-PocketAIS into work/tools/.
#
# Uses an alpine:3.20 (linux/arm64) container so all binaries are statically linked
# against musl with zero host glibc dependency on the RK3562 rootfs.
#
# Usage: ./build-tools.sh
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="$HERE/work/tools"
mkdir -p "$OUT"

ALPINE_IMAGE="${BASEOS_ALPINE_IMAGE:-alpine:3.20}"

echo "Building static aarch64 tools in $ALPINE_IMAGE (linux/arm64)..."
docker run --rm --platform linux/arm64 \
  -v "$HERE":/repo:ro \
  -v "$OUT":/out \
  "$ALPINE_IMAGE" sh -euc '
  apk add --no-cache \
    build-base pkgconf ca-certificates tar xz \
    busybox-static \
    freetype-dev freetype-static \
    zlib-static libpng-static bzip2-static brotli-static \
    linux-headers

  cp /bin/busybox.static /out/busybox

  CFLAGS="-static -O2 -Wall -Wextra"
  FT_FLAGS="$(pkg-config --static --cflags --libs freetype2)"

  gcc $CFLAGS -o /out/gptgrow /repo/tools/gptgrow.c
  gcc $CFLAGS -o /out/gptslot /repo/tools/gptslot.c
  gcc $CFLAGS -o /out/boot-clock /repo/src/boot-clock.c
  gcc $CFLAGS -o /out/baseos-boot-anim /repo/src/baseos-boot-anim.c
  gcc $CFLAGS -o /out/fbsplash /repo/src/fbsplash.c $FT_FLAGS -lm
  gcc $CFLAGS -o /out/baseos-control-center /repo/src/baseos-control-center.c $FT_FLAGS -lm

  strip /out/gptgrow /out/gptslot /out/boot-clock /out/baseos-boot-anim \
        /out/fbsplash /out/baseos-control-center

  # Build static e2fsck (same pinned version & SHA-256 as upstream BaseOS-MultiFrontend).
  if [ ! -x /out/e2fsck ]; then
    E2FS_VERSION=1.47.2
    E2FS_SHA256=08242e64ca0e8194d9c1caad49762b19209a06318199b63ce74ae4ef2d74e63c
    cd /tmp
    wget -q -t 3 -T 60 "https://mirrors.edge.kernel.org/pub/linux/kernel/people/tytso/e2fsprogs/v$E2FS_VERSION/e2fsprogs-$E2FS_VERSION.tar.xz"
    echo "$E2FS_SHA256  e2fsprogs-$E2FS_VERSION.tar.xz" | sha256sum -c -
    tar xf "e2fsprogs-$E2FS_VERSION.tar.xz"
    cd "e2fsprogs-$E2FS_VERSION"
    ./configure --disable-nls --disable-debugfs --disable-imager --disable-resizer \
      --disable-defrag --disable-uuidd --disable-fuse2fs --disable-e2initrd-helper \
      --disable-mmp --disable-tdb --disable-fsck LDFLAGS=-static >/dev/null
    make -j"$(nproc)" libs >/dev/null 2>&1
    make -j"$(nproc)" -C e2fsck e2fsck >/dev/null 2>&1
    strip e2fsck/e2fsck
    cp e2fsck/e2fsck /out/e2fsck
  fi

  chmod 0755 /out/busybox /out/e2fsck /out/gptgrow /out/gptslot \
             /out/boot-clock /out/baseos-boot-anim \
             /out/fbsplash /out/baseos-control-center
'

"$HERE/tools/tools-stamp.sh" > "$OUT/.stamp"
echo "Built tools in $OUT:"
ls -lh "$OUT"
