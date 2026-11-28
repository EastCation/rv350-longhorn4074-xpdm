# Diagnosis notes

These are the concrete findings from trying to get DWM/Aero working. They explain
why the project stops at a working 2D 1024×768×32 desktop.

## 1. DDraw rejects a hand-written D3D HAL (4074)

A minimal XPDM `DD_HALINFO` + `GUID_D3DCallbacks3` (+ surface callbacks,
`DDHALINFO_ISPRIMARYDISPLAY`, `DDCAPS_BLT/3D`, SRCCOPY ROPs) was built into the
display driver and a CRT-free probe (`tools/ddprobe.cpp`) was run on 4074.

Probe result (reproducible):

```
DirectDrawCreate hr = 0        (S_OK)
SetCooperativeLevel hr = 0
GetCaps hr = 0
HAL.dwCaps = 0x02000000        (= DDCAPS_NOHARDWARE)
HAL.ddsCaps = 0
HAL.dwVidMemTotal = 0          (our 32 MB was ignored)
HEL.dwCaps = 0xF4C08241        (software HEL is what actually runs)
CreateSurface(primary) = 0     (software surface)
Lock = 0x887601B3 (fail)
CreateSurface(offscreen vidmem) = 0x88760233 (fail)
```

Debug-console markers proved DDraw *does* call our
`DrvGetDirectDrawInfo` (twice), `DrvEnableDirectDraw`, `DdGetDriverInfo` — yet it
still reports `DDCAPS_NOHARDWARE` and ignores the caps we return, regardless of
which caps/ROPs we set. Without DDraw internals/symbols this cannot be diagnosed
further; the custom XPDM D3D HAL path is abandoned.

## 2. Standalone XPDM D3D driver crashes win32k (0x8E)

A full standalone display driver with a D3D9 HAL crashed `0x8E`
(KERNEL_MODE_EXCEPTION_NOT_HANDLED, `0xC0000005`) in win32k, right after
`DrvEnablePDEV` and before `DrvCompletePDEV`. From the minidumps:

```
bugcheck 0x8E (0xC0000005, 0xBF8C18F8, <varies>, 0)
win32k RVA 0xC18F8 ->  cmp dword ptr [esi+0x14], 0
ESI = bad, per-boot-varying user-mode-ish pointer
```

`win32k.sys` PE TimeDateStamp = 0x408CDB4A (matches the crashed module). Changes
tried with no effect: DDI version NT4 vs NT5, filling `ulHTPatternSize/HT_FORMAT/
ulHTOutputFlags`, DEVINFO fonts, removing the `DrvCompletePDEV` IOCTL, and even
removing the DirectDraw DRVFN entries. The driver is discarded in favor of the
(framebuf-based) display DLL, which does not hit this win32k bug.

## 3. 5112 (Vista Beta 1) requires WDDM; public LDK lacks UMD headers

5112 is > 5098, so DWM requires LDDM/WDDM. The 5112 Beta 1 LDK installer does not
run on Windows 11 (custom action `SetICFEnabled` fails on SCM access; disabling it
then hangs on WTT/SQL/AppSearch actions). The DDK tree was reconstructed instead by
reading the MSI `File/Media/Component/Directory` tables and extracting the cabs
(`tools`-style script; not included to avoid redistributing WDK content).

Findings in the reconstructed 5112 DDK:
- KMD/DXGK DDI **is present**: `inc\ddk\dispmprt.h` (`DXGKDDI_INTERFACE_VERSION
  0x1026`), plus `d3dkmdt.h` / `d3dukmdt.h`.
- The **UMD (D3D user-mode) DDI is absent**: no `d3dumddi.h` / `d3d10umddi.h`, no
  `D3DDDIARG_CREATEDEVICE` / `pfnCreateDevice` / `D3DDDI_DEVICECALLBACKS`.

Without a UMD DDI you cannot build a D3D user-mode driver, so a self-written
WDDM 3D stack is not possible with the public 5112 LDK.

## Conclusion

Getting DWM/Aero natively in QEMU on these builds would require either (a) DDraw
in 4074 accepting a custom HAL (blocked, see 1), (b) a win32k-crash-free full D3D
driver (blocked, see 2), or (c) a WDDM KMD+UMD where the public DDK lacks the UMD
headers (blocked, see 3). Reusing a vendor driver (VMware + its driver) is the only
demonstrated path, but that is not QEMU-native.
