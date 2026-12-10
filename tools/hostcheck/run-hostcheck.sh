#!/usr/bin/env bash
# Syntax-check all PulseGuard sources on a plain Linux host WITHOUT the
# QNX SDP, using the stub headers in this directory.  This catches typos
# and C errors early; it does NOT prove the code builds against the real
# QNX headers - that still needs `make` with the SDP (see README.md).
set -euo pipefail
cd "$(dirname "$0")/../.."
CC="${CC:-gcc}"
for f in src/pulseguard.c src/libpg.c src/watchdog_demo.c src/pgclient.c; do
    echo "== $f"
    "$CC" -fsyntax-only -Wall -Wextra -Wno-unused-parameter \
        -I tools/hostcheck/include -I include "$f"
done
echo "hostcheck: all sources parse cleanly (syntax only, QNX headers stubbed)"
