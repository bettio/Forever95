/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.clipper: IDirectDrawClipper through our DDRAW.DLL, as Windows 95 with
 * DirectX 3 has it (Q123KEY): what a new one answers, a window's visible part
 * alone and with another window over it, a program's own list, and blits cut
 * to each on a 256-colour screen.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) int WINAPI ShowCursor(BOOL bShow);
__declspec(dllimport) HRESULT WINAPI DirectDrawCreateClipper(DWORD dwFlags,
                                                             IDirectDrawClipper **lplpDDClipper,
                                                             IUnknown *pUnkOuter);

#define WIDTH 640
#define HEIGHT 480
#define UNTOUCHED ((IDirectDrawClipper *) 0x51225122UL)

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
    wc.lpszClassName = "DdrawClipper";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawClipper", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL,
                             NULL, wc.hInstance, NULL);
    SetForegroundWindow(window);
    ShowCursor(FALSE);
    return window;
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
                    DWORD index)
{
    RECT part = {left, top, right, bottom};
    DDBLTFX fx;
    HRESULT answer;

    zero(&fx, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = index;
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

typedef struct ClipList
{
    RGNDATAHEADER header;
    RECT rects[8];
} ClipList;

static ClipList list;

static HRESULT list_of(IDirectDrawClipper *clipper, RECT *within)
{
    DWORD size = sizeof(list);
    HRESULT answer;

    zero(&list, sizeof(list));
    BALANCED(answer = clipper->lpVtbl->GetClipList(clipper, within, (RGNDATA *) &list, &size));
    return size == sizeof(list) ? answer : DDERR_GENERIC;
}

static int rect_is(const RECT *rect, LONG left, LONG top, LONG right, LONG bottom)
{
    return rect->left == left && rect->top == top && rect->right == right &&
           rect->bottom == bottom;
}

/*
 * Every pixel of the screen that @p inside and one of the list's rectangles
 * hold has one index, but those in @p hole, and every other 0.
 */
static int drawn_as(IDirectDrawSurface *primary, const RECT *inside, const RECT *hole, BYTE index)
{
    LONG pitch;
    BYTE *pixels = locked(primary, NULL, &pitch);
    int fine = pixels != NULL;

    for (LONG y = 0; fine && y < HEIGHT; y++) {
        for (LONG x = 0; fine && x < WIDTH; x++) {
            int in = x >= inside->left && x < inside->right && y >= inside->top &&
                     y < inside->bottom &&
                     !(hole != NULL && x >= hole->left && x < hole->right && y >= hole->top &&
                       y < hole->bottom);

            fine = pixels[y * pitch + x] == (in ? index : 0);
        }
    }
    return unlocked(primary) == DD_OK && fine;
}

static HRESULT set_clipper(IDirectDrawSurface *surface, IDirectDrawClipper *clipper)
{
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->SetClipper(surface, clipper));
    return answer;
}

static ULONG holders(IDirectDrawClipper *clipper)
{
    clipper->lpVtbl->AddRef(clipper);
    return clipper->lpVtbl->Release(clipper);
}

/* The surface's clipper is @p wanted, or none, with NULL handed out. */
static int clipper_is(IDirectDrawSurface *surface, IDirectDrawClipper *wanted)
{
    IDirectDrawClipper *got = UNTOUCHED;
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->GetClipper(surface, &got));
    if (wanted == NULL) {
        return answer == DDERR_NOCLIPPERATTACHED && got == NULL;
    }
    if (answer != DD_OK) {
        return 0;
    }
    got->lpVtbl->Release(got);
    return got == wanted;
}

