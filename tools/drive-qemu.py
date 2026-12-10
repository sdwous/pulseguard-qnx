#!/usr/bin/env python3
"""Drive the QNX QEMU serial console: boot, run PulseGuard demo, save log."""
import os, pty, select, subprocess, sys, time

ROOT = os.path.expanduser("~/workspace/freelance/qnx-global-hackathon")
IMG = os.path.join(ROOT, "qemu-image/output")
LOG = os.path.join(ROOT, "qemu-run.log")

cmd = ["qemu-system-x86_64", "-cpu", "max", "-m", "1024", "-snapshot",
       "-nographic", "-drive", f"file={IMG}/disk-qemu,format=raw,if=ide",
       "-kernel", f"{IMG}/ifs.bin"]

master, slave = pty.openpty()
proc = subprocess.Popen(cmd, stdin=slave, stdout=slave, stderr=slave,
                        close_fds=True)
os.close(slave)

buf = b""
log = open(LOG, "wb")

def pump(seconds):
    """Read output for `seconds`, echo to log/stdout, return new text."""
    global buf
    end = time.time() + seconds
    out = b""
    while time.time() < end:
        r, _, _ = select.select([master], [], [], 0.25)
        if master in r:
            try:
                data = os.read(master, 65536)
            except OSError:
                break
            if not data:
                break
            log.write(data); log.flush()
            sys.stdout.buffer.write(data); sys.stdout.buffer.flush()
            out += data
            buf += data
    return out.decode(errors="replace")

def wait_for(patterns, timeout):
    end = time.time() + timeout
    while time.time() < end:
        text = buf.decode(errors="replace")
        for p in patterns:
            if p in text:
                return p
        pump(1)
    return None

def send(line):
    os.write(master, (line + "\r").encode())
    pump(0.5)

# Boot: shell prompt appears BEFORE post_startup finishes; wait for both
# the PulseGuard banner and "Startup complete" before sending commands.
hit = wait_for(["Startup complete"], 120)
print(f"\n[driver] boot marker: {hit}", flush=True)
pump(2)
if b"login:" in buf:
    send("root")
    pump(2)
    if b"Password" in buf[-2000:]:
        send("")  # empty password
        pump(2)
pump(1)

for command, wait in [
    ("uname -a", 3),
    ("ls -l /dev/pulseguard", 3),
    ("cat /dev/pulseguard", 4),
    ("/proc/boot/watchdog_demo", 12),
    ("cat /dev/pulseguard", 4),
    ("pidin | grep -i pulse", 3),
]:
    print(f"\n[driver] >>> {command}", flush=True)
    send(command)
    pump(wait)

print("\n[driver] shutting down QEMU", flush=True)
try:
    os.write(master, b"\x01x")  # Ctrl-A x
except OSError:
    pass
pump(2)
proc.terminate()
try:
    proc.wait(timeout=5)
except subprocess.TimeoutExpired:
    proc.kill()
log.close()
print("[driver] done, log:", LOG, flush=True)
