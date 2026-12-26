/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.surface: DirectDraw's surfaces in our DDRAW.DLL (ADR-482): what
 * CreateSurface makes and refuses, the surfaces' descriptions, video memory
 * as it fills, the primary at the normal level, Lock and Unlock, the
 * counts, and surfaces ending with their DirectDraw object.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);

#define GARBAGE ((void *) 0x5A5A5A5AUL)
#define SIDE 16
#define SCREEN_PITCH (640 * 4)
#define SCREEN_BYTES (SCREEN_PITCH * 480)
#define LOCALVIDMEM 0x10000000UL
#define UNKNOWN_CAPS 0x00800000UL

static const GUID iid_unknown = DDRAW_IID_IUNKNOWN;
static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;
static const GUID iid_surface = DDRAW_IID_IDIRECTDRAWSURFACE;
static const GUID iid_surface2 = DDRAW_IID_IDIRECTDRAWSURFACE2;
static const GUID iid_surface3 = DDRAW_IID_IDIRECTDRAWSURFACE3;
static const GUID iid_first = DDRAW_IID_IDIRECTDRAW;

static unsigned long before_call;
static int stack_balanced = 1;

static unsigned long stack_pointer(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(value));
    return value;
}

/* The stack is where it was after a call: every stdcall popped what it took. */
#define BALANCED(expression)                                                                       \
    (before_call = stack_pointer(), (expression),                                                  \
     stack_balanced = stack_balanced && before_call == stack_pointer())

static void zero(void *at, unsigned long count)
{
    unsigned char *byte = (unsigned char *) at;

    while (count-- > 0) {
        *byte++ = 0;
    }
}

/* A description of @p caps, with a size when @p width is not 0. */
static void describe(DDSURFACEDESC *desc, DWORD caps, DWORD width, DWORD height)
{
    zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    desc->dwFlags = DDSD_CAPS;
    desc->ddsCaps.dwCaps = caps;
    if (width != 0) {
        desc->dwFlags |= DDSD_WIDTH | DDSD_HEIGHT;
        desc->dwWidth = width;
        desc->dwHeight = height;
    }
}

static void name_format(DDSURFACEDESC *desc, DWORD flags, DWORD bits, DWORD red, DWORD green,
                        DWORD blue)
{
    desc->dwFlags |= DDSD_PIXELFORMAT;
    desc->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
    desc->ddpfPixelFormat.dwFlags = flags;
    desc->ddpfPixelFormat.dwRGBBitCount = bits;
    desc->ddpfPixelFormat.dwRBitMask = red;
    desc->ddpfPixelFormat.dwGBitMask = green;
    desc->ddpfPixelFormat.dwBBitMask = blue;
}

static HRESULT make(IDirectDraw *dd, DDSURFACEDESC *desc, IDirectDrawSurface **surface)
{
    HRESULT answer;

    *surface = (IDirectDrawSurface *) GARBAGE;
    BALANCED(answer = dd->lpVtbl->CreateSurface(dd, desc, surface, NULL));
    return answer;
}

/* The surface @p desc describes refused with @p expected, and the out-pointer NULL. */
static int refused(IDirectDraw *dd, DDSURFACEDESC *desc, HRESULT expected)
{
    IDirectDrawSurface *surface = NULL;

    return make(dd, desc, &surface) == expected && surface == NULL;
}

/* Releases a surface made, if one was, and forgets it. */
static void release(IDirectDrawSurface **surface)
{
    if (*surface != NULL && *surface != (IDirectDrawSurface *) GARBAGE) {
        BALANCED((*surface)->lpVtbl->Release(*surface));
    }
    *surface = NULL;
}

static int level_normal(IDirectDraw *dd)
{
    HRESULT answer;

    BALANCED(answer = dd->lpVtbl->SetCooperativeLevel(dd, NULL, DDSCL_NORMAL));
    return answer == DD_OK;
}

static DWORD video_free(IDirectDraw *dd)
{
    IDirectDraw2 *second = NULL;
    DDSCAPS caps;
    DWORD total = 0;
    DWORD left = 0;

    BALANCED(dd->lpVtbl->QueryInterface(dd, &iid_second, (void **) &second));
    if (second == NULL) {
        return 0;
    }
    caps.dwCaps = DDSCAPS_VIDEOMEMORY;
    BALANCED(second->lpVtbl->GetAvailableVidMem(second, &caps, &total, &left));
    BALANCED(second->lpVtbl->Release(second));
    return left;
}

