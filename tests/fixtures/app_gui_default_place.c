/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Where CW_USEDEFAULT puts windows, and MessageBoxA its box, when a taskbar
 * leaves the other windows 640x452 (run 11's SHOTSV4, SHOTSV5 and Q98SHLE):
 * 480 wide and three quarters of the work area less 18 high, 321; five
 * places, 0 to 88, then 0 again; a box of one line at 272,198,376,298 and of
 * four at 272,179,376,318, centred on the work area's middle. With the whole
 * screen again the windows are 342 high and the box sits at 211, as before.
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                               const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                         unsigned int uiParam, void *pvParam,
                                                         unsigned int fWinIni);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define CW_USEDEFAULT ((int) 0x80000000)
#define COLOR_WINDOW 5
#define WM_CLOSE 0x0010U
#define MB_OK 0x00000000U
#define SPI_SETWORKAREA 0x002FU

#define WINDOWS 6
#define BOX_CAPTION "Q98 box"
#define WAIT_MS 5000UL
#define POLL_MS 20UL

static const RECT taskbar_work = {0, 0, 640, 452};
static volatile RECT box_seen;
static volatile int box_found;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int is_rect(RECT rect, long left, long top, long right, long bottom)
{
    return rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

/* The box is read from another thread while MessageBoxA waits, then closed. */
static unsigned long __stdcall box_reader(void *parameter)
{
    (void) parameter;
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *box = FindWindowA("#32770", BOX_CAPTION);

        if (box != 0 && IsWindowVisible(box)) {
            RECT rect;

            GetWindowRect(box, &rect);
            box_seen.left = rect.left;
            box_seen.top = rect.top;
            box_seen.right = rect.right;
            box_seen.bottom = rect.bottom;
            box_found = 1;
            PostMessageA(box, WM_CLOSE, 0, 0);
            return 0;
        }
        Sleep(POLL_MS);
    }

    return 1;
}

static RECT box_rect(void *owner, const char *text)
{
    unsigned long id = 0;
    void *reader;
    RECT none = {0, 0, 0, 0};

    box_found = 0;
    reader = CreateThread(0, 0, box_reader, 0, 0, &id);
    MessageBoxA(owner, text, BOX_CAPTION, MB_OK);
    WaitForSingleObject(reader, WAIT_MS);
    CloseHandle(reader);
    if (!box_found) {
        return none;
    }

    RECT seen = {box_seen.left, box_seen.top, box_seen.right, box_seen.bottom};

    return seen;
}

/* Six windows: five places 22 apart, the sixth back at 0,0; each 480x321. */
static int taskbar_places(void)
{
    void *windows[WINDOWS];
    int right = 1;

    for (int index = 0; index < WINDOWS; index++) {
        RECT rect;
        long place = (index % 5) * 22;

        windows[index] =
            CreateWindowExA(0, "F95_PLACE", "placed", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0,
                            CW_USEDEFAULT, 0, 0, 0, GetModuleHandleA(0), 0);
        if (windows[index] == 0 || !GetWindowRect(windows[index], &rect) ||
            !is_rect(rect, place, place, place + 480, place + 321)) {
            right = 0;
        }
    }
    for (int index = 0; index < WINDOWS; index++) {
        DestroyWindow(windows[index]);
    }

    return right;
}

/* Q98SHLE's rectangles: one line and four, owned or not (Q98SHLE o1, o4, n1). */
static int taskbar_boxes(void *owner)
{
    RECT one = box_rect(owner, "Q98 line one.");
    RECT four =
        box_rect(owner, "Q98 line one.\nQ98 line two.\nQ98 line three.\nQ98 line four.");
    RECT ownerless = box_rect(0, "Q98 line one.");

    return is_rect(one, 272, 198, 376, 298) && is_rect(four, 272, 179, 376, 318) &&
           is_rect(ownerless, 272, 198, 376, 298);
}

/*
 * Back to the whole screen: a window 342 high again, and a box of one line
 * where Q97USER3 had it, at 211 (Q97USER3 own).
 */
static unsigned long check_whole_screen(void *owner, int places, int boxes)
{
    void *window;
    RECT rect = {0, 0, 0, 0};
    RECT box;
    unsigned long checks = 0;

    SystemParametersInfoA(SPI_SETWORKAREA, 0, 0, 0);
    window = CreateWindowExA(0, "F95_PLACE", "whole", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0,
                             CW_USEDEFAULT, 0, 0, 0, GetModuleHandleA(0), 0);
    GetWindowRect(window, &rect);
    DestroyWindow(window);
    box = box_rect(owner, "Q98 line one.");

    if (places && rect.bottom - rect.top == 342) {
        checks |= APP_DEFAULT_PLACE_PLACES;
    }
    if (boxes && is_rect(box, 272, 211, 376, 311)) {
        checks |= APP_DEFAULT_PLACE_BOX;
    }

    return checks;
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    unsigned long checks = 0;
    void *owner;

    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) (COLOR_WINDOW + 1);
    wc.lpszClassName = "F95_PLACE";
    RegisterClassA(&wc);

    SystemParametersInfoA(SPI_SETWORKAREA, 0, (void *) &taskbar_work, 0);
    /* One window that stays, so the count runs on as it does under a shell. */
    owner = CreateWindowExA(0, "F95_PLACE", "owner", 0x80000000UL, 30, 40, 10, 10, 0, 0,
                            GetModuleHandleA(0), 0);

    int places = taskbar_places();
    int boxes = taskbar_boxes(owner);

    checks |= check_whole_screen(owner, places, boxes);

    DestroyWindow(owner);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
