/*
 * rv350_miniport.c - XPDM VideoPort miniport for the emulated ATI RV350
 * (QEMU 'rv350-vga', 1002:4150, QEMU fork in D:\qemu-radeon).
 *
 * Strategy: drive only the Radeon *display controller* (CRTC) over the MMIO
 * BAR to bring up a 1024x768x32 linear framebuffer in the VRAM BAR (BAR0).
 * GDI draws straight into VRAM; the device dirty-tracks VRAM and rescans it.
 * No ATI 2D/3D engine programming is needed. D3D9/Aero would be a software
 * HAL inside the display DLL.
 *
 * Build: Longhorn 4074 DDK, /Gz stdcall (TARGETTYPE=DRIVER).
 */

#include <dderror.h>
#include <miniport.h>
#include <devioctl.h>
#include <ntddvdeo.h>
#include <video.h>

#define RV_TAG           '350R'
#define RV_VENDOR_ID     0x1002
#define RV_DEVICE_ID     0x4150

#define RV_W             1024
#define RV_H             768
#define RV_BPP           32
#define RV_PITCH         (RV_W * (RV_BPP / 8))          /* 4096 */
#define RV_FB_SIZE       (RV_PITCH * RV_H)              /* 3 MiB */
#define RV_MMIO_SIZE     0x00010000

/* RV350 MMIO display-controller registers (see hw/display/rv350_regs.h). */
#define REG_CRTC_GEN_CNTL        0x0050
#define REG_CRTC_EXT_CNTL        0x0054
#define REG_CRTC_H_TOTAL_DISP    0x0200
#define REG_CRTC_H_SYNC_STRT_WID 0x0204
#define REG_CRTC_V_TOTAL_DISP    0x0208
#define REG_CRTC_V_SYNC_STRT_WID 0x020c
#define REG_CRTC_OFFSET          0x0224
#define REG_CRTC_PITCH           0x022c
#define REG_DISPLAY_BASE_ADDR    0x023c

typedef struct _RV_EXT {
    volatile PUCHAR Mmio;
    PUCHAR          Vram;
    PHYSICAL_ADDRESS VramPa;
    PHYSICAL_ADDRESS MmioPa;
    ULONG           VramLen;
    ULONG           PciSlot;
    BOOLEAN         ModeSet;
} RV_EXT, *PRV_EXT;

static ULONG RegRead(volatile PUCHAR mmio, ULONG off)
{
    return VideoPortReadRegisterUlong((PULONG)(mmio + off));
}

static VOID RegWrite(volatile PUCHAR mmio, ULONG off, ULONG val)
{
    VideoPortWriteRegisterUlong((PULONG)(mmio + off), val);
}

/* Program the primary CRTC for 1024x768x32, scanout from VRAM offset 0. */
static VOID ProgramMode(PRV_EXT ext)
{
    volatile PUCHAR m = ext->Mmio;

    if (m == NULL)
        return;

    /* Let the display-controller own the console (clear EXT_DISPLAY_DIS). */
    RegWrite(m, REG_CRTC_EXT_CNTL, 0x00000000);

    /* hdisp=1024 (127 units), htotal=1344 (167 units) */
    RegWrite(m, REG_CRTC_H_TOTAL_DISP, 0x007F00A7);
    /* hsync_start=1048, hsync_width=136 */
    RegWrite(m, REG_CRTC_H_SYNC_STRT_WID, 0x00110418);
    /* vdisp=768 (767), vtotal=806 (805) */
    RegWrite(m, REG_CRTC_V_TOTAL_DISP, 0x02FF0325);
    /* vsync_start=771, vsync_width=6 */
    RegWrite(m, REG_CRTC_V_SYNC_STRT_WID, 0x00060303);

    /* Framebuffer at VRAM offset 0, pitch = 128 units * 8 * 4 = 4096 bytes. */
    RegWrite(m, REG_CRTC_OFFSET, 0x00000000);
    RegWrite(m, REG_CRTC_PITCH, 0x00000080);

    /* Display base address (bus address of BAR0); rendering is offset-relative
     * to VRAM, but setting it avoids the device's "differs from BAR0" warning. */
    RegWrite(m, REG_DISPLAY_BASE_ADDR, (ULONG)ext->VramPa.LowPart);

    /* Enable CRTC + extended display, 32bpp. */
    RegWrite(m, REG_CRTC_GEN_CNTL, 0x03000600);

    ext->ModeSet = TRUE;
}

