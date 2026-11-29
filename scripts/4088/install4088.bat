@echo off
REM ============================================================
REM  Longhorn 4088 install: boot the 4088 ISO (its own PE).
REM  The VHD hdd4088.vhd is ALREADY partitioned+formatted NTFS,
REM  because 4088's PE cannot format the disk itself.
REM  PE uses Cirrus (safe); set ISO to the 4088 media path.
REM ============================================================
set QEMU=D:\qemu-radeon\build\qemu-system-i386.exe
set L=D:\qemu-radeon\pc-bios
set BIOS=H:\Longhorn 4074 QEMU\bios.bin
set NVRAM=H:\Longhorn 4088 QEMU\nvram4088.bin
set HDD=H:\Longhorn 4088 QEMU\hdd4088.vhd
set ISO=F:\6.0.4088.0.lab02_n.040706-1655_x86fre_client-professional_retail_en-us-LMBFRE_EN.iso

if not exist "%NVRAM%" copy /y "H:\Longhorn 4074 QEMU\nvram.bin" "%NVRAM%"

"%QEMU%" -L "%L%" -M pc -m 1024 -accel tcg -cpu qemu32 -smp 4 ^
 -rtc base=2004-07-15T00:00:00 ^
 -vga cirrus ^
 -drive if=pflash,format=raw,readonly=on,file="%BIOS%" ^
 -drive if=pflash,format=raw,file="%NVRAM%" ^
 -drive file="%HDD%",format=vpc,if=ide,index=0 ^
 -cdrom "%ISO%" ^
 -boot order=d -usb -device usb-tablet -display sdl ^
 -monitor stdio
