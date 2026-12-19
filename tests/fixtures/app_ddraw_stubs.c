/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.stubs: what our DDRAW.DLL does not build (ADR-251, ADR-480): every
 * stub method of IDirectDraw, IDirectDraw2 and IDirectDrawSurface, the two
 * stub exports, and the unbuilt corners of the methods that are built
 * (CreateSurface's kinds, the primary's Lock and Blt, Blt's effects). Each
 * answers its failure, writes nothing, calls nothing back and pops its
 * arguments; the test asserts each one's `DLL_STUB:` line.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) HRESULT WINAPI DirectDrawCreateClipper(DWORD dwFlags, void **lplpDDClipper,
                                                             IUnknown *pUnkOuter);
__declspec(dllimport) HRESULT WINAPI DllGetClassObject(const GUID *rclsid, const GUID *riid,
                                                       void **ppv);

#define SENTINEL 0x5A5A5A5AUL
#define WORDS 32

/* Flags of methods DDRAW.DLL does not build, which ddraw.h leaves out. */
#define DDPCAPS_8BIT 0x00000004UL
#define DDENUMSURFACES_ALL 0x00000001UL
#define DDBLTFAST_WAIT 0x00000010UL
#define DDENUMOVERLAYZ_BACKTOFRONT 0x00000000UL
#define DDOVER_SHOW 0x00004000UL
#define DDOVERZ_SENDTOFRONT 0x00000000UL

static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;

/* Everything a stub could write to: out-pointers, structures, a callback's mark. */
static DWORD out[WORDS];
static int called_back;
static unsigned long before_call;
static int stack_balanced = 1;
static int failed = 1;
static int written_nothing = 1;

static void arm(void)
{
    int index;

    for (index = 0; index < WORDS; index++) {
        out[index] = SENTINEL;
    }
}

static int untouched(void)
{
    int index;

    for (index = 0; index < WORDS; index++) {
        if (out[index] != SENTINEL) {
            return 0;
        }
    }
    return !called_back;
}

static unsigned long stack_pointer(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(value));
    return value;
}

static HRESULT WINAPI enumerated(void *surface, void *desc, void *context)
{
    (void) surface;
    (void) desc;
    (void) context;
    called_back = 1;
    return DDENUMRET_OK;
}

/* One call: its answer, nothing written, its arguments popped. */
#define STUB(expression, expected)                                                                 \
    do {                                                                                           \
        HRESULT answer;                                                                            \
        arm();                                                                                     \
        before_call = stack_pointer();                                                             \
        answer = (expression);                                                                     \
        stack_balanced = stack_balanced && before_call == stack_pointer();                         \
        failed = failed && answer == (expected);                                                   \
        written_nothing = written_nothing && untouched();                                          \
    } while (0)

#define UNSUPPORTED DDERR_UNSUPPORTED
#define OUT(type) ((type) (void *) out)
#define CALLBACK_OF(type) ((type) (void *) enumerated)

static void object_stubs(IDirectDraw *dd)
{
    STUB(dd->lpVtbl->Compact(dd), UNSUPPORTED);
    STUB(dd->lpVtbl->CreateClipper(dd, 0, OUT(IDirectDrawClipper **), NULL), UNSUPPORTED);
    STUB(dd->lpVtbl->CreatePalette(dd, DDPCAPS_8BIT, OUT(PALETTEENTRY *),
                                   OUT(IDirectDrawPalette **), NULL),
         UNSUPPORTED);
    STUB(dd->lpVtbl->DuplicateSurface(dd, OUT(IDirectDrawSurface *), OUT(IDirectDrawSurface **)),
         UNSUPPORTED);
    STUB(dd->lpVtbl->EnumSurfaces(dd, DDENUMSURFACES_ALL, OUT(DDSURFACEDESC *), NULL,
                                  CALLBACK_OF(LPDDENUMSURFACESCALLBACK)),
         UNSUPPORTED);
    STUB(dd->lpVtbl->FlipToGDISurface(dd), UNSUPPORTED);
    STUB(dd->lpVtbl->GetGDISurface(dd, OUT(IDirectDrawSurface **)), UNSUPPORTED);
    STUB(dd->lpVtbl->GetMonitorFrequency(dd, OUT(DWORD *)), UNSUPPORTED);
    STUB(dd->lpVtbl->GetScanLine(dd, OUT(DWORD *)), UNSUPPORTED);
    STUB(dd->lpVtbl->GetVerticalBlankStatus(dd, OUT(BOOL *)), UNSUPPORTED);
    STUB(dd->lpVtbl->RestoreDisplayMode(dd), UNSUPPORTED);
    STUB(dd->lpVtbl->SetDisplayMode(dd, 640, 480, 32), UNSUPPORTED);
    STUB(dd->lpVtbl->WaitForVerticalBlank(dd, DDWAITVB_BLOCKBEGIN, NULL), UNSUPPORTED);
}

