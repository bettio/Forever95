/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.palette: DirectDraw's palettes through our DDRAW.DLL, as Windows 95
 * with DirectX 3 answers them (Q122PAL): the flags CreatePalette takes, the
 * entries it keeps for itself, who holds a palette, and a 256-colour chain on
 * the screen. The suite holds the screen after a flip and a change of some of
 * the front's entries with nothing drawn: the front's palette, not the back
 * buffer's, and the new colours.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) int WINAPI ShowCursor(BOOL bShow);
__declspec(dllimport) UINT WINAPI SetTimer(HWND hWnd, UINT nIDEvent, UINT uElapse, void *lpTimerFunc);
__declspec(dllimport) BOOL WINAPI KillTimer(HWND hWnd, UINT uIDEvent);

#define WIDTH 640UL
#define HEIGHT 480UL
#define CHAIN_CAPS (DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX)
#define BYTES_FORMAT (DDPF_PALETTEINDEXED8 | DDPF_RGB)
#define UNTOUCHED ((IDirectDrawPalette *) 0x51225122UL)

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
    wc.lpszClassName = "DdrawPalette";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawPalette", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL,
                             NULL, wc.hInstance, NULL);
    SetForegroundWindow(window);
    ShowCursor(FALSE);
    return window;
}

static PALETTEENTRY table[256];
static PALETTEENTRY read_back[256];

/* Every index a colour no other has; the second set is another. */
static void make_table(int second)
{
    for (int index = 0; index < 256; index++) {
        table[index].peRed = (BYTE) (second ? 255 - index : index);
        table[index].peGreen = (BYTE) (second ? index * 5 : 255 - index);
        table[index].peBlue = (BYTE) (second ? index : index * 3);
        table[index].peFlags = 0;
    }
}

static HRESULT make(IDirectDraw *dd, DWORD flags, PALETTEENTRY *entries, IDirectDrawPalette **out)
{
    HRESULT answer;

    *out = UNTOUCHED;
    BALANCED(answer = dd->lpVtbl->CreatePalette(dd, flags, entries, out, NULL));
    return answer;
}

static int entry_is(int index, BYTE red, BYTE green, BYTE blue)
{
    return read_back[index].peRed == red && read_back[index].peGreen == green &&
           read_back[index].peBlue == blue;
}

/* What each palette says of itself, and black and white at its ends but with ALLOW256. */
static int flags_taken(IDirectDraw *dd)
{
    static const struct
    {
        DWORD flags;
        DWORD caps;
        int ends_kept;
    } taken[] = {{0x04, 0x04, 1}, {0x44, 0x44, 0}, {0x4C, 0x44, 0}};
    int fine = 1;

    make_table(0);
    for (int index = 0; index < 3; index++) {
        IDirectDrawPalette *palette;
        DWORD caps = 0;
        HRESULT answers[2];

        if (make(dd, taken[index].flags, table, &palette) != DD_OK) {
            return 0;
        }
        BALANCED(answers[0] = palette->lpVtbl->GetCaps(palette, &caps));
        BALANCED(answers[1] = palette->lpVtbl->GetEntries(palette, 0, 0, 256, read_back));
        fine = fine && answers[0] == DD_OK && answers[1] == DD_OK && caps == taken[index].caps &&
               entry_is(1, 1, 254, 3) && entry_is(254, 254, 1, 0xFA);
        if (taken[index].ends_kept) {
            fine = fine && entry_is(0, 0, 0, 0) && entry_is(255, 255, 255, 255);
        } else {
            fine = fine && entry_is(0, 0, 255, 0) && entry_is(255, 255, 0, 0xFD);
        }
        fine = fine && palette->lpVtbl->Release(palette) == 0;
    }
    return fine;
}

static int flags_refused(IDirectDraw *dd, IDirectDraw *with_no_level)
{
    static const DWORD refused[] = {0x00, 0x14, 0x40, 0x41, 0x05};
    IDirectDrawPalette *palette;
    int fine = 1;

    for (int index = 0; index < 5; index++) {
        fine = fine && make(dd, refused[index], table, &palette) == DDERR_INVALIDPARAMS &&
               palette == NULL;
    }
    fine = fine && make(with_no_level, 0x44, table, &palette) == DDERR_NOCOOPERATIVELEVELSET;
    fine = fine && make(dd, 0x04, NULL, &palette) == DD_OK && palette->lpVtbl->Release(palette) == 0;
    /* A palette of sixteen has no more, and no surface of ours takes it. */
    if (make(dd, 0x01, table, &palette) != DD_OK) {
        return 0;
    }
    fine = fine &&
           palette->lpVtbl->GetEntries(palette, 0, 0, 256, read_back) == DDERR_INVALIDPARAMS &&
           palette->lpVtbl->GetEntries(palette, 0, 0, 16, read_back) == DD_OK &&
           entry_is(15, 15, 240, 45);
    palette->lpVtbl->Release(palette);
    return fine;
}

