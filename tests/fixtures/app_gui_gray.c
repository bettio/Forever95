/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GrayStringA. Q43USER's own calls first, with what Windows 95 answered and
 * drew: TRUE for a string and for a procedure, which was called once and
 * handed a count of 1, and nothing to see with the window DC's white brush.
 * Then with a black brush, which shows the string grey: its pixels on one
 * diagonal of a checkerboard, every one of them where the plain string has
 * ink. Last, a procedure's FALSE is the answer. It reports what it found in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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

typedef int(__stdcall *GRAYSTRINGPROC)(void *hdc, long lpData, int cchData);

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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall GrayStringA(void *hDC, void *hBrush,
                                                GRAYSTRINGPROC lpOutputFunc, long lpData,
                                                int nCount, int X, int Y, int nWidth, int nHeight);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                             const char *lpString, int cbString);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define BLACK_BRUSH 4
#define WHITE 0x00FFFFFFUL

typedef struct
{
    unsigned long even;
    unsigned long odd;
} Parity;

static void *dc;
static unsigned long calls;
static int length;
static long data;
static void *drawn_on;
static int answer_with = 1;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Q43USER's procedure: it writes "Out" where it is told to. */
static int __stdcall output(void *hdc, long given, int count)
{
    calls++;
    length = count;
    data = given;
    drawn_on = hdc;
    TextOutA(hdc, 0, 0, "Out", 3);
    return answer_with;
}

/* Inked pixels in a 40x20 box, by the parity of x + y in the client. */
static Parity parity(long left, long top)
{
    Parity counts = {0, 0};
    long x;
    long y;

    for (y = top; y < top + 20; y++) {
        for (x = left; x < left + 40; x++) {
            if (GetPixel(dc, x, y) != WHITE) {
                if ((x + y) % 2 == 0) {
                    counts.even++;
                } else {
                    counts.odd++;
                }
            }
        }
    }

    return counts;
}

/* Every pixel inked in the grey box is inked in the plain one, 90 rows above. */
static int within(long left, long top)
{
    long x;
    long y;

    for (y = top; y < top + 20; y++) {
        for (x = left; x < left + 40; x++) {
            if (GetPixel(dc, x, y) != WHITE && GetPixel(dc, x, y - 90) == WHITE) {
                return 0;
            }
        }
    }

    return 1;
}

static unsigned long check_measured(void)
{
    Parity plain;
    Parity gray;
    Parity drawn;
    int written;
    int grayed;
    int called;

    CALL(written = TextOutA(dc, 150, 10, "Gray", 4));
    CALL(grayed = GrayStringA(dc, 0, 0, (long) "Gray", 4, 150, 40, 0, 0));
    CALL(called = GrayStringA(dc, 0, output, 0x1234, 0, 150, 70, 40, 16));
    plain = parity(150, 10);
    gray = parity(150, 40);
    drawn = parity(150, 70);
    if (written == 1 && grayed == 1 && called == 1 && calls == 1 && length == 1 &&
        data == 0x1234 && drawn_on != 0 && drawn_on != dc && plain.even != 0 && plain.odd != 0 &&
        gray.even == 0 && gray.odd == 0 && drawn.even == 0 && drawn.odd == 0) {
        return APP_GUI_GRAY_MEASURED;
    }

    return 0;
}

static unsigned long check_brush(void)
{
    Parity gray;
    int grayed;

    CALL(grayed = GrayStringA(dc, GetStockObject(BLACK_BRUSH), 0, (long) "Gray", 4, 150, 100, 0,
                              0));
    gray = parity(150, 100);
    if (grayed == 1 && (gray.even == 0) != (gray.odd == 0) && within(150, 100)) {
        return APP_GUI_GRAY_BRUSH;
    }

    return 0;
}

static unsigned long check_answer(void)
{
    int refused;

    answer_with = 0;
    calls = 0;
    CALL(refused = GrayStringA(dc, 0, output, 0, 5, 150, 130, 40, 16));
    if (refused == 0 && calls == 1 && length == 5) {
        return APP_GUI_GRAY_ANSWER;
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    RECT client;
    unsigned long checks = 0;
    void *window;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_GRAY";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_GRAY", "gray", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0, 0,
                             GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    dc = GetDC(window);
    GetClientRect(window, &client);
    FillRect(dc, &client, (void *) (COLOR_WINDOW + 1));

    checks |= check_measured();
    checks |= check_brush();
    checks |= check_answer();
    if (stack_balanced) {
        checks |= APP_GUI_GRAY_STACK_BALANCE;
    }

    ReleaseDC(window, dc);
    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
