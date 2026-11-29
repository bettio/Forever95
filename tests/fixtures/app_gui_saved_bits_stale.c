/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Saved bits that went stale (ADR-107): a pop-up of a CS_SAVEBITS class keeps
 * the pixels under it as it is shown, and puts them back when it goes, so
 * that the windows it covered need not paint. A window under it that painted
 * meanwhile, clipped by it, must not get the old pixels back: one shown under
 * it after it kept them ("shown"), and one whose paint was still owed when it
 * kept them ("owed"), as the shell's group window was under WinRAR's
 * installer's last box. A window that did not change under it gets its
 * pixels back and paints nothing ("kept"). Each window draws its red in
 * WM_PAINT, with no background of its own. It reports what it found in its
 * exit status (ADR-029).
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
    long pt_x;
    long pt_y;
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
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_EX_TOPMOST 0x00000008UL
#define CS_SAVEBITS 0x0800U
#define WM_PAINT 0x000FU
#define PM_REMOVE 0x0001U
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL

/*
 * The frame at 100,100, 300x200, all its client one child; the pop-up from
 * 300,150 to 450,250, over the frame's right part, and a point under both.
 */
#define FRAME_X 100
#define FRAME_Y 100
#define BOX_X 300
#define BOX_Y 150
#define UNDER_X 350
#define UNDER_Y 200
#define POLL_MS 20UL

static void *red;
static int paints;

static long __stdcall painted_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                        long lParam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        void *dc = BeginPaint(hwnd, &paint);

        if (dc != 0) {
            FillRect(dc, &paint.rcPaint, red);
            EndPaint(hwnd, &paint);
        }
        paints++;
        return 0;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void pump(unsigned long milliseconds)
{
    MSG message;

    for (unsigned long waited = 0; waited < milliseconds; waited += POLL_MS) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(POLL_MS);
    }
}

static void register_class(const char *name, unsigned int style, void *procedure, void *brush)
{
    WNDCLASSA window_class = {0};

    window_class.style = style;
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = brush;
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

/* The pop-up keeping its bits, above every window made after it. */
static void *box(void)
{
    void *window = CreateWindowExA(WS_EX_TOPMOST, "StaleBox", "", WS_POPUP | WS_VISIBLE, BOX_X,
                                   BOX_Y, 150, 100, 0, 0, GetModuleHandleA(0), 0);

    UpdateWindow(window);

    return window;
}

/* The frame and its child, which paints itself red. */
static void *frame(void **child)
{
    void *made = CreateWindowExA(0, "StaleFrame", "Under",
                                 WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, FRAME_X,
                                 FRAME_Y, 300, 200, 0, 0, GetModuleHandleA(0), 0);

    *child = CreateWindowExA(0, "StalePainted", "", WS_CHILD | WS_VISIBLE, 0, 0, 2000, 2000, made,
                             (void *) 1, GetModuleHandleA(0), 0);

    return made;
}

/* What the screen shows under where the pop-up was, read through the child. */
static unsigned long under(void *child)
{
    RECT place;
    void *dc = GetDC(child);
    unsigned long colour;

    GetWindowRect(child, &place);
    colour = GetPixel(dc, UNDER_X - (int) place.left, UNDER_Y - (int) place.top);
    ReleaseDC(child, dc);

    return colour;
}

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *child;
    void *made;
    void *keeping;
    int before;

    red = CreateSolidBrush(RED);
    register_class("StaleBox", CS_SAVEBITS, DefWindowProcA, CreateSolidBrush(BLUE));
    register_class("StaleFrame", 0, DefWindowProcA, CreateSolidBrush(0x00C0C0C0UL));
    register_class("StalePainted", 0, painted_procedure, 0);

    /* Shown under the pop-up after it kept the bits. */
    keeping = box();
    pump(100);
    made = frame(&child);
    pump(200);
    DestroyWindow(keeping);
    pump(300);
    if (under(child) == RED) {
        checks |= APP_SAVED_BITS_STALE_SHOWN;
    }
    DestroyWindow(made);
    pump(100);

    /* Shown first, but painted only once the pop-up kept the bits. */
    made = frame(&child);
    keeping = box();
    pump(200);
    DestroyWindow(keeping);
    pump(300);
    if (under(child) == RED) {
        checks |= APP_SAVED_BITS_STALE_OWED;
    }
    DestroyWindow(made);
    pump(100);

    /* Nothing changed under it: the bits come back, and nothing paints. */
    made = frame(&child);
    pump(200);
    before = paints;
    keeping = box();
    pump(200);
    DestroyWindow(keeping);
    pump(300);
    if (paints == before && under(child) == RED) {
        checks |= APP_SAVED_BITS_STALE_KEPT;
    }
    DestroyWindow(made);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
