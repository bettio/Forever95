/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.mode: exclusive mode and the display's mode through our DDRAW.DLL
 * (ADR-487), over the display driver on QEMU's standard card, as Windows 95
 * with DirectX 6 does them (Q106FULL): the exclusive level covers the screen
 * with its window, topmost; SetDisplayMode sets 800x600 at 16 bits, 5:5:5,
 * and sizes the window to it; the normal level keeps the mode and takes the
 * window out of the topmost band; RestoreDisplayMode, or the object's end,
 * puts the desktop's mode back. Another process holding the level (a copy of
 * this program started with /hold) refuses it to ours with
 * DDERR_EXCLUSIVEMODEALREADYSET, as DirectX answers, until it lets go.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) BOOL WINAPI PostThreadMessageA(DWORD idThread, UINT Msg, WPARAM wParam,
                                                     LPARAM lParam);

#define DESKTOP_WIDTH 640L
#define DESKTOP_HEIGHT 480L
#define DESKTOP_BITS 32
#define GAME_WIDTH 800L
#define GAME_HEIGHT 600L
/* QEMU's standard VGA's memory, as its BIOS says. */
#define CARD_BYTES 0x01000000UL
#define HOLD_TAKEN "DdrawModeHeld"
#define HOLD_LET_GO "DdrawModeLetGo"
#define HOLD_WAIT_MS 10000UL
#define DX3_CAPS_WORDS (0x13CU / 4U)
#define WORD_VIDEO_TOTAL 15U
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define BITSPIXEL 12
#define RED_555 0x7C00UL
#define GREEN_555 0x03E0UL
#define BLUE_555 0x001FUL
#define RED_565 0xF800UL
/* A game's look at the screen's format: video memory, a 3D device, offscreen. */
#define PROBE_CAPS (DDSCAPS_VIDEOMEMORY | DDSCAPS_3DDEVICE | DDSCAPS_OFFSCREENPLAIN)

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
    wc.lpszClassName = "DdrawMode";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "DdrawMode", "", WS_POPUP | WS_VISIBLE, 40, 40, 240, 160, NULL,
                             NULL, wc.hInstance, NULL);
    SetForegroundWindow(window);
    return window;
}

/* The screen as GDI and the metrics say it is. */
static int screen_is(long width, long height, int bits)
{
    HDC dc = GetDC(NULL);
    int depth = GetDeviceCaps(dc, BITSPIXEL);

    ReleaseDC(NULL, dc);
    return GetSystemMetrics(SM_CXSCREEN) == width && GetSystemMetrics(SM_CYSCREEN) == height &&
           depth == bits;
}

/* The window at the screen's corner with a size, in the topmost band or not. */
static int window_is(HWND window, long width, long height, int topmost)
{
    RECT rect;
    LONG ex = GetWindowLongA(window, GWL_EXSTYLE);

    if (!GetWindowRect(window, &rect)) {
        return 0;
    }
    return rect.left == 0 && rect.top == 0 && rect.right == width && rect.bottom == height &&
           ((ex & (LONG) WS_EX_TOPMOST) != 0) == (topmost != 0);
}

static int level_covers(IDirectDraw *dd, HWND window)
{
    HRESULT answer;

    BALANCED(answer =
                 dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
    return answer == DD_OK && window_is(window, DESKTOP_WIDTH, DESKTOP_HEIGHT, 1) &&
           screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT, DESKTOP_BITS);
}

static HANDLE front_ready;

static int mode_set(IDirectDraw *dd, HWND window)
{
    HRESULT answer;

    BALANCED(answer = dd->lpVtbl->SetDisplayMode(dd, GAME_WIDTH, GAME_HEIGHT, 16));
    return answer == DD_OK && screen_is(GAME_WIDTH, GAME_HEIGHT, 16) &&
           window_is(window, GAME_WIDTH, GAME_HEIGHT, 1);
}

/* The window moved away first: SetDisplayMode places it over the new screen all the same. */
static int mode_set_moved(IDirectDraw *dd, HWND window)
{
    SetWindowPos(window, NULL, 10, 10, 300, 200, SWP_NOZORDER | SWP_NOACTIVATE);
    return mode_set(dd, window);
}

