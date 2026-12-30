/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What answers a message box with OK alone, whose button is numbered
 * IDCANCEL: a posted IDOK does not (Q119BOX plain), while a click, Space,
 * Enter with the focus on the button and off it, Esc, the close box and a
 * posted IDCANCEL do, each with IDOK. A box with OK and Cancel still takes a
 * posted IDOK. A timer of the program's plays each part while the box's own
 * loop runs. The box is as wide as Windows 95's with the same words. It
 * reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef void(__stdcall *TIMERPROC)(void *hwnd, unsigned int message, unsigned int id,
                                   unsigned long time);

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, TIMERPROC lpTimerFunc);

#define MB_OK 0x0000U
#define MB_OKCANCEL 0x0001U
#define IDOK 1
#define IDCANCEL 2
#define WM_CLOSE 0x0010U
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_COMMAND 0x0111U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define MK_LBUTTON 0x0001U
#define VK_RETURN 0x0DU
#define VK_ESCAPE 0x1BU
#define VK_SPACE 0x20U
#define INSIDE ((5L << 16) | 5L)

#define CAPTION "Answers"
#define TICK_MS 50U
/* The ticks a box that nothing answered is left before Esc ends it. */
#define STAYS 4

typedef enum
{
    WayPostedOk,
    WayPostedCancel,
    WayClick,
    WaySpace,
    WayEnter,
    WayEnterUnfocused,
    WayEscape,
    WayClose
} way_t;

static way_t way;
static int ticks;
static RECT client;

static void key(void *window, unsigned int code)
{
    PostMessageA(window, WM_KEYDOWN, code, 1);
    PostMessageA(window, WM_KEYUP, code, (long) 0xC0000001UL);
}

static void __stdcall tick(void *hwnd, unsigned int message, unsigned int id, unsigned long time)
{
    void *box = FindWindowA(0, CAPTION);
    void *button = GetDlgItem(box, IDCANCEL);

    (void) hwnd;
    (void) message;
    (void) id;
    (void) time;

    if (box == 0) {
        return;
    }
    ticks++;
    if (ticks == 1 + STAYS) {
        PostMessageA(box, WM_KEYDOWN, VK_ESCAPE, 1);
    }
    if (ticks != 1) {
        return;
    }
    GetClientRect(box, &client);

    switch (way) {
    case WayPostedOk:
        PostMessageA(box, WM_COMMAND, IDOK, (long) GetDlgItem(box, IDOK));
        break;
    case WayPostedCancel:
        PostMessageA(box, WM_COMMAND, IDCANCEL, (long) button);
        break;
    case WayClick:
        PostMessageA(button, WM_LBUTTONDOWN, MK_LBUTTON, INSIDE);
        PostMessageA(button, WM_LBUTTONUP, 0, INSIDE);
        break;
    case WaySpace:
        key(button, VK_SPACE);
        break;
    case WayEnter:
        key(button, VK_RETURN);
        break;
    case WayEnterUnfocused:
        SetFocus(box);
        if (GetFocus() == box) {
            key(box, VK_RETURN);
        }
        break;
    case WayEscape:
        key(button, VK_ESCAPE);
        break;
    default:
        PostMessageA(box, WM_CLOSE, 0, 0);
        break;
    }
}

/* What the box answered, 0 when it was still there STAYS ticks after the part was played. */
static int answered(way_t by, unsigned int type)
{
    unsigned int timer;
    int answer;

    way = by;
    ticks = 0;
    timer = SetTimer(0, 0, TICK_MS, tick);
    answer = MessageBoxA(0, "What the box says", CAPTION, type);
    KillTimer(0, timer);

    return ticks <= STAYS ? answer : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    checks |= answered(WayPostedOk, MB_OK) == 0 ? APP_GUI_BOX_ANSWERS_POSTED_OK_STAYS : 0;
    checks |= client.right == 110 && client.bottom == 75 ? APP_GUI_BOX_ANSWERS_WIDTH : 0;
    checks |= answered(WayPostedOk, MB_OKCANCEL) == IDOK ? APP_GUI_BOX_ANSWERS_POSTED_OK : 0;
    checks |= answered(WayPostedCancel, MB_OK) == IDOK ? APP_GUI_BOX_ANSWERS_POSTED_CANCEL : 0;
    checks |= answered(WayClick, MB_OK) == IDOK ? APP_GUI_BOX_ANSWERS_CLICK : 0;
    checks |= answered(WaySpace, MB_OK) == IDOK ? APP_GUI_BOX_ANSWERS_SPACE : 0;
    checks |= answered(WayEnter, MB_OK) == IDOK ? APP_GUI_BOX_ANSWERS_ENTER : 0;
    checks |= answered(WayEnterUnfocused, MB_OK) == IDOK ? APP_GUI_BOX_ANSWERS_ENTER_UNFOCUSED : 0;
    checks |= answered(WayEscape, MB_OK) == IDOK ? APP_GUI_BOX_ANSWERS_ESCAPE : 0;
    checks |= answered(WayClose, MB_OK) == IDOK ? APP_GUI_BOX_ANSWERS_CLOSE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
