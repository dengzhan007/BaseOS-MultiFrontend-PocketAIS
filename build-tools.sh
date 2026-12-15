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
    build-base pkgconf \
    busybox-static e2fsprogs-static \
    freetype-dev freetype-static \
    zlib-static libpng-static bzip2-static brotli-static \
    linux-headers

  cp /bin/busybox.static /out/busybox
  cp /sbin/e2fsck.static /out/e2fsck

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

  chmod 0755 /out/busybox /out/e2fsck /out/gptgrow /out/gptslot \
             /out/boot-clock /out/baseos-boot-anim \
             /out/fbsplash /out/baseos-control-center
'

"$HERE/tools/tools-stamp.sh" > "$OUT/.stamp"
echo "Built tools in $OUT:"
ls -lh "$OUT"