/* GetCaps' video memory, all of it or what is left. */
static DWORD video_in_caps(IDirectDraw *dd, int left)
{
    DDCAPS caps;
    HRESULT answer;

    zero(&caps, sizeof(caps));
    caps.dwSize = 0x13C;
    BALANCED(answer = dd->lpVtbl->GetCaps(dd, &caps, NULL));
    if (answer != DD_OK) {
        return 0;
    }
    return left ? caps.dwVidMemFree : caps.dwVidMemTotal;
}

static DWORD video_total(IDirectDraw *dd)
{
    return video_in_caps(dd, 0);
}

/* Before any cooperative level, no surface, and the out-pointer as it was. */
static int level_first(void)
{
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    HRESULT answer;
    int fine;

    DirectDrawCreate(NULL, &dd, NULL);
    if (dd == NULL) {
        return 0;
    }
    describe(&desc, DDSCAPS_PRIMARYSURFACE, 0, 0);
    surface = (IDirectDrawSurface *) GARBAGE;
    BALANCED(answer = dd->lpVtbl->CreateSurface(dd, &desc, &surface, NULL));
    fine = answer == DDERR_NOCOOPERATIVELEVELSET && surface == (IDirectDrawSurface *) GARBAGE;
    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, SIDE, SIDE);
    BALANCED(answer = dd->lpVtbl->CreateSurface(dd, &desc, &surface, NULL));
    fine = fine && answer == DDERR_NOCOOPERATIVELEVELSET &&
           surface == (IDirectDrawSurface *) GARBAGE;
    BALANCED(dd->lpVtbl->Release(dd));
    return fine;
}

static int refusals(IDirectDraw *dd)
{
    const DWORD system = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    IDirectDrawSurface *surface = (IDirectDrawSurface *) GARBAGE;
    DDSURFACEDESC desc;
    HRESULT nowhere;
    HRESULT no_description;
    HRESULT outer;
    int fine = 1;

    /* A description of the wrong size leaves the out-pointer alone. */
    describe(&desc, system, SIDE, SIDE);
    desc.dwSize = 0;
    fine = fine && make(dd, &desc, &surface) == DDERR_INVALIDPARAMS &&
           surface == (IDirectDrawSurface *) GARBAGE;
    desc.dwSize = 0x7C;
    fine = fine && make(dd, &desc, &surface) == DDERR_INVALIDPARAMS &&
           surface == (IDirectDrawSurface *) GARBAGE;
    describe(&desc, system, SIDE, SIDE);
    BALANCED(nowhere = dd->lpVtbl->CreateSurface(dd, &desc, NULL, NULL));
    BALANCED(no_description = dd->lpVtbl->CreateSurface(dd, NULL, &surface, NULL));
    fine = fine && nowhere == DDERR_INVALIDPARAMS && no_description == DDERR_INVALIDPARAMS &&
           surface == (IDirectDrawSurface *) GARBAGE;
    BALANCED(outer = dd->lpVtbl->CreateSurface(dd, &desc, &surface, (IUnknown *) GARBAGE));
    fine = fine && outer == CLASS_E_NOAGGREGATION && surface == NULL;

    describe(&desc, system, SIDE, SIDE);
    desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT;
    fine = fine && refused(dd, &desc, DDERR_INVALIDPARAMS);
    describe(&desc, system, 0, 0);
    desc.dwFlags |= DDSD_WIDTH | DDSD_HEIGHT;
    desc.dwHeight = SIDE;
    fine = fine && refused(dd, &desc, DDERR_INVALIDPARAMS);
    describe(&desc, system | DDSCAPS_VIDEOMEMORY, SIDE, SIDE);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);
    describe(&desc, system | DDSCAPS_FRONTBUFFER, SIDE, SIDE);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);
    describe(&desc, system | DDSCAPS_BACKBUFFER, SIDE, SIDE);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);
    describe(&desc, system | UNKNOWN_CAPS, SIDE, SIDE);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);
    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY | LOCALVIDMEM, SIDE, SIDE);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);
    describe(&desc, system | DDSCAPS_FLIP, SIDE, SIDE);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);

    describe(&desc, system, SIDE, SIDE);
    name_format(&desc, DDPF_FOURCC, 0, 0, 0, 0);
    desc.ddpfPixelFormat.dwFourCC = 0x32595559UL;
    fine = fine && refused(dd, &desc, DDERR_INVALIDPIXELFORMAT);
    describe(&desc, system, SIDE, SIDE);
    name_format(&desc, DDPF_PALETTEINDEXED4 | DDPF_RGB, 4, 0, 0, 0);
    fine = fine && refused(dd, &desc, DDERR_INVALIDPIXELFORMAT);
    describe(&desc, system, SIDE, SIDE);
    name_format(&desc, DDPF_RGB, 16, 0xF000, 0x0F00, 0x00F0);
    fine = fine && refused(dd, &desc, DDERR_INVALIDPIXELFORMAT);

    describe(&desc, system, 0x10000, 0x10000);
    fine = fine && refused(dd, &desc, DDERR_OUTOFMEMORY);
    describe(&desc, system, 8193, 1);
    fine = fine && refused(dd, &desc, DDERR_OUTOFMEMORY);
    return fine;
}

