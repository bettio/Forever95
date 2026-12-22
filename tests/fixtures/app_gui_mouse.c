/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A program that works its own mouse with mouse_event. Window a, at 40,40,
 * holds a push button and a child of its own class; window b is shown after
 * it, over its lower right corner, so a starts inactive. The pointer is
 * placed on the child absolutely and moved on relatively, by a move quick
 * enough for Windows 95 to take it twice as far, the child is
 * clicked, which activates a, the button is clicked, and then pressed and
 * dragged off onto the child before it is released. Last, it holds Shift
 * down with keybd_event, and a move tells the child so. Then a child that
 * lets the pointer through, over another made after it and so below it,
 * hands a press to the one below, and where nothing lies below, to a. A
 * press and a move given in one call are told in that order, the press where
 * the pointer was (Q112MOVE call). One bit per thing the windows were told as
 * they should have been, with the app_checks signature (ADR-029).
 */

#include "app_checks.h"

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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void *__stdcall GetTopWindow(void *hWnd);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define WM_ACTIVATE 0x0006U
#define WM_TIMER 0x0113U
#define WM_COMMAND 0x0111U
#define WM_NCHITTEST 0x0084U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONDOWN 0x0201U
#define WM_PARENTNOTIFY 0x0210U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define BS_PUSHBUTTON 0x00000000UL
#define BN_CLICKED 0U
#define WA_CLICKACTIVE 2U
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define COLOR_BTNFACE 15

#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_SHIFT 0x10
#define SCAN_SHIFT 0x2A
#define MK_SHIFT 0x0004U

#define PUMP_TIMER 7U
#define PUMP_MS 50U
#define BUTTON_ID 100
#define KID_ID 200

/* a's client is at 44,63; the button at 20,20 140x32 in it, the child at 20,100 140x60. */
#define KID_X 134
#define KID_Y 193
#define BUTTON_X 134
#define BUTTON_Y 99
/*
 * The cover at 180,20 120x140 in a's client, the child under it at 190,40
 * 100x80: the middle of the one under, and a point of the cover below it.
 */
#define UNDER_X 284
#define UNDER_Y 143
#define COVER_X 229
#define COVER_Y 213
#define HTTRANSPARENT (-1)

#define PACK(x, y) ((long) (((unsigned long) (unsigned short) (x)) | ((unsigned long) (y) << 16)))

static void *window_a;
static void *window_b;
static void *button;
static int hit_seen;
static int moved_after_hit;
static int kid_moves;
static long kid_last_move;
static long kid_last_press;
static unsigned int kid_last_keys;
static int commands;
static unsigned int command_wparam;
static long command_lparam;
static int notified;
static int under_presses;
static int cover_presses;
static int a_presses;
static int click_activated;

static unsigned long absolute(long pixel, long extent)
{
    return ((unsigned long) pixel * 65536UL + 32768UL) / (unsigned long) extent;
}

static void place(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, absolute(x, 640), absolute(y, 480), 0, 0);
}

