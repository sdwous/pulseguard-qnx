# PulseGuard — a deadline watchdog for QNX 8.0

**A hardware watchdog watches a whole board. PulseGuard watches every
process, individually, by deadline.**

Safety-critical software rarely fails by crashing loudly. It fails by
*hanging*: a control loop wedges, a driver stops responding, a medical
pump task misses its cycle — while the process still looks "alive" to a
process table. PulseGuard is a QNX 8.0 resource manager that supervises
processes the way real systems need: each task registers a **deadline
period** ("I will check in at least every 150 ms") and a **policy**, and
PulseGuard enforces it with microkernel message passing, pulses, and
monotonic timers.

When a task misses too many deadlines, PulseGuard:

1. marks it **FAILED** in a live status table,
2. delivers a **pulse** to a supervisor process (no polling), and
3. optionally **SIGKILLs** the wedged process so the supervisor can
   restart it clean.

```text
$ cat /dev/pulseguard
PulseGuard - deadline watchdog on QNX 8.0
tick 10 ms | uptime 6.214 s | 1 active client(s)

name                 pid     period   max   kicks  misses  state  action
rover                12345   250 ms     3      40       0  OK     notify

totals: registrations=2 kicks=52 failures=1 kills=1

recent events:
  [    0.512] motor: registered by pid 12346 (period 150 ms, max misses 3, action kill)
  [    1.512] motor: deadline missed (period 150 ms, misses 1)
  [    2.115] motor: FAILED after 4 missed deadlines
  [    2.115] motor: SIGKILL sent to pid 12346
  [    2.120] motor: owner pid 12346 exited, slot freed
```

This repository is also a **codelab**: follow it top to bottom and you
will go from a free QNX license to a booting QNX 8.0 QEMU image running
a real resource manager that catches a wedged process in about a second.

---

## Why QNX, and why a resource manager?

A watchdog is the purest possible QNX program:

| PulseGuard piece | QNX mechanism it demonstrates |
| --- | --- |
| `/dev/pulseguard` device | Resource manager (`resmgr_attach`, iofunc layer) — servers own pathnames in QNX, no kernel module needed |
| Register / kick / stats | Synchronous message passing (`MsgSend`/`MsgReply`) plus out-of-band `_IO_MSG` control messages with a private manager id |
| Deadline engine | A dedicated thread woken by a POSIX timer firing `SIGEV_PULSE` — pulses are the QNX way to turn time into messages |
| Failure notification | `MsgSendPulse` to a supervisor-owned channel registered at `ConnectAttach` time — the supervisor blocks on `MsgReceive` and burns zero CPU while nothing is wrong |
| Deadline math | `CLOCK_MONOTONIC` nanosecond deadlines, immune to wall-clock changes |
| Status file | `io_read` handler generating a live table, `/proc`-style |
| Shell control | `io_write` handler parsing `arm` / `kick` / `disarm` commands |

Everything runs in user space on the microkernel. If PulseGuard itself
were killed, the OS and every other server keep running — the QNX
argument in miniature.

## Architecture

```text
 supervised tasks                     supervisor (optional)
 +----------------+                     +------------------+
 | motor control  | -- MsgSend kick --> | blocks on        |
 | vision pipeline|                     | MsgReceive; gets |
 | pump driver    |                     | a PULSE the      |
 +-------+--------+                     | moment a client  |
         | REGISTER (period, policy,    | fails            |
         |            notify target)    +--------^---------+
         v                                       | MsgSendPulse
 +----------------------------------------------------------+
 |              pulseguard  (resource manager)              |
 |  /dev/pulseguard : read = status, write = shell commands |
 |  registry (64 slots) + event ring buffer                 |
 |  ticker thread: timer pulse every 10 ms -> deadline scan |
 +----------------------------------------------------------+
              QNX 8.0 microkernel (QEMU x86_64)
```

Policies per client: **notify** (pulse the supervisor, leave the task
running — for tasks that may recover) or **kill** (pulse, then SIGKILL —
for tasks a supervisor will restart). A task that starts kicking again
after a WARN recovers automatically; a task that exits on its own has
its slot reclaimed automatically.

---

# Codelab: build and run PulseGuard on QEMU

**Time:** ~45 minutes (mostly the SDP download). **Cost:** $0.
**You need:** an Ubuntu 22.04/24.04 machine (a VM is fine) and ~10 GB
of free disk.

## Step 1 — Get the free QNX license (5 minutes)

QNX SDP 8.0 is free for non-commercial use through **QNX Everywhere**:

1. Create a free myQNX account and request the free non-commercial
   license at <https://www.qnx.com/getqnx>
2. In myQNX, **accept** the license and **deploy** it to your account.
   The installer in the next step looks for it.

## Step 2 — Install QNX SDP 8.0 (15–30 minutes)

1. Download the **QNX Software Center** installer for Linux hosts from
   qnx.com and run it (it installs to `~/qnx/qnxsoftwarecenter`).
2. Sign in with your myQNX account and install **QNX SDP 8.0** into
   `~/qnx800`. You do **not** need the large prebuilt Quick Start image
   packages for this codelab — step 5 builds a ~170 MB image locally.
3. In every terminal that will use the tools, load the environment:

```bash
source ~/qnx800/qnxsdp-env.sh
which qcc mkqnximage   # both must resolve inside ~/qnx800
```

## Step 3 — Install QEMU on the host

```bash
sudo apt install -y qemu-system-x86
qemu-system-x86_64 --version
```

## Step 4 — Build PulseGuard