/* A description as GetSurfaceDesc and Lock hand it out. */
static int described_as(const DDSURFACEDESC *desc, DWORD flags, DWORD width, DWORD height,
                        LONG pitch, DWORD caps)
{
    return desc->dwSize == sizeof(*desc) && desc->dwFlags == flags && desc->dwWidth == width &&
           desc->dwHeight == height && desc->lPitch == pitch && desc->ddsCaps.dwCaps == caps &&
           desc->dwBackBufferCount == 0 && desc->ddpfPixelFormat.dwSize == sizeof(DDPIXELFORMAT);
}

static int format_is(const DDPIXELFORMAT *format, DWORD flags, DWORD bits, DWORD red,
                     DWORD green, DWORD blue)
{
    return format->dwSize == sizeof(*format) && format->dwFlags == flags &&
           format->dwFourCC == 0 && format->dwRGBBitCount == bits && format->dwRBitMask == red &&
           format->dwGBitMask == green && format->dwBBitMask == blue &&
           format->dwRGBAlphaBitMask == 0;
}

/* A surface's description, caps and pixel format, read three ways. */
static int surface_is(IDirectDrawSurface *surface, DWORD width, DWORD height, LONG pitch,
                      DWORD caps, DWORD flags, DWORD bits, DWORD red, DWORD green, DWORD blue)
{
    DDSURFACEDESC desc;
    DDSCAPS read_caps;
    DDPIXELFORMAT format;
    HRESULT described;
    HRESULT capped;
    HRESULT formatted;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.lpSurface = GARBAGE;
    zero(&format, sizeof(format));
    read_caps.dwCaps = 0;
    BALANCED(described = surface->lpVtbl->GetSurfaceDesc(surface, &desc));
    BALANCED(capped = surface->lpVtbl->GetCaps(surface, &read_caps));
    BALANCED(formatted = surface->lpVtbl->GetPixelFormat(surface, &format));
    return described == DD_OK && capped == DD_OK && formatted == DD_OK &&
           described_as(&desc, DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT,
                        width, height, pitch, caps) &&
           desc.lpSurface == NULL &&
           format_is(&desc.ddpfPixelFormat, flags, bits, red, green, blue) &&
           read_caps.dwCaps == caps && format_is(&format, flags, bits, red, green, blue);
}