static void second_stubs(IDirectDraw2 *dd2)
{
    STUB(dd2->lpVtbl->Compact(dd2), UNSUPPORTED);
    STUB(dd2->lpVtbl->GetScanLine(dd2, OUT(DWORD *)), UNSUPPORTED);
    STUB(dd2->lpVtbl->SetDisplayMode(dd2, 640, 480, 32, 60, 0), UNSUPPORTED);
}

static void surface_stubs(IDirectDrawSurface *surface)
{
    STUB(surface->lpVtbl->AddAttachedSurface(surface, surface), UNSUPPORTED);
    STUB(surface->lpVtbl->AddOverlayDirtyRect(surface, OUT(RECT *)), UNSUPPORTED);
    STUB(surface->lpVtbl->BltBatch(surface, OUT(void *), 1, 0), UNSUPPORTED);
    STUB(surface->lpVtbl->BltFast(surface, 0, 0, surface, NULL, DDBLTFAST_WAIT), UNSUPPORTED);
    STUB(surface->lpVtbl->DeleteAttachedSurface(surface, 0, surface), UNSUPPORTED);
    STUB(surface->lpVtbl->EnumAttachedSurfaces(surface, NULL,
                                               CALLBACK_OF(LPDDENUMSURFACESCALLBACK)),
         UNSUPPORTED);
    STUB(surface->lpVtbl->EnumOverlayZOrders(surface, DDENUMOVERLAYZ_BACKTOFRONT, NULL,
                                             CALLBACK_OF(LPDDENUMSURFACESCALLBACK)),
         UNSUPPORTED);
    STUB(surface->lpVtbl->Flip(surface, NULL, DDFLIP_WAIT), UNSUPPORTED);
    STUB(surface->lpVtbl->GetClipper(surface, OUT(IDirectDrawClipper **)), UNSUPPORTED);
    STUB(surface->lpVtbl->GetColorKey(surface, DDCKEY_SRCBLT, OUT(DDCOLORKEY *)), UNSUPPORTED);
    STUB(surface->lpVtbl->GetDC(surface, OUT(HDC *)), UNSUPPORTED);
    STUB(surface->lpVtbl->GetOverlayPosition(surface, OUT(LONG *), OUT(LONG *) + 1), UNSUPPORTED);
    STUB(surface->lpVtbl->GetPalette(surface, OUT(IDirectDrawPalette **)), UNSUPPORTED);
    STUB(surface->lpVtbl->ReleaseDC(surface, (HDC) SENTINEL), UNSUPPORTED);
    STUB(surface->lpVtbl->SetClipper(surface, NULL), UNSUPPORTED);
    STUB(surface->lpVtbl->SetColorKey(surface, DDCKEY_SRCBLT, OUT(DDCOLORKEY *)), UNSUPPORTED);
    STUB(surface->lpVtbl->SetOverlayPosition(surface, 1, 2), UNSUPPORTED);
    STUB(surface->lpVtbl->SetPalette(surface, NULL), UNSUPPORTED);
    STUB(surface->lpVtbl->UpdateOverlay(surface, NULL, surface, NULL, DDOVER_SHOW, NULL),
         UNSUPPORTED);
    STUB(surface->lpVtbl->UpdateOverlayDisplay(surface, 0), UNSUPPORTED);
    STUB(surface->lpVtbl->UpdateOverlayZOrder(surface, DDOVERZ_SENDTOFRONT, NULL), UNSUPPORTED);
}

