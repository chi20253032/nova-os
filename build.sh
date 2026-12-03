#!/bin/sh
# NOVA OS build: compile the original kernel and pack a bootable ISO with GRUB.
set -e
cd "$(dirname "$0")"

CC="gcc -ffreestanding -fno-pic -fno-pie -mno-red-zone -m64 -O2 -Wall -Wextra -std=gnu11 -Isrc"
mkdir -p build/iso/boot/grub

nasm -f elf64 src/boot.asm -o build/boot.o
nasm -f elf64 src/isr.asm -o build/isr.o
$CC -c src/kernel.c -o build/kernel.o
$CC -c src/gui.c -o build/gui.o
ld -n -T src/linker.ld -o build/kernel.bin build/boot.o build/isr.o build/kernel.o build/gui.o

cp build/kernel.bin build/iso/boot/kernel.bin
cp grub.cfg build/iso/boot/grub/grub.cfg
grub-mkrescue -o nova-os.iso build/iso 2>/dev/null
echo "Built nova-os.iso ($(stat -c%s nova-os.iso) bytes)"
