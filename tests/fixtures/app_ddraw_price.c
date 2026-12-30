/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What DirectDraw's Blt takes for a picture, in instructions of the PC's: two
 * surfaces of 16 bits, one copied to the other. On its guest's own time
 * (GUEST_TIME) each instruction takes a nanosecond, so the performance counter
 * counts them. Where an engine runs the program's code, its DDRAW.DLL has the
 * pixels moved as native code (ADR-964), and this shows that it does.
 *
 * The command line gives the most that a hundred pixels may be. The exit code is
 * 1 when they are no more, and the copy is one.
 */

#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) BOOL WINAPI QueryPerformanceFrequency(DWORD lpFrequency[2]);

#define SIDE 256UL
#define TIMES 8UL
#define PIXELS (SIDE * SIDE * TIMES)
#define PER_HUNDRED (PIXELS / 100UL)

static void zero(void *at, unsigned long count)
{
    unsigned char *byte = (unsigned char *) at;

    while (count-- > 0) {
        *byte++ = 0;
    }
}

static void say(const char *name, unsigned long value)
{
    char line[64];
    char digits[12];
    unsigned long length = 0;
    DWORD written;
    int count = 0;

    while (*name != '\0') {
        line[length++] = *name++;
    }
    do {
        digits[count++] = (char) ('0' + value % 10UL);
        value /= 10UL;
    } while (value != 0UL);
    while (count > 0) {
        line[length++] = digits[--count];
    }
    line[length++] = '\r';
    line[length++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, length, &written, NULL);
}

/* The number behind the program's own name. */
static unsigned long limit_given(void)
{
    const char *at = GetCommandLineA();
    unsigned long value = 0;

    while (*at != '\0' && *at != ' ') {
        at++;
    }
    while (*at == ' ') {
        at++;
    }
    for (; *at >= '0' && *at <= '9'; at++) {
        value = value * 10UL + (unsigned long) (*at - '0');
    }

    return value;
}

static IDirectDrawSurface *make(IDirectDraw *dd)
{
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    desc.dwWidth = SIDE;
    desc.dwHeight = SIDE;
    desc.ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
    desc.ddpfPixelFormat.dwFlags = DDPF_RGB;
    desc.ddpfPixelFormat.dwRGBBitCount = 16;
    desc.ddpfPixelFormat.dwRBitMask = 0xF800;
    desc.ddpfPixelFormat.dwGBitMask = 0x07E0;
    desc.ddpfPixelFormat.dwBBitMask = 0x001F;

    return dd->lpVtbl->CreateSurface(dd, &desc, &surface, NULL) == DD_OK ? surface : NULL;
}

/* The pixels' sum, or with @p fill each its place. */
static unsigned long go_over(IDirectDrawSurface *surface, int fill)
{
    unsigned long sum = 0;
    DDSURFACEDESC desc;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (surface->lpVtbl->Lock(surface, NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK) {
        return 0;
    }
    for (unsigned long y = 0; y < SIDE; y += 5UL) {
        WORD *row = (WORD *) ((BYTE *) desc.lpSurface + y * (unsigned long) desc.lPitch);

        for (unsigned long x = 0; x < SIDE; x += 3UL) {
            if (fill) {
                row[x] = (WORD) (y * 257UL + x);
            }
            sum = sum * 3UL + row[x];
        }
    }
    surface->lpVtbl->Unlock(surface, NULL);

    return sum;
}

void mainCRTStartup(void)
{
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *from;
    IDirectDrawSurface *to;
    unsigned long frequency[2];
    unsigned long began[2];
    unsigned long ended[2];
    unsigned long most = limit_given();
    unsigned long price;
    unsigned long sum;

    if (DirectDrawCreate(NULL, &dd, NULL) != DD_OK ||
        dd->lpVtbl->SetCooperativeLevel(dd, NULL, DDSCL_NORMAL) != DD_OK) {
        ExitProcess(2);
    }
    from = make(dd);
    to = make(dd);
    if (from == NULL || to == NULL) {
        ExitProcess(3);
    }
    sum = go_over(from, 1);
    QueryPerformanceFrequency(frequency);
    QueryPerformanceCounter(began);
    for (unsigned long time = 0; time < TIMES; time++) {
        if (to->lpVtbl->Blt(to, NULL, from, NULL, DDBLT_WAIT, NULL) != DD_OK) {
            ExitProcess(4);
        }
    }
    QueryPerformanceCounter(ended);
    price = (ended[0] - began[0]) * (1000000000UL / frequency[0]) / PER_HUNDRED;
    say("PRICE: pixels=", price);
    ExitProcess(price <= most && go_over(to, 0) == sum && sum != 0 ? 1U : 5U);
}