```bash
git clone <this repository> pulseguard
cd pulseguard
make
ls build/   # pulseguard  watchdog_demo  pgclient
```

All three binaries are plain C11 against the QNX C library — no
third-party dependencies.

## Step 5 — Build the QEMU image

```bash
scripts/build-image.sh
```

The script runs `mkqnximage --type=qemu --arch=x86_64` to create a
stock QNX 8.0 image, then adds the three binaries to the boot image
through the standard `local/snippets/ifs_files.custom` mechanism and a
`post_start.custom` line that starts `pulseguard` at boot.

## Step 6 — Boot it

```bash
scripts/run-qemu.sh
```

The serial console shows the QNX banner, `Startup complete`, and:

```text
PulseGuard: watching deadlines on /dev/pulseguard (tick 10 ms)
```

Leave QEMU running; use the guest shell for the next steps.
(Exit QEMU any time with **Ctrl-A** then **X**.)

## Step 7 — Watch a process get caught

In the guest shell:

```bash
cat /dev/pulseguard        # empty table, one "started" event
/proc/boot/watchdog_demo   # the 5-second demo
cat /dev/pulseguard        # the aftermath: failure + kill in the log
```

What the demo does:

- **rover** registers with a 250 ms period and kicks every 125 ms,
  40 times — a healthy worker. It unregisters cleanly at the end.
- **motor** registers with a 150 ms period and the *kill* policy, kicks
  12 times, then hangs forever, simulating a wedged control loop.
- ≈0.6 s after the hang, PulseGuard marks the motor **FAILED**, pulses
  the supervisor (the demo's parent process prints
  `*** ALERT pulse from PulseGuard: client #2 FAILED ***`), and sends
  SIGKILL. The supervisor reaps the motor and reports
  `motor TERMINATED by signal 9 (watchdog kill)`.

## Step 8 — Drive it yourself from the shell

`pgclient run` is a stand-in supervised task. In two guest shells:

```bash
# shell 1
/proc/boot/pgclient run pump 500 3
# shell 2
cat /dev/pulseguard        # pump: OK, kicks counting up
kill -STOP <pid-of-pgclient-run>   # freeze it: deadlines start missing
cat /dev/pulseguard        # pump: WARN, then FAILED
kill -CONT <pid>           # it kicks again and recovers to OK
```

Or skip C entirely — the write interface arms shell-owned slots:

```bash
echo "arm beacon 1000 2" > /dev/pulseguard
echo "kick beacon"       > /dev/pulseguard
echo "disarm beacon"     > /dev/pulseguard
```

Congratulations — you have run a deadline-enforcing supervisor built
entirely on QNX IPC primitives.

---

# Reference

## Client API (`include/pgclient.h`, `src/libpg.c`)

```c
pg_client_t wd;
pg_open(&wd, "motor-controller");
pg_register(&wd, /*period_ms*/ 150, /*max_misses*/ 3,
            PG_ACTION_KILL, &notify);   // notify may be NULL
while (working) {
    do_control_cycle();
    pg_kick(&wd);                        // resets this slot's deadline
}
pg_unregister(&wd);
pg_close(&wd);
```

`notify` names a supervisor channel (`pid`, `chid`, pulse `code` and
`value`); PulseGuard `ConnectAttach`es to it at registration time and
pulses it on failure.

## Wire protocol (`include/pulseguard.h`)

Out-of-band `_IO_MSG` messages with manager id `PG_MGRID`:
`REGISTER` (returns a slot token), `KICK` (token), `UNREGISTER`
(token), `GETSTATS`. The status table is `read()`; shell commands are
`write()`.

## Server options

```text
pulseguard [--tick-ms N]   deadline scan interval, default 10 ms
```

## Design notes

- **Deadlines, not intervals.** Each kick sets an absolute
  `CLOCK_MONOTONIC` deadline (`now + period`); the ticker counts whole
  elapsed periods arithmetically, so a stalled system catches up in one
  scan instead of replaying ticks.
- **Pulses, not signals, for notification.** Signals interrupt whatever
  the supervisor is doing and carry almost no data. A pulse arrives as
  an ordinary message with a code and a value, in priority order, and
  the supervisor's main loop stays a clean `MsgReceive`.
- **One lock, two threads.** The dispatch thread (client messages) and
  the ticker thread (deadline scans) share the registry under a single
  mutex; critical sections are a few dozen instructions.
- **Death is a normal event.** Slots are reclaimed when the owner pid
  disappears (ESRCH check in the ticker), so crashed clients cannot leak
  watchdog slots.
- **Limits.** 64 concurrent clients, fixed at compile time; the kill
  policy assumes PulseGuard runs with permission to signal its clients
  (same user, as in the demo image); periods are milliseconds — a
  nanosecond-period variant is a protocol change, not a redesign.

## Repository layout

```text
include/   pulseguard.h (wire protocol), pgclient.h (client API)
src/       pulseguard.c (resource manager), libpg.c (client library),
           watchdog_demo.c (5-second demo), pgclient.c (CLI)
scripts/   build-image.sh (mkqnximage flow), run-qemu.sh
docs/      DEMO_VIDEO_SCRIPT.md (shot list for the <3 min demo video)
tools/     hostcheck/ - gcc syntax check with stub headers (no SDP)
Makefile   qcc build for gcc_ntox86_64 (QEMU) / gcc_ntoaarch64le
```

## License

MIT — see `LICENSE`. PulseGuard is an original work built on the free
non-commercial QNX SDP 8.0 (QNX Everywhere) license; QNX is a trademark
of BlackBerry Limited. This project is not affiliated with or endorsed
by BlackBerry.
