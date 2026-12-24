@echo off
rem Starts Panos in QEMU, at twice the size. For a screen with large pixels, "set GDK_SCALE=1" first.
cd /d "%~dp0"
if not defined GDK_SCALE set GDK_SCALE=2
if not defined QEMU set QEMU=%ProgramFiles%\qemu\qemu-system-i386.exe
if not exist "%QEMU%" (
    echo QEMU is not there: %QEMU%
    echo Get it from https://www.qemu.org/download/ or set QEMU to where it is.
    pause
    exit /b 1
)
start "" "%QEMU%" -kernel panos-x86.bin -drive file=panos.dat,format=raw,if=ide %*
