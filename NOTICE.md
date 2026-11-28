# NOTICE / attribution

- `src/miniport/rv350_miniport.c` is original code (MIT, see LICENSE).

- The display DLL (`vgpu_fb.dll`) is a modified build of the **`framebuf` GDI
  display driver sample** shipped in the Microsoft Windows Driver Kit (WDK/LDK).
  The Microsoft sample sources are **not redistributed** in this repository.
  `src/display/README.md` documents the two modifications so you can rebuild it
  from your own copy of the WDK.

- `prebuilt/vgpu_fb.dll` is therefore a **derivative binary** of that Microsoft
  sample (with the modifications above). Your use of it and of any rebuilt DLL is
  subject to the license terms of the WDK under which you obtained the sample.

- `prebuilt/rv350.sys`, `rv350.cat`, `rv350.inf` are built from the original
  miniport/INF in this repository (self-signed; not trusted by default).

- This project is not affiliated with, or endorsed by, Microsoft Corporation or
  AMD/ATI. "Windows", "Longhorn", "DirectX", "ATI", "Radeon" are trademarks of
  their respective owners.
