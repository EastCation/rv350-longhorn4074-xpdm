# Building the display DLL (`vgpu_fb.dll`)

The display DLL is the `framebuf` GDI display driver sample from the
Microsoft Longhorn 4074 WDK, with two modifications. The sample sources are
**not** included here; build it from your own WDK copy.

1. Copy the sample:
   `%WINDDK%\4074\src\video\displays\framebuf\disp` → a working folder
   (e.g. `build\vfb`).

2. In `sources`, change the target name so the output file is `vgpu_fb.dll`:
   ```
   TARGETNAME=vgpu_fb
   ```
   (originally `TARGETNAME=framebuf`)

3. In `driver.h`, change the DLL name the driver reports:
   ```c
   #define DLL_NAME L"vgpu_fb"
   ```
   (originally `L"framebuf"`)

4. In `screen.c`, inside `bInitPDEV`, make it fall back to the first supported
   mode when there is no exact match. This is needed because at boot the registry
   may request 640×480×4 while the miniport only advertises 1024×768×32; without
   the fallback the driver fails and Windows reverts to VGA. Add this block
   **before** the existing `if (pVideoModeSelected == NULL) { ...; return FALSE; }`:

   ```c
   if (pVideoModeSelected == NULL)
   {
       /* No exact match (e.g. the registry asks for 640x480x4).
        * Use the first supported mode so the display settles on
        * 1024x768x32 instead of reverting to VGA. */
       if (pVideoBuffer->Length != 0)
           pVideoModeSelected = pVideoBuffer;
   }
   ```

5. Build with the Longhorn 4074 DDK:
   ```
   call <WINDDK>\4074\bin\setenv.bat <WINDDK>\4074 x86 fre wlh
   cd build\vfb
   build -cZ
   ```
   Output: `objfre_wlh_x86\i386\vgpu_fb.dll`.

You may optionally remove any debug (DISPDBG / 0xE9) instrumentation you added;
the released `prebuilt/vgpu_fb.dll` has none.

## How it fits together

- `rv350.sys` (the miniport, `src/miniport`) maps BAR0 (VRAM) and BAR2 (MMIO),
  programs the primary CRTC for 1024×768×32 with the framebuffer at VRAM offset 0,
  and implements `IOCTL_VIDEO_MAP_VIDEO_MEMORY` returning a mapping of the 128 MB
  VRAM BAR.
- `vgpu_fb.dll` (this display driver) uses that mapping as its framebuffer and lets
  GDI draw straight into VRAM; the emulated RV350 rescans it.