static long __stdcall kid_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_NCHITTEST && lparam == PACK(KID_X, KID_Y)) {
        hit_seen = 1;
    } else if (message == WM_MOUSEMOVE) {
        kid_moves++;
        kid_last_move = lparam;
        kid_last_keys = wparam;
        if (hit_seen && lparam == PACK(70, 30)) {
            moved_after_hit = 1;
        }
    } else if (message == WM_LBUTTONDOWN) {
        kid_last_press = lparam;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* A child the pointer passes through. */
static long __stdcall cover_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    if (message == WM_NCHITTEST) {
        return HTTRANSPARENT;
    }
    if (message == WM_LBUTTONDOWN) {
        cover_presses++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* The child under the cover. */
static long __stdcall under_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    if (message == WM_LBUTTONDOWN) {
        under_presses++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_LBUTTONDOWN && hwnd == window_a) {
        a_presses++;
    }
    if (message == WM_COMMAND) {
        commands++;
        command_wparam = wparam;
        command_lparam = lparam;
        return 0;
    }
    /* The press on the child, 10 to the right of its middle, in a's client. */
    if (message == WM_PARENTNOTIFY && (wparam & 0xFFFFU) == WM_LBUTTONDOWN &&
        lparam == PACK(100, 130)) {
        notified = 1;
    }
    if (message == WM_ACTIVATE && hwnd == window_a && (wparam & 0xFFFFU) == WA_CLICKACTIVE) {
        click_activated = 1;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Everything the last steps caused is handled before the timer comes round. */
static void pump(void)
{
    MSG message;

    SetTimer(window_a, PUMP_TIMER, PUMP_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == window_a) {
            break;
        }
        DispatchMessageA(&message);
    }
    KillTimer(window_a, PUMP_TIMER);
}

static void register_class(const char *name, void *procedure, int background)
{
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (background + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    int moves_before;

    register_class("F95_MOUSE", (void *) window_proc, COLOR_WINDOW);
    register_class("F95_MOUSE_KID", (void *) kid_proc, COLOR_BTNFACE);
    register_class("F95_MOUSE_COVER", (void *) cover_proc, COLOR_BTNFACE);
    register_class("F95_MOUSE_UNDER", (void *) under_proc, COLOR_WINDOW);

    window_a = CreateWindowExA(0, "F95_MOUSE", "a", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0, 0,
                               GetModuleHandleA(0), 0);
    button = CreateWindowExA(0, "BUTTON", "OK", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20, 20, 140,
                             32, window_a, (void *) BUTTON_ID, GetModuleHandleA(0), 0);
    CreateWindowExA(0, "F95_MOUSE_KID", "kid", WS_CHILD | WS_VISIBLE, 20, 100, 140, 60, window_a,
                    (void *) KID_ID, GetModuleHandleA(0), 0);
    window_b = CreateWindowExA(0, "F95_MOUSE", "b", WS_OVERLAPPEDWINDOW, 240, 200, 320, 240, 0, 0,
                               GetModuleHandleA(0), 0);
    if (window_a == 0 || button == 0 || window_b == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window_a, SW_SHOW);
    UpdateWindow(window_a);
    ShowWindow(window_b, SW_SHOW);
    UpdateWindow(window_b);
    pump();

    place(KID_X, KID_Y);
    pump();
    if (moved_after_hit) {
        bits |= APP_GUI_MOUSE_ABSOLUTE;
    }

    mouse_event(MOUSEEVENTF_MOVE, 5, 0, 0, 0);
    pump();
    if (kid_last_move == PACK(80, 30)) {
        bits |= APP_GUI_MOUSE_RELATIVE;
    }

    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();
    if (notified) {
        bits |= APP_GUI_MOUSE_PARENTNOTIFY;
    }
    if (click_activated && GetTopWindow(0) == window_a) {
        bits |= APP_GUI_MOUSE_ACTIVATED;
    }

    place(BUTTON_X, BUTTON_Y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();
    if (commands == 1 && command_wparam == (BUTTON_ID | (BN_CLICKED << 16)) &&
        command_lparam == (long) button) {
        bits |= APP_GUI_MOUSE_COMMAND;
    }

    place(BUTTON_X - 40, BUTTON_Y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    pump();
    moves_before = kid_moves;
    place(KID_X, KID_Y);
    pump();
    if (kid_moves == moves_before) {
        bits |= APP_GUI_MOUSE_CAPTURED;
    }
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();
    if (commands == 1) {
        bits |= APP_GUI_MOUSE_RELEASED_OFF;
    }

    keybd_event(VK_SHIFT, SCAN_SHIFT, 0, 0);
    mouse_event(MOUSEEVENTF_MOVE, 1, 0, 0, 0);
    pump();
    if (kid_last_keys == MK_SHIFT) {
        keybd_event(VK_SHIFT, SCAN_SHIFT, KEYEVENTF_KEYUP, 0);
        mouse_event(MOUSEEVENTF_MOVE, 1, 0, 0, 0);
        pump();
        if (kid_last_keys == 0) {
            bits |= APP_GUI_MOUSE_SHIFT;
        }
    }

    CreateWindowExA(0, "F95_MOUSE_COVER", "", WS_CHILD | WS_VISIBLE, 180, 20, 120, 140, window_a,
                    0, GetModuleHandleA(0), 0);
    CreateWindowExA(0, "F95_MOUSE_UNDER", "", WS_CHILD | WS_VISIBLE, 190, 40, 100, 80, window_a, 0,
                    GetModuleHandleA(0), 0);
    pump();
    place(UNDER_X, UNDER_Y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();
    if (under_presses == 1 && cover_presses == 0 && a_presses == 0) {
        place(COVER_X, COVER_Y);
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        pump();
        if (under_presses == 1 && cover_presses == 0 && a_presses == 1) {
            bits |= APP_GUI_MOUSE_THROUGH;
        }
    }

    place(KID_X, KID_Y);
    pump();
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_LEFTDOWN, 5, 0, 0, 0);
    pump();
    if (kid_last_press == PACK(70, 30) && kid_last_move == PACK(80, 30)) {
        bits |= APP_GUI_MOUSE_PRESS_FIRST;
    }
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    pump();

    DestroyWindow(window_b);
    DestroyWindow(window_a);
    ExitProcess(APP_CHECKS_STATUS(bits));
}