/* System memory surfaces in the screen's format and in each format named. */
static int system_surfaces(IDirectDraw *dd)
{
    const DWORD system = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    int fine = 1;

    describe(&desc, system, SIDE, SIDE);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, SIDE, SIDE, SIDE * 4, system, DDPF_RGB, 32, 0xFF0000, 0xFF00,
                      0xFF);
    release(&surface);
    describe(&desc, system, 1, 53);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, 1, 53, 4, system, DDPF_RGB, 32, 0xFF0000, 0xFF00, 0xFF);
    release(&surface);

    /* The caps are read whether or not DDSD_CAPS says so. */
    describe(&desc, system, SIDE, SIDE);
    desc.dwFlags &= ~DDSD_CAPS;
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, SIDE, SIDE, SIDE * 4, system, DDPF_RGB, 32, 0xFF0000, 0xFF00,
                      0xFF);
    release(&surface);

    describe(&desc, system, 640, 28);
    name_format(&desc, DDPF_PALETTEINDEXED8 | DDPF_RGB, 8, 0, 0, 0);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, 640, 28, 640, system, DDPF_PALETTEINDEXED8 | DDPF_RGB, 8, 0, 0, 0);
    release(&surface);
    describe(&desc, system, 13, 2);
    name_format(&desc, DDPF_PALETTEINDEXED8 | DDPF_RGB, 8, 0, 0, 0);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, 13, 2, 16, system, DDPF_PALETTEINDEXED8 | DDPF_RGB, 8, 0, 0, 0);
    release(&surface);
    describe(&desc, system, SIDE, SIDE);
    name_format(&desc, DDPF_RGB, 16, 0x7C00, 0x03E0, 0x001F);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, SIDE, SIDE, SIDE * 2, system, DDPF_RGB, 16, 0x7C00, 0x03E0,
                      0x001F);
    release(&surface);
    describe(&desc, system, 3, SIDE);
    name_format(&desc, DDPF_RGB, 16, 0xF800, 0x07E0, 0x001F);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, 3, SIDE, 8, system, DDPF_RGB, 16, 0xF800, 0x07E0, 0x001F);
    release(&surface);
    describe(&desc, system, 3, 1);
    name_format(&desc, DDPF_RGB, 24, 0xFF0000, 0xFF00, 0xFF);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, 3, 1, 12, system, DDPF_RGB, 24, 0xFF0000, 0xFF00, 0xFF);
    release(&surface);
    describe(&desc, system | DDSCAPS_3DDEVICE, SIDE, SIDE);
    name_format(&desc, DDPF_RGB, 32, 0xFF0000, 0xFF00, 0xFF);
    fine = fine && make(dd, &desc, &surface) == DD_OK &&
           surface_is(surface, SIDE, SIDE, SIDE * 4, system | DDSCAPS_3DDEVICE, DDPF_RGB, 32,
                      0xFF0000, 0xFF00, 0xFF);
    release(&surface);
    return fine;
}

/*
 * Video memory is counted to the byte, runs out where a card's would, and
 * a surface asking for no memory goes where it fits.
 */
static int video_surfaces(IDirectDraw *dd)
{
    const DWORD screen_kind = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY;
    IDirectDrawSurface *made[4] = {NULL, NULL, NULL, NULL};
    IDirectDrawSurface *probe = NULL;
    IDirectDrawSurface *spilled = NULL;
    IDirectDrawSurface *small = NULL;
    DDSURFACEDESC desc;
    DWORD total = video_total(dd);
    DWORD start = video_free(dd);
    DWORD fitting = total / SCREEN_BYTES;
    DWORD count = 0;
    HRESULT last = DD_OK;
    int fine;

    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY | DDSCAPS_3DDEVICE, SIDE, SIDE);
    fine = total != 0 && start == total && fitting >= 1 && fitting < 4 &&
           make(dd, &desc, &probe) == DD_OK &&
           surface_is(probe, SIDE, SIDE, SIDE * 4,
                      DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY | DDSCAPS_3DDEVICE, DDPF_RGB, 32,
                      0xFF0000, 0xFF00, 0xFF) &&
           video_free(dd) == total - SIDE * SIDE * 4;
    release(&probe);
    fine = fine && video_free(dd) == total;

    while (count < 4 && last == DD_OK) {
        describe(&desc, screen_kind, 640, 480);
        last = make(dd, &desc, &made[count]);
        if (last == DD_OK) {
            count++;
        }
    }
    fine = fine && count == fitting && last == DDERR_OUTOFVIDEOMEMORY &&
           made[count] == NULL && video_free(dd) == total - count * SCREEN_BYTES &&
           video_in_caps(dd, 1) == total - count * SCREEN_BYTES;

    describe(&desc, DDSCAPS_OFFSCREENPLAIN, 640, 480);
    fine = fine && make(dd, &desc, &spilled) == DD_OK &&
           surface_is(spilled, 640, 480, SCREEN_PITCH,
                      DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, DDPF_RGB, 32, 0xFF0000,
                      0xFF00, 0xFF);
    describe(&desc, DDSCAPS_OFFSCREENPLAIN, SIDE, SIDE);
    fine = fine && make(dd, &desc, &small) == DD_OK &&
           surface_is(small, SIDE, SIDE, SIDE * 4, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY,
                      DDPF_RGB, 32, 0xFF0000, 0xFF00, 0xFF) &&
           video_free(dd) == total - count * SCREEN_BYTES - SIDE * SIDE * 4;
    release(&small);
    release(&spilled);
    while (count > 0) {
        release(&made[--count]);
    }
    return fine && video_free(dd) == total;
}