static VOID FillModeInfo(PVIDEO_MODE_INFORMATION mi)
{
    VideoPortZeroMemory(mi, sizeof(*mi));
    mi->Length = sizeof(*mi);
    mi->ModeIndex = 0;
    mi->VisScreenWidth = RV_W;
    mi->VisScreenHeight = RV_H;
    mi->ScreenStride = RV_PITCH;
    mi->NumberOfPlanes = 1;
    mi->BitsPerPlane = RV_BPP;
    mi->AttributeFlags = VIDEO_MODE_GRAPHICS | VIDEO_MODE_LINEAR | VIDEO_MODE_COLOR;
    mi->Frequency = 60;
    mi->NumberRedBits = 8;
    mi->NumberGreenBits = 8;
    mi->NumberBlueBits = 8;
    mi->RedMask = 0x00FF0000;
    mi->GreenMask = 0x0000FF00;
    mi->BlueMask = 0x000000FF;
    mi->VideoMemoryBitmapWidth = RV_W;
    mi->VideoMemoryBitmapHeight = RV_H;
}

/* ---- Forward declarations ---- */
ULONG DriverEntry(IN PVOID Context1, IN PVOID Context2);
static VP_STATUS RvFindAdapter(PVOID HwDeviceExtension, PVOID HwContext,
                               PWSTR ArgumentString, PVIDEO_PORT_CONFIG_INFO ConfigInfo,
                               PUCHAR Again);
static BOOLEAN RvInitialize(PVOID HwDeviceExtension);
static BOOLEAN RvStartIO(PVOID HwDeviceExtension, PVIDEO_REQUEST_PACKET Vrp);
static BOOLEAN RvResetHw(PVOID HwDeviceExtension, ULONG Columns, ULONG Rows);

ULONG DriverEntry(IN PVOID Context1, IN PVOID Context2)
{
    VIDEO_HW_INITIALIZATION_DATA hwInit;
    ULONG status;


    VideoPortZeroMemory(&hwInit, sizeof(hwInit));
    hwInit.HwInitDataSize = sizeof(VIDEO_HW_INITIALIZATION_DATA);
    hwInit.HwDeviceExtensionSize = sizeof(RV_EXT);
    hwInit.StartingDeviceNumber = 0;
    hwInit.HwFindAdapter = RvFindAdapter;
    hwInit.HwInitialize = RvInitialize;
    hwInit.HwStartIO = RvStartIO;
    hwInit.HwResetHw = RvResetHw;
    hwInit.AdapterInterfaceType = PCIBus;

    status = VideoPortInitialize(Context1, Context2, &hwInit, NULL);
    return status;
}

