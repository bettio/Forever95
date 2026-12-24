/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The minimize program: Q41MDIB's top-level window minimized and restored
 * again (mintop, restoretop), its messages held to the order and values
 * Windows 95 traced; then WM_QUERYOPEN refusing, a second window beside the
 * first, and a shell's ARW_HIDE (ADR-188). It reports in its exit status
 * (ADR-029).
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

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    void *hwnd;
    void *hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    unsigned int flags;
} WINDOWPOS;

typedef struct
{
    unsigned int length;
    unsigned int flags;
    unsigned int showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

typedef struct
{
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) unsigned int __stdcall ArrangeIconicWindows(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowPlacement(void *hWnd, WINDOWPLACEMENT *lpwndpl);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                int cx, int cy, unsigned int uFlags);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall ValidateRect(void *hWnd, const RECT *lpRect);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                         void *pvParam, unsigned int fWinIni);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_VISIBLE 0x10000000UL
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_ACTIVATE 0x0006U
#define WM_KILLFOCUS 0x0008U
#define WM_QUERYOPEN 0x0013U
#define WM_ACTIVATEAPP 0x001CU
#define WM_GETMINMAXINFO 0x0024U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_NCCALCSIZE 0x0083U
#define WM_NCACTIVATE 0x0086U
#define WM_SYSCOMMAND 0x0112U
#define SC_MINIMIZE 0xF020U
#define SW_HIDE 0
#define SIZE_MINIMIZED 1U
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define SM_ARRANGE 56
#define SPI_GETMINIMIZEDMETRICS 43U
#define SPI_SETMINIMIZEDMETRICS 44U
#define ARW_HIDE 8
#define GW_HWNDNEXT 2U
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOACTIVATE 0x0010U

void mainCRTStartup(void);

/* One message the frame or its child was sent, with what Q41MDIB traced of it. */
typedef struct
{
    unsigned int message;
    void *hwnd;
    unsigned int wparam;
    long lparam;
    WINDOWPOS position;
} Seen;

#define SEEN_CAPACITY 96

static Seen seen[SEEN_CAPACITY];
static unsigned int seen_count;
static long open_answer = 1;

/* The messages Q41MDIB's lines are held by here; the frame's paints and texts are left out. */
static int traced(unsigned int message)
{
    switch (message) {
    case WM_MOVE:
    case WM_SIZE:
    case WM_ACTIVATE:
    case WM_KILLFOCUS:
    case WM_QUERYOPEN:
    case WM_ACTIVATEAPP:
    case WM_GETMINMAXINFO:
    case WM_WINDOWPOSCHANGING:
    case WM_WINDOWPOSCHANGED:
    case WM_NCCALCSIZE:
    case WM_NCACTIVATE:
        return 1;
    default:
        return 0;
    }
}

/* The window that hides itself when it hears that it is minimized. */
static void *hiding;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (traced(message) && seen_count < SEEN_CAPACITY) {
        Seen *one = &seen[seen_count++];

        one->message = message;
        one->hwnd = hwnd;
        one->wparam = wparam;
        one->lparam = lparam;
        if (message == WM_WINDOWPOSCHANGING || message == WM_WINDOWPOSCHANGED) {
            one->position = *(const WINDOWPOS *) lparam;
        }
    }
    if (message == WM_QUERYOPEN) {
        return open_answer;
    }
    if (message == WM_SIZE && wparam == SIZE_MINIMIZED && hwnd == hiding) {
        ShowWindow(hwnd, SW_HIDE);
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *frame;
static void *button;

/* The messages since the last forget, as Q41MDIB's trace lists them for f and b. */
static int sequence_is(const unsigned int *messages, unsigned int count)
{
    unsigned int index;

    if (seen_count != count) {
        return 0;
    }
    for (index = 0; index < count; index++) {
        if (seen[index].message != messages[index]) {
            return 0;
        }
    }

    return 1;
}

static const Seen *first(unsigned int message)
{
    unsigned int index;

    for (index = 0; index < seen_count; index++) {
        if (seen[index].message == message && seen[index].hwnd == frame) {
            return &seen[index];
        }
    }

    return 0;
}

static unsigned int position_of(unsigned int message)
{
    unsigned int index;

    for (index = 0; index < seen_count; index++) {
        if (seen[index].message == message && seen[index].hwnd == frame) {
            return index;
        }
    }

    return SEEN_CAPACITY;
}

static int rect_is(void *window, long left, long top, long right, long bottom)
{
    RECT rect = {0, 0, 0, 0};

    return GetWindowRect(window, &rect) && rect.left == left && rect.top == top &&
           rect.right == right && rect.bottom == bottom;
}

static int position_is(const Seen *one, int x, int y, int cx, int cy, unsigned int flags)
{
    return one != 0 && one->position.x == x && one->position.y == y && one->position.cx == cx &&
           one->position.cy == cy && one->position.flags == flags;
}

static int arrange(int how)
{
    MINIMIZEDMETRICS metrics = {sizeof(metrics), 154, 0, 0, how};

    return SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
}

static int arranged(int how)
{
    MINIMIZEDMETRICS metrics = {sizeof(metrics), 0, 0, 0, -1};

    return SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0) &&
           metrics.iArrange == how && metrics.iWidth == 154 && GetSystemMetrics(SM_ARRANGE) == how;
}

