/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.lost: a flip chain lost and restored through our DDRAW.DLL
 * (ADR-489), as Windows 95 with DirectX 6 loses one (Q106LOST): another
 * thread's window takes the foreground, the program's window is minimized
 * and the desktop's mode comes back, and the chain answers
 * DDERR_SURFACELOST, its front's Restore DDERR_WRONGMODE and its back
 * buffer's DDERR_IMPLICITLYCREATED, the icon active again or not. The icon
 * opened, its mode is back and Restore is allowed (Q124BAR); once more, as
 * the program sets its mode again, the front's Restore gives the chain new
 * buffers. A system-memory surface is never lost. The window destroyed, the
 * chain is lost again, and says so.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) BOOL WINAPI PostThreadMessageA(DWORD idThread, UINT Msg, WPARAM wParam,
                                                     LPARAM lParam);

#define WIDTH 800UL
#define HEIGHT 600UL
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define BITSPIXEL 12
#define WM_APP 0x8000
#define CHAIN_CAPS                                                                                 \
    (DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE)

static unsigned long before_call;
static int stack_balanced = 1;
static HANDLE front_ready;
static HANDLE opened;
static DWORD opener_id;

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

/* It keeps every system command to itself, as full-screen programs may: it is minimized without one. */
static LRESULT WINAPI procedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_SYSCOMMAND) {
        return 0;
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static HWND make_window(void)
{
    WNDCLASSA wc;
    HWND window;

    zero(&wc, sizeof(wc));
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "DdrawLost";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawLost", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL,
                             wc.hInstance, NULL);
    SetForegroundWindow(window);
    return window;
}

static int screen_is(long width, long height, int bits)
{
    HDC dc = GetDC(NULL);
    int depth = GetDeviceCaps(dc, BITSPIXEL);

    ReleaseDC(NULL, dc);
    return GetSystemMetrics(SM_CXSCREEN) == width && GetSystemMetrics(SM_CYSCREEN) == height &&
           depth == bits;
}

static void pump(unsigned int rounds)
{
    MSG msg;

    for (unsigned int round = 0; round < rounds; round++) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&msg);
        }
        Sleep(20);
    }
}

/* Another thread's window, put in front: what takes the foreground from the program's. */
static DWORD WINAPI other(void *parameter)
{
    MSG msg;
    HWND front = CreateWindowExA(0, "DdrawLost", "Other", WS_POPUP | WS_VISIBLE, 20, 20, 200, 120,
                                 NULL, NULL, GetModuleHandleA(NULL), NULL);

    (void) parameter;
    SetForegroundWindow(front);
    SetEvent(front_ready);
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_APP) {
            ShowWindow((HWND) msg.wParam, SW_RESTORE);
            SetForegroundWindow((HWND) msg.wParam);
            SetEvent(opened);
            continue;
        }
        DispatchMessageA(&msg);
    }
    DestroyWindow(front);
    return 0;
}

/* What a surface answers: IsLost, a lock, a fill, and Restore, as Q106LOST tries them. */
typedef struct
{
    HRESULT is;
    HRESULT lock;
    HRESULT blt;
    HRESULT restore;
} Answers;

static Answers answers_of(IDirectDrawSurface *surface)
{
    Answers answers;
    DDSURFACEDESC desc;
    DDBLTFX fx;
    RECT part = {0, 0, 16, 16};

    BALANCED(answers.is = surface->lpVtbl->IsLost(surface));
    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers.lock = surface->lpVtbl->Lock(surface, NULL, &desc, DDLOCK_WAIT, NULL));
    if (answers.lock == DD_OK) {
        surface->lpVtbl->Unlock(surface, NULL);
    }
    zero(&fx, sizeof(fx));
    fx.dwSize = sizeof(fx);
    BALANCED(answers.blt = surface->lpVtbl->Blt(surface, &part, NULL, NULL,
                                                DDBLT_COLORFILL | DDBLT_WAIT, &fx));
    BALANCED(answers.restore = surface->lpVtbl->Restore(surface));
    return answers;
}

