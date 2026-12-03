#!/usr/bin/env python3
"""Drag test: press on the Terminal titlebar, move, release, screendump."""
import socket, subprocess, time, os
from PIL import Image
MON = "/tmp/nova-mon3.sock"; PPM = "/tmp/nova-drag.ppm"
for p in (MON, PPM):
    if os.path.exists(p): os.unlink(p)
proc = subprocess.Popen(["qemu-system-x86_64", "-cdrom", "nova-os.iso", "-m", "512",
    "-display", "none", "-serial", "file:serial.log",
    "-monitor", f"unix:{MON},server,nowait", "-device", "VGA,vgamem_mb=16"])
def mon(cmd):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); s.connect(MON); s.recv(4096)
    s.sendall((cmd + "\n").encode()); time.sleep(0.25)
    try: s.recv(4096)
    except Exception: pass
    s.close()
def cursor_pos():
    mon(f"screendump {PPM}"); time.sleep(0.4)
    img = Image.open(PPM).convert("RGB"); w, h = img.size; px = img.load()
    pts = [(x, y) for y in range(h) for x in range(w) if px[x, y] == (0, 0, 0)]
    return ((min(p[0] for p in pts), min(p[1] for p in pts)), img) if pts else (None, img)
def move_to(target, cur):
    for _ in range(14):
        if cur is None: return None
        dx, dy = target[0] - cur[0], target[1] - cur[1]
        if abs(dx) <= 3 and abs(dy) <= 3: return cur
        mon(f"mouse_move {max(-80, min(80, dx))} {max(-80, min(80, dy))}")
        time.sleep(0.35)
        cur, _ = cursor_pos()
    return cur
try:
    time.sleep(6)
    mon("mouse_move 10 0"); time.sleep(0.6)
    cur, _ = cursor_pos(); print("probe:", cur)
    cur = move_to((300, 164), cur); print("on titlebar:", cur)
    mon("mouse_button 1"); time.sleep(0.6)
    cur = move_to((420, 250), cur); print("dragged to:", cur)
    mon("mouse_button 0"); time.sleep(1.0)
    cur, img = cursor_pos()
    img.save("/tmp/drag.png")
    # Terminal titlebar was at y=150..178 x=100..600. After drag by (+120,+86)
    # the old spot (110,160) should be wallpaper, new titlebar around (230,240).
    print("pixel old titlebar spot (110,160):", img.getpixel((110, 160)))
    print("pixel new titlebar spot (300,243):", img.getpixel((300, 243)))
finally:
    proc.terminate()
    try: proc.wait(timeout=5)
    except Exception: proc.kill()
