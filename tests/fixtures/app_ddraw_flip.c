/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.flip: a flip chain on the screen through our DDRAW.DLL (ADR-488), in
 * the kernel's buffers at 800x600 and 16 bits, as Windows 95 with DirectX 6 flips
 * one (Q106FULL): bars drawn in the back buffer with Lock and Blt, flipped
 * to the screen, then a fill, a copy and a locked box drawn on the front,
 * and the back filled and written, which the screen must not show; the suite
 * holds the screen as it is then; then the buffers' memory
 * moving at each flip, a flip to a target, the refusals, a flip still
 * drawing, and the chain lost when the mode changes and when the level is
 * given back.
 *
 * Built with FLIP_SHOWN it is ddraw.flip_shown: the frame held is the first
 * flip's alone, as the screen shows a buffer drawn on after it either way.
 * Built with FLIP_PACED it is ddraw.flip_paced: flips paced by the refresh,
 * which are timed, and no frame.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(DWORD *lpPerformanceCount);
__declspec(dllimport) int WINAPI ShowCursor(BOOL bShow);
__declspec(dllimport) UINT WINAPI SetTimer(HWND hWnd, UINT nIDEvent, UINT uElapse, void *lpTimerFunc);
__declspec(dllimport) BOOL WINAPI KillTimer(HWND hWnd, UINT uIDEvent);

#define WIDTH 800UL
#define HEIGHT 600UL
#define PITCH 1600L
/* A game's chain: the primary, flipping, complex, for 3D, one back buffer. */
#define CHAIN_CAPS                                                                                 \
    (DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE)
#define FRONT_CAPS 0x0000E238UL
#define PERIOD 19886UL
#define FLIPS 10UL
#define RED_555 0x7C00UL
#define GREEN_555 0x03E0UL
#define BLUE_555 0x001FUL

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
    wc.lpszClassName = "DdrawFlip";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawFlip", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL,
                             wc.hInstance, NULL);
    SetForegroundWindow(window);
    ShowCursor(FALSE);
    return window;
}

static DWORD counts(void)
{
    DWORD count[2] = {0, 0};

    QueryPerformanceCounter(count);
    return count[0];
}

static HRESULT lock(IDirectDrawSurface *surface, RECT *part, DDSURFACEDESC *desc)
{
    HRESULT answer;

    zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    BALANCED(answer = surface->lpVtbl->Lock(surface, part, desc,
                                            DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL));
    return answer;
}

static HRESULT unlock(IDirectDrawSurface *surface, void *at)
{
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->Unlock(surface, at));
    return answer;
}

static HRESULT fill(IDirectDrawSurface *surface, LONG left, LONG top, LONG right, LONG bottom,
                    DWORD colour)
{
    RECT part = {left, top, right, bottom};
    DDBLTFX fx;
    HRESULT answer;

    zero(&fx, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = colour;
    BALANCED(answer = surface->lpVtbl->Blt(surface, &part, NULL, NULL,
                                           DDBLT_COLORFILL | DDBLT_WAIT, &fx));
    return answer;
}

static HRESULT flip(IDirectDrawSurface *front, IDirectDrawSurface *target, DWORD flags)
{
    HRESULT answer;

    BALANCED(answer = front->lpVtbl->Flip(front, target, flags));
    return answer;
}

static int chain_made(IDirectDraw *dd, IDirectDrawSurface **front, IDirectDrawSurface **back)
{
    DDSURFACEDESC desc;
    DDSCAPS caps;
    HRESULT answers[3];

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.dwBackBufferCount = 1;
    desc.ddsCaps.dwCaps = CHAIN_CAPS;
    BALANCED(answers[0] = dd->lpVtbl->CreateSurface(dd, &desc, front, NULL));
    if (answers[0] != DD_OK || *front == NULL) {
        return 0;
    }
    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers[1] = (*front)->lpVtbl->GetSurfaceDesc(*front, &desc));
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    BALANCED(answers[2] = (*front)->lpVtbl->GetAttachedSurface(*front, &caps, back));
    return answers[1] == DD_OK && desc.dwWidth == WIDTH && desc.dwHeight == HEIGHT &&
           desc.lPitch == PITCH && desc.ddsCaps.dwCaps == FRONT_CAPS &&
           desc.ddpfPixelFormat.dwRGBBitCount == 16 &&
           desc.ddpfPixelFormat.dwRBitMask == RED_555 &&
           desc.ddpfPixelFormat.dwGBitMask == GREEN_555 &&
           desc.ddpfPixelFormat.dwBBitMask == BLUE_555 && answers[2] == DD_OK && *back != NULL;
}