/* Q41MDIB, mintop 00-33: f is b's frame, and nothing else of the program's is shown. */
static const unsigned int minimizing[] = {
    WM_KILLFOCUS,        WM_WINDOWPOSCHANGING, WM_GETMINMAXINFO, WM_NCCALCSIZE,
    WM_WINDOWPOSCHANGED, WM_MOVE,              WM_SIZE,          WM_NCACTIVATE,
    WM_ACTIVATE,         WM_ACTIVATEAPP,
};

void mainCRTStartup(void)
{
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "Minimize"};
    WINDOWPLACEMENT place;
    unsigned long checks = 0;
    const Seen *one;

    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);

    frame = CreateWindowExA(0, "Minimize", "f", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 600,
                            400, 0, 0, GetModuleHandleA(0), 0);
    button = CreateWindowExA(0, "Minimize", "b", WS_CHILD | WS_VISIBLE, 10, 10, 80, 24, frame,
                             (void *) 1, GetModuleHandleA(0), 0);
    SetFocus(button);
    seen_count = 0;

    ShowWindow(frame, SW_MINIMIZE);
    if (sequence_is(minimizing, sizeof(minimizing) / sizeof(minimizing[0])) &&
        seen[0].hwnd == button && seen[0].wparam == 0) {
        checks |= APP_MINIMIZE_ORDER;
    }

    one = first(WM_WINDOWPOSCHANGING);
    if (position_is(one, 0, 456, 160, 24, 0x8170U) && one->position.hwndInsertAfter == (void *) 1 &&
        position_is(first(WM_WINDOWPOSCHANGED), 0, 456, 160, 24, 0x8130U) &&
        first(WM_MOVE)->lparam == ((456L << 16) | 0) && first(WM_SIZE)->wparam == 1 &&
        first(WM_SIZE)->lparam == 0 && first(WM_ACTIVATE)->wparam == 0x00200000U &&
        first(WM_ACTIVATEAPP)->wparam == 0) {
        checks |= APP_MINIMIZE_TOLD;
    }

    place.length = sizeof(place);
    if (rect_is(frame, 0, 456, 160, 480) && IsIconic(frame) &&
        GetWindowPlacement(frame, &place) && place.showCmd == 2 && place.ptMinPosition.x == 0 &&
        place.ptMinPosition.y == 456 && place.rcNormalPosition.left == 10 &&
        place.rcNormalPosition.bottom == 410 && GetForegroundWindow() != frame) {
        checks |= APP_MINIMIZE_STATE;
    }

    /* Q41MDIB, restoretop: asked first, placed, activated, then told where it went. */
    seen_count = 0;
    ShowWindow(frame, SW_RESTORE);
    one = first(WM_WINDOWPOSCHANGING);
    if (seen_count > 0 && seen[0].message == WM_QUERYOPEN &&
        position_is(one, 10, 10, 600, 400, 0x8120U) &&
        position_of(WM_WINDOWPOSCHANGING) < position_of(WM_ACTIVATE) &&
        position_of(WM_ACTIVATE) < position_of(WM_WINDOWPOSCHANGED) &&
        position_of(WM_WINDOWPOSCHANGED) < position_of(WM_SIZE) && first(WM_SIZE)->wparam == 0 &&
        first(WM_ACTIVATE)->wparam == 1 && rect_is(frame, 10, 10, 610, 410) && !IsIconic(frame) &&
        GetForegroundWindow() == frame) {
        checks |= APP_MINIMIZE_RESTORE;
    }

    SendMessageA(frame, WM_SYSCOMMAND, SC_MINIMIZE, 0);
    open_answer = 0;
    ShowWindow(frame, SW_RESTORE);
    if (IsIconic(frame) && rect_is(frame, 0, 456, 160, 480)) {
        checks |= APP_MINIMIZE_REFUSED;
    }
    open_answer = 1;

    void *second = CreateWindowExA(0, "Minimize", "second", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                   40, 300, 200, 0, 0, GetModuleHandleA(0), 0);

    ShowWindow(second, SW_MINIMIZE);
    if (IsIconic(second) && rect_is(second, 160, 456, 320, 480)) {
        checks |= APP_MINIMIZE_BESIDE;
    }
    ShowWindow(second, SW_RESTORE);

    /*
     * A window under the one minimized owes what it had covered, though the
     * minimized one went under it.
     */
    {
        void *under = CreateWindowExA(0, "Minimize", "under", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                      300, 20, 300, 300, 0, 0, GetModuleHandleA(0), 0);
        void *over = CreateWindowExA(0, "Minimize", "over", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                     350, 60, 200, 150, 0, 0, GetModuleHandleA(0), 0);
        RECT owed = {0, 0, 0, 0};

        ValidateRect(under, 0);
        ShowWindow(over, SW_MINIMIZE);
        /* It went under every other window: none comes after it. */
        if (GetUpdateRect(under, &owed, 0) && owed.right > owed.left && owed.bottom > owed.top &&
            GetWindow(over, GW_HWNDNEXT) == 0) {
            checks |= APP_MINIMIZE_UNCOVERED;
        }

        /*
         * A minimized window raised above another passes the foreground on to
         * the window below it that is not minimized, not to itself.
         */
        SetWindowPos(over, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetActiveWindow(under);
        {
            void *next = CreateWindowExA(0, "Minimize", "next", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                         20, 20, 200, 150, 0, 0, GetModuleHandleA(0), 0);

            SetWindowPos(over, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            ShowWindow(next, SW_MINIMIZE);
            if (GetForegroundWindow() == under) {
                checks |= APP_MINIMIZE_NEXT;
            }
            DestroyWindow(next);
        }
        DestroyWindow(over);
        DestroyWindow(under);
    }

    /*
     * A window of a program that keeps to an icon in the tray, and a child:
     * hidden from within, each stays so, and is minimized all the same.
     */
    {
        int hid;
        void *kid;

        hiding = CreateWindowExA(0, "Minimize", "hides", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60,
                                 200, 150, 0, 0, GetModuleHandleA(0), 0);
        ShowWindow(hiding, SW_MINIMIZE);
        hid = !IsWindowVisible(hiding) && IsIconic(hiding);
        ShowWindow(hiding, SW_RESTORE);
        hid = hid && IsWindowVisible(hiding) && !IsIconic(hiding) &&
              rect_is(hiding, 60, 60, 260, 210);
        kid = hiding;
        hiding = CreateWindowExA(0, "Minimize", "kid", WS_CHILD | WS_CAPTION | WS_VISIBLE, 5, 5,
                                 120, 60, kid, 0, GetModuleHandleA(0), 0);
        ShowWindow(hiding, SW_MINIMIZE);
        if (hid && !IsWindowVisible(hiding) && IsIconic(hiding)) {
            checks |= APP_MINIMIZE_HID_ITSELF;
        }
        DestroyWindow(kid);
        hiding = 0;
    }

    if (arranged(0) && arrange(ARW_HIDE) && arranged(ARW_HIDE)) {
        unsigned int none = ArrangeIconicWindows(0);

        ShowWindow(second, SW_MINIMIZE);

        /*
         * Hidden minimized windows are counted, and left where they are
         * (Q83TRAY): the frame, still iconic since its restore was refused,
         * then the second window as well.
         */
        unsigned int two = ArrangeIconicWindows(0);

        if (none == 1 && two == 2 && rect_is(second, 3000, 3000, 3160, 3024)) {
            checks |= APP_MINIMIZE_COUNTED;
        }
        if (IsIconic(second) && IsWindowVisible(second) &&
            rect_is(second, 3000, 3000, 3160, 3024) && arrange(0) && arranged(0)) {
            checks |= APP_MINIMIZE_HIDDEN;
        }
    }

    DestroyWindow(second);
    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