/* The primary at the normal level: the screen's description, one an object. */
static int primary_surface(IDirectDraw *dd)
{
    const DWORD shown = DDSCAPS_PRIMARYSURFACE | DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY;
    const DWORD chain = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    IDirectDrawSurface *primary = NULL;
    IDirectDrawSurface *again = NULL;
    DDSURFACEDESC desc;
    DWORD start = video_free(dd);
    int fine;

    describe(&desc, DDSCAPS_PRIMARYSURFACE, 0, 0);
    fine = make(dd, &desc, &primary) == DD_OK &&
           surface_is(primary, 640, 480, SCREEN_PITCH, shown, DDPF_RGB, 32, 0xFF0000, 0xFF00,
                      0xFF) &&
           video_free(dd) == start;
    describe(&desc, DDSCAPS_PRIMARYSURFACE, 0, 0);
    fine = fine && refused(dd, &desc, DDERR_PRIMARYSURFACEALREADYEXISTS);
    release(&primary);
    describe(&desc, DDSCAPS_PRIMARYSURFACE | DDSCAPS_3DDEVICE, 0, 0);
    fine = fine && make(dd, &desc, &again) == DD_OK &&
           surface_is(again, 640, 480, SCREEN_PITCH, shown | DDSCAPS_3DDEVICE, DDPF_RGB, 32,
                      0xFF0000, 0xFF00, 0xFF);
    release(&again);

    describe(&desc, DDSCAPS_PRIMARYSURFACE, 640, 480);
    fine = fine && refused(dd, &desc, DDERR_INVALIDPARAMS);
    describe(&desc, DDSCAPS_PRIMARYSURFACE | DDSCAPS_SYSTEMMEMORY, 0, 0);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);
    describe(&desc, chain, 0, 0);
    desc.dwFlags |= DDSD_BACKBUFFERCOUNT;
    desc.dwBackBufferCount = 1;
    fine = fine && refused(dd, &desc, DDERR_NOEXCLUSIVEMODE);
    describe(&desc, DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP, 0, 0);
    fine = fine && refused(dd, &desc, DDERR_INVALIDCAPS);
    describe(&desc, DDSCAPS_PRIMARYSURFACE | DDSCAPS_COMPLEX, 0, 0);
    return fine && refused(dd, &desc, DDERR_INVALIDCAPS);
}

static HRESULT lock_whole(IDirectDrawSurface *surface, DDSURFACEDESC *desc, DWORD flags)
{
    HRESULT answer;

    zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    BALANCED(answer = surface->lpVtbl->Lock(surface, NULL, desc, flags, NULL));
    return answer;
}

static HRESULT lock_part(IDirectDrawSurface *surface, LONG left, LONG top, LONG right,
                         LONG bottom, DDSURFACEDESC *desc)
{
    RECT part;
    HRESULT answer;

    part.left = left;
    part.top = top;
    part.right = right;
    part.bottom = bottom;
    zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    BALANCED(answer = surface->lpVtbl->Lock(surface, &part, desc, 0, NULL));
    return answer;
}

static HRESULT unlock(IDirectDrawSurface *surface, void *at)
{
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->Unlock(surface, at));
    return answer;
}

/* Each pixel names its place, (y << 8) | x, and a new surface's pixels are zero. */
static int painted(DDSURFACEDESC *desc)
{
    DWORD *row = (DWORD *) desc->lpSurface;
    int was_zero = 1;
    int y;
    int x;

    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            was_zero = was_zero && row[x] == 0;
            row[x] = ((DWORD) y << 8) | (DWORD) x;
        }
        row = (DWORD *) ((BYTE *) row + desc->lPitch);
    }
    return was_zero;
}

