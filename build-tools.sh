#!/bin/sh
# Build static aarch64 userspace tools for BaseOS-MultiFrontend-PocketAIS into work/tools/.
#
# Uses an alpine:3.20 (linux/arm64) container so all binaries are statically linked
# against musl with zero host glibc dependency on the RK3562 rootfs.
#
# Binaries & assets produced:
#   work/tools/busybox                (Alpine busybox-static)
#   work/tools/e2fsck                 (e2fsprogs 1.47.2, static)
#   work/tools/gptgrow                (first-boot p4 GPT expander, static)
#   work/tools/gptslot                (A/B root slot geometry & flip, static)
#   work/tools/boot-clock             (boot timing helper, static)
#   work/tools/baseos-boot-anim       (boot animation helper, static)
#   work/tools/baseos-ledd            (native UART1 joystick RGB LED daemon, static)
#   work/tools/fbsplash               (framebuffer splash, static + freetype)
#   work/tools/baseos-control-center  (native framebuffer control center, static + freetype)
#   work/tools/boot.ttf               (Lexend primary UI font for fbsplash & control center)
#   work/tools/boot-cjk.ttc           (WenQuanYi Zen Hei CJK UI font)
#   work/tools/dropbearmulti          (dropbear 2024.85 SSH/SCP server & client, static)
#   work/tools/sftp-server            (OpenSSH 10.4p1 SFTP subsystem, static)
#   work/tools/curl                   (curl 8.21.0 static HTTPS client + OpenSSL/zlib)
#   work/tools/ca-certificates.crt    (TLS CA trust bundle)
#   work/tools/adbd                   (USB-only static Android adb daemon)
#   work/tools/avahi-daemon           (mDNS responder for <hostname>.local, static)
#
# Usage: ./build-tools.sh
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="$HERE/work/tools"
mkdir -p "$OUT"

ALPINE_IMAGE="${BASEOS_ALPINE_IMAGE:-alpine:3.20}"

echo "Building static aarch64 tools in $ALPINE_IMAGE (linux/arm64)..."

# 1. Core BaseOS C tools, BusyBox, UI fonts, and Dropbear.
docker run --rm --platform linux/arm64 \
  -v "$HERE":/repo:ro \
  -v "$OUT":/out \
  "$ALPINE_IMAGE" sh -euc '
  apk add --no-cache \
    build-base pkgconf ca-certificates tar xz bzip2 curl \
    busybox-static font-wqy-zenhei \
    freetype-dev freetype-static \
    zlib-dev zlib-static libpng-static bzip2-static brotli-static \
    linux-headers

  cp /bin/busybox.static /out/busybox

  # Stage UI fonts required by fbsplash and baseos-control-center.
  if [ ! -s /out/boot.ttf ]; then
    curl -fsSL --retry 3 --retry-delay 2 \
      "https://raw.githubusercontent.com/dengzhan007/BaseOS-MultiFrontend/09ad4f917eed7dd04a96069a888af389ef81a6d2/assets/boot.ttf" \
      -o /out/boot.ttf
  fi
  if [ ! -s /out/boot-cjk.ttc ]; then
    cp /usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc /out/boot-cjk.ttc
  fi

  CFLAGS="-static -O2 -Wall -Wextra"
  FT_FLAGS="$(pkg-config --static --cflags --libs freetype2)"

  gcc $CFLAGS -o /out/gptgrow /repo/tools/gptgrow.c
  gcc $CFLAGS -o /out/gptslot /repo/tools/gptslot.c
  gcc $CFLAGS -o /out/boot-clock /repo/src/boot-clock.c
  gcc $CFLAGS -o /out/baseos-boot-anim /repo/src/baseos-boot-anim.c
  gcc $CFLAGS -o /out/baseos-ledd /repo/src/baseos-ledd.c
  gcc $CFLAGS -o /out/fbsplash /repo/src/fbsplash.c $FT_FLAGS -lm
  gcc $CFLAGS -o /out/baseos-control-center /repo/src/baseos-control-center.c $FT_FLAGS -lm

  strip /out/gptgrow /out/gptslot /out/boot-clock /out/baseos-boot-anim /out/baseos-ledd \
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

  # Build static dropbearmulti (dropbear + dropbearkey + dbclient + scp).
  if [ ! -x /out/dropbearmulti ]; then
    cd /tmp
    curl -fsSLO --retry 3 --retry-delay 2 --retry-connrefused \
      https://matt.ucc.asn.au/dropbear/releases/dropbear-2024.85.tar.bz2
    tar xf dropbear-2024.85.tar.bz2
    cd dropbear-2024.85
    ./configure --enable-static --disable-lastlog --disable-wtmp >/dev/null
    make -j"$(nproc)" PROGRAMS="dropbear dropbearkey dbclient scp" MULTI=1 >/dev/null
    strip dropbearmulti
    cp dropbearmulti /out/dropbearmulti
  fi

  chmod 0755 /out/busybox /out/e2fsck /out/gptgrow /out/gptslot \
             /out/boot-clock /out/baseos-boot-anim /out/baseos-ledd \
             /out/fbsplash /out/baseos-control-center /out/dropbearmulti
