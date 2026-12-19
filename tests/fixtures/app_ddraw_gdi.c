/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.gdi: GetGDISurface and FlipToGDISurface through our DDRAW.DLL
 * (ADR-490): with no primary both answer DDERR_NOTFOUND, GetGDISurface
 * writing NULL out, as DirectX 3 does (Q106DDRW); the normal level's primary
 * is the GDI surface; in a flip chain
 * it is the first front buffer's memory, wherever flips have moved it, and
 * FlipToGDISurface makes it the front again, the chain flipping on after;
 * a lost chain refuses it, and a restored one starts from its front again.
 *
 * Built with GDI_SHOWN it is ddraw.gdi_shown: a red frame flipped to the
 * screen, then FlipToGDISurface, which shows the desktop GDI draws on: the
 * suite holds the screen as it is then, the window's own background painted
 * over it, where the red buffer would still show without the desktop's
 * present.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);

#define WIDTH 800UL
#define HEIGHT 600UL
#define GARBAGE ((IDirectDrawSurface *) 0xA5A5A5A5UL)
#define CHAIN_CAPS                                                                                 \
    (DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE)

static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;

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

static HWND make_window(void)
{
    WNDCLASSA wc;
    HWND window;

    zero(&wc, sizeof(wc));
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "DdrawGdi";
#ifdef GDI_SHOWN
    wc.hbrBackground = (HBRUSH) (COLOR_HIGHLIGHT + 1);
#endif
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawGdi", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL,
                             wc.hInstance, NULL);
    SetForegroundWindow(window);
#ifdef GDI_SHOWN
    ShowCursor(FALSE);
#endif
    return window;
}

static IDirectDrawSurface *gdi_of(IDirectDraw *dd, HRESULT *answer)
{
    IDirectDrawSurface *gdi = GARBAGE;

    BALANCED(*answer = dd->lpVtbl->GetGDISurface(dd, &gdi));
    return gdi;
}

/* The GDI surface is @p expected, handed out held once more. */
static int gdi_is(IDirectDraw *dd, IDirectDrawSurface *expected)
{
    HRESULT answer;
    IDirectDrawSurface *gdi = gdi_of(dd, &answer);
    ULONG held_now;

    if (answer != DD_OK || gdi != expected) {
        return 0;
    }
    expected->lpVtbl->AddRef(expected);
    held_now = expected->lpVtbl->Release(expected);
    gdi->lpVtbl->Release(gdi);
    return held_now >= 2;
}

static void *memory_of(IDirectDrawSurface *surface)
{
    DDSURFACEDESC desc;
    void *at = NULL;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (surface->lpVtbl->Lock(surface, NULL, &desc, DDLOCK_WAIT, NULL) == DD_OK) {
        at = desc.lpSurface;
        surface->lpVtbl->Unlock(surface, NULL);
    }
    return at;
}

/* No primary: neither has a surface to answer with, and GetGDISurface writes NULL out. */
static int none_found(IDirectDraw *dd, IDirectDraw2 *dd2)
{
    HRESULT answers[4];
    IDirectDrawSurface *gdi = gdi_of(dd, &answers[0]);
    IDirectDrawSurface *second = GARBAGE;

    BALANCED(answers[1] = dd->lpVtbl->FlipToGDISurface(dd));
    BALANCED(answers[2] = dd2->lpVtbl->GetGDISurface(dd2, &second));
    BALANCED(answers[3] = dd->lpVtbl->GetGDISurface(dd, NULL));
    return answers[0] == DDERR_NOTFOUND && gdi == NULL && answers[1] == DDERR_NOTFOUND &&
           answers[2] == DDERR_NOTFOUND && second == NULL && answers[3] == DDERR_INVALIDPARAMS;
}

/* The normal level's primary is the GDI surface, and FlipToGDISurface has nothing to move. */
static int normal_primary(IDirectDraw *dd)
{
    IDirectDrawSurface *primary = NULL;
    DDSURFACEDESC desc;
    HRESULT answer;
    int fine;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    if (dd->lpVtbl->CreateSurface(dd, &desc, &primary, NULL) != DD_OK || primary == NULL) {
        return 0;
    }
    BALANCED(answer = dd->lpVtbl->FlipToGDISurface(dd));
    fine = gdi_is(dd, primary) && answer == DD_OK;
    primary->lpVtbl->Release(primary);
    return fine;
}

static int chain_made(IDirectDraw *dd, IDirectDrawSurface **front, IDirectDrawSurface **back)
{
    DDSURFACEDESC desc;
    DDSCAPS caps;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.dwBackBufferCount = 1;
    desc.ddsCaps.dwCaps = CHAIN_CAPS;
    if (dd->lpVtbl->CreateSurface(dd, &desc, front, NULL) != DD_OK || *front == NULL) {
        return 0;
    }
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    return (*front)->lpVtbl->GetAttachedSurface(*front, &caps, back) == DD_OK && *back != NULL;
}

