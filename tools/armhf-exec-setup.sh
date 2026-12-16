#!/bin/sh
#
# Make the arm64 CI runner execute armhf (32-bit ARM) binaries.
# Exits 0 when an armhf binary runs, and 1 otherwise.
#
# Usage: tools/armhf-exec-setup.sh
#
# Requires arm-linux-gnueabihf-gcc and musl-tools:armhf.  Needs sudo
# to install packages and to register a binfmt_misc handler.
#
# Some arm64 CPUs can run AArch32 code at EL0 and some can't, and the
# GitHub ubuntu-24.04-arm pool has both.  So we build a static armhf
# probe with musl-gcc and try it.  If it doesn't run, we install
# qemu-user-static and register qemu-arm-static for ARM ELF executables,
# so that armhf binaries run under emulation, and try again.
#
# We check the probe's output and not its exit status, since on a host
# without AArch32, execve() returns ENOEXEC and sh runs the file as a
# script, which can exit 0.

DIR=$(mktemp -d)
trap 'rm -rf "$DIR"' EXIT
PROBE="$DIR/probe"
EXPECT="armhf probe ok"

# The magic and mask match an ARM ELF32 little-endian executable
# (ET_EXEC or ET_DYN, EM_ARM 0x28).  The mask ignores EI_OSABI.
MAGIC='\x7fELF\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00'
MAGIC="$MAGIC"'\x02\x00\x28\x00'
MASK='\xff\xff\xff\xff\xff\xff\xff\x00\xff\xff\xff\xff\xff\xff\xff\xff'
MASK="$MASK"'\xfe\xff\xff\xff'
BINFMT=/proc/sys/fs/binfmt_misc

probe_runs() {
    out=$("$PROBE" 2>/dev/null)
    [ "$out" = "$EXPECT" ]
}

echo "Host: $(uname -a)"
lscpu || true

printf '#include <stdio.h>\nint main(void)\n{\n' > "$DIR/probe.c"
printf '    puts("%s");\n    return 0;\n}\n' "$EXPECT" >> "$DIR/probe.c"
if ! REALGCC=arm-linux-gnueabihf-gcc musl-gcc -static \
        -o "$PROBE" "$DIR/probe.c"; then
    echo "$0: cannot build the armhf probe" >&2
    exit 1
fi

if probe_runs; then
    echo "The host CPU runs armhf binaries natively."
    exit 0
fi

echo "The host CPU does not run armhf binaries.  Using qemu-arm-static."
sudo apt-get install -y qemu-user-static || exit 1
if [ ! -e "$BINFMT/register" ]; then
    sudo mount -t binfmt_misc binfmt_misc "$BINFMT" || exit 1
fi
# The qemu-user-static package can register qemu-arm itself.
if [ ! -e "$BINFMT/qemu-arm" ]; then
    printf ':qemu-arm:M::%s:%s:/usr/bin/qemu-arm-static:F\n' \
        "$MAGIC" "$MASK" | sudo tee "$BINFMT/register" > /dev/null \
        || exit 1
fi
cat "$BINFMT/qemu-arm"

if probe_runs; then
    echo "armhf binaries run under qemu-arm-static."
    exit 0
fi
echo "$0: the armhf probe does not run under qemu-arm-static" >&2
exit 1
