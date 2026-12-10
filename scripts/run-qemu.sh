#!/usr/bin/env bash
# Boot the PulseGuard QNX 8.0 image in QEMU (serial console on stdio).
#
# The guest boots with pulseguard already running (post_start.custom).
# At the guest shell try:
#     cat /dev/pulseguard
#     /proc/boot/watchdog_demo
#     cat /dev/pulseguard
#
# Exit QEMU with Ctrl-A then X.  The full serial log is saved to
# qemu-run.log in the repository root.
set -euo pipefail

cd "$(dirname "$0")/.."
IMGDIR="$PWD/qemu-image"

if [ ! -f "$IMGDIR/output/ifs.bin" ]; then
    echo "ERROR: no image yet - run scripts/build-image.sh first" >&2
    exit 1
fi
command -v qemu-system-x86_64 >/dev/null || {
    echo "ERROR: qemu-system-x86_64 not installed (sudo apt install qemu-system-x86)" >&2
    exit 1
}

# -cpu max is required: without it the QNX kernel can stop early on a
# CPUID check.  -snapshot keeps the disk image untouched between runs.
exec qemu-system-x86_64 -cpu max -m 1024 -snapshot -nographic \
    -drive file="$IMGDIR/output/disk-qemu",format=raw,if=ide \
    -kernel "$IMGDIR/output/ifs.bin" 2>&1 | tee "$PWD/qemu-run.log"
