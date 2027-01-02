#!/bin/sh
#
# Run a command in a Debian container with the i386 musl toolchain,
# which CI uses to build the i386 static binaries for the i486
# instruction set.
#
# Usage: tools/i386-musl-container.sh <command> [args...]
#
# For example:
#
#   tools/i386-musl-container.sh \
#     tools/build-musl-libs.sh .ci-cache/musl-libs i386
#   P="$PWD/.ci-cache/musl-libs"
#   tools/i386-musl-container.sh ./configure \
#     CC="musl-gcc -static -L$P/lib" \
#     CFLAGS="-O2 -march=i486 -I$P/include -I$P/include/ncursesw"
#   tools/i386-musl-container.sh make
#   tools/check-i486-insns.sh gopher/gopher
#
# The first call builds a local Docker image named gopher-i386-musl.
# The command runs as you, in the current directory, which is mounted at
# the same path inside the container.  PKG_CONFIG_PATH is passed along.
#
# musl-tools:i386 has a musl-gcc wrapper that calls i686-linux-gnu-gcc,
# which links libgcc from libgcc-14-dev-i386-cross.  The 64-bit integer
# division helpers in that one only use i486 instructions.  We also need
# gcc and libc6-dev to build host programs such as ncurses' tic.
#
# Use tools/check-i486-insns.sh to check the finished binary.

set -e

if [ $# -eq 0 ]; then
    echo "usage: $0 <command> [args...]" >&2
    exit 2
fi

IMAGE=gopher-i386-musl

if ! docker image inspect "$IMAGE" > /dev/null 2>&1; then
    docker build -t "$IMAGE" - <<'EOF'
FROM debian:trixie
RUN dpkg --add-architecture i386 \
    && apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates curl gcc gcc-i686-linux-gnu libc6-dev make \
        pkg-config musl-tools:i386 \
    && rm -rf /var/lib/apt/lists/*
EOF
fi

exec docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp \
    -e PKG_CONFIG_PATH -v "$PWD:$PWD" -w "$PWD" "$IMAGE" "$@"