static int answers_are(Answers answers, HRESULT lost, HRESULT restore)
{
    return answers.is == lost && answers.lock == lost && answers.blt == lost &&
           answers.restore == restore;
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

static IDirectDrawSurface *system_surface(IDirectDraw *dd)
{
    IDirectDrawSurface *plain = NULL;
    DDSURFACEDESC desc;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.dwWidth = 16;
    desc.dwHeight = 16;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    if (dd->lpVtbl->CreateSurface(dd, &desc, &plain, NULL) != DD_OK) {
        return NULL;
    }
    return plain;
}

/* Away: the window minimized, the desktop's mode back, the chain lost. */
static int lost_away(HWND window, IDirectDrawSurface *front, IDirectDrawSurface *back,
                     HANDLE *thread, DWORD *other_id)
{
    HRESULT flipped;

    front_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    opened = CreateEventA(NULL, TRUE, FALSE, NULL);
    *thread = CreateThread(NULL, 0, other, NULL, 0, other_id);
    if (front_ready == NULL || *thread == NULL) {
        return 0;
    }
    WaitForSingleObject(front_ready, 5000);
    pump(25);
    BALANCED(flipped = front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT));
    return IsIconic(window) && screen_is(640, 480, 32) &&
           answers_are(answers_of(front), DDERR_SURFACELOST, DDERR_WRONGMODE) &&
           answers_are(answers_of(back), DDERR_SURFACELOST, DDERR_IMPLICITLYCREATED) &&
           flipped == DDERR_SURFACELOST;
}

/*
 * Away, a copy from a lost buffer is refused as a fill into one is, and the
 * mode cannot be set until the window is in front again, the desktop's mode
 * kept: both ours, PROVISIONAL, as Q106LOST tried neither.
 */
static int away_refused(IDirectDraw *dd, IDirectDrawSurface *plain, IDirectDrawSurface *back)
{
    RECT part = {0, 0, 16, 16};
    HRESULT copied;
    HRESULT mode;

    BALANCED(copied = plain->lpVtbl->Blt(plain, &part, back, &part, DDBLT_WAIT, NULL));
    BALANCED(mode = dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16));
    return copied == DDERR_SURFACELOST && mode == DDERR_SURFACELOST && screen_is(640, 480, 32);
}

/* Active again while it is still an icon: nothing comes back (Q106LOST, again). */
static int lost_again(HWND window, IDirectDrawSurface *front)
{
    SetForegroundWindow(window);
    pump(5);
    return IsIconic(window) && screen_is(640, 480, 32) &&
           answers_are(answers_of(front), DDERR_SURFACELOST, DDERR_WRONGMODE);
}

/* The icon opens on the desktop's screen, not at the size the program had on its own. */
static int icon_fits(HWND window)
{
    WINDOWPLACEMENT placement;

    zero(&placement, sizeof(placement));
    placement.length = sizeof(placement);
    return GetWindowPlacement(window, &placement) && placement.rcNormalPosition.right <= 640 &&
           placement.rcNormalPosition.bottom <= 480;
}

/*
 * The icon opened by another thread, as a taskbar opens one, and the program
 * back with its mode, its window over the whole screen and above every other.
 * Its chain is lost until the front's Restore, which the screen allows now
 * (Q124BAR).
 */
static int came_back(HWND window, IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    RECT place;
    Answers first;

    PostThreadMessageA(opener_id, WM_APP, (WPARAM) window, 0);
    WaitForSingleObject(opened, 5000);
    pump(10);
    zero(&place, sizeof(place));
    GetWindowRect(window, &place);
    first = answers_of(front);
    return !IsIconic(window) && screen_is((long) WIDTH, (long) HEIGHT, 16) && place.left == 0 &&
           place.top == 0 && place.right == (LONG) WIDTH && place.bottom == (LONG) HEIGHT &&
           (GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0 &&
           answers_are(first, DDERR_SURFACELOST, DD_OK) &&
           answers_are(answers_of(front), DD_OK, DD_OK) &&
           answers_are(answers_of(back), DD_OK, DD_OK);
}

/*
 * The mode set again: the front's Restore gives the chain new buffers, the
 * back buffer with it, and a flip shows what is drawn in them.
 */
static int restored(IDirectDraw *dd, IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    DDSURFACEDESC desc;
    HRESULT answers[5];
    WORD word = 0;

    BALANCED(answers[0] = dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16));
    BALANCED(answers[1] = front->lpVtbl->Restore(front));
    if (!answers_are(answers_of(front), DD_OK, DD_OK) ||
        !answers_are(answers_of(back), DD_OK, DD_OK)) {
        return 0;
    }
    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers[2] = back->lpVtbl->Lock(back, NULL, &desc, DDLOCK_WAIT, NULL));
    if (answers[2] == DD_OK) {
        *(WORD *) desc.lpSurface = 0x7C00;
        back->lpVtbl->Unlock(back, NULL);
    }
    BALANCED(answers[3] = front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT));
    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers[4] = front->lpVtbl->Lock(front, NULL, &desc, DDLOCK_WAIT, NULL));
    if (answers[4] == DD_OK) {
        word = *(WORD *) desc.lpSurface;
        front->lpVtbl->Unlock(front, NULL);
    }
    return answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DD_OK &&
           answers[3] == DD_OK && answers[4] == DD_OK && word == 0x7C00 &&
           desc.lPitch == (LONG) (WIDTH * 2);
}

