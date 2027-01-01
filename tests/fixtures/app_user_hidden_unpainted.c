/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SetWindowPos that hides a window or shows one with SWP_NOREDRAW: nothing is
 * painted, neither the window nor what is under it, and the screen keeps what
 * it had. A program that hides its window so, and makes it visible again by
 * WM_SETREDRAW alone, finds it as it was.
 *
 * A line a step: what the screen shows in the window, where it lies over the
 * lower window, and in its caption; whether it is visible; and what was heard:
 *   < >  WM_WINDOWPOSCHANGING, WM_WINDOWPOSCHANGED
 *   N E P  WM_NCPAINT, WM_ERASEBKGND, WM_PAINT
 * O is the window, U the lower one, C a child of that. Windows 95 prints the
 * same lines.
 */

#include "app_support.h"

typedef void *HANDLE;
typedef HANDLE HWND;
typedef HANDLE HDC;
typedef unsigned int UINT;
typedef unsigned long DWORD;
typedef long LONG;

typedef struct
{
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT;

typedef struct
{
    UINT style;
    LONG(__stdcall *lpfnWndProc)(HWND, UINT, UINT, LONG);
    int cbClsExtra;
    int cbWndExtra;
    HANDLE hInstance;
    HANDLE hIcon;
    HANDLE hCursor;
    HANDLE hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    HWND hwnd;
    UINT message;
    UINT wParam;
    LONG lParam;
    DWORD time;
    LONG x;
    LONG y;
} MSG;

#define IMPORTED __declspec(dllimport)
IMPORTED HANDLE __stdcall GetModuleHandleA(const char *name);
IMPORTED void __stdcall Sleep(DWORD milliseconds);
IMPORTED unsigned short __stdcall RegisterClassA(const WNDCLASSA *window_class);
IMPORTED HWND __stdcall CreateWindowExA(DWORD ex_style, const char *class_name, const char *text,
                                        DWORD style, int x, int y, int width, int height,
                                        HWND parent, HANDLE menu, HANDLE instance, void *data);
IMPORTED int __stdcall DestroyWindow(HWND window);
IMPORTED LONG __stdcall DefWindowProcA(HWND window, UINT message, UINT wparam, LONG lparam);
IMPORTED int __stdcall PeekMessageA(MSG *message, HWND window, UINT first, UINT last, UINT remove);
IMPORTED LONG __stdcall DispatchMessageA(const MSG *message);
IMPORTED LONG __stdcall SendMessageA(HWND window, UINT message, UINT wparam, LONG lparam);
IMPORTED int __stdcall SetWindowPos(HWND window, HWND after, int x, int y, int width, int height,
                                    UINT flags);
IMPORTED int __stdcall InvalidateRect(HWND window, const RECT *rect, int erase);
IMPORTED int __stdcall IsWindowVisible(HWND window);
IMPORTED HDC __stdcall GetDC(HWND window);
IMPORTED int __stdcall ReleaseDC(HWND window, HDC dc);
IMPORTED DWORD __stdcall GetPixel(HDC dc, int x, int y);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define COLOR_WINDOW 5
#define COLOR_HIGHLIGHT 13
#define PM_REMOVE 1U

#define SWP_NOREDRAW 0x0008U
#define SWP_SHOWWINDOW 0x0040U
#define SWP_HIDEWINDOW 0x0080U
/* SWP_NOZORDER and SWP_NOACTIVATE; and with SWP_NOSIZE and SWP_NOMOVE. */
#define ALONE 0x0014U
#define IN_PLACE 0x0017U

static const struct
{
    UINT message;
    const char *sign;
} signs[] = {
    {0x000BU, "R"}, {0x000FU, "P"}, {0x0014U, "E"}, {0x0046U, "<"}, {0x0047U, ">"}, {0x0085U, "N"},
};

static char heard[200];
static unsigned int heard_length;
static HWND under;
static HWND over;
static HWND child;

static void hear(const char *text)
{
    while (*text != '\0' && heard_length < sizeof(heard) - 1U) {
        heard[heard_length++] = *text++;
    }
    heard[heard_length] = '\0';
}

static void hear_nothing(void)
{
    heard_length = 0;
    heard[0] = '\0';
}

static LONG __stdcall procedure(HWND window, UINT message, UINT wparam, LONG lparam)
{
    for (unsigned int at = 0; at < sizeof(signs) / sizeof(signs[0]); at++) {
        if (signs[at].message == message) {
            hear(window == under ? " U" : window == child ? " C" : " O");
            hear(signs[at].sign);
        }
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void say(const char *text)
{
    (void) app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), text);
}

static void settle(void)
{
    MSG message;

    for (int round = 0; round < 3; round++) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            (void) DispatchMessageA(&message);
        }
        Sleep(30);
    }
}

