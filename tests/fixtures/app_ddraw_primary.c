/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.primary: a 256-colour primary with no back buffer through our
 * DDRAW.DLL, as Windows 95 with DirectX 3 has one (Q123KEY): its own memory,
 * which is the screen, so that whatever is drawn there is seen with no call
 * more. The suite holds the screen after fills, a copy with a key, a locked
 * box, and a line written through a pointer kept from the lock; and that the
 * screen is this memory again once it was lost, restored and drawn on.
 *
 * ddraw.primary16 is the same program at 16 bits, whose pixels are the
 * palette's colours. That primary has what the screen shows when it is made:
 * the window's own ground, white.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) int WINAPI ShowCursor(BOOL bShow);
__declspec(dllimport) UINT WINAPI SetTimer(HWND hWnd, UINT nIDEvent, UINT uElapse, void *lpTimerFunc);
__declspec(dllimport) BOOL WINAPI KillTimer(HWND hWnd, UINT uIDEvent);

#define WIDTH 640
#define HEIGHT 480

#if BITS == 16
typedef WORD Pixel;
#define OTHER_BITS 8
#define GROUND 0x7FFF
#else
typedef BYTE Pixel;
#define OTHER_BITS 16
#define GROUND 0
#endif
#define ROW ((LONG) (WIDTH * sizeof(Pixel)))
#define PRIMARY_CAPS (DDSCAPS_PRIMARYSURFACE | DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY)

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

static LRESULT WINAPI procedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

/* Three bits of red, three of green and two of blue: a colour each index. */
static PALETTEENTRY colour_of(int index)
{
    PALETTEENTRY colour = {(BYTE) ((index & 7) * 36), (BYTE) (((index >> 3) & 7) * 36),
                           (BYTE) ((index >> 6) * 85), 0};

    return colour;
}

static Pixel pixel_of(int index)
{
#if BITS == 16
    PALETTEENTRY colour = colour_of(index);

    return (Pixel) ((colour.peRed >> 3) << 10 | (colour.peGreen >> 3) << 5 | colour.peBlue >> 3);
#else
    return (Pixel) index;
#endif
}

static HWND make_window(void)
{
    WNDCLASSA wc;
    HWND window;

    zero(&wc, sizeof(wc));
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "DdrawPrimary";
#if BITS == 16
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
#endif
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawPrimary", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL,
                             NULL, wc.hInstance, NULL);
    SetForegroundWindow(window);
    ShowCursor(FALSE);
    return window;
}

/* The screen at the depth asked for, with the window painted there as a new mode has it do. */
static HRESULT set_mode(IDirectDraw *dd, HWND window, DWORD bits)
{
    HRESULT answer;

    BALANCED(answer = dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, bits));
    UpdateWindow(window);
    return answer;
}

static HRESULT create(IDirectDraw *dd, DWORD caps, DWORD width, DWORD height,
                      IDirectDrawSurface **out)
{
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | (width != 0 ? DDSD_WIDTH | DDSD_HEIGHT : 0);
    desc.dwWidth = width;
    desc.dwHeight = height;
    desc.ddsCaps.dwCaps = caps;
    *out = NULL;
    BALANCED(answer = dd->lpVtbl->CreateSurface(dd, &desc, out, NULL));
    return answer;
}

static HRESULT fill(IDirectDrawSurface *surface, LONG left, LONG top, LONG right, LONG bottom,
                    int index)
{
    RECT part = {left, top, right, bottom};
    DDBLTFX fx;
    HRESULT answer;

    zero(&fx, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = pixel_of(index);
    BALANCED(answer = surface->lpVtbl->Blt(surface, &part, NULL, NULL,
                                           DDBLT_COLORFILL | DDBLT_WAIT, &fx));
    return answer;
}

static BYTE *locked(IDirectDrawSurface *surface, RECT *part, LONG *pitch)
{
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answer = surface->lpVtbl->Lock(surface, part, &desc, DDLOCK_WAIT, NULL));
    *pitch = desc.lPitch;
    return answer == DD_OK ? (BYTE *) desc.lpSurface : NULL;
}

static HRESULT unlocked(IDirectDrawSurface *surface)
{
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->Unlock(surface, NULL));
    return answer;
}