static int locks(IDirectDraw *dd)
{
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    DDSURFACEDESC other;
    BYTE *base;
    HRESULT nothing;
    HRESULT unsized;
    HRESULT nobody;
    int fine;

    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, SIDE, SIDE);
    if (make(dd, &desc, &surface) != DD_OK) {
        return 0;
    }
    fine = lock_whole(surface, &desc, DDLOCK_WAIT) == DD_OK &&
           described_as(&desc,
                        DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT |
                            DDSD_LPSURFACE,
                        SIDE, SIDE, SIDE * 4, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY) &&
           desc.lpSurface != NULL && painted(&desc);
    base = (BYTE *) desc.lpSurface;
    fine = fine && lock_whole(surface, &other, 0) == DDERR_SURFACEBUSY &&
           lock_part(surface, 3, 2, 5, 4, &other) == DDERR_SURFACEBUSY;
    fine = fine && unlock(surface, GARBAGE) == DDERR_NOTLOCKED &&
           unlock(surface, base + 4) == DDERR_NOTLOCKED &&
           lock_whole(surface, &other, 0) == DDERR_SURFACEBUSY && unlock(surface, base) == DD_OK &&
           unlock(surface, NULL) == DDERR_NOTLOCKED;

    fine = fine && lock_part(surface, 3, 2, 5, 4, &desc) == DD_OK &&
           desc.lpSurface == base + 2 * SIDE * 4 + 3 * 4 &&
           *(DWORD *) desc.lpSurface == 0x0203 && unlock(surface, NULL) == DD_OK;
    fine = fine && lock_whole(surface, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK) == DD_OK &&
           desc.lpSurface == base && unlock(surface, base) == DD_OK;
    fine = fine && lock_whole(surface, &desc, DDLOCK_READONLY) == DD_OK &&
           unlock(surface, NULL) == DD_OK &&
           lock_whole(surface, &desc, DDLOCK_WRITEONLY) == DD_OK &&
           unlock(surface, NULL) == DD_OK;

    fine = fine && lock_whole(surface, &desc, DDLOCK_EVENT) == DDERR_INVALIDPARAMS &&
           lock_whole(surface, &desc, 0x4) == DDERR_INVALIDPARAMS &&
           lock_part(surface, 0, 0, SIDE + 1, SIDE, &desc) == DDERR_INVALIDPARAMS &&
           lock_part(surface, 5, 2, 3, 4, &desc) == DDERR_INVALIDPARAMS &&
           lock_part(surface, 3, 2, 3, 4, &desc) == DDERR_INVALIDPARAMS &&
           lock_part(surface, -1, 0, 4, 4, &desc) == DDERR_INVALIDPARAMS;
    zero(&desc, sizeof(desc));
    BALANCED(unsized = surface->lpVtbl->Lock(surface, NULL, &desc, 0, NULL));
    BALANCED(nothing = surface->lpVtbl->Lock(surface, NULL, NULL, 0, NULL));
    BALANCED(nobody = surface->lpVtbl->Lock(NULL, NULL, &other, 0, NULL));
    fine = fine && unsized == DDERR_INVALIDPARAMS && nothing == DDERR_INVALIDPARAMS &&
           nobody == DDERR_INVALIDOBJECT && unlock(surface, NULL) == DDERR_NOTLOCKED;

    /* What was written stays for the next lock. */
    fine = fine && lock_whole(surface, &desc, 0) == DD_OK &&
           ((DWORD *) desc.lpSurface)[SIDE * (SIDE - 1) + SIDE - 1] == 0x0F0F &&
           unlock(surface, NULL) == DD_OK;
    release(&surface);

    /* A new surface never shows what an old one held. */
    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, SIDE, SIDE);
    fine = fine && make(dd, &desc, &surface) == DD_OK && lock_whole(surface, &desc, 0) == DD_OK &&
           painted(&desc) && unlock(surface, NULL) == DD_OK;
    release(&surface);
    return fine;
}

static HRESULT query(IDirectDrawSurface *surface, const GUID *iid, void **out)
{
    HRESULT answer;

    *out = GARBAGE;
    BALANCED(answer = surface->lpVtbl->QueryInterface(surface, iid, out));
    return answer;
}

/*
 * The later interfaces: each counted by itself, all of them the same surface,
 * which stays until the last is let go; and what they have beyond the first
 * one's methods.
 */
