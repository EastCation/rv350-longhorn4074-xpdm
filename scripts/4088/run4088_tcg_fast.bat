@echo off
REM ============================================================
REM  Longhorn 4088 Aero - best TCG config (WHPX does not work for
REM  this 32-bit guest). x86_64 binary + big TB cache + MTTCG
REM  + slirp networking + Cirrus.
REM  Tip: set the guest to 800x600 to make the software DWM lighter,
REM  and press Ctrl+Shift+F10 to toggle Aero effects off.
REM ============================================================
set QEMU=D:\qemu-radeon\build\qemu-system-x86_64.exe
set L=D:\qemu-radeon\pc-bios
set BIOS=H:\Longhorn 4074 QEMU\bios.bin
set NVRAM=H:\Longhorn 4088 QEMU\nvram4088_fast.bin
set HDD=H:\Longhorn 4088 QEMU\hdd4088.vhd

if not exist "%NVRAM%" copy /y "H:\Longhorn 4088 QEMU\nvram4088.bin" "%NVRAM%"

"%QEMU%" -L "%L%" -M pc -m 2048 -accel tcg,thread=multi,tb-size=1024 -cpu qemu32 -smp 4 ^
 -rtc base=2004-07-15T00:00:00 ^
 -vga cirrus ^
 -drive if=pflash,format=raw,readonly=on,file="%BIOS%" ^
 -drive if=pflash,format=raw,file="%NVRAM%" ^
 -drive file="%HDD%",format=vpc,if=ide,index=0 ^
 -netdev user,id=net0 -device rtl8139,netdev=net0 ^
 -boot order=c -usb -device usb-tablet -display sdl ^
 -monitor stdio