/* Every pixel of the screen's memory is as it was when nothing had been drawn there. */
static int all_ground(IDirectDrawSurface *surface)
{
    LONG pitch;
    const Pixel *pixels = (const Pixel *) locked(surface, NULL, &pitch);
    int fine = pixels != NULL && pitch == ROW;

    for (LONG at = 0; fine && at < (LONG) WIDTH * HEIGHT; at++) {
        fine = pixels[at] == GROUND;
    }
    return unlocked(surface) == DD_OK && fine;
}

static int made(IDirectDraw *dd, IDirectDrawSurface **primary)
{
    DDSURFACEDESC desc;
    HRESULT answer;

    if (create(dd, DDSCAPS_PRIMARYSURFACE, 0, 0, primary) != DD_OK || *primary == NULL) {
        return 0;
    }
    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answer = (*primary)->lpVtbl->GetSurfaceDesc(*primary, &desc));
    return answer == DD_OK && desc.dwFlags == 0x100F && desc.dwWidth == WIDTH &&
           desc.dwHeight == HEIGHT && desc.lPitch == ROW && desc.ddsCaps.dwCaps == PRIMARY_CAPS &&
           desc.ddpfPixelFormat.dwRGBBitCount == BITS && all_ground(*primary);
}

/* One primary an object, with nothing to flip to and nothing attached. */
static int refused(IDirectDraw *dd, IDirectDrawSurface *primary)
{
    IDirectDrawSurface *second;
    IDirectDrawSurface *attached = NULL;
    IDirectDrawSurface *gdi = NULL;
    DDSCAPS caps = {DDSCAPS_PRIMARYSURFACE};
    HRESULT answers[5];

    answers[0] = create(dd, DDSCAPS_PRIMARYSURFACE, 0, 0, &second);
    BALANCED(answers[1] = primary->lpVtbl->Flip(primary, NULL, DDFLIP_WAIT));
    BALANCED(answers[2] = primary->lpVtbl->GetAttachedSurface(primary, &caps, &attached));
    BALANCED(answers[3] = dd->lpVtbl->FlipToGDISurface(dd));
    BALANCED(answers[4] = dd->lpVtbl->GetGDISurface(dd, &gdi));
    if (gdi != NULL) {
        gdi->lpVtbl->Release(gdi);
    }
    return answers[0] == DDERR_PRIMARYSURFACEALREADYEXISTS && answers[1] == DDERR_NOTFLIPPABLE &&
           answers[2] == DDERR_NOTFOUND && answers[3] == DD_OK && answers[4] == DD_OK &&
           gdi == primary;
}

#if BITS == 8
static IDirectDrawPalette *colours(IDirectDraw *dd)
{
    static PALETTEENTRY table[256];
    IDirectDrawPalette *palette = NULL;
    HRESULT answer;

    for (int index = 0; index < 256; index++) {
        table[index] = colour_of(index);
    }
    BALANCED(answer = dd->lpVtbl->CreatePalette(dd, 0x44, table, &palette, NULL));
    return answer == DD_OK ? palette : NULL;
}
#endif

/* Fills, a ring whose middle its key leaves out, and a ramp in a locked box. */
static int drawn(IDirectDraw *dd, IDirectDrawSurface *primary)
{
    IDirectDrawSurface *ring;
    RECT box = {400, 100, 528, 228};
    DDCOLORKEY key = {0, 0};
    LONG pitch;
    BYTE *pixels;
    HRESULT answers[3];
    int fine;

    fine = fill(primary, 0, 0, WIDTH, HEIGHT, 0x80) == DD_OK &&
           fill(primary, 40, 40, 200, 140, 0x07) == DD_OK;
    if (create(dd, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, 64, 64, &ring) != DD_OK) {
        return 0;
    }
    fine = fine && fill(ring, 0, 0, 64, 64, 0x3F) == DD_OK && fill(ring, 16, 16, 48, 48, 0) == DD_OK;
    BALANCED(answers[0] = ring->lpVtbl->SetColorKey(ring, DDCKEY_SRCBLT, &key));
    BALANCED(answers[1] = primary->lpVtbl->BltFast(primary, 168, 108, ring, NULL,
                                                   DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT));
    ring->lpVtbl->Release(ring);
    pixels = locked(primary, &box, &pitch);
    for (LONG y = 0; pixels != NULL && y < 128; y++) {
        for (LONG x = 0; x < 128; x++) {
            ((Pixel *) (pixels + y * pitch))[x] = pixel_of((int) (y / 8 * 16 + x / 8));
        }
    }
    answers[2] = unlocked(primary);
    return fine && answers[0] == DD_OK && answers[1] == DD_OK && pixels != NULL &&
           answers[2] == DD_OK;
}

