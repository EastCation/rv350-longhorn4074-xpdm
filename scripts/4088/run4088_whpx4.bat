@echo off
REM ============================================================
REM  WHPX variant: 32-bit CPU model, single vCPU, irqchip off.
REM ============================================================
set QEMU=D:\qemu-radeon\build\qemu-system-x86_64.exe
set L=D:\qemu-radeon\pc-bios
set BIOS=H:\Longhorn 4074 QEMU\bios.bin
set NVRAM=H:\Longhorn 4088 QEMU\nvram4088_whpx4.bin
set HDD=H:\Longhorn 4088 QEMU\hdd4088.vhd
if not exist "%NVRAM%" copy /y "H:\Longhorn 4088 QEMU\nvram4088.bin" "%NVRAM%"
"%QEMU%" -L "%L%" -M pc,kernel-irqchip=off -m 2048 -accel whpx -cpu qemu32 -smp 1 ^
 -rtc base=2004-07-15T00:00:00 ^
 -vga cirrus ^
 -drive if=pflash,format=raw,readonly=on,file="%BIOS%" ^
 -drive if=pflash,format=raw,file="%NVRAM%" ^
 -drive file="%HDD%",format=vpc,if=ide,index=0 ^
 -netdev user,id=net0 -device rtl8139,netdev=net0 ^
 -boot order=c -usb -device usb-tablet -display sdl ^
 -monitor stdio