/* A new clipper has no window and no list, and lets nothing be drawn. */
static int made(IDirectDraw *dd, IDirectDrawSurface *primary, IDirectDrawClipper **out)
{
    IDirectDrawClipper *clipper = UNTOUCHED;
    RECT nowhere = {0, 0, 0, 0};
    HWND window = (HWND) 1;
    BOOL changed = FALSE;
    HRESULT answers[4];

    BALANCED(answers[0] = dd->lpVtbl->CreateClipper(dd, 1, &clipper, NULL));
    if (answers[0] != DDERR_INVALIDPARAMS || clipper != NULL) {
        return 0;
    }
    BALANCED(answers[1] = dd->lpVtbl->CreateClipper(dd, 0, &clipper, NULL));
    if (answers[1] != DD_OK) {
        return 0;
    }
    *out = clipper;
    BALANCED(answers[2] = clipper->lpVtbl->GetHWnd(clipper, &window));
    BALANCED(answers[3] = clipper->lpVtbl->IsClipListChanged(clipper, &changed));
    return answers[2] == DD_OK && window == NULL && answers[3] == DD_OK && changed &&
           holders(clipper) == 1 && list_of(clipper, NULL) == DDERR_NOCLIPLIST &&
           clipper_is(primary, NULL) && set_clipper(primary, clipper) == DD_OK &&
           clipper_is(primary, clipper) && holders(clipper) == 2 &&
           fill(primary, 0, 0, 100, 100, 1) == DDERR_NOCLIPLIST &&
           drawn_as(primary, &nowhere, NULL, 0) &&
           clipper->lpVtbl->Initialize(clipper, dd, 0) == DDERR_ALREADYINITIALIZED;
}

/* The whole of a window over the screen; a fill past an edge is cut, where none without is. */
static int by_window(IDirectDrawSurface *primary, IDirectDrawClipper *clipper, HWND window)
{
    RECT part = {600, 450, 640, 480};
    RECT within = {10, 20, 30, 40};
    HWND held = NULL;
    DWORD size = 0;
    HRESULT answers[4];
    int fine;

    BALANCED(answers[0] = clipper->lpVtbl->SetHWnd(clipper, 1, window));
    BALANCED(answers[1] = clipper->lpVtbl->SetHWnd(clipper, 0, window));
    BALANCED(answers[2] = clipper->lpVtbl->GetHWnd(clipper, &held));
    BALANCED(answers[3] = clipper->lpVtbl->GetClipList(clipper, NULL, NULL, &size));
    fine = answers[0] == DDERR_INVALIDPARAMS && answers[1] == DD_OK && answers[2] == DD_OK &&
           held == window && answers[3] == DD_OK && size == sizeof(RGNDATAHEADER) + sizeof(RECT);
    fine = fine && list_of(clipper, NULL) == DD_OK && list.header.nCount == 1 &&
           rect_is(&list.header.rcBound, 0, 0, WIDTH, HEIGHT) &&
           rect_is(&list.rects[0], 0, 0, WIDTH, HEIGHT) && list_of(clipper, &within) == DD_OK &&
           list.header.nCount == 1 && rect_is(&list.rects[0], 10, 20, 30, 40);
    fine = fine && fill(primary, 600, 450, 700, 500, 2) == DD_OK &&
           drawn_as(primary, &part, NULL, 2) && fill(primary, 600, 450, 640, 480, 0) == DD_OK;
    fine = fine && fill(primary, 700, 500, 720, 520, 2) == DD_OK &&
           fill(primary, 9, 9, 9, 12, 2) == DDERR_INVALIDRECT;
    return fine;
}

/* A window over it leaves four pieces, and what is under that one is not drawn. */
static int covered(IDirectDrawSurface *primary, IDirectDrawClipper *clipper, const RECT *over)
{
    RECT all = {50, 60, 400, 300};
    DWORD tight = sizeof(RGNDATAHEADER) + 3 * sizeof(RECT);
    HRESULT answer;

    BALANCED(answer = clipper->lpVtbl->GetClipList(clipper, NULL, (RGNDATA *) &list, &tight));
    return answer == DDERR_REGIONTOOSMALL &&
           tight == sizeof(RGNDATAHEADER) + 4 * sizeof(RECT) && list_of(clipper, NULL) == DD_OK &&
           list.header.nCount == 4 && rect_is(&list.header.rcBound, 0, 0, WIDTH, HEIGHT) &&
           rect_is(&list.rects[0], 0, 0, WIDTH, over->top) &&
           fill(primary, 50, 60, 400, 300, 3) == DD_OK && drawn_as(primary, &all, over, 3);
}