/* A system-memory surface of one colour, for a blit onto the front. */
static IDirectDrawSurface *green_square(IDirectDraw *dd)
{
    IDirectDrawSurface *square = NULL;
    DDSURFACEDESC desc;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.dwWidth = 50;
    desc.dwHeight = 50;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    if (dd->lpVtbl->CreateSurface(dd, &desc, &square, NULL) != DD_OK || square == NULL) {
        return NULL;
    }
    if (fill(square, 0, 0, 50, 50, GREEN_555) != DD_OK) {
        square->lpVtbl->Release(square);
        return NULL;
    }
    return square;
}

/* Eight bars and a grey box drawn in the back buffer, flipped to the screen. */
static int back_flipped(IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    static const WORD colours[8] = {0x7FFF, 0x7FE0, 0x03FF, 0x03E0, 0x7C1F, 0x7C00, 0x001F, 0x0000};
    DDSURFACEDESC desc;
    HRESULT answers[3];
    BYTE *rows;

    if (lock(back, NULL, &desc) != DD_OK) {
        return 0;
    }
    rows = (BYTE *) desc.lpSurface;
    for (DWORD y = 0; y < HEIGHT; y++) {
        WORD *row = (WORD *) (rows + y * (DWORD) desc.lPitch);

        for (DWORD x = 0; x < WIDTH; x++) {
            row[x] = colours[x * 8UL / WIDTH];
        }
    }
    answers[0] = unlock(back, NULL);
    answers[1] = fill(back, 50, 50, 250, 150, 0x4210);
    answers[2] = flip(front, NULL, DDFLIP_WAIT);
    return answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DD_OK;
}

/* A dark box filled, a green square copied and a white box locked and written on the front. */
static int front_drawn(IDirectDraw *dd, IDirectDrawSurface *front)
{
    RECT box = {550, 400, 650, 500};
    RECT place = {700, 50, 750, 100};
    IDirectDrawSurface *square = green_square(dd);
    DDSURFACEDESC desc;
    HRESULT answers[4];
    BYTE *rows;

    if (square == NULL) {
        return 0;
    }
    answers[0] = fill(front, 300, 250, 500, 350, 0x1084);
    answers[1] = lock(front, &box, &desc);
    if (answers[1] == DD_OK) {
        rows = (BYTE *) desc.lpSurface;
        for (LONG y = 0; y < box.bottom - box.top; y++) {
            WORD *row = (WORD *) (rows + y * desc.lPitch);

            for (LONG x = 0; x < box.right - box.left; x++) {
                row[x] = 0x7FFF;
            }
        }
    }
    answers[2] = unlock(front, desc.lpSurface);
    BALANCED(answers[3] = front->lpVtbl->Blt(front, &place, square, NULL, DDBLT_WAIT, NULL));
    square->lpVtbl->Release(square);
    return answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DD_OK &&
           answers[3] == DD_OK;
}

/* The back filled red and a word written into it: none of it reaches the screen. */
static int back_unseen(IDirectDrawSurface *back)
{
    DDSURFACEDESC desc;
    HRESULT answers[3];

    answers[0] = fill(back, 0, 0, WIDTH, HEIGHT, 0x7C00);
    answers[1] = lock(back, NULL, &desc);
    if (answers[1] == DD_OK) {
        *(WORD *) desc.lpSurface = 0x001F;
    }
    answers[2] = unlock(back, desc.lpSurface);
    return answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DD_OK;
}

/* A wait for a message with the frame on the screen: the suite holds that frame. */
static void hold_frame(HWND window)
{
    MSG msg;

    SetTimer(window, 1, 300, NULL);
    while (GetMessageA(&msg, NULL, 0, 0) > 0 && msg.message != WM_TIMER) {
        DispatchMessageA(&msg);
    }
    KillTimer(window, 1);
}

