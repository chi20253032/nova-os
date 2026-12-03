#!/bin/sh
# NOVA OS disk installer (host side): builds a bootable UEFI disk image
# (nova-disk.img) containing GRUB (x86_64-efi), the NOVA kernel and config.
# No loop device is needed: the FAT partition is written with mtools at an
# offset. Boot it with QEMU + OVMF (see README.md) or write it to a USB
# stick / disk on a machine where you can use dd (that part is manual).
set -e
cd "$(dirname "$0")"

DISK=nova-disk.img
SIZE_MB=64
PART_START=2048          # sectors (1 MiB offset)
PART_SECTORS=$((SIZE_MB * 2048 - PART_START))

[ -f build/kernel.bin ] || ./build.sh

# Standalone GRUB EFI binary with the modules NOVA needs, prefix /EFI/BOOT
grub-mkimage -O x86_64-efi -o build/BOOTX64.EFI -p /EFI/BOOT \
    part_msdos part_gpt fat multiboot2 normal configfile efi_gop efi_uga \
    video_fb gfxterm gfxmenu all_video

# Raw disk image with one MBR partition (FAT32, type 0x0C)
dd if=/dev/zero of="$DISK" bs=1M count=$SIZE_MB status=none
python3 - "$DISK" "$PART_START" "$PART_SECTORS" <<'PYEOF'
import struct, sys
path, start, sectors = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
with open(path, "r+b") as f:
    f.seek(446)
    # boot flag 0x80, CHS dummy, type 0x0C (FAT32 LBA), LBA start, sector count
    entry = struct.pack("<B3sB3sII", 0x80, b"\x02\x03\x00", 0x0C, b"\xfe\xff\xff", start, sectors)
    f.write(entry + b"\x00" * 48)
    f.seek(510)
    f.write(b"\x55\xaa")
print("partition table written")
PYEOF

export MTOOLS_SKIP_CHECK=1
OFF=$((PART_START * 512))
mformat -i "$DISK"@@"$OFF" -F -T "$PART_SECTORS" -h 64 -s 32 ::
mmd -i "$DISK"@@"$OFF" ::/EFI
mmd -i "$DISK"@@"$OFF" ::/EFI/BOOT
mmd -i "$DISK"@@"$OFF" ::/boot
mmd -i "$DISK"@@"$OFF" ::/boot/grub
mcopy -i "$DISK"@@"$OFF" build/BOOTX64.EFI ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$DISK"@@"$OFF" grub.cfg ::/EFI/BOOT/grub.cfg
mcopy -i "$DISK"@@"$OFF" build/kernel.bin ::/boot/kernel.bin
mcopy -i "$DISK"@@"$OFF" grub.cfg ::/boot/grub/grub.cfg
echo "Installed NOVA OS into $DISK ($(stat -c%s "$DISK") bytes)"
