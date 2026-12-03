#!/usr/bin/env python3
"""Closed-loop mouse test: boot NOVA OS, find the drawn cursor in each
screendump (pure-black outline pixels), steer it in small relative steps,
click the Settings desktop icon, then click the Classic Mode button.
Saves the final frame to screenshot-classic.png."""
import socket, subprocess, sys, time, os
from PIL import Image

MON = "/tmp/nova-mon2.sock"
PPM = "/tmp/nova-mouse.ppm"
for p in (MON, PPM):
    if os.path.exists(p):
        os.unlink(p)

proc = subprocess.Popen([
    "qemu-system-x86_64", "-cdrom", "nova-os.iso", "-m", "512",
    "-display", "none", "-serial", "file:serial.log",
    "-monitor", f"unix:{MON},server,nowait",
    "-device", "VGA,vgamem_mb=16",
])

def mon(cmd):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(MON)
    s.recv(4096)
    s.sendall((cmd + "\n").encode())
    time.sleep(0.25)
    try:
        s.recv(4096)
    except Exception:
        pass
    s.close()

def cursor_pos():
    mon(f"screendump {PPM}")
    time.sleep(0.4)
    img = Image.open(PPM).convert("RGB")
    w, h = img.size
    px = img.load()
    pts = [(x, y) for y in range(h) for x in range(w) if px[x, y] == (0, 0, 0)]
    if not pts:
        return None, img
    return (min(p[0] for p in pts), min(p[1] for p in pts)), img

def move_to(target, cur):
    """Relative steps of <=80px, re-measuring after each couple of steps."""
    tx, ty = target
    for _ in range(12):
        if cur is None:
            return None
        dx, dy = tx - cur[0], ty - cur[1]
        if abs(dx) <= 3 and abs(dy) <= 3:
            return cur
        sx = max(-80, min(80, dx))
        sy = max(-80, min(80, dy))
        mon(f"mouse_move {sx} {sy}")
        time.sleep(0.35)
        cur, _ = cursor_pos()
        print(f"  step -> cursor {cur} (target {target})")
    return cur

try:
    time.sleep(6)
    mon("mouse_move 10 0")  # probe move (absorbs any startup artifact)
    time.sleep(0.6)
    cur, _ = cursor_pos()
    print("probe cursor:", cur)

    print("moving to Settings icon (56,322)...")
    cur = move_to((56, 322), cur)
    print("at icon:", cur)
    mon("mouse_button 1")
    time.sleep(0.5)
    mon("mouse_button 0")
    time.sleep(1.2)
    cur, img = cursor_pos()
    print("after icon click, cursor:", cur)

    print("moving to Classic button (587,368)...")
    cur = move_to((587, 368), cur)
    print("at button:", cur)
    mon("mouse_button 1")
    time.sleep(0.5)
    mon("mouse_button 0")
    time.sleep(1.5)
    cur, img = cursor_pos()
    print("final cursor:", cur)
    img.save("screenshot-classic.png")
    colors = img.getcolors(maxcolors=1 << 24)
    colors.sort(reverse=True)
    classic_taskbar = sum(n for n, c in colors if c == (33, 100, 216))
    classic_winbg = sum(n for n, c in colors if c == (236, 233, 216))
    print(f"classic taskbar px={classic_taskbar} classic winbg px={classic_winbg}")
    print("top colors:", colors[:4])
finally:
    proc.terminate()
    try:
        proc.wait(timeout=5)
    except Exception:
        proc.kill()
