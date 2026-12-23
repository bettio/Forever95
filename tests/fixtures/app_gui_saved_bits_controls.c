/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Controls that draw themselves at once, outside any paint, under a pop-up
 * that keeps the pixels it covers (ADR-107): as the pop-up goes they show what
 * they drew, not what they were. Each control has a twin beside the pop-up,
 * told the same: the two look alike afterwards, and not as before. One bit a
 * control, by the exit status (ADR-029).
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_EX_TOPMOST 0x00000008UL
#define CS_SAVEBITS 0x0800UL
#define COLOR_BTNFACE 15
#define PM_REMOVE 0x0001U
#define ES_MULTILINE 0x0004UL
#define CBS_DROPDOWNLIST 0x0003UL
#define SB_CTL 2
#define WM_SETTEXT 0x000CU
#define BM_SETSTATE 0x00F3U
#define CB_ADDSTRING 0x0143U
#define CB_SETCURSEL 0x014EU
#define LB_ADDSTRING 0x0180U
#define LB_SETCURSEL 0x0186U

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
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall SetScrollRange(void *hWnd, int nBar, int nMinPos, int nMaxPos,
                                                   int bRedraw);
__declspec(dllimport) int __stdcall SetScrollPos(void *hWnd, int nBar, int nPos, int bRedraw);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WIDTH 80
#define HEIGHT 24
/* The two columns, on the screen: the first is under the pop-up. */
#define COVERED_X 110
#define BESIDE_X 310
#define FIRST_Y 110
#define STEP_Y 30

static void set_text(void *control)
{
    SendMessageA(control, WM_SETTEXT, 0, (long) "WWWW");
}

static void press(void *control)
{
    SendMessageA(control, BM_SETSTATE, 1, 0);
}

static void add_line(void *control)
{
    SendMessageA(control, LB_ADDSTRING, 0, (long) "WWWW");
}

static void select_line(void *control)
{
    SendMessageA(control, LB_SETCURSEL, 0, 0);
}

static void add_chosen(void *control)
{
    SendMessageA(control, CB_ADDSTRING, 0, (long) "WWWW");
    SendMessageA(control, CB_SETCURSEL, 0, 0);
}

static void disable(void *control)
{
    EnableWindow(control, 0);
}

/* A scroll bar that is a window of its own has no range to start with. */
static void add_range(void *control)
{
    SetScrollRange(control, SB_CTL, 0, 100, 0);
}

static void scroll(void *control)
{
    SetScrollPos(control, SB_CTL, 100, 1);
}

static const struct
{
    const char *name;
    unsigned long style;
    void (*prepare)(void *control);
    void (*change)(void *control);
    unsigned long bit;
} kinds[] = {
    {"STATIC", 0, 0, set_text, APP_SAVED_BITS_CONTROLS_STATIC},
    {"BUTTON", 0, 0, press, APP_SAVED_BITS_CONTROLS_BUTTON},
    {"LISTBOX", 0, add_line, select_line, APP_SAVED_BITS_CONTROLS_LISTBOX},
    {"COMBOBOX", CBS_DROPDOWNLIST, add_chosen, disable, APP_SAVED_BITS_CONTROLS_COMBOBOX},
    {"SCROLLBAR", 0, add_range, scroll, APP_SAVED_BITS_CONTROLS_SCROLLBAR},
    {"EDIT", 0, 0, set_text, APP_SAVED_BITS_CONTROLS_EDIT},
    {"EDIT", ES_MULTILINE, 0, set_text, APP_SAVED_BITS_CONTROLS_MEMO},
};

#define KINDS ((int) (sizeof(kinds) / sizeof(kinds[0])))

static unsigned long before[HEIGHT][WIDTH];

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void *made(int kind, int x, void *parent)
{
    void *control = CreateWindowExA(0, kinds[kind].name, "",
                                    WS_CHILD | WS_VISIBLE | kinds[kind].style, x,
                                    FIRST_Y + kind * STEP_Y, WIDTH, HEIGHT, parent, 0,
                                    GetModuleHandleA(0), 0);

    if (kinds[kind].prepare != 0) {
        kinds[kind].prepare(control);
    }

    return control;
}

/* Whether the control under the pop-up looks as its twin does, and neither as before. */
static int drawn(void *dc, int kind)
{
    int changed = 0;

    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            unsigned long color = GetPixel(dc, BESIDE_X + x, FIRST_Y + kind * STEP_Y + y);

            if (GetPixel(dc, COVERED_X + x, FIRST_Y + kind * STEP_Y + y) != color) {
                return 0;
            }
            changed |= color != before[y][x];
        }
    }

    return changed;
}

/* The pair of one kind told the same while a pop-up covers the first of them. */
static int redrawn_under(int kind, void *parent)
{
    void *covered = made(kind, COVERED_X, parent);
    void *beside = made(kind, BESIDE_X, parent);
    void *dc = GetDC(0);
    void *cover;
    int ok;

    pump();
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            before[y][x] = GetPixel(dc, BESIDE_X + x, FIRST_Y + kind * STEP_Y + y);
        }
    }
    cover = CreateWindowExA(WS_EX_TOPMOST, "F95_COVER", "", WS_POPUP | WS_VISIBLE, COVERED_X - 5,
                            FIRST_Y - 5, WIDTH + 10, KINDS * STEP_Y + 10, 0, 0,
                            GetModuleHandleA(0), 0);
    pump();
    kinds[kind].change(covered);
    kinds[kind].change(beside);
    pump();
    DestroyWindow(cover);
    pump();
    ok = drawn(dc, kind);
    ReleaseDC(0, dc);

    return ok;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0};
    unsigned long checks = 0;
    void *parent;

    kind.lpfnWndProc = (void *) DefWindowProcA;
    kind.hInstance = GetModuleHandleA(0);
    kind.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    kind.lpszClassName = "F95_UNDER";
    RegisterClassA(&kind);
    kind.style = CS_SAVEBITS;
    kind.lpszClassName = "F95_COVER";
    RegisterClassA(&kind);
    parent = CreateWindowExA(0, "F95_UNDER", "", WS_POPUP | WS_VISIBLE, 0, 0, 500, 400, 0, 0,
                             GetModuleHandleA(0), 0);
    for (int index = 0; index < KINDS; index++) {
        checks |= redrawn_under(index, parent) ? kinds[index].bit : 0;
    }
    DestroyWindow(parent);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