static int ranges(IDirectDrawPalette *palette)
{
    HRESULT answers[6];

    BALANCED(answers[0] = palette->lpVtbl->SetEntries(palette, 0, 250, 7, table));
    BALANCED(answers[1] = palette->lpVtbl->SetEntries(palette, 0, 0, 0, table));
    BALANCED(answers[2] = palette->lpVtbl->SetEntries(palette, 1, 0, 1, table));
    BALANCED(answers[3] = palette->lpVtbl->GetEntries(palette, 0, 250, 7, read_back));
    BALANCED(answers[4] = palette->lpVtbl->Initialize(palette, NULL, 0, table));
    BALANCED(answers[5] = palette->lpVtbl->SetEntries(palette, 0, 250, 6, table + 250));
    return answers[0] == DDERR_INVALIDPARAMS && answers[1] == DDERR_INVALIDPARAMS &&
           answers[2] == DDERR_INVALIDPARAMS && answers[3] == DDERR_INVALIDPARAMS &&
           answers[4] == DDERR_ALREADYINITIALIZED && answers[5] == DD_OK;
}

static ULONG holders(IDirectDrawPalette *palette)
{
    palette->lpVtbl->AddRef(palette);
    return palette->lpVtbl->Release(palette);
}

static HRESULT set(IDirectDrawSurface *surface, IDirectDrawPalette *palette)
{
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->SetPalette(surface, palette));
    return answer;
}

/* The palette a surface answers with, let go of again; UNTOUCHED when it answers an error. */
static IDirectDrawPalette *palette_on(IDirectDrawSurface *surface)
{
    IDirectDrawPalette *palette = UNTOUCHED;
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->GetPalette(surface, &palette));
    if (answer == DDERR_NOPALETTEATTACHED) {
        return palette;
    }
    if (answer != DD_OK || palette == NULL || palette == UNTOUCHED) {
        return UNTOUCHED;
    }
    palette->lpVtbl->Release(palette);
    return palette;
}

static IDirectDrawSurface *surface_made(IDirectDraw *dd, DWORD caps, DWORD backs)
{
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | (backs != 0 ? DDSD_BACKBUFFERCOUNT : DDSD_WIDTH | DDSD_HEIGHT);
    desc.dwBackBufferCount = backs;
    desc.dwWidth = backs != 0 ? 0 : 64;
    desc.dwHeight = backs != 0 ? 0 : 8;
    desc.ddsCaps.dwCaps = caps;
    BALANCED(answer = dd->lpVtbl->CreateSurface(dd, &desc, &surface, NULL));
    return answer == DD_OK ? surface : NULL;
}

static int of_bytes(IDirectDrawSurface *surface, LONG pitch)
{
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answer = surface->lpVtbl->GetSurfaceDesc(surface, &desc));
    return answer == DD_OK && desc.lPitch == pitch &&
           desc.ddpfPixelFormat.dwFlags == BYTES_FORMAT &&
           desc.ddpfPixelFormat.dwRGBBitCount == 8;
}

/* A surface holds its palette once, and each surface has its own. */
static int held(IDirectDrawSurface *front, IDirectDrawSurface *back, IDirectDrawSurface *system,
                IDirectDrawPalette *first, IDirectDrawPalette *second)
{
    int fine = palette_on(front) == NULL && palette_on(system) == NULL && holders(first) == 1;

    fine = fine && set(front, first) == DD_OK && holders(first) == 2 && palette_on(front) == first;
    fine = fine && palette_on(back) == NULL;
    fine = fine && set(front, first) == DD_OK && holders(first) == 2;
    fine = fine && set(system, first) == DD_OK && holders(first) == 3;
    fine = fine && set(system, NULL) == DD_OK && holders(first) == 2 && palette_on(system) == NULL;
    fine = fine && set(system, NULL) == DDERR_NOPALETTEATTACHED;
    fine = fine && set(back, second) == DD_OK && holders(second) == 2;
    return fine;
}

/*
 * A ramp drawn in the back buffer and flipped, then sixteen of the front's
 * entries made blue: palettes stay with their surfaces, whatever memory they
 * have.
 */
