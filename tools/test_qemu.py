#!/usr/bin/env python3
"""Boot NOVA OS in QEMU, wait, screendump, convert to PNG, report pixel stats.
Usage: test_qemu.py <screenshot_png> <wait_seconds> [key_script]
key_script: comma-separated monitor commands sent before the screendump,
each optionally prefixed with sleep seconds as 'sleep:N'."""
import socket, subprocess, sys, time, os
from PIL import Image

png_out = sys.argv[1]
wait_s = float(sys.argv[2]) if len(sys.argv) > 2 else 6
script = sys.argv[3] if len(sys.argv) > 3 else ""
mon_path = "/tmp/nova-mon.sock"
ppm_path = "/tmp/nova-screen.ppm"
for p in (mon_path, ppm_path):
    if os.path.exists(p): os.unlink(p)

proc = subprocess.Popen([
    "qemu-system-x86_64", "-cdrom", "nova-os.iso", "-m", "512",
    "-display", "none", "-serial", "file:serial.log",
    "-monitor", f"unix:{mon_path},server,nowait",
    "-device", "VGA,vgamem_mb=16",
])
def mon(cmd):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(mon_path)
    s.recv(4096)
    s.sendall((cmd + "\n").encode())
    time.sleep(0.3)
    try: s.recv(4096)
    except Exception: pass
    s.close()

try:
    time.sleep(wait_s)
    if script:
        for step in script.split(","):
            step = step.strip()
            if not step: continue
            if step.startswith("sleep:"):
                time.sleep(float(step[6:]))
            else:
                mon(step)
    mon(f"screendump {ppm_path}")
    time.sleep(0.5)
finally:
    proc.terminate()
    try: proc.wait(timeout=5)
    except Exception: proc.kill()

img = Image.open(ppm_path).convert("RGB")
img.save(png_out)
colors = img.getcolors(maxcolors=1 << 24)
colors.sort(reverse=True)
total = img.width * img.height
nonblack = sum(n for n, c in colors if c != (0, 0, 0))
print(f"size={img.width}x{img.height} distinct_colors={len(colors)} nonblack={nonblack/total:.1%}")
print("top colors:", colors[:5])