/* Where each buffer's memory is, as a lock hands it out, and its first word. */
static int memory_of(IDirectDrawSurface *surface, void **at, WORD *word)
{
    DDSURFACEDESC desc;

    if (lock(surface, NULL, &desc) != DD_OK) {
        return 0;
    }
    *at = desc.lpSurface;
    *word = *(WORD *) desc.lpSurface;
    return unlock(surface, desc.lpSurface) == DD_OK;
}

static int mark(IDirectDrawSurface *surface, WORD word)
{
    DDSURFACEDESC desc;

    if (lock(surface, NULL, &desc) != DD_OK) {
        return 0;
    }
    *(WORD *) desc.lpSurface = word;
    return unlock(surface, desc.lpSurface) == DD_OK;
}

/* A flip, along the chain or to a target, moves the buffers' memory between them. */
static int memory_moves(IDirectDrawSurface *front, IDirectDrawSurface *back,
                        IDirectDrawSurface *target)
{
    void *front_at;
    void *back_at;
    void *front_after;
    void *back_after;
    WORD front_word;
    WORD back_word;

    if (!mark(front, 0x1111) || !mark(back, 0x2222) ||
        !memory_of(front, &front_at, &front_word) || !memory_of(back, &back_at, &back_word) ||
        flip(front, target, DDFLIP_WAIT) != DD_OK ||
        !memory_of(front, &front_after, &front_word) ||
        !memory_of(back, &back_after, &back_word)) {
        return 0;
    }
    return front_after == back_at && back_after == front_at && front_word == 0x2222 &&
           back_word == 0x1111;
}

/*
 * Only a chain's front flips, with no flag but DDFLIP_WAIT, to none of its
 * back buffers or one of them, and with none of its buffers locked.
 */
static int flips_refused(IDirectDraw *dd, IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    IDirectDrawSurface *plain = NULL;
    DDSURFACEDESC desc;
    HRESULT answers[5] = {DD_OK, DD_OK, DD_OK, DD_OK, DD_OK};

    answers[0] = flip(back, NULL, DDFLIP_WAIT);
    answers[1] = flip(front, NULL, 0x00000002);
    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.dwWidth = 16;
    desc.dwHeight = 16;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    if (dd->lpVtbl->CreateSurface(dd, &desc, &plain, NULL) == DD_OK && plain != NULL) {
        answers[2] = flip(plain, NULL, DDFLIP_WAIT);
        answers[3] = flip(front, plain, DDFLIP_WAIT);
        plain->lpVtbl->Release(plain);
    }
    if (lock(back, NULL, &desc) == DD_OK) {
        answers[4] = flip(front, NULL, DDFLIP_WAIT);
        unlock(back, NULL);
    }
    return answers[0] == DDERR_NOTFLIPPABLE && answers[1] == DDERR_INVALIDPARAMS &&
           answers[2] == DDERR_NOTFLIPPABLE && answers[3] == DDERR_INVALIDPARAMS &&
           answers[4] == DDERR_SURFACEBUSY;
}

/*
 * A flip shows at the next vertical blank: until then another without
 * DDFLIP_WAIT, and the flip's status, say it is still drawing; once the
 * blank has begun both are done. A busy host can hold the program past the
 * blank between two calls, so a try in five that sees it is enough, where a
 * flip that never waits fails every try.
 */
static int still_drawing(IDirectDraw *dd, IDirectDrawSurface *front)
{
    int kept = 0;

    for (int attempt = 0; attempt < 5 && !kept; attempt++) {
        HRESULT answers[5];

        answers[0] = flip(front, NULL, DDFLIP_WAIT);
        answers[1] = flip(front, NULL, 0);
        BALANCED(answers[2] = front->lpVtbl->GetFlipStatus(front, DDGFS_ISFLIPDONE));
        dd->lpVtbl->WaitForVerticalBlank(dd, DDWAITVB_BLOCKBEGIN, NULL);
        BALANCED(answers[3] = front->lpVtbl->GetFlipStatus(front, DDGFS_ISFLIPDONE));
        answers[4] = flip(front, NULL, 0);
        kept = answers[0] == DD_OK && answers[1] == DDERR_WASSTILLDRAWING &&
               answers[2] == DDERR_WASSTILLDRAWING && answers[3] == DD_OK && answers[4] == DD_OK;
    }
    return kept;
}

