#!/usr/bin/env bash
# Build a bootable QNX 8.0 QEMU image with the PulseGuard binaries baked in.
#
# Flow (all stock QNX SDP 8.0 tooling):
#   1. source the SDP environment (qcc, mkqnximage)
#   2. cross-compile with make
#   3. create a stock QEMU image with mkqnximage (first run only)
#   4. drop our binaries + a startup line into local/snippets/
#   5. rebuild the image
#
# Result: qemu-image/output/ifs.bin and qemu-image/output/disk-qemu
# Boot it with scripts/run-qemu.sh.
set -euo pipefail

cd "$(dirname "$0")/.."
ROOT="$PWD"
IMGDIR="$ROOT/qemu-image"
SDP_ENV="${QNX_SDP_ENV:-$HOME/qnx800/qnxsdp-env.sh}"

if [ ! -f "$SDP_ENV" ]; then
    echo "ERROR: SDP environment file not found: $SDP_ENV" >&2
    echo "Install QNX SDP 8.0 first (free QNX Everywhere license, see README.md)," >&2
    echo "or set QNX_SDP_ENV to your qnxsdp-env.sh location." >&2
    exit 1
fi
# shellcheck disable=SC1090
source "$SDP_ENV"

command -v qcc >/dev/null        || { echo "qcc not on PATH" >&2; exit 1; }
command -v mkqnximage >/dev/null || { echo "mkqnximage not on PATH" >&2; exit 1; }

echo "== Building PulseGuard binaries =="
make clean all

mkdir -p "$IMGDIR"
cd "$IMGDIR"

if [ ! -f output/ifs.bin ]; then
    echo "== Creating stock QEMU image with mkqnximage =="
    mkqnximage --type=qemu --arch=x86_64 --hostname=pulseguard --noprompt
fi

echo "== Adding PulseGuard to the image (local/snippets) =="
mkdir -p local/snippets
cat > local/snippets/ifs_files.custom <<EOF
/proc/boot/pulseguard=$ROOT/build/pulseguard
/proc/boot/watchdog_demo=$ROOT/build/watchdog_demo
/proc/boot/pgclient=$ROOT/build/pgclient
EOF
cat > local/snippets/post_start.custom <<'EOF'
/proc/boot/pulseguard &
EOF

echo "== Rebuilding image =="
mkqnximage --type=qemu --arch=x86_64 --hostname=pulseguard --noprompt --build

echo
echo "Image ready:"
echo "  kernel: $IMGDIR/output/ifs.bin"
echo "  disk:   $IMGDIR/output/disk-qemu"
echo "Boot it with: scripts/run-qemu.sh"
