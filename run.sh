#!/bin/sh
set -e
gcc -Wall -static -O2 -o init "$@" -lm
find init pieces | cpio -o -H newc > initramfs.cpio
qemu-system-x86_64 -m 512 -vga std \
  -kernel "$HOME/chesslinux/linux-6.18.48/arch/x86/boot/bzImage" \
  -initrd initramfs.cpio -append "quiet video=800x600"
