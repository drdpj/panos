@echo off
rem Starts the kernel in QEMU, at twice the size for a screen with small pixels.
rem usage: try.cmd KERNEL [OPTIONS FOR QEMU]     "set GDK_SCALE=1" first gives the usual size
if not defined GDK_SCALE set GDK_SCALE=2
if not defined QEMU set QEMU=C:\Program Files\qemu\qemu-system-i386.exe
start "" "%QEMU%" -kernel %*