static HRESULT WINAPI keep_16_bits(DDSURFACEDESC *desc, void *context)
{
    if (desc->dwWidth == (DWORD) GAME_WIDTH && desc->dwHeight == (DWORD) GAME_HEIGHT &&
        desc->ddpfPixelFormat.dwRGBBitCount == 16) {
        *(DWORD *) context = desc->ddpfPixelFormat.dwRBitMask;
    }
    return DDENUMRET_OK;
}

/*
 * The mode as GetDisplayMode, the caps and a new surface see it: 5:5:5, where
 * the mode list still says 5:6:5, and video memory a 4 MiB card leaves.
 */
static int mode_described(IDirectDraw *dd)
{
    DDSURFACEDESC desc;
    DWORD caps[DX3_CAPS_WORDS];
    DWORD listed_red = 0;
    HRESULT answers[3];

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers[0] = dd->lpVtbl->GetDisplayMode(dd, &desc));
    BALANCED(answers[1] = dd->lpVtbl->EnumDisplayModes(dd, 0, NULL, &listed_red, keep_16_bits));
    zero(caps, sizeof(caps));
    caps[0] = sizeof(caps);
    BALANCED(answers[2] = dd->lpVtbl->GetCaps(dd, (DDCAPS *) caps, NULL));
    return answers[0] == DD_OK && desc.dwWidth == (DWORD) GAME_WIDTH &&
           desc.dwHeight == (DWORD) GAME_HEIGHT && desc.lPitch == GAME_WIDTH * 2 &&
           desc.ddpfPixelFormat.dwRGBBitCount == 16 && desc.ddpfPixelFormat.dwRBitMask == RED_555 &&
           desc.ddpfPixelFormat.dwGBitMask == GREEN_555 &&
           desc.ddpfPixelFormat.dwBBitMask == BLUE_555 && answers[1] == DD_OK &&
           listed_red == RED_565 && answers[2] == DD_OK &&
           caps[WORD_VIDEO_TOTAL] == CARD_BYTES - (DWORD) (GAME_WIDTH * GAME_HEIGHT * 2);
}

static int probe_is_555(IDirectDraw *dd)
{
    DDSURFACEDESC desc;
    DDPIXELFORMAT format;
    IDirectDrawSurface *probe = NULL;
    HRESULT answers[2];
    int fine;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.dwWidth = 16;
    desc.dwHeight = 16;
    desc.ddsCaps.dwCaps = PROBE_CAPS;
    BALANCED(answers[0] = dd->lpVtbl->CreateSurface(dd, &desc, &probe, NULL));
    if (answers[0] != DD_OK || probe == NULL) {
        return 0;
    }
    zero(&format, sizeof(format));
    format.dwSize = sizeof(format);
    BALANCED(answers[1] = probe->lpVtbl->GetPixelFormat(probe, &format));
    fine = answers[1] == DD_OK && format.dwRGBBitCount == 16 && format.dwRBitMask == RED_555 &&
           format.dwGBitMask == GREEN_555 && format.dwBBitMask == BLUE_555;
    probe->lpVtbl->Release(probe);
    return fine;
}

static int second_form(IDirectDraw2 *dd2, HWND window)
{
    HRESULT answer;

    BALANCED(answer = dd2->lpVtbl->SetDisplayMode(dd2, DESKTOP_WIDTH, DESKTOP_HEIGHT, 16, 0, 0));
    return answer == DD_OK && screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT, 16) &&
           window_is(window, DESKTOP_WIDTH, DESKTOP_HEIGHT, 1);
}

/*
 * Sizes and depths not listed, a refresh rate the list lacks, a flag, and an
 * object without exclusive mode change nothing.
 */