/* Copies and stretches put in each piece what the whole blit would have. */
static int copied(IDirectDraw *dd, IDirectDrawSurface *primary, IDirectDrawClipper *clipper,
                  const RECT *over)
{
    static BYTE whole[96 * 64];
    IDirectDrawSurface *source;
    IDirectDrawSurface *to;
    RECT place = {over->left - 40, over->top - 20, over->left + 56, over->top + 44};
    LONG pitch;
    BYTE *pixels;
    HRESULT answers[4];
    int fine = 1;

    if (create(dd, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, 40, 40, &source) != DD_OK ||
        create(dd, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, 96, 64, &to) != DD_OK) {
        return 0;
    }
    pixels = locked(source, NULL, &pitch);
    for (LONG at = 0; at < 40 * 40; at++) {
        pixels[at / 40 * pitch + at % 40] = (BYTE) (at * 7 + at / 40);
    }
    unlocked(source);
    BALANCED(answers[0] = to->lpVtbl->Blt(to, NULL, source, NULL, DDBLT_WAIT, NULL));
    pixels = locked(to, NULL, &pitch);
    for (LONG at = 0; at < 96 * 64; at++) {
        whole[at] = pixels[at / 96 * pitch + at % 96];
    }
    unlocked(to);

    fine = fill(primary, 0, 0, WIDTH, HEIGHT, 0) == DD_OK;
    BALANCED(answers[1] = primary->lpVtbl->Blt(primary, &place, source, NULL, DDBLT_WAIT, NULL));
    pixels = locked(primary, NULL, &pitch);
    for (LONG y = 0; y < 64; y++) {
        for (LONG x = 0; x < 96; x++) {
            int under = x >= 40 && y >= 20;
            BYTE is = pixels[(place.top + y) * pitch + place.left + x];

            fine = fine && is == (under ? 0 : whole[y * 96 + x]);
        }
    }
    unlocked(primary);
    BALANCED(answers[2] = primary->lpVtbl->BltFast(primary, 0, 0, source, NULL, DDBLTFAST_WAIT));

    /* The first copy again a step to the right, out of the screen itself. */
    BALANCED(answers[3] = to->lpVtbl->SetClipper(to, clipper));
    if (answers[3] == DD_OK) {
        RECT from = {0, 0, 90, 60};
        RECT moved = {3, 2, 93, 62};

        BALANCED(answers[3] = to->lpVtbl->Blt(to, &moved, to, &from, DDBLT_WAIT, NULL));
        pixels = locked(to, NULL, &pitch);
        for (LONG at = 0; at < 90 * 60; at++) {
            fine = fine && pixels[(at / 90 + 2) * pitch + at % 90 + 3] ==
                               whole[at / 90 * 96 + at % 90];
        }
        unlocked(to);
    }
    to->lpVtbl->Release(to);
    source->lpVtbl->Release(source);
    return fine && answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DDERR_UNSUPPORTED &&
           answers[3] == DD_OK && holders(clipper) == 2;
}

/* A program's own list of two pieces, in a clipper of no DirectDraw object's. */
static int listed(IDirectDrawSurface *primary)
{
    IDirectDrawClipper *clipper = NULL;
    ClipList own;
    RECT all = {90, 100, 170, 130};
    RECT between = {98, 100, 160, 130};
    HRESULT answers[4];
    int fine;

    BALANCED(answers[0] = DirectDrawCreateClipper(0, &clipper, NULL));
    if (answers[0] != DD_OK) {
        return 0;
    }
    zero(&own, sizeof(own));
    own.header.dwSize = sizeof(own.header);
    own.header.iType = RDH_RECTANGLES;
    own.header.nCount = 2;
    own.header.nRgnSize = 2 * sizeof(RECT);
    own.header.rcBound = all;
    own.rects[0] = all;
    own.rects[0].right = 98;
    own.rects[1] = all;
    own.rects[1].left = 160;
    BALANCED(answers[1] = clipper->lpVtbl->SetClipList(clipper, (RGNDATA *) &own, 0));
    fine = answers[1] == DD_OK && list_of(clipper, NULL) == DD_OK && list.header.nCount == 2 &&
           rect_is(&list.header.rcBound, 90, 100, 170, 130) &&
           rect_is(&list.rects[0], 90, 100, 98, 130) &&
           set_clipper(primary, NULL) == DD_OK && fill(primary, 0, 0, WIDTH, HEIGHT, 0) == DD_OK &&
           set_clipper(primary, clipper) == DD_OK && fill(primary, 0, 0, WIDTH, HEIGHT, 7) == DD_OK &&
           drawn_as(primary, &all, &between, 7);
    BALANCED(answers[2] = clipper->lpVtbl->SetClipList(clipper, NULL, 0));
    fine = fine && answers[2] == DD_OK && fill(primary, 0, 0, 9, 9, 7) == DDERR_NOCLIPLIST;
    /* The surface holds the last of it. */
    fine = fine && clipper->lpVtbl->Release(clipper) == 1 && clipper_is(primary, clipper);
    BALANCED(answers[3] = clipper->lpVtbl->GetClipList(clipper, NULL, NULL, NULL));
    return fine && answers[3] == DDERR_INVALIDPARAMS && set_clipper(primary, NULL) == DD_OK;
}