static void say_pixel(HDC dc, const char *where, int x, int y)
{
    char digits[9];

    say(where);
    app_hex8(GetPixel(dc, x, y), digits);
    say(digits + 2);
}

static void state(const char *step)
{
    HDC dc;

    settle();
    dc = GetDC(0);
    say(step);
    say_pixel(dc, ": inside ", 200, 200);
    say_pixel(dc, ", over the lower window ", 360, 260);
    say_pixel(dc, ", caption ", 330, 112);
    say(IsWindowVisible(over) ? ", visible /" : ", hidden /");
    say(heard);
    say("\n");
    (void) ReleaseDC(0, dc);
    hear_nothing();
}

static void child_state(const char *step)
{
    HDC dc;

    settle();
    dc = GetDC(0);
    say(step);
    say_pixel(dc, ": ", 465, 315);
    say(IsWindowVisible(child) ? ", visible /" : ", hidden /");
    say(heard);
    say("\n");
    (void) ReleaseDC(0, dc);
    hear_nothing();
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (HANDLE) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "Over";
    (void) RegisterClassA(&window_class);
    window_class.hbrBackground = (HANDLE) (COLOR_HIGHLIGHT + 1);
    window_class.lpszClassName = "Under";
    (void) RegisterClassA(&window_class);

    under = CreateWindowExA(0, "Under", "", WS_POPUP | WS_VISIBLE, 300, 200, 200, 150, 0, 0,
                            window_class.hInstance, 0);
    child = CreateWindowExA(0, "Over", "", WS_CHILD | WS_VISIBLE, 140, 90, 50, 50, under, 0,
                            window_class.hInstance, 0);
    over = CreateWindowExA(0, "Over", "Over", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 300, 200,
                           0, 0, window_class.hInstance, 0);
    settle();
    hear_nothing();
    state("made");

    (void) SetWindowPos(over, 0, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOREDRAW | IN_PLACE);
    state("hidden, not to be painted");
    (void) SendMessageA(over, 0x000BU, 1, 0);
    /* Ours owes it a frame after that, which Windows 95 does not paint by itself. */
    settle();
    hear_nothing();
    state("WM_SETREDRAW");
    (void) SetWindowPos(over, 0, 0, 0, 0, 0, SWP_HIDEWINDOW | IN_PLACE);
    state("hidden");
    (void) SetWindowPos(over, 0, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOREDRAW | IN_PLACE);
    state("shown, not to be painted");
    (void) SetWindowPos(over, 0, 0, 0, 0, 0, SWP_HIDEWINDOW | IN_PLACE);
    (void) SetWindowPos(over, 0, 0, 0, 0, 0, SWP_SHOWWINDOW | IN_PLACE);
    state("hidden and shown");

    (void) SetWindowPos(child, 0, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOREDRAW | IN_PLACE);
    child_state("the child hidden, not to be painted");
    (void) InvalidateRect(under, 0, 1);
    child_state("its parent painted");
    (void) SetWindowPos(child, 0, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOREDRAW | IN_PLACE);
    child_state("the child shown, not to be painted");

    (void) SetWindowPos(over, 0, 140, 130, 0, 0, SWP_NOREDRAW | ALONE | 0x0001U);
    state("moved, not to be painted");

    (void) DestroyWindow(over);
    (void) DestroyWindow(under);
    ExitProcess(0);
}