static int modes_refused(IDirectDraw *dd, IDirectDraw2 *dd2)
{
    IDirectDraw *other = NULL;
    HRESULT answers[6] = {DD_OK, DD_OK, DD_OK, DD_OK, DD_OK, DD_OK};

    BALANCED(answers[0] = dd->lpVtbl->SetDisplayMode(dd, 700, GAME_HEIGHT, 16));
    BALANCED(answers[1] = dd->lpVtbl->SetDisplayMode(dd, GAME_WIDTH, GAME_HEIGHT, 24));
    BALANCED(answers[2] = dd2->lpVtbl->SetDisplayMode(dd2, GAME_WIDTH, GAME_HEIGHT, 16, 75, 0));
    BALANCED(answers[3] = dd2->lpVtbl->SetDisplayMode(dd2, GAME_WIDTH, GAME_HEIGHT, 16, 0, 1));
    if (DirectDrawCreate(NULL, &other, NULL) == DD_OK && other != NULL) {
        BALANCED(answers[4] = other->lpVtbl->SetCooperativeLevel(other, NULL, DDSCL_NORMAL));
        BALANCED(answers[5] = other->lpVtbl->SetDisplayMode(other, GAME_WIDTH, GAME_HEIGHT, 16));
        other->lpVtbl->Release(other);
    }
    return answers[0] == DDERR_INVALIDMODE && answers[1] == DDERR_INVALIDMODE &&
           answers[2] == DDERR_INVALIDMODE && answers[3] == DDERR_INVALIDPARAMS &&
           answers[4] == DD_OK && answers[5] == DDERR_NOEXCLUSIVEMODE &&
           screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT, 16);
}

/* The normal level, without a window: the mode stays, the window leaves the topmost band. */
static int level_given_back(IDirectDraw *dd, HWND window)
{
    HRESULT answer;

    BALANCED(answer = dd->lpVtbl->SetCooperativeLevel(dd, NULL, DDSCL_NORMAL));
    return answer == DD_OK && screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT, 16) &&
           window_is(window, DESKTOP_WIDTH, DESKTOP_HEIGHT, 0);
}

/* Another thread's window, put in front: what takes the foreground from the program's. */
static DWORD WINAPI other(void *parameter)
{
    MSG msg;
    HWND front = CreateWindowExA(0, "DdrawMode", "Other", WS_POPUP | WS_VISIBLE, 20, 20, 200, 120,
                                 NULL, NULL, GetModuleHandleA(NULL), NULL);

    (void) parameter;
    SetForegroundWindow(front);
    SetEvent(front_ready);
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        DispatchMessageA(&msg);
    }
    DestroyWindow(front);
    return 0;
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

/*
 * With the screen given back, another thread's window in front loses
 * nothing: the kernel minimizes the window and puts the desktop's mode back
 * only for the screen's holder.
 */
static int not_held(HWND window)
{
    DWORD other_id = 0;
    HANDLE thread;
    int fine;

    front_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, other, NULL, 0, &other_id);
    if (front_ready == NULL || thread == NULL) {
        return 0;
    }
    WaitForSingleObject(front_ready, 5000);
    pump(25);
    fine = !IsIconic(window) && screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT, 16);
    PostThreadMessageA(other_id, WM_QUIT, 0, 0);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    CloseHandle(front_ready);
    SetForegroundWindow(window);
    pump(5);
    return fine;
}

static int mode_restored(IDirectDraw *dd)
{
    HRESULT answers[2];

    BALANCED(answers[0] = dd->lpVtbl->RestoreDisplayMode(dd));
    BALANCED(answers[1] = dd->lpVtbl->RestoreDisplayMode(dd));
    return answers[0] == DD_OK && answers[1] == DD_OK &&
           screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT, DESKTOP_BITS);
}

/*
 * An object's end with a mode set puts the desktop's back and leaves its
 * window in the topmost band. DirectX 6 left the window's size too; ours
 * places windows again at a mode's change, as ChangeDisplaySettingsA does,
 * which is the kernel's, not the DLL's.
 */
static int release_restores(HWND window)
{
    IDirectDraw *dd = NULL;
    int fine;

    if (DirectDrawCreate(NULL, &dd, NULL) != DD_OK || dd == NULL) {
        return 0;
    }
    fine = level_covers(dd, window) && mode_set(dd, window);
    dd->lpVtbl->Release(dd);
    return fine && screen_is(DESKTOP_WIDTH, DESKTOP_HEIGHT, DESKTOP_BITS) &&
           (GetWindowLongA(window, GWL_EXSTYLE) & (LONG) WS_EX_TOPMOST) != 0;
}

static int is_holder(void)
{
    const char *line = GetCommandLineA();

    for (; line != NULL && *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'h' && line[2] == 'o' && line[3] == 'l' &&
            line[4] == 'd') {
            return 1;
        }
    }
    return 0;
}