'

# 2. Static curl + CA bundle (RetroAchievements / HTTPS).
if [ -f "$OUT/ca-certificates.crt" ] && [ -x "$OUT/curl" ]; then
  echo "reusing tools: ca-certificates.crt curl"
else
  docker run --rm --platform linux/arm64 -v "$OUT":/out "$ALPINE_IMAGE" sh -euc '
    apk add --no-cache build-base ca-certificates tar xz perl \
      openssl-dev openssl-libs-static zlib-dev zlib-static
    CURL_VERSION=8.21.0
    CURL_SHA256=aa1b66a70eace83dc624508745646c08ae561de512ab403adffb93ac87fc72e6
    cd /tmp
    wget -q -t 3 -T 60 "https://curl.se/download/curl-$CURL_VERSION.tar.xz"
    echo "$CURL_SHA256  curl-$CURL_VERSION.tar.xz" | sha256sum -c -
    tar xf "curl-$CURL_VERSION.tar.xz"
    cd "curl-$CURL_VERSION"
    ./configure \
      --disable-shared --enable-static --with-openssl --with-zlib \
      --without-libpsl --without-brotli --without-zstd --without-libidn2 \
      --without-nghttp2 --disable-ldap --disable-ldaps --disable-rtsp \
      --disable-dict --disable-telnet --disable-tftp --disable-pop3 \
      --disable-imap --disable-smb --disable-smtp --disable-gopher \
      --disable-mqtt --disable-manual >/dev/null
    make -j"$(nproc)" LDFLAGS=-all-static >/dev/null
    strip src/curl
    cp src/curl /out/curl
    cp /etc/ssl/certs/ca-certificates.crt /out/ca-certificates.crt
    chmod 0755 /out/curl
  '
fi

# 3. Static OpenSSH sftp-server (dropbear SFTPSERVER_PATH=/usr/libexec/sftp-server).
if [ -x "$OUT/sftp-server" ]; then
  echo "reusing tools: sftp-server"
else
  docker run --rm --platform linux/arm64 -v "$OUT":/out "$ALPINE_IMAGE" sh -euc '
    apk add --no-cache build-base linux-headers ca-certificates zlib-dev zlib-static
    OPENSSH_VERSION=10.4p1
    OPENSSH_SHA256=ef6026dd2aea8d56059638d5d3262902c892ceba9f88395835e0d06d3fb63238
    cd /tmp
    wget -q -t 3 -T 60 "https://cdn.openbsd.org/pub/OpenBSD/OpenSSH/portable/openssh-$OPENSSH_VERSION.tar.gz"
    echo "$OPENSSH_SHA256  openssh-$OPENSSH_VERSION.tar.gz" | sha256sum -c -
    tar xf "openssh-$OPENSSH_VERSION.tar.gz"
    cd "openssh-$OPENSSH_VERSION"
    ./configure --without-openssl --without-zlib --without-pam LDFLAGS=-static >/dev/null
    make sftp-server >/dev/null
    strip sftp-server
    cp sftp-server /out/sftp-server
    chmod 0755 /out/sftp-server
  '