static int refused(IDirectDraw *dd, IDirectDrawSurface *primary, IDirectDrawClipper *clipper)
{
    HRESULT answers[3];

    BALANCED(answers[0] = clipper->lpVtbl->SetHWnd(clipper, 0, (HWND) 0x7777));
    zero(&list, sizeof(list));
    BALANCED(answers[1] = clipper->lpVtbl->SetClipList(clipper, (RGNDATA *) &list, 0));
    BALANCED(answers[2] = primary->lpVtbl->SetClipper(primary, (IDirectDrawClipper *) dd));
    return answers[0] == DDERR_INVALIDPARAMS && answers[1] == DDERR_INVALIDPARAMS &&
           answers[2] == DDERR_INVALIDPARAMS && clipper_is(primary, NULL) &&
           set_clipper(primary, NULL) == DDERR_NOCLIPPERATTACHED &&
           fill(primary, 600, 450, 700, 500, 5) == DDERR_INVALIDRECT;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *primary = NULL;
    IDirectDrawClipper *clipper = NULL;
    RECT over = {100, 100, 200, 180};
    HWND window = make_window();
    HWND above;
    HRESULT answers[3];

    if (DirectDrawCreate(NULL, &dd, NULL) == DD_OK && dd != NULL) {
        BALANCED(answers[0] = dd->lpVtbl->SetCooperativeLevel(
                     dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
        BALANCED(answers[1] = dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 8));
        if (answers[0] == DD_OK && answers[1] == DD_OK &&
            create(dd, DDSCAPS_PRIMARYSURFACE, 0, 0, &primary) == DD_OK &&
            made(dd, primary, &clipper)) {
            checks |= APP_DDRAW_CLIPPER_MADE;
        }
    }
    if ((checks & APP_DDRAW_CLIPPER_MADE) != 0) {
        if (by_window(primary, clipper, window)) {
            checks |= APP_DDRAW_CLIPPER_WINDOW;
        }
        above = CreateWindowExA(WS_EX_TOPMOST, "DdrawClipper", "", WS_POPUP | WS_VISIBLE, over.left,
                                over.top, over.right - over.left, over.bottom - over.top, window,
                                NULL, GetModuleHandleA(NULL), NULL);
        if (covered(primary, clipper, &over)) {
            checks |= APP_DDRAW_CLIPPER_COVERED;
        }
        if (copied(dd, primary, clipper, &over)) {
            checks |= APP_DDRAW_CLIPPER_COPIED;
        }
        DestroyWindow(above);
        if (listed(primary)) {
            checks |= APP_DDRAW_CLIPPER_LISTED;
        }
        if (refused(dd, primary, clipper)) {
            checks |= APP_DDRAW_CLIPPER_REFUSED;
        }
        /* A surface that ends lets go of its clipper. */
        answers[0] = set_clipper(primary, clipper);
        BALANCED(answers[1] = (HRESULT) primary->lpVtbl->Release(primary));
        if (answers[0] == DD_OK && answers[1] == 0 && clipper->lpVtbl->Release(clipper) == 0) {
            checks |= APP_DDRAW_CLIPPER_ENDED;
        }
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    DestroyWindow(window);
    if (stack_balanced) {
        checks |= APP_DDRAW_CLIPPER_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
