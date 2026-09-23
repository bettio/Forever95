/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * One of two processes whose windows overlap as Q09EXPOS's do, clicked by
 * the host. Its arguments say where its window goes and which it is:
 * "40 40 lower" or "200 120 upper". The upper one is shown last and so
 * starts in the foreground. The host clicks the lower one where the upper
 * does not cover it: the click has to activate it, raise it, reach it in
 * its client's coordinates, and have it repaint the corner the upper one
 * covered; the upper one has to hear that another application took the
 * foreground. Both wait for their window to be closed, and exit with one
 * bit per thing they heard as they should have, under the app_checks
 * signature (ADR-029).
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) void *__stdcall GetTopWindow(void *hWnd);

#define WM_DESTROY 0x0002U
#define WM_ACTIVATE 0x0006U
#define WM_PAINT 0x000FU
#define WM_ACTIVATEAPP 0x001CU
#define WM_LBUTTONDOWN 0x0201U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WA_INACTIVE 0U
#define WA_CLICKACTIVE 2U
#define SW_SHOW 5
#define COLOR_WINDOW 5

/* The host clicks 100,100 on the screen, which is 56,37 in the lower client at 44,63. */
#define PRESS_X 56
#define PRESS_Y 37

/* What the upper window at 200,120 covered of the lower one's client (Q09EXPOS). */
#define CORNER_LEFT 156
#define CORNER_TOP 57
#define CORNER_RIGHT 312
#define CORNER_BOTTOM 213

#define PACK(x, y) ((long) (((unsigned long) (unsigned short) (x)) | ((unsigned long) (y) << 16)))

static void *self;
static int lower;
static int foreground_apps;
static int click_activated;
static unsigned long bits;

static const char *skip_spaces(const char *text)
{
    while (*text == ' ') {
        text++;
    }
    return text;
}

static const char *next_word(const char *text)
{
    while (*text != ' ' && *text != '\0') {
        text++;
    }
    return skip_spaces(text);
}

static int number(const char *text)
{
    int value = 0;

    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (*text - '0');
        text++;
    }
    return value;
}

static int starts(const char *text, const char *word)
{
    while (*word != '\0') {
        if (*text != *word) {
            return 0;
        }
        text++;
        word++;
    }
    return *text == ' ' || *text == '\0';
}

static void painted(void *hwnd)
{
    PAINTSTRUCT paint;

    BeginPaint(hwnd, &paint);
    if (lower && click_activated && paint.rcPaint.left == CORNER_LEFT &&
        paint.rcPaint.top == CORNER_TOP && paint.rcPaint.right == CORNER_RIGHT &&
        paint.rcPaint.bottom == CORNER_BOTTOM) {
        bits |= APP_GUI_CLICK_REPAINTED;
    }
    EndPaint(hwnd, &paint);
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    switch (message) {
    case WM_ACTIVATEAPP:
        if (wparam != 0) {
            foreground_apps++;
        } else if (!lower && foreground_apps > 0) {
            bits |= APP_GUI_CLICK_LEFT_APP;
        }
        break;
    case WM_ACTIVATE:
        if (lower && (wparam & 0xFFFFU) == WA_CLICKACTIVE) {
            click_activated = 1;
            bits |= APP_GUI_CLICK_ACTIVATED;
            if (foreground_apps >= 2) {
                bits |= APP_GUI_CLICK_APP_BACK;
            }
        } else if (!lower && (wparam & 0xFFFFU) == WA_INACTIVE) {
            bits |= APP_GUI_CLICK_DEACTIVATED;
            if (GetTopWindow(0) != hwnd) {
                bits |= APP_GUI_CLICK_STACKED;
            }
        }
        break;
    case WM_LBUTTONDOWN:
        if (lower && click_activated && lparam == PACK(PRESS_X, PRESS_Y)) {
            bits |= APP_GUI_CLICK_PRESSED;
        }
        if (lower && GetTopWindow(0) == hwnd) {
            bits |= APP_GUI_CLICK_STACKED;
        }
        return 0;
    case WM_PAINT:
        painted(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    const char *arguments = next_word(skip_spaces(GetCommandLineA()));
    int x = number(arguments);
    int y;

    arguments = next_word(arguments);
    y = number(arguments);
    lower = starts(next_word(arguments), "lower");

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_CLICK";
    RegisterClassA(&window_class);

    self = CreateWindowExA(0, "F95_CLICK", lower ? "lower" : "upper", WS_OVERLAPPEDWINDOW, x, y,
                           320, 240, 0, 0, GetModuleHandleA(0), 0);
    if (self == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(self, SW_SHOW);
    UpdateWindow(self);

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(APP_CHECKS_STATUS(bits));
}