static int later_interfaces(IDirectDraw *dd)
{
    IDirectDrawSurface *surface = NULL;
    IDirectDrawSurface2 *second;
    IDirectDrawSurface3 *third;
    IDirectDraw *owner = NULL;
    DDSURFACEDESC desc;
    void *out;
    void *memory;
    ULONG counts[6];
    HRESULT answers[9];
    int fine;

    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, SIDE, SIDE);
    if (make(dd, &desc, &surface) != DD_OK) {
        return 0;
    }
    if (query(surface, &iid_surface2, &out) != DD_OK || out == surface) {
        return 0;
    }
    second = (IDirectDrawSurface2 *) out;
    if (query((IDirectDrawSurface *) second, &iid_surface3, &out) != DD_OK || out == second) {
        return 0;
    }
    third = (IDirectDrawSurface3 *) out;
    fine = query((IDirectDrawSurface *) third, &iid_surface, &out) == DD_OK && out == surface;
    BALANCED(counts[0] = surface->lpVtbl->Release(surface));
    BALANCED(counts[1] = second->lpVtbl->first.AddRef((IDirectDrawSurface *) second));
    BALANCED(counts[2] = second->lpVtbl->first.Release((IDirectDrawSurface *) second));
    fine = fine && counts[0] == 1 && counts[1] == 2 && counts[2] == 1;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers[0] = second->lpVtbl->first.Lock((IDirectDrawSurface *) second, NULL, &desc, 0,
                                                     NULL));
    memory = desc.lpSurface;
    BALANCED(answers[1] = third->lpVtbl->second.first.Unlock((IDirectDrawSurface *) third, memory));
    BALANCED(answers[2] = second->lpVtbl->GetDDInterface(second, (void **) &owner));
    fine = fine && answers[0] == DD_OK && memory != NULL && answers[1] == DD_OK &&
           answers[2] == DD_OK && owner == dd;
    if (owner != NULL) {
        owner->lpVtbl->Release(owner);
    }
    BALANCED(answers[3] = second->lpVtbl->PageUnlock(second, 0));
    BALANCED(answers[4] = second->lpVtbl->PageLock(second, 1));
    BALANCED(answers[5] = second->lpVtbl->PageLock(second, 0));
    BALANCED(answers[6] = third->lpVtbl->second.PageUnlock((IDirectDrawSurface2 *) third, 0));
    BALANCED(answers[7] = second->lpVtbl->GetDDInterface(second, NULL));
    fine = fine && answers[3] == DDERR_NOTPAGELOCKED && answers[4] == DDERR_INVALIDPARAMS &&
           answers[5] == DD_OK && answers[6] == DD_OK && answers[7] == DDERR_INVALIDPARAMS;

    /* The first one let go, the surface is still there for the others. */
    BALANCED(counts[3] = surface->lpVtbl->Release(surface));
    BALANCED(answers[8] = third->lpVtbl->second.first.IsLost((IDirectDrawSurface *) third));
    BALANCED(counts[4] = second->lpVtbl->first.Release((IDirectDrawSurface *) second));
    BALANCED(counts[5] = third->lpVtbl->second.first.Release((IDirectDrawSurface *) third));
    return fine && counts[3] == 0 && answers[8] == DD_OK && counts[4] == 0 && counts[5] == 0;
}

