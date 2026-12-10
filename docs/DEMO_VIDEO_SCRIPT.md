# Demo video script — PulseGuard (target 2:40, hard limit 3:00)

Rules from the hackathon: public YouTube video, < 3 minutes, must show
the project functioning on QNX 8.0, no third-party trademarks or
copyrighted music. Record the host terminal at 1080p, font large
(18–20 pt), dark theme. Narration can be voiceover or burned-in
captions; every shot below lists both the screen action and the line.

Prerequisite: SDP installed, `make` done, image built
(`scripts/build-image.sh`). Do one full rehearsal run first so the
console output is familiar.

| Time | Screen | Action / terminal commands | Narration |
| --- | --- | --- | --- |
| 0:00–0:12 | Title card (text editor or terminal `cat`) | Show title: "PulseGuard — a deadline watchdog for QNX 8.0" | "Safety software rarely crashes loudly. It hangs — one loop wedges, and the process still looks alive. PulseGuard catches exactly that." |
| 0:12–0:30 | Terminal: boot | `scripts/run-qemu.sh` — show QNX banner, `Startup complete`, and the line `PulseGuard: watching deadlines on /dev/pulseguard` | "This is QNX 8.0 booting in QEMU. PulseGuard is a resource manager — it owns the path /dev/pulseguard and starts automatically." |
| 0:30–0:45 | Guest shell | `cat /dev/pulseguard` — empty table, "pulseguard started" event | "Reading the device gives a live status table. No clients yet." |
| 0:45–1:40 | Guest shell | `/proc/boot/watchdog_demo` — let it run fully (~5 s). Keep the whole output on screen; the motor hang, the ALERT line, and "TERMINATED by signal 9" are the money shots. | "Two workers register. Rover kicks every 125 milliseconds and stays healthy. Motor kicks, then hangs — a wedged control loop. About half a second after its last deadline, PulseGuard marks it FAILED, pulses the supervisor, and kills it. Rover never notices." |
| 1:40–2:05 | Guest shell | `cat /dev/pulseguard` — totals line (failures=1, kills=1) and the event log | "The status table and event log show the whole story: the missed deadlines, the failure, the kill — all timed on a monotonic clock." |
| 2:05–2:30 | Guest shell, two panes if possible | `pgclient run pump 500 3` in one shell; in the other: `kill -STOP <pid>`, wait ~2 s, `cat /dev/pulseguard` (WARN/FAILED), then `kill -CONT <pid>` and `cat` again (recovered OK) | "Any process can be supervised with three calls: register, kick, unregister. Freeze this one with SIGSTOP and it goes WARN, then FAILED. Resume it, and it recovers on its next kick." |
| 2:30–2:50 | Editor with source | Scroll `src/pulseguard.c` highlights: `resmgr_attach`, `SIGEV_PULSE_INIT`, `MsgSendPulse`; then `include/pulseguard.h` | "Under the hood it's pure QNX: a resource manager, message passing, timer pulses, and a supervisor pulse instead of polling. The code is MIT-licensed — the README is a full codelab that rebuilds everything you just saw." |
| 2:50–3:00 | Title card | "PulseGuard — every process, watched by deadline. QNX 8.0 · QEMU · MIT" + repository URL | "PulseGuard: because 'the process is running' is not the same as 'the system is safe.'" |

## Recording checklist

- [ ] Rehearse once; confirm demo output matches the script timings
- [ ] Terminal font ≥ 18 pt, window ≥ 120 columns (status table is wide)
- [ ] No desktop notifications, no other windows with personal data
- [ ] No music, or only self-made/royalty-free audio
- [ ] Total runtime < 3:00 (judges may stop watching at 3:00)
- [ ] Upload to YouTube as **public**, title:
      "PulseGuard — a deadline watchdog for QNX 8.0 (QNX Global Hackathon)"
- [ ] Paste the video URL into the Devpost submission form
