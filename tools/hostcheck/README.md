# Host syntax check (developer tool, not part of the QNX build)

`run-hostcheck.sh` runs `gcc -fsyntax-only` over every PulseGuard source
file using the small stub headers under `include/sys/`. The stubs only
declare the QNX types and functions the code uses, with approximately the
right shapes, so plain C mistakes (typos, missing semicolons, mismatched
braces, bad struct members in our own headers) are caught on any Linux
machine — no SDP install needed.

This is deliberately **not** a substitute for the real build: API misuse
that the stubs cannot model is only caught by `make` with the QNX SDP
8.0 toolchain. The stubs are never on the include path of the real build.
