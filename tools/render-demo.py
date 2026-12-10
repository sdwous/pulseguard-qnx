#!/usr/bin/env python3
"""Render demo-recording.json to a 1080p MP4 with burned-in captions."""
import json, os, re, subprocess, textwrap
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.expanduser("~/workspace/freelance/qnx-global-hackathon")
rec = json.load(open(os.path.join(ROOT, "demo-recording.json")))
events, segments = rec["events"], rec["segments"]
DUR = rec["duration"]

W, H = 1920, 1080
CAP_H = 170
COLS, ROWS = 122, 28
FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 25)
CAP_FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 34)
BG, FG, CAP_BG, CAP_FG = (16, 18, 24), (220, 230, 220), (8, 10, 14), (240, 240, 235)
ANSI = re.compile(r"\x1b\[[0-9;?]*[a-zA-Z]|\x1b\][^\x07]*\x07|\x1b.")

class Term:
    def __init__(self):
        self.lines = [""]
    def feed(self, data):
        data = ANSI.sub("", data)
        for ch in data:
            if ch == "\n":
                self.lines.append("")
            elif ch == "\r":
                pass
            elif ch == "\x08":
                if self.lines[-1]:
                    self.lines[-1] = self.lines[-1][:-1]
            elif ch == "\t":
                self.lines[-1] += " " * (8 - len(self.lines[-1]) % 8)
            elif ch >= " ":
                self.lines[-1] += ch
        self.lines = self.lines[-ROWS:]
    def text(self):
        return "\n".join(l[:COLS] for l in self.lines)

def caption_at(t):
    for s in segments:
        if s["t_start"] <= t and (s["t_end"] is None or t < s["t_end"]):
            return s["caption"]
    return segments[-1]["caption"]

def render(term_text, caption):
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    d.multiline_text((36, 28), term_text, font=FONT, fill=FG, spacing=7)
    d.rectangle([0, H - CAP_H, W, H], fill=CAP_BG)
    wrapped = textwrap.wrap(caption, width=88)
    y = H - CAP_H + (CAP_H - len(wrapped) * 44) // 2
    for line in wrapped:
        w = d.textlength(line, font=CAP_FONT)
        d.text(((W - w) / 2, y), line, font=CAP_FONT, fill=CAP_FG)
        y += 44
    return img

os.makedirs("/tmp/demo-frames", exist_ok=True)
term = Term()
ei = 0
fps = 10
frames = []  # (path, duration)
prev_key = None
prev_t = 0.0
n = 0
steps = int(DUR * fps) + 1
for i in range(steps + 1):
    t = min(i / fps, DUR)
    while ei < len(events) and events[ei]["t"] <= t:
        term.feed(events[ei]["data"])
        ei += 1
    key = (term.text(), caption_at(t))
    if key != prev_key:
        if prev_key is not None:
            frames.append((f"/tmp/demo-frames/f{n-1:04d}.png", t - prev_t))
        img = render(key[0], key[1])
        img.save(f"/tmp/demo-frames/f{n:04d}.png")
        n += 1
        prev_key, prev_t = key, t
frames.append((f"/tmp/demo-frames/f{n-1:04d}.png", max(DUR - prev_t, 0.1)))
print(f"{n} unique frames, total {sum(d for _, d in frames):.1f}s")

with open("/tmp/demo-frames/concat.txt", "w") as f:
    for path, d in frames:
        f.write(f"file '{path}'\nduration {d:.3f}\n")
    f.write(f"file '{frames[-1][0]}'\n")

out = os.path.join(ROOT, "pulseguard-demo.mp4")
subprocess.run([
    "ffmpeg", "-y", "-f", "concat", "-safe", "0", "-i",
    "/tmp/demo-frames/concat.txt",
    "-f", "lavfi", "-i", "anullsrc=channel_layout=stereo:sample_rate=44100",
    "-c:v", "libx264", "-pix_fmt", "yuv420p", "-r", "30",
    "-c:a", "aac", "-shortest", out,
], check=True, capture_output=True)
print("wrote", out)
