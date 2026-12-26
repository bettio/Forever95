/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.dc: the DC a surface hands out through our DDRAW.DLL, as Windows 95
 * with DirectX 3 has it (Q124DC): one at a time, the surface locked while a
 * program has it and never moved; GDI's colours given the nearest index of
 * the surface's palette, or of the primary's where it has none, and every
 * pixel it does not draw left with its own index.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) int WINAPI ShowCursor(BOOL bShow);
__declspec(dllimport) DWORD WINAPI SetPixel(HDC hdc, int x, int y, DWORD color);
__declspec(dllimport) DWORD WINAPI GetPixel(HDC hdc, int x, int y);
__declspec(dllimport) DWORD WINAPI SetTextColor(HDC hdc, DWORD color);
__declspec(dllimport) DWORD WINAPI GetTextColor(HDC hdc);
__declspec(dllimport) int WINAPI SetBkMode(HDC hdc, int mode);

#define WIDTH 640
#define HEIGHT 480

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
    wc.lpszClassName = "DdrawDc";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawDc", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL,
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

/* The colour of an index: red by its low three bits, green by the next, blue by the last. */
static DWORD colour_of(DWORD index)
{
    return ((index & 7) * 36) | ((((index >> 3) & 7) * 36) << 8) | (((index >> 6) * 85) << 16);
}

static IDirectDrawPalette *palette_made(IDirectDraw *dd, int turned)
{
    static PALETTEENTRY table[256];
    IDirectDrawPalette *palette = NULL;
    HRESULT answer;

    for (DWORD index = 0; index < 256; index++) {
        DWORD colour = colour_of(turned ? 255 - index : index);

        table[index].peRed = (BYTE) colour;
        table[index].peGreen = (BYTE) (colour >> 8);
        table[index].peBlue = (BYTE) (colour >> 16);
        table[index].peFlags = 0;
    }
    /* Two indexes of one colour, which a drawing beside them must not mix up. */
    table[turned ? 255 - 0x31 : 0x31] = table[turned ? 255 - 0x12 : 0x12];
    BALANCED(answer = dd->lpVtbl->CreatePalette(dd, 0x44, table, &palette, NULL));
    return answer == DD_OK ? palette : NULL;
}

static HRESULT get_dc(IDirectDrawSurface *surface, HDC *dc)
{
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->GetDC(surface, dc));
    return answer;
}

static HRESULT release_dc(IDirectDrawSurface *surface, HDC dc)
{
    HRESULT answer;

    BALANCED(answer = surface->lpVtbl->ReleaseDC(surface, dc));
    return answer;
}

/* One DC at a time, no lock and no blit meanwhile; any DC gives it back. */
static int busy(IDirectDrawSurface *surface)
{
    HDC dc = NULL;
    HDC second = NULL;
    LONG pitch;
    BYTE *before = locked(surface, NULL, &pitch);
    BYTE *after;
    HRESULT answers[4];
    int fine;

    answers[0] = get_dc(surface, &dc);
    fine = before != NULL && answers[0] == DDERR_SURFACEBUSY && unlocked(surface) == DD_OK;
    answers[1] = get_dc(surface, &dc);
    answers[2] = get_dc(surface, &second);
    fine = fine && answers[1] == DD_OK && dc != NULL && answers[2] == DDERR_DCALREADYCREATED &&
           locked(surface, NULL, &pitch) == NULL && fill(surface, 0, 0, 4, 4, 1) == DDERR_SURFACEBUSY &&
           unlocked(surface) == DDERR_NOTLOCKED;
    answers[3] = release_dc(surface, (HDC) 0x1234);
    after = locked(surface, NULL, &pitch);
    return fine && answers[3] == DD_OK && release_dc(surface, dc) == DDERR_NODC &&
           after == before && unlocked(surface) == DD_OK;
}

/*
 * What GDI leaves: an exact colour its index, a near one the nearest, text
 * its colour's index alone over a ground of an index with a twin; and what a
 * program set in one DC is gone in the next.
 */
static int drawn(IDirectDrawSurface *surface, int turned)
{
    const DWORD turn = turned ? 0xFF : 0;
    HDC dc = NULL;
    LONG pitch;
    BYTE *pixels;
    DWORD text = 0;
    int others = 0;
    int ink = 0;
    int fine;

    fine = fill(surface, 0, 0, 64, 48, 0x31 ^ turn) == DD_OK && get_dc(surface, &dc) == DD_OK;
    if (!fine) {
        return 0;
    }
    fine = GetPixel(dc, 5, 5) == colour_of(0x12) && GetTextColor(dc) == 0;
    SetPixel(dc, 1, 0, colour_of(0x9C));
    SetPixel(dc, 2, 0, colour_of(0x9C) + 5);
    SetTextColor(dc, colour_of(0xC7));
    SetBkMode(dc, 1);
    TextOutA(dc, 8, 8, "Ink", 3);
    fine = release_dc(surface, dc) == DD_OK && fine;

    pixels = locked(surface, NULL, &pitch);
    if (pixels == NULL) {
        return 0;
    }
    fine = fine && pixels[0] == (0x31 ^ turn) && pixels[1] == (0x9C ^ turn) &&
           pixels[2] == (0x9C ^ turn) && pixels[3] == (0x31 ^ turn);
    for (LONG y = 1; y < 48; y++) {
        for (LONG x = 0; x < 64; x++) {
            BYTE is = pixels[y * pitch + x];

            ink += is == (0xC7 ^ turn);
            others += is != (0xC7 ^ turn) && is != (0x31 ^ turn);
        }
    }
    unlocked(surface);
    if (get_dc(surface, &dc) == DD_OK) {
        text = GetTextColor(dc);
        release_dc(surface, dc);
    }
    return fine && ink > 20 && others == 0 && text == 0;
}