static int counts(IDirectDraw *dd)
{
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    DDSCAPS caps;
    void *out;
    ULONG first;
    ULONG second;
    ULONG third;
    HRESULT nowhere;
    HRESULT answers[12];
    int fine;

    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, SIDE, SIDE);
    if (make(dd, &desc, &surface) != DD_OK) {
        return 0;
    }
    BALANCED(first = surface->lpVtbl->AddRef(surface));
    BALANCED(second = surface->lpVtbl->Release(surface));
    fine = first == 2 && second == 1;
    fine = fine && query(surface, &iid_unknown, &out) == DD_OK && out == surface &&
           query(surface, &iid_surface, &out) == DD_OK && out == surface;
    BALANCED(first = surface->lpVtbl->Release(surface));
    BALANCED(second = surface->lpVtbl->Release(surface));
    BALANCED(third = surface->lpVtbl->AddRef(surface));
    fine = fine && first == 2 && second == 1 && third == 2;
    BALANCED(surface->lpVtbl->Release(surface));
    fine = fine && query(surface, &iid_first, &out) == E_NOINTERFACE && out == NULL;
    BALANCED(nowhere = surface->lpVtbl->QueryInterface(surface, &iid_surface, NULL));
    fine = fine && nowhere == DDERR_INVALIDPARAMS;

    BALANCED(answers[0] = surface->lpVtbl->IsLost(surface));
    BALANCED(answers[1] = surface->lpVtbl->Restore(surface));
    BALANCED(answers[2] = surface->lpVtbl->GetBltStatus(surface, DDGBS_CANBLT));
    BALANCED(answers[3] = surface->lpVtbl->GetBltStatus(surface, DDGBS_ISBLTDONE));
    BALANCED(answers[4] = surface->lpVtbl->GetBltStatus(surface, 3));
    BALANCED(answers[5] = surface->lpVtbl->GetFlipStatus(surface, DDGFS_CANFLIP));
    BALANCED(answers[6] = surface->lpVtbl->GetFlipStatus(surface, 3));
    BALANCED(answers[7] = surface->lpVtbl->Initialize(surface, dd, &desc));
    zero(&desc, sizeof(desc));
    BALANCED(answers[8] = surface->lpVtbl->GetSurfaceDesc(surface, &desc));
    BALANCED(answers[9] = surface->lpVtbl->GetSurfaceDesc(surface, NULL));
    BALANCED(answers[10] = surface->lpVtbl->GetCaps(surface, NULL));
    BALANCED(answers[11] = surface->lpVtbl->GetPixelFormat(surface, NULL));
    fine = fine && answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DD_OK &&
           answers[3] == DD_OK && answers[4] == DDERR_INVALIDPARAMS &&
           answers[5] == DDERR_NOTFLIPPABLE && answers[6] == DDERR_INVALIDPARAMS &&
           answers[7] == DDERR_ALREADYINITIALIZED && answers[8] == DDERR_INVALIDPARAMS &&
           answers[9] == DDERR_INVALIDPARAMS && answers[10] == DDERR_INVALIDPARAMS &&
           answers[11] == DDERR_INVALIDPARAMS;
    BALANCED(answers[0] = surface->lpVtbl->GetCaps(NULL, &caps));
    BALANCED(third = surface->lpVtbl->Release(surface));
    return fine && answers[0] == DDERR_INVALIDOBJECT && third == 0;
}

/* An object's surfaces end with it, held or not: their video memory comes back. */
static int ends(IDirectDraw *dd)
{
    IDirectDraw *other = NULL;
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    DWORD total = video_total(dd);
    ULONG left;
    int fine;

    DirectDrawCreate(NULL, &other, NULL);
    if (other == NULL || !level_normal(other)) {
        return 0;
    }
    describe(&desc, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY, SIDE, SIDE);
    fine = make(other, &desc, &surface) == DD_OK && video_free(dd) == total - SIDE * SIDE * 4;
    BALANCED(left = other->lpVtbl->Release(other));
    return fine && left == 0 && video_free(dd) == total;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;

    if (level_first()) {
        checks |= APP_DDRAW_SURFACE_LEVEL;
    }
    DirectDrawCreate(NULL, &dd, NULL);
    if (dd != NULL && level_normal(dd)) {
        if (refusals(dd)) {
            checks |= APP_DDRAW_SURFACE_REFUSED;
        }
        if (system_surfaces(dd)) {
            checks |= APP_DDRAW_SURFACE_SYSTEM;
        }
        if (video_surfaces(dd)) {
            checks |= APP_DDRAW_SURFACE_VIDEO;
        }
        if (primary_surface(dd)) {
            checks |= APP_DDRAW_SURFACE_PRIMARY;
        }
        if (locks(dd)) {
            checks |= APP_DDRAW_SURFACE_LOCK;
        }
        if (later_interfaces(dd)) {
            checks |= APP_DDRAW_SURFACE_LATER;
        }
        if (counts(dd)) {
            checks |= APP_DDRAW_SURFACE_COUNTS;
        }
        if (ends(dd)) {
            checks |= APP_DDRAW_SURFACE_ENDS;
        }
    }
    if (dd != NULL) {
        BALANCED(dd->lpVtbl->Release(dd));
    }
    if (stack_balanced) {
        checks |= APP_DDRAW_SURFACE_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