/* With another window of the program's active, its mode can be set again all the same. */
static int mode_from_another(IDirectDraw *dd, IDirectDrawSurface *front)
{
    HWND second = CreateWindowExA(0, "DdrawLost", "Second", WS_POPUP | WS_VISIBLE, 40, 40, 80, 60,
                                  NULL, NULL, GetModuleHandleA(NULL), NULL);
    HRESULT answers[2];
    int active;

    SetForegroundWindow(second);
    active = GetActiveWindow() == second;
    BALANCED(answers[0] = dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16));
    DestroyWindow(second);
    pump(1);
    BALANCED(answers[1] = front->lpVtbl->Restore(front));
    return active && answers[0] == DD_OK && answers[1] == DD_OK;
}

/* The window destroyed, and the level with it: the chain the program still holds is lost. */
static int window_gone(HWND window, IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    DestroyWindow(window);
    pump(1);
    return answers_are(answers_of(front), DDERR_SURFACELOST, DDERR_WRONGMODE) &&
           answers_are(answers_of(back), DDERR_SURFACELOST, DDERR_IMPLICITLYCREATED);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *front = NULL;
    IDirectDrawSurface *back = NULL;
    IDirectDrawSurface *plain = NULL;
    HWND window = make_window();
    HANDLE thread = NULL;
    DWORD other_id = 0;
    int plain_kept = 1;

    DirectDrawCreate(NULL, &dd, NULL);
    if (window != NULL && dd != NULL &&
        dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK &&
        dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) == DD_OK && chain_made(dd, &front, &back)) {
        plain = system_surface(dd);
        if (plain != NULL && answers_are(answers_of(front), DD_OK, DD_OK) &&
            answers_are(answers_of(back), DD_OK, DD_OK)) {
            checks |= APP_DDRAW_LOST_SETUP;
        }
        if (lost_away(window, front, back, &thread, &other_id)) {
            checks |= APP_DDRAW_LOST_AWAY;
        }
        if (plain != NULL && away_refused(dd, plain, back)) {
            checks |= APP_DDRAW_LOST_AWAY_REFUSED;
        }
        plain_kept = plain != NULL && answers_are(answers_of(plain), DD_OK, DD_OK);
        if (icon_fits(window)) {
            checks |= APP_DDRAW_LOST_ICON_FITS;
        }
        if (thread != NULL && lost_again(window, front)) {
            checks |= APP_DDRAW_LOST_AGAIN;
        }
        opener_id = other_id;
        if (thread != NULL && came_back(window, front, back)) {
            checks |= APP_DDRAW_LOST_CAME_BACK;
        }
        if (thread != NULL) {
            PostThreadMessageA(other_id, WM_QUIT, 0, 0);
            WaitForSingleObject(thread, 5000);
            CloseHandle(thread);
        }
        if (restored(dd, front, back)) {
            checks |= APP_DDRAW_LOST_RESTORED;
        }
        if (plain_kept && plain != NULL && answers_are(answers_of(plain), DD_OK, DD_OK)) {
            checks |= APP_DDRAW_LOST_SYSTEM_KEPT;
        }
        if (mode_from_another(dd, front)) {
            checks |= APP_DDRAW_LOST_ANOTHER;
        }
        if (plain != NULL) {
            plain->lpVtbl->Release(plain);
        }
        if (window_gone(window, front, back)) {
            checks |= APP_DDRAW_LOST_WINDOW_GONE;
        }
        if (front->lpVtbl->Release(front) == 0 && dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK) {
            checks |= APP_DDRAW_LOST_ENDED;
        }
        if (stack_balanced) {
            checks |= APP_DDRAW_LOST_STACK_BALANCE;
        }
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