/* Flips with DDFLIP_WAIT one after another come a refresh apart. */
static int flips_paced(IDirectDrawSurface *front)
{
    DWORD start;
    DWORD took;
    int fine = 1;

    fine = flip(front, NULL, DDFLIP_WAIT) == DD_OK;
    start = counts();
    for (DWORD index = 0; index < FLIPS; index++) {
        fine = fine && flip(front, NULL, DDFLIP_WAIT) == DD_OK;
    }
    took = counts() - start;
    return fine && took > (FLIPS - 1) * PERIOD && took < 3 * FLIPS * PERIOD;
}

/*
 * A new mode loses the chain: its buffers are gone, nothing reaches them,
 * and its front's Restore is refused in a mode not its own (Q106FULL);
 * giving the level back with the chain kept, the kernel takes even the
 * screen's word away, and the chain stays lost, its Restore refused.
 */
static int lost(IDirectDraw *dd, HWND window, IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    DDSURFACEDESC desc;
    HRESULT answers[9];

    BALANCED(answers[0] = dd->lpVtbl->SetDisplayMode(dd, 640, 480, 16));
    answers[1] = lock(back, NULL, &desc);
    answers[2] = fill(front, 0, 0, 16, 16, 0);
    answers[3] = flip(front, NULL, DDFLIP_WAIT);
    BALANCED(answers[4] = front->lpVtbl->Restore(front));
    BALANCED(answers[5] = dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_NORMAL));
    answers[6] = lock(back, NULL, &desc);
    answers[7] = flip(front, NULL, DDFLIP_WAIT);
    BALANCED(answers[8] = front->lpVtbl->Restore(front));
    return answers[0] == DD_OK && answers[1] == DDERR_SURFACELOST &&
           answers[2] == DDERR_SURFACELOST && answers[3] == DDERR_SURFACELOST &&
           answers[4] == DDERR_WRONGMODE && answers[5] == DD_OK &&
           answers[6] == DDERR_SURFACELOST && answers[7] == DDERR_SURFACELOST &&
           answers[8] == DDERR_WRONGMODE;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *front = NULL;
    IDirectDrawSurface *back = NULL;
    HWND window = make_window();

    DirectDrawCreate(NULL, &dd, NULL);
    if (window != NULL && dd != NULL &&
        dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK &&
        dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) == DD_OK) {
        if (chain_made(dd, &front, &back)) {
            checks |= APP_DDRAW_FLIP_MADE;
        }
#ifdef FLIP_SHOWN
        if (front != NULL && back != NULL) {
            if (back_flipped(front, back)) {
                checks |= APP_DDRAW_FLIP_DRAWN;
            }
            hold_frame(window);
            if (front->lpVtbl->Release(front) == 0 &&
                dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK) {
                checks |= APP_DDRAW_FLIP_ENDED;
            }
        }
#elif defined(FLIP_PACED)
        if (front != NULL && back != NULL) {
            if (flips_paced(front)) {
                checks |= APP_DDRAW_FLIP_PACED;
            }
            if (front->lpVtbl->Release(front) == 0 &&
                dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK) {
                checks |= APP_DDRAW_FLIP_ENDED;
            }
        }
#else
        if (front != NULL && back != NULL) {
            if (back_flipped(front, back) && front_drawn(dd, front) && back_unseen(back)) {
                checks |= APP_DDRAW_FLIP_DRAWN;
            }
            hold_frame(window);
            if (memory_moves(front, back, NULL)) {
                checks |= APP_DDRAW_FLIP_MOVED;
            }
            if (memory_moves(front, back, back)) {
                checks |= APP_DDRAW_FLIP_TARGET;
            }
            if (flips_refused(dd, front, back)) {
                checks |= APP_DDRAW_FLIP_REFUSED;
            }
            if (still_drawing(dd, front)) {
                checks |= APP_DDRAW_FLIP_STILL_DRAWING;
            }
            if (lost(dd, window, front, back)) {
                checks |= APP_DDRAW_FLIP_LOST;
            }
            if (front->lpVtbl->Release(front) == 0 &&
                dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK) {
                checks |= APP_DDRAW_FLIP_ENDED;
            }
        }
#endif
        if (stack_balanced) {
            checks |= APP_DDRAW_FLIP_STACK_BALANCE;
        }
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
