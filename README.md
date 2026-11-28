# RV350 XPDM display driver for Windows Longhorn 4074 (QEMU `rv350-vga`)

An experimental XPDM display driver that brings up a **1024×768×32** linear
framebuffer on the **emulated ATI RV350 (Radeon 9600, PCI 1002:4150)** used by a
custom QEMU fork (`rv350-vga`), inside **Windows Longhorn 4074**.

> **Status: WORKING 2D (1024×768×32). Aero / DWM: NOT achieved.**
> See "What works / what doesn't" below before you get excited.

中文简介：这是一个给 QEMU 模拟 ATI RV350 (`rv350-vga`) 用的 Longhorn 4074 XPDM
显示驱动，能把系统稳定跑在 1024×768×32 桌面（不回退 VGA）。**Aero/DWM 未实现**。

## What works / what doesn't

Works:
- Stable 1024×768×32 desktop on Longhorn 4074, no fallback to 640×480×4.
- Clean build (no debug breadcrumbs), signed package in `prebuilt/`.
- Registry default display mode can be pinned to 1024×768x32@60.

Does **not** work (and why):
- **Aero / DWM.** 4074 DWM needs a hardware-accelerated D3D9 HAL exposed through the
  XPDM display driver. A hand-written DDraw/D3D HAL was tried, but the 4074 DDraw
  runtime marks it `DDCAPS_NOHARDWARE` and never uses it (`tools/ddprobe.cpp` proves
  this). A standalone full D3D driver instead crashes win32k (`0x8E`, see
  `docs/DIAGNOSIS.md`). Newer builds (e.g. 5112) require a WDDM driver, but the public
  5112 LDK ships no user-mode D3D (UMD) DDI headers.
- Running a real/vendor ATI driver on the emulated RV350 is unlikely: the emulation
  is not faithful enough and its upstream author has not demonstrated a native driver.

## Hardware / host requirements

- [qemu-radeon](https://github.com/EastCation/qemu-radeon) — a QEMU fork that
  emulates the ATI RV350 (2D+3D). Its `rv350-vga` device is what this driver
  targets; the RV350 model lives in `hw/display/rv350_*.c` there.
- RV350 VGA BIOS ROM (`56214.rom`) for `-device rv350-vga,romfile=...`.
- SeaBIOS pflash `bios.bin` + `nvram.bin` (keyboard works in ntldr this way).
- Windows Longhorn 4074 installed on a disk image.

## Repository layout

```
src/miniport/   rv350 XPDM miniport (original code, MIT)
src/display/    how to build the display DLL from the WDK framebuf sample
inf/            rv350.inf
prebuilt/       signed rv350.sys + vgpu_fb.dll + rv350.cat + rv350.inf
tools/          deploy / registry / run scripts, ddprobe.cpp diagnostics
docs/           PROGRESS.md (full log), DIAGNOSIS.md (crash/DDraw findings)
```

The display DLL is built from the **Microsoft WDK 4074 `framebuf` sample** with two
changes (TARGETNAME/DLL_NAME → `vgpu_fb`, and a "fall back to the single supported
mode" fix). The sample sources are **not** redistributed here; see `src/display/README.md`.

## Build

Miniport (Longhorn 4074 DDK, free WLH x86):

```
call F:\WINDDK\4074\bin\setenv.bat F:\WINDDK\4074 x86 fre wlh
cd src\miniport
build -cZ
```

Display DLL: see `src/display/README.md`.

## Install (offline, recommended)

Deploying files into a running Windows is unreliable (DriverStore/file locks). Prefer
mounting the VM disk offline and copying `rv350.sys` → `Windows\System32\drivers\` and
`vgpu_fb.dll` → `Windows\System32\`, then run `chkdsk /f` before dismounting. See
`tools/deploy_rv350.ps1`.

Default mode: set `DefaultSettings.XResolution/YResolution/BitsPerPel/VRefresh` to
1024/768/32/60 for the display adapter (see `tools/regmode.ps1`). `inf/rv350.inf`
also sets these.

## Signing

`prebuilt/` is signed with a **self-signed** certificate (not trusted by default).
For a real install you must either enable test-signing, install the certificate into
the trusted store, or re-sign with your own key.

## Related projects

- [qemu-radeon](https://github.com/EastCation/qemu-radeon) — the QEMU fork whose
  emulated ATI RV350 (`rv350-vga`, 2D+3D) this display driver runs on.
  Prebuilt Windows x86 binary:
  [v11.1.50-rv350-win32](https://github.com/EastCation/qemu-radeon/releases/tag/v11.1.50-rv350-win32).
- [longhorn.ms](https://longhorn.ms/) — Longhorn desktop-compositing reference
  (the VMware-based working path).

## Disclaimer

Experimental, for research/nostalgia. No warranty. Not affiliated with Microsoft or
AMD/ATI. Use at your own risk; keep a backup of your VM disk.

## License

Your/original code in this repo is MIT (`LICENSE`). The `prebuilt/vgpu_fb.dll` and any
build of the display DLL are derivatives of a Microsoft WDK sample; see `NOTICE`.