/* Words and dwords have a DC too: a pixel drawn is the colour in the surface's own format. */
static int other_formats(IDirectDraw *dd)
{
    static const struct
    {
        DWORD bits;
        DWORD masks[3];
        DWORD value;
    } formats[] = {{16, {0x7C00, 0x03E0, 0x001F}, 0x7C1F},
                   {16, {0xF800, 0x07E0, 0x001F}, 0xF81F},
                   {24, {0xFF0000, 0xFF00, 0xFF}, 0xFF00FF},
                   {32, {0xFF0000, 0xFF00, 0xFF}, 0xFF00FF}};
    int fine = 1;

    for (int index = 0; index < 4; index++) {
        IDirectDrawSurface *surface = NULL;
        DDSURFACEDESC desc;
        HRESULT answer;
        HDC dc;
        LONG pitch;
        BYTE *pixels;
        DWORD value = 0;

        zero(&desc, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
        desc.dwWidth = 13;
        desc.dwHeight = 5;
        desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        desc.ddpfPixelFormat.dwSize = sizeof(desc.ddpfPixelFormat);
        desc.ddpfPixelFormat.dwFlags = DDPF_RGB;
        desc.ddpfPixelFormat.dwRGBBitCount = formats[index].bits;
        desc.ddpfPixelFormat.dwRBitMask = formats[index].masks[0];
        desc.ddpfPixelFormat.dwGBitMask = formats[index].masks[1];
        desc.ddpfPixelFormat.dwBBitMask = formats[index].masks[2];
        BALANCED(answer = dd->lpVtbl->CreateSurface(dd, &desc, &surface, NULL));
        if (answer != DD_OK || get_dc(surface, &dc) != DD_OK) {
            return 0;
        }
        SetPixel(dc, 12, 4, 0xFF00FF);
        fine = fine && release_dc(surface, dc) == DD_OK;
        pixels = locked(surface, NULL, &pitch);
        for (DWORD at = 0; pixels != NULL && at < formats[index].bits / 8; at++) {
            value |= (DWORD) pixels[4 * pitch + 12 * (LONG) (formats[index].bits / 8) + (LONG) at]
                     << (8 * at);
        }
        fine = fine && value == formats[index].value && pixels[0] == 0;
        unlocked(surface);
        surface->lpVtbl->Release(surface);
    }
    return fine;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDrawSurface *primary = NULL;
    IDirectDrawSurface *system = NULL;
    IDirectDrawPalette *straight = NULL;
    IDirectDrawPalette *turned = NULL;
    HWND window = make_window();
    HRESULT answers[4];
    HDC dc;

    if (DirectDrawCreate(NULL, &dd, NULL) == DD_OK && dd != NULL) {
        BALANCED(answers[0] = dd->lpVtbl->SetCooperativeLevel(
                     dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
        BALANCED(answers[1] = dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 8));
        straight = palette_made(dd, 0);
        turned = palette_made(dd, 1);
        if (answers[0] == DD_OK && answers[1] == DD_OK && straight != NULL && turned != NULL &&
            create(dd, DDSCAPS_PRIMARYSURFACE, 0, 0, &primary) == DD_OK &&
            create(dd, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY, 64, 48, &system) == DD_OK) {
            BALANCED(answers[2] = primary->lpVtbl->SetPalette(primary, straight));
            if (answers[2] == DD_OK) {
                checks |= APP_DDRAW_DC_MADE;
            }
        }
    }
    if ((checks & APP_DDRAW_DC_MADE) != 0) {
        if (busy(system)) {
            checks |= APP_DDRAW_DC_BUSY;
        }
        if (drawn(system, 0)) {
            checks |= APP_DDRAW_DC_BARE;
        }
        BALANCED(answers[3] = system->lpVtbl->SetPalette(system, turned));
        if (answers[3] == DD_OK && drawn(system, 1)) {
            checks |= APP_DDRAW_DC_SYSTEM;
        }
        if (busy(primary) && drawn(primary, 0)) {
            checks |= APP_DDRAW_DC_PRIMARY;
        }
        if (other_formats(dd)) {
            checks |= APP_DDRAW_DC_OTHER_FORMATS;
        }
        /* A surface that ends takes the DC a program never gave back. */
        answers[0] = get_dc(system, &dc);
        BALANCED(answers[1] = (HRESULT) system->lpVtbl->Release(system));
        BALANCED(answers[2] = (HRESULT) primary->lpVtbl->Release(primary));
        if (answers[0] == DD_OK && answers[1] == 0 && answers[2] == 0 &&
            straight->lpVtbl->Release(straight) == 0 && turned->lpVtbl->Release(turned) == 0) {
            checks |= APP_DDRAW_DC_ENDED;
        }
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    DestroyWindow(window);
    if (stack_balanced) {
        checks |= APP_DDRAW_DC_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
