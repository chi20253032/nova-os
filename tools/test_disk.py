#!/usr/bin/env python3
"""Boot nova-disk.img under OVMF (UEFI) and screendump."""
import socket, subprocess, sys, time, os, shutil
from PIL import Image
shutil.copy("/usr/share/OVMF/OVMF_VARS_4M.fd", "/tmp/vars.fd")
MON = "/tmp/nova-mon4.sock"; PPM = "/tmp/nova-disk.ppm"
for p in (MON, PPM):
    if os.path.exists(p): os.unlink(p)
proc = subprocess.Popen([
    "qemu-system-x86_64", "-m", "512", "-display", "none",
    "-drive", "if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd",
    "-drive", "if=pflash,format=raw,file=/tmp/vars.fd",
    "-drive", "format=raw,file=nova-disk.img",
    "-serial", "file:serial-disk.log",
    "-monitor", f"unix:{MON},server,nowait",
])
def mon(cmd):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); s.connect(MON); s.recv(4096)
    s.sendall((cmd + "\n").encode()); time.sleep(0.3)
    try: s.recv(4096)
    except Exception: pass
    s.close()
try:
    time.sleep(14)  # UEFI + GRUB + kernel
    mon(f"screendump {PPM}")
    time.sleep(0.5)
finally:
    proc.terminate()
    try: proc.wait(timeout=5)
    except Exception: proc.kill()
img = Image.open(PPM).convert("RGB")
img.save("screenshot-disk-boot.png")
colors = img.getcolors(maxcolors=1 << 24); colors.sort(reverse=True)
total = img.width * img.height
nonblack = sum(n for n, c in colors if c != (0, 0, 0))
print(f"size={img.width}x{img.height} distinct={len(colors)} nonblack={nonblack/total:.1%}")
print("top:", colors[:4])
