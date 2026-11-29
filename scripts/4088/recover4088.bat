@echo off
REM ============================================================
REM  Longhorn 4088 - RECOVERY boot: single Cirrus VGA only.
REM  If the RV350/Radeon driver black-screens, run this to get a
REM  visible standard-VGA desktop (no safe mode needed).
REM ============================================================
set QEMU=D:\qemu-radeon\build\qemu-system-i386.exe
set L=D:\qemu-radeon\pc-bios
set BIOS=H:\Longhorn 4074 QEMU\bios.bin
set NVRAM=H:\Longhorn 4088 QEMU\nvram4088.bin
set HDD=H:\Longhorn 4088 QEMU\hdd4088.vhd

"%QEMU%" -L "%L%" -M pc -m 1024 -accel tcg -cpu qemu32 -smp 4 ^
 -rtc base=2004-07-15T00:00:00 ^
 -vga cirrus ^
 -drive if=pflash,format=raw,readonly=on,file="%BIOS%" ^
 -drive if=pflash,format=raw,file="%NVRAM%" ^
 -drive file="%HDD%",format=vpc,if=ide,index=0 ^
 -boot order=c -usb -device usb-tablet -display sdl ^
 -monitor stdio