static VP_STATUS RvFindAdapter(PVOID HwDeviceExtension, PVOID HwContext,
                               PWSTR ArgumentString, PVIDEO_PORT_CONFIG_INFO ConfigInfo,
                               PUCHAR Again)
{
    PRV_EXT ext = (PRV_EXT)HwDeviceExtension;
    VIDEO_ACCESS_RANGE ranges[6];
    UCHAR cfg[256];
    ULONG d, got, slot = 0;
    BOOLEAN found = FALSE;

    UNREFERENCED_PARAMETER(HwContext);
    UNREFERENCED_PARAMETER(ArgumentString);

    *Again = FALSE;
    VideoPortZeroMemory(ranges, sizeof(ranges));

    {
        USHORT vid = RV_VENDOR_ID, did = RV_DEVICE_ID;
        if (VideoPortGetAccessRanges(HwDeviceExtension, 0, NULL, 6, ranges,
                                     &vid, &did, &slot) != NO_ERROR) {
            return ERROR_DEV_NOT_EXIST;
        }
    }

    /* Find our device (1002:4150). VideoPortGetBusData's SlotNumber is the plain
     * device number on this port; also try the encoded PCI_SLOT_NUMBER form. */
    for (d = 0; d < 32 && !found; d++) {
        if (VideoPortGetBusData(HwDeviceExtension, PCIConfiguration, d, cfg, 0, 4) == 4 &&
            cfg[0] == 0x02 && cfg[1] == 0x10 && cfg[2] == 0x50 && cfg[3] == 0x41) {
            found = TRUE; ext->PciSlot = d;
            VideoPortGetBusData(HwDeviceExtension, PCIConfiguration, d, cfg, 0, sizeof(cfg));
        }
    }
    for (d = 0; d < 32 && !found; d++) {
        ULONG s = d << 11;
        if (VideoPortGetBusData(HwDeviceExtension, PCIConfiguration, s, cfg, 0, 4) == 4 &&
            cfg[0] == 0x02 && cfg[1] == 0x10 && cfg[2] == 0x50 && cfg[3] == 0x41) {
            found = TRUE; ext->PciSlot = s;
            VideoPortGetBusData(HwDeviceExtension, PCIConfiguration, s, cfg, 0, sizeof(cfg));
        }
    }
    if (!found) {
        return ERROR_DEV_NOT_EXIST;
    }

    ext->VramPa.QuadPart = (ULONG)(*(ULONG *)&cfg[0x10] & ~0xFUL);   /* BAR0 */
    ext->MmioPa.QuadPart = (ULONG)(*(ULONG *)&cfg[0x18] & ~0xFUL);   /* BAR2 */
    ext->VramLen = RV_FB_SIZE;

    ConfigInfo->NumEmulatorAccessEntries = 0;
    ConfigInfo->EmulatorAccessEntries = NULL;
    ConfigInfo->EmulatorAccessEntriesContext = 0;
    ConfigInfo->HardwareStateSize = 0;
    /* Standard VGA/Vdm aperture. The GDI framebuffer is mapped via
     * IOCTL_VIDEO_MAP_VIDEO_MEMORY (BAR0), not through VDM. */
    ConfigInfo->VdmPhysicalVideoMemoryAddress.LowPart = 0x000A0000;
    ConfigInfo->VdmPhysicalVideoMemoryAddress.HighPart = 0;
    ConfigInfo->VdmPhysicalVideoMemoryLength = 0x00020000;

    return NO_ERROR;
}

static BOOLEAN RvInitialize(PVOID HwDeviceExtension)
{
    PRV_EXT ext = (PRV_EXT)HwDeviceExtension;

    ext->Vram = (PUCHAR)VideoPortGetDeviceBase(HwDeviceExtension, ext->VramPa,
                                               RV_FB_SIZE, FALSE);
    if (ext->Vram == NULL) {
        return FALSE;
    }

    ext->Mmio = (volatile PUCHAR)VideoPortGetDeviceBase(HwDeviceExtension, ext->MmioPa,
                                                        RV_MMIO_SIZE, FALSE);
    if (ext->Mmio == NULL) {
        return FALSE;
    }

    ProgramMode(ext);
    return TRUE;
}

static BOOLEAN RvResetHw(PVOID HwDeviceExtension, ULONG Columns, ULONG Rows)
{
    UNREFERENCED_PARAMETER(HwDeviceExtension);
    UNREFERENCED_PARAMETER(Columns);
    UNREFERENCED_PARAMETER(Rows);
    return TRUE;
}