/* The copy started with /hold: it takes the level and keeps it until told to let go. */
static void hold_for_parent(void)
{
    HANDLE taken = CreateEventA(NULL, TRUE, FALSE, HOLD_TAKEN);
    HANDLE let_go = CreateEventA(NULL, TRUE, FALSE, HOLD_LET_GO);
    HWND window = make_window();
    IDirectDraw *dd = NULL;

    if (taken != NULL && let_go != NULL && window != NULL &&
        DirectDrawCreate(NULL, &dd, NULL) == DD_OK && dd != NULL &&
        dd->lpVtbl->SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK) {
        SetEvent(taken);
        WaitForSingleObject(let_go, HOLD_WAIT_MS);
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(0);
}

/*
 * Another process holding the exclusive level: ours is refused it with
 * DDERR_EXCLUSIVEMODEALREADYSET, and takes it once the other has let go.
 */
static int held_elsewhere(HWND window)
{
    static char command[] = "APP.EXE /hold";
    HANDLE taken = CreateEventA(NULL, TRUE, FALSE, HOLD_TAKEN);
    HANDLE let_go = CreateEventA(NULL, TRUE, FALSE, HOLD_LET_GO);
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    IDirectDraw *dd = NULL;
    HRESULT refused = DD_OK;
    HRESULT taken_after = DDERR_GENERIC;
    int started;

    zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    zero(&child, sizeof(child));
    started = taken != NULL && let_go != NULL && DirectDrawCreate(NULL, &dd, NULL) == DD_OK &&
              dd != NULL &&
              CreateProcessA("C:\\APP.EXE", command, NULL, NULL, FALSE, 0, NULL, NULL, &startup,
                             &child);
    if (started && WaitForSingleObject(taken, HOLD_WAIT_MS) == WAIT_OBJECT_0) {
        BALANCED(refused = dd->lpVtbl->SetCooperativeLevel(dd, window,
                                                           DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
    }
    if (let_go != NULL) {
        SetEvent(let_go);
    }
    if (started) {
        WaitForSingleObject(child.hProcess, HOLD_WAIT_MS);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
        SetForegroundWindow(window);
        BALANCED(taken_after = dd->lpVtbl->SetCooperativeLevel(dd, window,
                                                               DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    if (taken != NULL) {
        CloseHandle(taken);
    }
    if (let_go != NULL) {
        CloseHandle(let_go);
    }
    return refused == DDERR_EXCLUSIVEMODEALREADYSET && taken_after == DD_OK;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDraw2 *dd2 = NULL;
    HWND window;

    if (is_holder()) {
        hold_for_parent();
    }
    window = make_window();
    DirectDrawCreate(NULL, &dd, NULL);
    if (window != NULL && dd != NULL &&
        dd->lpVtbl->QueryInterface(dd, &iid_second, (void **) &dd2) == DD_OK) {
        if (level_covers(dd, window)) {
            checks |= APP_DDRAW_MODE_LEVEL;
        }
        if (mode_set_moved(dd, window)) {
            checks |= APP_DDRAW_MODE_SET;
        }
        if (mode_described(dd)) {
            checks |= APP_DDRAW_MODE_DESCRIBED;
        }
        if (probe_is_555(dd)) {
            checks |= APP_DDRAW_MODE_PROBE;
        }
        if (second_form(dd2, window)) {
            checks |= APP_DDRAW_MODE_SECOND_FORM;
        }
        if (modes_refused(dd, dd2)) {
            checks |= APP_DDRAW_MODE_REFUSED;
        }
        if (level_given_back(dd, window)) {
            checks |= APP_DDRAW_MODE_GIVEN_BACK;
        }
        if (not_held(window)) {
            checks |= APP_DDRAW_MODE_NOT_HELD;
        }
        if (mode_restored(dd)) {
            checks |= APP_DDRAW_MODE_RESTORED;
        }
        dd2->lpVtbl->Release(dd2);
        dd->lpVtbl->Release(dd);
        dd = NULL;
        if (release_restores(window)) {
            checks |= APP_DDRAW_MODE_RELEASED;
        }
        if (held_elsewhere(window)) {
            checks |= APP_DDRAW_MODE_HELD_ELSEWHERE;
        }
        if (stack_balanced) {
            checks |= APP_DDRAW_MODE_STACK_BALANCE;
        }
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
