/* ddprobe.cpp - minimal DirectDraw capability probe for Longhorn 4074.
 * CRT-free Win32; writes results to C:\ddprobe.txt. */
#include <windows.h>
#include <ddraw.h>

static HANDLE g_h = INVALID_HANDLE_VALUE;

static void zzero(void *p, DWORD n)
{
    volatile unsigned char *b = (volatile unsigned char *)p;
    while (n--)
        *b++ = 0;
}

static void out(const char *s)
{
    DWORD w;
    if (g_h != INVALID_HANDLE_VALUE)
        WriteFile(g_h, s, lstrlenA(s), &w, NULL);
}
static void outhex(const char *tag, DWORD v)
{
    char b[64];
    wsprintfA(b, "%s%08X\r\n", tag, v);
    out(b);
}
static void outdec(const char *tag, DWORD v)
{
    char b[64];
    wsprintfA(b, "%s%u\r\n", tag, v);
    out(b);
}

extern "C" void __cdecl myentry(void)
{
    HRESULT hr;
    IDirectDraw *pDD = NULL;
    DDCAPS hal, hel;

    g_h = CreateFileA("C:\\ddprobe.txt", GENERIC_WRITE, 0, NULL,
                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_h == INVALID_HANDLE_VALUE)
        ExitProcess(2);

    out("=== ddprobe start ===\r\n");

    hr = DirectDrawCreate(NULL, &pDD, NULL);
    outhex("DirectDrawCreate hr = ", (DWORD)hr);

    if (pDD != NULL) {
        hr = pDD->SetCooperativeLevel(NULL, DDSCL_NORMAL);
        outhex("SetCooperativeLevel hr = ", (DWORD)hr);

        zzero(&hal, sizeof(hal));
        zzero(&hel, sizeof(hel));
        hal.dwSize = sizeof(hal);
        hel.dwSize = sizeof(hel);
        hr = pDD->GetCaps(&hal, &hel);
        outhex("GetCaps hr = ", (DWORD)hr);
        outhex("HAL.dwCaps   = ", hal.dwCaps);
        outhex("HAL.dwCaps2  = ", hal.dwCaps2);
        outhex("HAL.ddsCaps  = ", hal.ddsCaps.dwCaps);
        outdec("HAL.dwVidMemTotal = ", hal.dwVidMemTotal);
        outhex("HEL.dwCaps   = ", hel.dwCaps);

        {
            DDSURFACEDESC d;
            IDirectDrawSurface *ps = NULL;

            zzero(&d, sizeof(d));
            d.dwSize = sizeof(d);
            d.dwFlags = DDSD_CAPS;
            d.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
            hr = pDD->CreateSurface(&d, &ps, NULL);
            outhex("CreateSurface(primary) hr = ", (DWORD)hr);
            if (ps != NULL) {
                DDSURFACEDESC l;
                zzero(&l, sizeof(l));
                l.dwSize = sizeof(l);
                hr = ps->Lock(NULL, &l, DDLOCK_WAIT, NULL);
                outhex("Lock hr = ", (DWORD)hr);
                outhex("Lock lPitch = ", (DWORD)l.lPitch);
                if (SUCCEEDED(hr))
                    ps->Unlock(NULL);
                ps->Release();
            }

            zzero(&d, sizeof(d));
            d.dwSize = sizeof(d);
            d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
            d.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY;
            d.dwWidth = 256;
            d.dwHeight = 256;
            ps = NULL;
            hr = pDD->CreateSurface(&d, &ps, NULL);
            outhex("CreateSurface(offscreen vidmem) hr = ", (DWORD)hr);
            if (ps != NULL)
                ps->Release();
        }

        pDD->Release();
    }

    out("=== ddprobe end ===\r\n");
    CloseHandle(g_h);
    ExitProcess(0);
}