static BOOLEAN RvStartIO(PVOID HwDeviceExtension, PVIDEO_REQUEST_PACKET Vrp)
{
    PRV_EXT ext = (PRV_EXT)HwDeviceExtension;

    switch (Vrp->IoControlCode) {
    case IOCTL_VIDEO_QUERY_CURRENT_MODE:
        if (Vrp->OutputBufferLength < sizeof(VIDEO_MODE_INFORMATION)) {
            Vrp->StatusBlock->Status = ERROR_INSUFFICIENT_BUFFER;
            return TRUE;
        }
        FillModeInfo((PVIDEO_MODE_INFORMATION)Vrp->OutputBuffer);
        Vrp->StatusBlock->Information = sizeof(VIDEO_MODE_INFORMATION);
        Vrp->StatusBlock->Status = NO_ERROR;
        return TRUE;

    case IOCTL_VIDEO_SET_CURRENT_MODE:
        ProgramMode(ext);
        Vrp->StatusBlock->Status = ext->ModeSet ? NO_ERROR : ERROR_DEV_NOT_EXIST;
        return TRUE;

    case IOCTL_VIDEO_QUERY_NUM_AVAIL_MODES: {
        PVIDEO_NUM_MODES m;
        if (Vrp->OutputBufferLength < sizeof(VIDEO_NUM_MODES)) {
            Vrp->StatusBlock->Status = ERROR_INSUFFICIENT_BUFFER;
            return TRUE;
        }
        m = (PVIDEO_NUM_MODES)Vrp->OutputBuffer;
        m->NumModes = 1;
        m->ModeInformationLength = sizeof(VIDEO_MODE_INFORMATION);
        Vrp->StatusBlock->Information = sizeof(VIDEO_NUM_MODES);
        Vrp->StatusBlock->Status = NO_ERROR;
        return TRUE;
    }
    case IOCTL_VIDEO_QUERY_AVAIL_MODES:
        if (Vrp->OutputBufferLength < sizeof(VIDEO_MODE_INFORMATION)) {
            Vrp->StatusBlock->Status = ERROR_INSUFFICIENT_BUFFER;
            return TRUE;
        }
        FillModeInfo((PVIDEO_MODE_INFORMATION)Vrp->OutputBuffer);
        Vrp->StatusBlock->Information = sizeof(VIDEO_MODE_INFORMATION);
        Vrp->StatusBlock->Status = NO_ERROR;
        return TRUE;

    case IOCTL_VIDEO_MAP_VIDEO_MEMORY: {
        PVIDEO_MEMORY_INFORMATION mi;
        ULONG inIoSpace = 0, length;
        VP_STATUS st;

        if (Vrp->OutputBufferLength < sizeof(VIDEO_MEMORY_INFORMATION) ||
            Vrp->InputBufferLength < sizeof(VIDEO_MEMORY)) {
            Vrp->StatusBlock->Status = ERROR_INSUFFICIENT_BUFFER;
            return TRUE;
        }
        mi = (PVIDEO_MEMORY_INFORMATION)Vrp->OutputBuffer;
        /* Expose more than the 3MB primary so DirectDraw/D3D get an offscreen
         * heap for textures / render targets / back buffers. */
        length = 0x02000000;   /* 32 MB of the 128MB VRAM */
        mi->VideoRamBase = NULL;
        mi->VideoRamLength = length;
        mi->FrameBufferBase = NULL;
        mi->FrameBufferLength = length;

        st = VideoPortMapMemory(HwDeviceExtension, ext->VramPa, &length,
                                &inIoSpace, &mi->FrameBufferBase);
        if (st != NO_ERROR || mi->FrameBufferBase == NULL) {
            Vrp->StatusBlock->Status = st != NO_ERROR ? st : ERROR_NOT_ENOUGH_MEMORY;
            return TRUE;
        }
        mi->VideoRamBase = mi->FrameBufferBase;
        mi->VideoRamLength = length;
        mi->FrameBufferLength = length;

        Vrp->StatusBlock->Information = sizeof(*mi);
        Vrp->StatusBlock->Status = NO_ERROR;
        return TRUE;
    }

    case IOCTL_VIDEO_UNMAP_VIDEO_MEMORY: {
        PVIDEO_MEMORY vm;
        if (Vrp->InputBufferLength < sizeof(VIDEO_MEMORY)) {
            Vrp->StatusBlock->Status = ERROR_INSUFFICIENT_BUFFER;
            return TRUE;
        }
        vm = (PVIDEO_MEMORY)Vrp->InputBuffer;
        VideoPortUnmapMemory(HwDeviceExtension, vm->RequestedVirtualAddress, NULL);
        Vrp->StatusBlock->Status = NO_ERROR;
        return TRUE;
    }

    case IOCTL_VIDEO_RESET_DEVICE:
        Vrp->StatusBlock->Status = NO_ERROR;
        return TRUE;

    case IOCTL_VIDEO_QUERY_POINTER_CAPABILITIES: {
        PVIDEO_POINTER_CAPABILITIES pc = (PVIDEO_POINTER_CAPABILITIES)Vrp->OutputBuffer;
        if (Vrp->OutputBufferLength < sizeof(*pc)) {
            Vrp->StatusBlock->Status = ERROR_INSUFFICIENT_BUFFER;
            return TRUE;
        }
        VideoPortZeroMemory(pc, sizeof(*pc));
        pc->Flags = 0;
        pc->MaxWidth = 32;
        pc->MaxHeight = 32;
        Vrp->StatusBlock->Information = sizeof(*pc);
        Vrp->StatusBlock->Status = NO_ERROR;
        return TRUE;
    }

    default:
        Vrp->StatusBlock->Status = ERROR_INVALID_FUNCTION;
        return TRUE;
    }
}