/* The parts of built methods that are not built: an overlay, the primary's pixels, a ROP. */
static void unbuilt_corners(IDirectDraw *dd, IDirectDrawSurface *primary,
                            IDirectDrawSurface *surface)
{
    static DDSURFACEDESC desc;
    static DDBLTFX fx;
    IDirectDrawSurface *made = (IDirectDrawSurface *) SENTINEL;
    HRESULT answer;
    DDSURFACEDESC *lock = OUT(DDSURFACEDESC *);

    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OVERLAY;
    desc.dwWidth = 16;
    desc.dwHeight = 16;
    before_call = stack_pointer();
    answer = dd->lpVtbl->CreateSurface(dd, &desc, &made, NULL);
    stack_balanced = stack_balanced && before_call == stack_pointer();
    failed = failed && answer == UNSUPPORTED && made == NULL;

    arm();
    lock->dwSize = sizeof(*lock);
    before_call = stack_pointer();
    answer = primary->lpVtbl->Lock(primary, NULL, lock, DDLOCK_WAIT, NULL);
    stack_balanced = stack_balanced && before_call == stack_pointer();
    failed = failed && answer == UNSUPPORTED;
    lock->dwSize = SENTINEL;
    written_nothing = written_nothing && untouched();

    fx.dwSize = sizeof(fx);
    fx.dwFillColor = 0x00FFFFFFUL;
    STUB(primary->lpVtbl->Blt(primary, NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx),
         UNSUPPORTED);
    fx.dwROP = 0x00CC0020UL;
    STUB(surface->lpVtbl->Blt(surface, NULL, surface, NULL, DDBLT_ROP | DDBLT_WAIT, &fx),
         UNSUPPORTED);
}

static void export_stubs(void)
{
    STUB(DirectDrawCreateClipper(0, OUT(void **), NULL), UNSUPPORTED);
    STUB(DllGetClassObject(&iid_second, &iid_second, OUT(void **)), CLASS_E_CLASSNOTAVAILABLE);
}

static IDirectDrawSurface *made(IDirectDraw *dd, DWORD caps)
{
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    int index;

    for (index = 0; index < (int) sizeof(desc); index++) {
        ((unsigned char *) &desc)[index] = 0;
    }
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = caps;
    if ((caps & DDSCAPS_PRIMARYSURFACE) == 0) {
        desc.dwFlags |= DDSD_WIDTH | DDSD_HEIGHT;
        desc.dwWidth = 16;
        desc.dwHeight = 16;
    }
    if (dd->lpVtbl->CreateSurface(dd, &desc, &surface, NULL) != DD_OK) {
        return NULL;
    }
    return surface;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDraw2 *dd2 = NULL;
    IDirectDrawSurface *primary = NULL;
    IDirectDrawSurface *surface = NULL;
    int pass;

    DirectDrawCreate(NULL, &dd, NULL);
    if (dd != NULL && dd->lpVtbl->SetCooperativeLevel(dd, NULL, DDSCL_NORMAL) == DD_OK &&
        dd->lpVtbl->QueryInterface(dd, &iid_second, (void **) &dd2) == DD_OK) {
        primary = made(dd, DDSCAPS_PRIMARYSURFACE);
        surface = made(dd, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY);
    }
    if (primary != NULL && surface != NULL) {
        /* Twice: each says so the first time only, and answers the same both times. */
        for (pass = 0; pass < 2; pass++) {
            object_stubs(dd);
            second_stubs(dd2);
            surface_stubs(surface);
            unbuilt_corners(dd, primary, surface);
            export_stubs();
        }
        if (failed) {
            checks |= APP_DDRAW_STUBS_FAILED;
        }
        if (written_nothing) {
            checks |= APP_DDRAW_STUBS_UNWRITTEN;
        }
        if (stack_balanced) {
            checks |= APP_DDRAW_STUBS_STACK_BALANCE;
        }
    }
    if (surface != NULL) {
        surface->lpVtbl->Release(surface);
    }
    if (primary != NULL) {
        primary->lpVtbl->Release(primary);
    }
    if (dd2 != NULL) {
        dd2->lpVtbl->Release(dd2);
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
