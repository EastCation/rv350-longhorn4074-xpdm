@echo off
REM ============================================================
REM  WHPX without the custom pflash firmware (use default SeaBIOS).
REM  Tests whether the pflash firmware is what hangs under WHPX.
REM ============================================================
set QEMU=D:\qemu-radeon\build\qemu-system-x86_64.exe
set L=D:\qemu-radeon\pc-bios
set HDD=H:\Longhorn 4088 QEMU\hdd4088.vhd

"%QEMU%" -L "%L%" -M pc -m 2048 -accel whpx -cpu qemu64 -smp 4 ^
 -rtc base=2004-07-15T00:00:00 ^
 -vga cirrus ^
 -drive file="%HDD%",format=vpc,if=ide,index=0 ^
 -netdev user,id=net0 -device rtl8139,netdev=net0 ^
 -boot order=c -usb -device usb-tablet -display sdl ^
 -monitor stdio
