#!/bin/sh
#
# Build static ncurses and check libraries against musl libc for a
# static build of gopher.  check provides the unit test framework for
# "make check".
#
# This script comes from C-Kermit.  It builds both libraries from source
# with musl-gcc into a private prefix, which you then give to configure:
#
#   tools/build-musl-libs.sh .ci-cache/musl-libs
#   P="$PWD/.ci-cache/musl-libs"
#   ./configure CC="musl-gcc -static -L$P/lib" \
#     CFLAGS="-O2 -I$P/include -I$P/include/ncursesw" </dev/null
#
# An optional second argument cross-builds for armhf or i386 instead
# of the host architecture:
#
#   tools/build-musl-libs.sh .ci-cache/musl-libs armhf
#   tools/build-musl-libs.sh .ci-cache/musl-libs i386
#
# Cross-compiling for armhf requires gcc-arm-linux-gnueabihf, plus
# musl-tools installed for the armhf architecture (via dpkg
# --add-architecture armhf).
#
# musl-tools:armhf installs a musl-gcc wrapper that calls cc unless you
# set REALGCC=arm-linux-gnueabihf-gcc to get the cross compiler.
#
# The i386 target compiles for the i486 instruction set (-march=i486).
# It requires gcc-i686-linux-gnu and musl-tools:i386, which has a musl-gcc
# wrapper that calls it.  tools/i386-musl-container.sh has both.
#
# ncurses has support for wide characters, which gopher needs for UTF-8.
#
# ncurses carries built-in fallback entries for common terminal types
# on every target.  Generating them requires a host C compiler (cc).
#
# Idempotent: does nothing if the target's libraries already exist in
# <prefix>/lib, so CI can cache the prefix directory across runs.

set -e

PREFIX=${1:?"usage: $0 <prefix-dir> [armhf|i386]"}
TARGET=${2:-native}

NCURSES_VERSION=6.6
NCURSES_URL="https://ftp.gnu.org/gnu/ncurses/ncurses-$NCURSES_VERSION.tar.gz"
NCURSES_SHA256=355b4cbbed880b0381a04c46617b7656e362585d52e9cf84a67e2009b749ff11

CHECK_VERSION=0.15.2
CHECK_URL="https://github.com/libcheck/check/releases/download/\
$CHECK_VERSION/check-$CHECK_VERSION.tar.gz"
CHECK_SHA256=a8de4e0bacfb4d76dd1c618ded263523b53b85d92a146d8835eb1a52932fa20a

# Terminal types compiled into ncurses as fallback entries.
NCURSES_FALLBACKS=ansi,dumb,linux,putty,rxvt,screen,screen-256color,\
tmux,tmux-256color,vt100,vt102,vt220,xterm,xterm-256color

case "$TARGET" in
    native|armhf|i386) ;;
    *) echo "unknown target '$TARGET'; expected 'armhf', 'i386'," \
        "or no second argument" >&2
       exit 1 ;;
esac

if [ -f "$PREFIX/lib/libncursesw.a" ] && [ -f "$PREFIX/lib/libcheck.a" ]; then
    echo "musl libraries already built in $PREFIX, skipping."
    exit 0
fi

if ! command -v musl-gcc > /dev/null 2>&1; then
    echo "musl-gcc not found; install musl-tools first." >&2
    exit 1
fi

PREFIX=$(mkdir -p "$PREFIX" && cd "$PREFIX" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

fetch() {
    url=$1
    sha256=$2
    out=$3
    curl -sSfL -o "$out" "$url"
    echo "$sha256  $out" | sha256sum -c -
}

# TARGET_CC compiles ncurses and check.
case "$TARGET" in
    armhf)
        export REALGCC=arm-linux-gnueabihf-gcc
        export AR=arm-linux-gnueabihf-ar
        export RANLIB=arm-linux-gnueabihf-ranlib
        AUTOCONF_HOST_FLAG="--host=arm-linux-gnueabihf"
        TARGET_CC=musl-gcc
        ;;
    i386)
        AUTOCONF_HOST_FLAG="--host=i686-linux-musl"
        TARGET_CC="musl-gcc -march=i486"
        ;;
    *)
        AUTOCONF_HOST_FLAG=""
        TARGET_CC=musl-gcc
        ;;
esac

# --with-terminfo-dirs/--with-default-terminfo-dir point the library
# at the target system's terminfo database (the usual system
# paths) rather than bundling one.
#
# --with-fallbacks compiles the NCURSES_FALLBACKS entries, from
# misc/terminfo.src in the ncurses source, into the library.  ncurses
# only uses them if it can't find the terminal in the target system's
# terminfo database.
#
# This runs tic and infocmp on the build host to generate C code with
# ncurses' internal TERMTYPE2 structures, so they have to be built from
# the same ncurses source with the same configure options.
#
# "install.libs install.includes" (not the default "install" target)
# skips installing that terminfo database, which needs root to write
# under /usr/share/terminfo and which we don't want anyway, since
# nothing here should touch the build host's terminfo files.
NCURSES_OPTS="--without-shared --without-debug --without-ada \
--without-manpages --without-tests --without-cxx-binding \
--enable-widec \
--with-terminfo-dirs=/usr/share/terminfo:/etc/terminfo:/lib/terminfo \
--with-default-terminfo-dir=/usr/share/terminfo"

cd "$WORK"
fetch "$NCURSES_URL" "$NCURSES_SHA256" ncurses.tar.gz
mkdir ncurses-host
tar xzf ncurses.tar.gz -C ncurses-host
cd "ncurses-host/ncurses-$NCURSES_VERSION"
CC=cc AR=ar RANLIB=ranlib ./configure \
    --prefix="$WORK/ncurses-host-prefix" $NCURSES_OPTS
make -j"$(nproc)" AR=ar RANLIB=ranlib
HOST_PROGS="$WORK/ncurses-host/ncurses-$NCURSES_VERSION/progs"

cd "$WORK"
tar xzf ncurses.tar.gz
cd "ncurses-$NCURSES_VERSION"
CC="$TARGET_CC" ./configure $AUTOCONF_HOST_FLAG \
    --prefix="$PREFIX" $NCURSES_OPTS \
    --without-progs \
    --with-fallbacks="$NCURSES_FALLBACKS" \
    --with-tic-path="$HOST_PROGS/tic" \
    --with-infocmp-path="$HOST_PROGS/infocmp"
make -j"$(nproc)"
make install.libs install.includes

# The gopher configure script looks for -lncursesw, and for -lcurses with
# --disable-utf8.
ln -sf libncursesw.a "$PREFIX/lib/libcurses.a"

# Skip the documentation, which needs texinfo, and the shared library.
#
# configure turns on subunit support if the build host has
# /usr/include/subunit, so turn that off, since we don't build libsubunit.
#
# "make check" finds this build if $PREFIX/lib/pkgconfig is in
# PKG_CONFIG_PATH.
cd "$WORK"
fetch "$CHECK_URL" "$CHECK_SHA256" check.tar.gz
tar xzf check.tar.gz
cd "check-$CHECK_VERSION"
CC="$TARGET_CC" ./configure $AUTOCONF_HOST_FLAG \
    --prefix="$PREFIX" \
    --disable-shared \
    --disable-build-docs \
    --disable-subunit
make -j"$(nproc)"
make install

echo "musl ncurses $NCURSES_VERSION and check $CHECK_VERSION" \
    "installed to $PREFIX"