fi

# 4. Static USB-only adbd (android-tools 4.2.2+git20130218 + upstream BaseOS patches).
if [ -x "$OUT/adbd" ]; then
  echo "reusing tools: adbd"
else
  docker run --rm --platform linux/arm64 \
    -v "$HERE":/repo:ro -v "$OUT":/out "$ALPINE_IMAGE" sh -euc '
    apk add --no-cache build-base linux-headers pkgconf ca-certificates tar xz patch curl \
      openssl-dev openssl-libs-static zlib-dev zlib-static bsd-compat-headers
    AT_VER=4.2.2+git20130218
    SITE=https://launchpad.net/ubuntu/+archive/primary/+files
    ORIG_SHA256=9bfba987e1351b12aa983787b9ae4424ab752e9e646d8e93771538dc1e5d932f
    DEB_SHA256=73c3078de3e44d8a3cadf7a360863c63155d9d558c2f0933cf38ad901a3f5998
    UPSTREAM_COMMIT=09ad4f917eed7dd04a96069a888af389ef81a6d2

    PATCH_DIR=/tmp/adbd-patches
    mkdir -p "$PATCH_DIR"
    if [ -d /repo/src/adbd-patches ] && [ -n "$(find /repo/src/adbd-patches -maxdepth 1 -name "0*.patch" 2>/dev/null)" ]; then
      cp /repo/src/adbd-patches/0*.patch "$PATCH_DIR/"
    else
      cd /tmp
      curl -fsSL --retry 3 --retry-delay 2 \
        "https://github.com/dengzhan007/BaseOS-MultiFrontend/archive/${UPSTREAM_COMMIT}.tar.gz" \
        -o upstream-baseos.tar.gz
      tar -xzf upstream-baseos.tar.gz "BaseOS-MultiFrontend-${UPSTREAM_COMMIT}/src/adbd-patches"
      cp "BaseOS-MultiFrontend-${UPSTREAM_COMMIT}/src/adbd-patches"/0*.patch "$PATCH_DIR/"
    fi

    cd /tmp
    wget -q -t 3 -T 60 "$SITE/android-tools_$AT_VER.orig.tar.xz"
    wget -q -t 3 -T 60 "$SITE/android-tools_$AT_VER-3ubuntu41.debian.tar.gz"
    echo "$ORIG_SHA256  android-tools_$AT_VER.orig.tar.xz" | sha256sum -c -
    echo "$DEB_SHA256  android-tools_$AT_VER-3ubuntu41.debian.tar.gz" | sha256sum -c -
    tar xf "android-tools_$AT_VER.orig.tar.xz"
    cd android-tools
    tar xf "/tmp/android-tools_$AT_VER-3ubuntu41.debian.tar.gz"
    while read -r p; do [ -z "$p" ] && continue
      patch -g0 -p1 -E -i "debian/patches/$p" >/dev/null
    done < debian/patches/series
    for p in "$PATCH_DIR"/0*.patch; do patch -g0 -p1 -E -i "$p" >/dev/null; done
    mkdir -p build-adbd
    make SRCDIR="$PWD" -C build-adbd -f "$PWD/debian/makefiles/adbd.mk" \
      CC=gcc LDFLAGS=-static LIBS="-lc -lpthread -lz -lcrypto" >/dev/null 2>&1
    strip build-adbd/adbd
    cp build-adbd/adbd /out/adbd
    chmod 0755 /out/adbd
  '
fi

# 5. Static avahi-daemon (mDNS responder without D-Bus).
if [ -x "$OUT/avahi-daemon" ]; then
  echo "reusing tools: avahi-daemon"