static int shown(IDirectDrawSurface *front, IDirectDrawSurface *back, IDirectDrawPalette *first,
                 IDirectDrawPalette *second)
{
    DDSURFACEDESC desc;
    HRESULT answers[4];

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers[0] = back->lpVtbl->Lock(back, NULL, &desc, DDLOCK_WAIT, NULL));
    if (answers[0] != DD_OK) {
        return 0;
    }
    for (DWORD y = 0; y < HEIGHT; y++) {
        for (DWORD x = 0; x < WIDTH; x++) {
            ((BYTE *) desc.lpSurface)[y * (DWORD) desc.lPitch + x] = (BYTE) (x * 2 / 5);
        }
    }
    BALANCED(answers[1] = back->lpVtbl->Unlock(back, NULL));
    BALANCED(answers[2] = front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT));
    for (int index = 0; index < 16; index++) {
        table[index].peRed = 0;
        table[index].peGreen = 0;
        table[index].peBlue = 255;
    }
    BALANCED(answers[3] = first->lpVtbl->SetEntries(first, 0, 100, 16, table));
    return answers[1] == DD_OK && answers[2] == DD_OK && answers[3] == DD_OK &&
           palette_on(front) == first && palette_on(back) == second;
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

/* A surface lets go of its palette as it ends, and the palette outlives it. */
static int ended(IDirectDraw *dd, IDirectDrawSurface *front, IDirectDrawSurface *back,
                 IDirectDrawPalette *first, IDirectDrawPalette *second)
{
    int fine = set(front, second) == DD_OK && holders(first) == 1 && holders(second) == 3;

    back->lpVtbl->Release(back);
    front->lpVtbl->Release(front);
    fine = fine && holders(second) == 1;
    fine = fine && first->lpVtbl->Release(first) == 0 && second->lpVtbl->Release(second) == 0;
    fine = fine && dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK;
    return fine;
}

/* At a mode with no palette, a surface takes none. */
static int none_at_16_bits(IDirectDraw *dd)
{
    IDirectDrawPalette *palette = NULL;
    IDirectDrawSurface *words = NULL;
    int fine;

    if (dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) != DD_OK ||
        make(dd, 0x44, table, &palette) != DD_OK) {
        return 0;
    }
    words = surface_made(dd, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, 0);
    fine = words != NULL && set(words, palette) == DDERR_INVALIDPIXELFORMAT &&
           holders(palette) == 1;
    if (words != NULL) {
        words->lpVtbl->Release(words);
    }
    palette->lpVtbl->Release(palette);
    return fine;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDraw *other = NULL;
    IDirectDrawSurface *front = NULL;
    IDirectDrawSurface *back = NULL;
    IDirectDrawSurface *system = NULL;
    IDirectDrawPalette *first = NULL;
    IDirectDrawPalette *second = NULL;
    DDSCAPS caps = {DDSCAPS_BACKBUFFER};
    HWND window = make_window();
    HRESULT answers[2];

    if (DirectDrawCreate(NULL, &dd, NULL) == DD_OK && DirectDrawCreate(NULL, &other, NULL) == DD_OK) {
        BALANCED(answers[0] = dd->lpVtbl->SetCooperativeLevel(
                     dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
        if (flags_taken(dd)) {
            checks |= APP_DDRAW_PALETTE_FLAGS;
        }
        if (flags_refused(dd, other)) {
            checks |= APP_DDRAW_PALETTE_REFUSED;
        }
        if (none_at_16_bits(dd)) {
            checks |= APP_DDRAW_PALETTE_WORDS;
        }
        BALANCED(answers[1] = dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 8));
        front = surface_made(dd, CHAIN_CAPS, 1);
        system = surface_made(dd, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, 0);
        if (answers[0] == DD_OK && answers[1] == DD_OK && front != NULL && system != NULL &&
            front->lpVtbl->GetAttachedSurface(front, &caps, &back) == DD_OK &&
            of_bytes(front, 640) && of_bytes(back, 640) && of_bytes(system, 64)) {
            checks |= APP_DDRAW_PALETTE_MADE;
        }
    }
    make_table(0);
    if ((checks & APP_DDRAW_PALETTE_MADE) != 0 && make(dd, 0x44, table, &first) == DD_OK) {
        make_table(1);
        if (make(dd, 0x04, table, &second) == DD_OK &&
            held(front, back, system, first, second)) {
            checks |= APP_DDRAW_PALETTE_HELD;
        }
        make_table(0);
        if (ranges(first)) {
            checks |= APP_DDRAW_PALETTE_RANGES;
        }
        if (shown(front, back, first, second)) {
            checks |= APP_DDRAW_PALETTE_SHOWN;
        }
        hold_frame(window);
        system->lpVtbl->Release(system);
        if (ended(dd, front, back, first, second)) {
            checks |= APP_DDRAW_PALETTE_ENDED;
        }
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    if (other != NULL) {
        other->lpVtbl->Release(other);
    }
    DestroyWindow(window);
    if (stack_balanced) {
        checks |= APP_DDRAW_PALETTE_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
