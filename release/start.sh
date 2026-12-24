#!/bin/sh
# Starts Panos in QEMU. QEMU can say where qemu-system-i386 is. Any options go to it too.
cd "$(dirname "$0")" || exit
exec "${QEMU:-qemu-system-i386}" -kernel panos-x86.bin -drive file=panos.dat,format=raw,if=ide "$@"
