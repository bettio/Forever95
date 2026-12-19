/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * FLIPDEMO.EXE, hand.shell's DirectDraw demo (C:\DX): the screen taken at
 * 800x600 in 16 bits and a chain with one back buffer, drawn every frame
 * with Blt's fills and through Lock, then flipped at the refresh's pace
 * (ADR-488). Esc ends it and puts the desktop's mode back. Another window
 * in front loses the chain (ADR-489); coming back to the demo sets its mode
 * again and restores the chain.
 *
 * With /test it draws thirty frames and ends by itself, for ddraw.demo,
 * reporting through its exit status as every fixture does.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);

#define WIDTH 800L
#define HEIGHT 600L
#define BARS 8L
#define BAR_HEIGHT 400L
#define STRIP_TOP 420L
#define STRIP_BAND 40L
#define BOX 64L
#define TEST_FRAMES 30UL
/* How long a lost demo sleeps between looks at whether it is in front again. */
#define LOST_NAP_MS 50UL

static const WORD bar_colours[BARS] = {0x7FFF, 0x7FE0, 0x03FF, 0x03E0,
                                       0x7C1F, 0x7C00, 0x001F, 0x4210};

static IDirectDraw *dd;
static IDirectDrawSurface *front;
static IDirectDrawSurface *back;
static HWND window;
static int quitting;
static int lost;
static long box_x = 40;
static long box_y = 40;
static long step_x = 3;
static long step_y = 2;

static void zero(void *at, unsigned long count)
{
    unsigned char *byte = (unsigned char *) at;

    while (count-- > 0) {
        *byte++ = 0;
    }
}

static int is_test_run(void)
{
    const char *line = GetCommandLineA();

    for (; line != NULL && *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 't' && line[2] == 'e' && line[3] == 's' &&
            line[4] == 't') {
            return 1;
        }
    }
    return 0;
}

static LRESULT WINAPI procedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_KEYDOWN && wParam == VK_ESCAPE) {
        quitting = 1;
        return 0;
    }
    if (message == WM_CLOSE) {
        quitting = 1;
        return 0;
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static HWND make_window(void)
{
    WNDCLASSA wc;
    HWND made;

    zero(&wc, sizeof(wc));
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "FlipDemo";
    RegisterClassA(&wc);
    made = CreateWindowExA(0, "FlipDemo", "DirectDraw demo", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480,
                           NULL, NULL, wc.hInstance, NULL);
    SetForegroundWindow(made);
    ShowCursor(FALSE);
    return made;
}

static HRESULT fill(long left, long top, long right, long bottom, WORD colour)
{
    DDBLTFX fx;
    RECT part;

    zero(&fx, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = colour;
    part.left = left;
    part.top = top;
    part.right = right;
    part.bottom = bottom;
    return back->lpVtbl->Blt(back, &part, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
}

/* Four bands, red, green, blue and grey, each a ramp moving along by @p frame. */
static HRESULT strip(unsigned long frame)
{
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    answer = back->lpVtbl->Lock(back, NULL, &desc, DDLOCK_WAIT, NULL);
    if (answer != DD_OK) {
        return answer;
    }
    for (long y = 0; y < 4 * STRIP_BAND; y++) {
        WORD *row = (WORD *) ((BYTE *) desc.lpSurface + (STRIP_TOP + y) * desc.lPitch);
        long band = y / STRIP_BAND;

        for (long x = 0; x < WIDTH; x++) {
            WORD level = (WORD) ((((unsigned long) x + frame * 4UL) % (unsigned long) WIDTH) * 32UL /
                                 (unsigned long) WIDTH);
            WORD colour = band == 0   ? (WORD) (level << 10)
                          : band == 1 ? (WORD) (level << 5)
                          : band == 2 ? level
                                      : (WORD) ((level << 10) | (level << 5) | level);

            row[x] = colour;
        }
    }
    return back->lpVtbl->Unlock(back, NULL);
}

static void move_box(void)
{
    box_x += step_x;
    box_y += step_y;
    if (box_x < 0 || box_x > WIDTH - BOX) {
        step_x = -step_x;
        box_x += 2 * step_x;
    }
    if (box_y < 0 || box_y > HEIGHT - BOX) {
        step_y = -step_y;
        box_y += 2 * step_y;
    }
}

static HRESULT draw(unsigned long frame)
{
    HRESULT answer = fill(0, 0, WIDTH, HEIGHT, 0x0008);

    for (long bar = 0; bar < BARS && answer == DD_OK; bar++) {
        answer = fill(bar * (WIDTH / BARS), 0, (bar + 1) * (WIDTH / BARS), BAR_HEIGHT,
                      bar_colours[bar]);
    }
    if (answer == DD_OK) {
        answer = strip(frame);
    }
    if (answer == DD_OK) {
        move_box();
        answer = fill(box_x, box_y, box_x + BOX, box_y + BOX, bar_colours[(frame / 30UL) % BARS]);
    }
    if (answer == DD_OK) {
        answer = front->lpVtbl->Flip(front, NULL, DDFLIP_WAIT);
    }
    return answer;
}

static int take_screen(void)
{
    DDSURFACEDESC desc;
    DDSCAPS caps;

    if (DirectDrawCreate(NULL, &dd, NULL) != DD_OK || dd == NULL ||
        dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) !=
            DD_OK ||
        dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) != DD_OK) {
        return 0;
    }
    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.dwBackBufferCount = 1;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    if (dd->lpVtbl->CreateSurface(dd, &desc, &front, NULL) != DD_OK || front == NULL) {
        return 0;
    }
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    return front->lpVtbl->GetAttachedSurface(front, &caps, &back) == DD_OK && back != NULL;
}

/* Back in front after a loss: the window shown again, the mode set again, the chain restored. */
static void come_back(void)
{
    if (GetForegroundWindow() != window) {
        return;
    }
    if (IsIconic(window)) {
        ShowWindow(window, SW_RESTORE);
    }
    if (dd->lpVtbl->SetDisplayMode(dd, WIDTH, HEIGHT, 16) == DD_OK &&
        front->lpVtbl->Restore(front) == DD_OK) {
        lost = 0;
    }
}

static int give_screen_back(void)
{
    int ended = 1;

    if (back != NULL) {
        back->lpVtbl->Release(back);
    }
    if (front != NULL) {
        ended = front->lpVtbl->Release(front) == 0;
    }
    if (dd != NULL) {
        ended = ended && dd->lpVtbl->RestoreDisplayMode(dd) == DD_OK &&
                dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_NORMAL) == DD_OK &&
                dd->lpVtbl->Release(dd) == 0;
    }
    return ended;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long frames = 0;
    unsigned long wanted = is_test_run() ? TEST_FRAMES : 0;
    int failed = 0;

    window = make_window();
    if (window != NULL && take_screen()) {
        checks |= APP_DDRAW_DEMO_STARTED;
        while (!quitting && (wanted == 0 || frames < wanted)) {
            MSG message;

            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
            if (lost) {
                come_back();
                if (lost) {
                    Sleep(LOST_NAP_MS);
                }
                continue;
            }
            switch (draw(frames)) {
            case DD_OK:
                frames++;
                break;
            case DDERR_SURFACELOST:
                lost = 1;
                break;
            default:
                failed = 1;
                quitting = 1;
                break;
            }
        }
        if (!failed && frames == wanted) {
            checks |= APP_DDRAW_DEMO_DRAWN;
        }
    }
    if (give_screen_back()) {
        checks |= APP_DDRAW_DEMO_ENDED;
    }
    if (window != NULL) {
        DestroyWindow(window);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
