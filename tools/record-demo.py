#!/usr/bin/env python3
"""Record a timed QEMU serial session for the PulseGuard demo video.

Writes demo-recording.json: timestamped output chunks + segment markers
with burned-in caption text (from docs/DEMO_VIDEO_SCRIPT.md).
"""
import json, os, pty, re, select, subprocess, sys, time

ROOT = os.path.expanduser("~/workspace/freelance/qnx-global-hackathon")
IMG = os.path.join(ROOT, "qemu-image/output")
OUT = os.path.join(ROOT, "demo-recording.json")

events = []          # {t, data}
segments = []        # {name, caption, t_start, t_end}
T0 = time.time()

def now():
    return round(time.time() - T0, 3)

def segment(name, caption):
    segments.append({"name": name, "caption": caption,
                     "t_start": now(), "t_end": None})
    print(f"[seg] {name} @ {now()}s", flush=True)

def end_segment():
    if segments and segments[-1]["t_end"] is None:
        segments[-1]["t_end"] = now()

master = None
proc = None
buf = b""

def pump(seconds):
    global buf
    if master is None:
        time.sleep(seconds)
        return
    end = time.time() + seconds
    while time.time() < end:
        r, _, _ = select.select([master], [], [], 0.1)
        if master in r:
            try:
                data = os.read(master, 65536)
            except OSError:
                break
            if not data:
                break
            events.append({"t": now(), "data": data.decode(errors="replace")})
            sys.stdout.buffer.write(data); sys.stdout.buffer.flush()
            buf += data

def wait_for(text, timeout):
    end = time.time() + timeout
    while time.time() < end:
        if text.encode() in buf:
            return True
        pump(0.5)
    return False

def send(line, wait=1.0):
    # type like a human, ~25 chars/s, echo comes from guest
    for ch in line:
        os.write(master, ch.encode())
        pump(0.04)
    pump(0.4)
    os.write(master, b"\r")
    pump(wait)

# --- title card (host side, rendered as text segment) ---
segment("title", "Safety software rarely crashes loudly. It hangs — one loop "
                 "wedges, and the process still looks alive. PulseGuard "
                 "catches exactly that.")
events.append({"t": now(), "data":
    "\r\n\r\n\r\n"
    "        PulseGuard — a deadline watchdog for QNX 8.0\r\n\r\n"
    "        Resource manager  ·  message passing  ·  timer pulses\r\n"
    "        QNX Global Hackathon\r\n"})
pump(0.1)
time.sleep(7)
end_segment()

# --- boot ---
segment("boot", "This is QNX 8.0 booting in QEMU. PulseGuard is a resource "
                "manager — it owns the path /dev/pulseguard and starts "
                "automatically.")
events.append({"t": now(), "data": "\r\n$ scripts/run-qemu.sh\r\n"})
master, slave = pty.openpty()
proc = subprocess.Popen(
    ["qemu-system-x86_64", "-cpu", "max", "-m", "1024", "-snapshot",
     "-nographic", "-drive", f"file={IMG}/disk-qemu,format=raw,if=ide",
     "-kernel", f"{IMG}/ifs.bin"],
    stdin=slave, stdout=slave, stderr=slave, close_fds=True)
os.close(slave)
wait_for("Startup complete", 120)
pump(2)
end_segment()

segment("status-empty", "Reading the device gives a live status table. "
                        "No clients yet.")
send("cat /dev/pulseguard", 3)
end_segment()

segment("demo", "Two workers register. Rover kicks every 125 milliseconds "
                "and stays healthy. Motor kicks, then hangs — a wedged "
                "control loop. About half a second after its last "
                "deadline, PulseGuard marks it FAILED, pulses the "
                "supervisor, and kills it. Rover never notices.")
send("/proc/boot/watchdog_demo", 8)
end_segment()

segment("status-after", "The status table and event log show the whole "
                        "story: the missed deadlines, the failure, the "
                        "kill — all timed on a monotonic clock.")
send("cat /dev/pulseguard", 4)
end_segment()

segment("sigstop", "Any process can be supervised with three calls: "
                   "register, kick, unregister. Freeze this one with "
                   "SIGSTOP and it goes WARN, then FAILED. Resume it, "
                   "and it recovers on its next kick.")
send("/proc/boot/pgclient run pump 500 3 &", 2)
send("pidin | grep pgclient", 2)
m = re.findall(rb"(\d+)\s+1 proc/boot/pgclient", buf)
pid = m[-1].decode() if m else None
print(f"[driver] pgclient pid={pid}", flush=True)
if pid:
    send(f"kill -STOP {pid}", 3)
    send("cat /dev/pulseguard", 4)
    send(f"kill -CONT {pid}", 2)
    pump(2)
    send("cat /dev/pulseguard", 4)
    send(f"kill {pid}", 2)
end_segment()

# --- source highlights (host side) ---
segment("source", "Under the hood it's pure QNX: a resource manager, "
                  "message passing, timer pulses, and a supervisor pulse "
                  "instead of polling. The code is MIT-licensed — the "
                  "README is a full codelab that rebuilds everything you "
                  "just saw.")
src = subprocess.run(
    ["grep", "-n", "-E",
     "resmgr_attach|SIGEV_PULSE_INIT|MsgSendPulse|_IO_MSG|timer_create",
     os.path.join(ROOT, "src/pulseguard.c"),
     os.path.join(ROOT, "include/pulseguard.h")],
    capture_output=True, text=True).stdout
events.append({"t": now(), "data":
    "\r\n$ grep -nE 'resmgr_attach|SIGEV_PULSE_INIT|MsgSendPulse|_IO_MSG' "
    "src/pulseguard.c include/pulseguard.h\r\n" +
    src.replace("\n", "\r\n")})
time.sleep(12)
end_segment()

segment("end", "PulseGuard: because 'the process is running' is not the "
               "same as 'the system is safe.'")
events.append({"t": now(), "data":
    "\r\n\r\n\r\n"
    "        PulseGuard — every process, watched by deadline.\r\n\r\n"
    "        QNX 8.0  ·  QEMU  ·  MIT license\r\n"})
time.sleep(7)
end_segment()

try:
    os.write(master, b"\x01x")
except OSError:
    pass
pump(1)
proc.terminate()
try:
    proc.wait(timeout=5)
except subprocess.TimeoutExpired:
    proc.kill()

with open(OUT, "w") as f:
    json.dump({"events": events, "segments": segments,
               "duration": now()}, f)
print(f"\n[driver] recorded {now()}s -> {OUT}", flush=True)
for s in segments:
    print(f"  {s['name']}: {s['t_start']}..{s['t_end']}", flush=True)