/*
 * A line written after the unlock through a pointer the lock gave, as movie
 * players do, once what was drawn before it has had time to be shown.
 */
static int kept_pointer(IDirectDrawSurface *primary)
{
    LONG pitch;
    BYTE *pixels = locked(primary, NULL, &pitch);

    if (pixels == NULL || unlocked(primary) != DD_OK) {
        return 0;
    }
    Sleep(50);
    for (LONG x = 100; x < 540; x++) {
        ((Pixel *) (pixels + 400 * pitch))[x] = pixel_of(0x38);
        ((Pixel *) (pixels + 401 * pitch))[x] = pixel_of(0x38);
    }
    Sleep(50);
    return 1;
}

/* A wait for a message with the frame on the screen, for the suite to look at. */
static void hold_frame(HWND window)
{
    MSG msg;

    SetTimer(window, 1, 300, NULL);
    while (GetMessageA(&msg, NULL, 0, 0) > 0 && msg.message != WM_TIMER) {
        DispatchMessageA(&msg);
    }
    KillTimer(window, 1);
}

/* Another mode loses it; its own again and Restore give new memory. */
static int lost(IDirectDraw *dd, IDirectDrawSurface *primary, HWND window)
{
    HRESULT answers[6];

    answers[0] = set_mode(dd, window, OTHER_BITS);
    BALANCED(answers[1] = primary->lpVtbl->IsLost(primary));
    answers[2] = fill(primary, 0, 0, 8, 8, 1);
    BALANCED(answers[3] = primary->lpVtbl->Restore(primary));
    answers[4] = set_mode(dd, window, BITS);
    BALANCED(answers[5] = primary->lpVtbl->Restore(primary));
    return answers[0] == DD_OK && answers[1] == DDERR_SURFACELOST &&
           answers[2] == DDERR_SURFACELOST && answers[3] == DDERR_WRONGMODE &&
           answers[4] == DD_OK && answers[5] == DD_OK && all_ground(primary) &&
           fill(primary, 0, 0, 8, 8, 1) == DD_OK;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *primary = NULL;
#if BITS == 8
    IDirectDrawPalette *palette = NULL;
#endif
    HWND window = make_window();
    HRESULT answers[3];

    if (DirectDrawCreate(NULL, &dd, NULL) == DD_OK && dd != NULL) {
        BALANCED(answers[0] = dd->lpVtbl->SetCooperativeLevel(
                     dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
        answers[1] = set_mode(dd, window, BITS);
        if (answers[0] == DD_OK && answers[1] == DD_OK && made(dd, &primary)) {
            checks |= APP_DDRAW_PRIMARY_MADE;
        }
    }
    if ((checks & APP_DDRAW_PRIMARY_MADE) != 0) {
#if BITS == 8
        palette = colours(dd);
        BALANCED(answers[2] = primary->lpVtbl->SetPalette(primary, palette));
#else
        answers[2] = DD_OK;
#endif
        if (answers[2] == DD_OK && drawn(dd, primary)) {
            checks |= APP_DDRAW_PRIMARY_DRAWN;
        }
        if (refused(dd, primary)) {
            checks |= APP_DDRAW_PRIMARY_REFUSED;
        }
        if (kept_pointer(primary)) {
            checks |= APP_DDRAW_PRIMARY_KEPT_POINTER;
        }
        hold_frame(window);
        if (lost(dd, primary, window)) {
            checks |= APP_DDRAW_PRIMARY_LOST;
        }
        hold_frame(window);
        BALANCED(answers[0] = (HRESULT) primary->lpVtbl->Release(primary));
        BALANCED(answers[1] = dd->lpVtbl->RestoreDisplayMode(dd));
        if (answers[0] == 0 && answers[1] == DD_OK) {
            checks |= APP_DDRAW_PRIMARY_ENDED;
        }
#if BITS == 8
        if (palette == NULL || palette->lpVtbl->Release(palette) != 0) {
            checks &= ~(unsigned long) APP_DDRAW_PRIMARY_ENDED;
        }
#endif
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    DestroyWindow(window);
    if (stack_balanced) {
        checks |= APP_DDRAW_PRIMARY_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
