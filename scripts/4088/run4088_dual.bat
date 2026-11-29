@echo off
REM ============================================================
REM  Longhorn 4088 - dual GPU: Cirrus = PRIMARY output (safe),
REM  RV350 = secondary (let 4088 install its built-in Radeon
REM  driver without risking the primary display). SMP 4.
REM ============================================================
set QEMU=D:\qemu-radeon\build\qemu-system-i386.exe
set L=D:\qemu-radeon\pc-bios
set ROM=H:\rv350-phase33-final\56214.rom
set BIOS=H:\Longhorn 4074 QEMU\bios.bin
set NVRAM=H:\Longhorn 4088 QEMU\nvram4088.bin
set HDD=H:\Longhorn 4088 QEMU\hdd4088.vhd

if not exist "%NVRAM%" copy /y "H:\Longhorn 4074 QEMU\nvram.bin" "%NVRAM%"

"%QEMU%" -L "%L%" -M pc -m 1024 -accel tcg -cpu qemu32 -smp 4 ^
 -rtc base=2004-07-15T00:00:00 ^
 -vga cirrus ^
 -device rv350-vga,romfile="%ROM%" ^
 -drive if=pflash,format=raw,readonly=on,file="%BIOS%" ^
 -drive if=pflash,format=raw,file="%NVRAM%" ^
 -drive file="%HDD%",format=vpc,if=ide,index=0 ^
 -boot order=c -usb -device usb-tablet -display sdl ^
 -monitor stdio