else
  docker run --rm --platform linux/arm64 -v "$OUT":/out "$ALPINE_IMAGE" sh -euc '
    apk add --no-cache build-base pkgconf \
      expat-dev expat-static libevent-dev libevent-static linux-headers

    LIBDAEMON_VERSION=0.14
    LIBDAEMON_SHA256=fd23eb5f6f986dcc7e708307355ba3289abe03cc381fc47a80bca4a50aa6b834
    cd /tmp
    wget -q -t 3 -T 60 "https://0pointer.de/lennart/projects/libdaemon/libdaemon-$LIBDAEMON_VERSION.tar.gz"
    echo "$LIBDAEMON_SHA256  libdaemon-$LIBDAEMON_VERSION.tar.gz" | sha256sum -c -
    tar xf "libdaemon-$LIBDAEMON_VERSION.tar.gz"
    cd "libdaemon-$LIBDAEMON_VERSION"
    ./configure --build=aarch64-unknown-linux-gnu \
      --disable-shared --enable-static --prefix=/usr >/dev/null
    make -C libdaemon -j"$(nproc)" >/dev/null
    make -C libdaemon install >/dev/null

    AVAHI_VERSION=0.8
    AVAHI_SHA256=060309d7a333d38d951bc27598c677af1796934dbd98e1024e7ad8de798fedda
    cd /tmp
    wget -q -t 3 -T 60 "https://github.com/lathiat/avahi/releases/download/v$AVAHI_VERSION/avahi-$AVAHI_VERSION.tar.gz"
    echo "$AVAHI_SHA256  avahi-$AVAHI_VERSION.tar.gz" | sha256sum -c -
    tar xf "avahi-$AVAHI_VERSION.tar.gz"
    cd "avahi-$AVAHI_VERSION"
    ./configure --build=aarch64-unknown-linux-gnu \
      --prefix=/usr --sysconfdir=/etc --localstatedir=/var \
      --disable-dbus --disable-glib --disable-gobject --disable-gtk3 \
      --disable-qt4 --disable-qt5 \
      --disable-python --disable-python-dbus --disable-pygobject \
      --disable-gdbm \
      --disable-manpages --disable-doxygen-doc --disable-xmltoman \
      --disable-compat-howl --disable-compat-libdns_sd \
      --disable-shared --enable-static \
      --with-distro=none \
      LIBDAEMON_CFLAGS=-I/usr/include \
      LIBDAEMON_LIBS=-ldaemon >/dev/null
    make -j"$(nproc)" >/dev/null
    touch avahi-daemon/main.c
    make -C avahi-daemon LDFLAGS=-all-static avahi-daemon >/dev/null
    strip avahi-daemon/avahi-daemon
    cp avahi-daemon/avahi-daemon /out/avahi-daemon
    chmod 0755 /out/avahi-daemon
  '
fi

# Verify all binaries are statically linked executables and UI fonts are present.
for bin in busybox e2fsck gptgrow gptslot boot-clock baseos-boot-anim baseos-ledd \
           fbsplash baseos-control-center dropbearmulti curl sftp-server \
           adbd avahi-daemon; do
  [ -x "$OUT/$bin" ] || { echo "build-tools: missing executable $OUT/$bin" >&2; exit 1; }
  if command -v file >/dev/null 2>&1; then
    file "$OUT/$bin" | grep -q "statically linked" || {
      echo "build-tools: $OUT/$bin is not statically linked" >&2
      file "$OUT/$bin" >&2
      exit 1
    }
  fi
done
[ -s "$OUT/ca-certificates.crt" ] || { echo "build-tools: ca-certificates.crt missing or empty" >&2; exit 1; }
[ -s "$OUT/boot.ttf" ] || { echo "build-tools: boot.ttf missing or empty" >&2; exit 1; }
[ -s "$OUT/boot-cjk.ttc" ] || { echo "build-tools: boot-cjk.ttc missing or empty" >&2; exit 1; }

"$HERE/tools/tools-stamp.sh" > "$OUT/.stamp"
echo "Built static aarch64 tools in $OUT:"
ls -lh "$OUT"