#ifdef GDI_SHOWN
/* The suite takes the frame the first time the program waits with everything painted. */
static void hold_frame(HWND window)
{
    MSG msg;

    SetTimer(window, 1, 300, NULL);
    while (GetMessageA(&msg, NULL, 0, 0) > 0 && msg.message != WM_TIMER) {
        DispatchMessageA(&msg);
    }
    KillTimer(window, 1);
}

/* The back filled red and flipped: the screen shows the chain. */
static int red_shown(IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    DDBLTFX fx;
    RECT whole = {0, 0, WIDTH, HEIGHT};
    HRESULT filled;
    HRESULT flipped;

    zero(&fx, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = 0x7C00;
    BALANCED(filled = back->lpVtbl->Blt(back, &whole, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT,
                                        &fx));
    BALANCED(flipped = front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT));
    return filled == DD_OK && flipped == DD_OK;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *front = NULL;
    IDirectDrawSurface *back = NULL;
    HWND window = make_window();
    HRESULT answer = DDERR_GENERIC;

    DirectDrawCreate(NULL, &dd, NULL);
    if (window != NULL && dd != NULL &&
        dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK &&
        dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) == DD_OK &&
        chain_made(dd, &front, &back)) {
        checks |= APP_DDRAW_GDI_CHAIN_FRONT;
        if (red_shown(front, back)) {
            BALANCED(answer = dd->lpVtbl->FlipToGDISurface(dd));
        }
        if (answer == DD_OK) {
            checks |= APP_DDRAW_GDI_FLIPPED_TO;
        }
        hold_frame(window);
        if (front->lpVtbl->Release(front) == 0 && dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK) {
            checks |= APP_DDRAW_GDI_ENDED;
        }
    }
    if (stack_balanced) {
        checks |= APP_DDRAW_GDI_STACK_BALANCE;
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
#else
void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDraw2 *dd2 = NULL;
    IDirectDrawSurface *front = NULL;
    IDirectDrawSurface *back = NULL;
    HWND window = make_window();
    void *first_memory = NULL;
    HRESULT answer;

    DirectDrawCreate(NULL, &dd, NULL);
    if (window != NULL && dd != NULL &&
        dd->lpVtbl->QueryInterface(dd, &iid_second, (void **) &dd2) == DD_OK &&
        dd->lpVtbl->SetCooperativeLevel(dd, NULL, DDSCL_NORMAL) == DD_OK) {
        if (none_found(dd, dd2)) {
            checks |= APP_DDRAW_GDI_NOT_FOUND;
        }
        if (normal_primary(dd)) {
            checks |= APP_DDRAW_GDI_NORMAL_PRIMARY;
        }
        if (dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) ==
                DD_OK &&
            dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) == DD_OK &&
            chain_made(dd, &front, &back)) {
            first_memory = memory_of(front);
            if (first_memory != NULL && gdi_is(dd, front)) {
                checks |= APP_DDRAW_GDI_CHAIN_FRONT;
            }
            if (front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT) == DD_OK && gdi_is(dd, back) &&
                memory_of(back) == first_memory) {
                checks |= APP_DDRAW_GDI_AFTER_FLIP;
            }
            BALANCED(answer = dd->lpVtbl->FlipToGDISurface(dd));
            if (answer == DD_OK && gdi_is(dd, front) && memory_of(front) == first_memory) {
                checks |= APP_DDRAW_GDI_FLIPPED_TO;
            }
            if (front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT) == DD_OK && gdi_is(dd, back)) {
                checks |= APP_DDRAW_GDI_FLIPS_ON;
            }
            if (dd->lpVtbl->SetDisplayMode(dd, 640, 480, 16) == DD_OK) {
                BALANCED(answer = dd->lpVtbl->FlipToGDISurface(dd));
                if (answer == DDERR_SURFACELOST) {
                    checks |= APP_DDRAW_GDI_LOST;
                }
            }
            if (dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) == DD_OK &&
                front->lpVtbl->Restore(front) == DD_OK && gdi_is(dd, front) &&
                front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT) == DD_OK && gdi_is(dd, back)) {
                checks |= APP_DDRAW_GDI_RESTORED;
            }
            if (front->lpVtbl->Release(front) == 0 &&
                dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK) {
                checks |= APP_DDRAW_GDI_ENDED;
            }
        }
        if (stack_balanced) {
            checks |= APP_DDRAW_GDI_STACK_BALANCE;
        }
    }
    if (dd2 != NULL) {
        dd2->lpVtbl->Release(dd2);
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
#endif
