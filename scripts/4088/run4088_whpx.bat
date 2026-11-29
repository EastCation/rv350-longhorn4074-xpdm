@echo off
REM ============================================================
REM  Longhorn 4088 Aero - WHPX-accelerated QEMU (x86_64 host binary
REM  running the 32-bit guest), Cirrus display, slirp networking.
REM  Hardware-accelerated via Windows Hypervisor Platform (WHPX).
REM  If the guest fails to boot, change -cpu qemu64 to -cpu qemu64.
REM ============================================================
set QEMU=D:\qemu-radeon\build\qemu-system-x86_64.exe
set L=D:\qemu-radeon\pc-bios
set BIOS=H:\Longhorn 4074 QEMU\bios.bin
set NVRAM=H:\Longhorn 4088 QEMU\nvram4088_whpx.bin
set HDD=H:\Longhorn 4088 QEMU\hdd4088.vhd

if not exist "%NVRAM%" copy /y "H:\Longhorn 4088 QEMU\nvram4088.bin" "%NVRAM%"

"%QEMU%" -L "%L%" -M pc -m 2048 -accel whpx -cpu qemu64 -smp 4 ^
 -rtc base=2004-07-15T00:00:00 ^
 -vga cirrus ^
 -drive if=pflash,format=raw,readonly=on,file="%BIOS%" ^
 -drive if=pflash,format=raw,file="%NVRAM%" ^
 -drive file="%HDD%",format=vpc,if=ide,index=0 ^
 -netdev user,id=net0 -device rtl8139,netdev=net0 ^
 -boot order=c -usb -device usb-tablet -display sdl ^
 -monitor stdio
