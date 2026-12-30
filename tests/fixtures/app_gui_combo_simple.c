/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A simple combo box given other sizes. Its list, 24 pixels down with the
 * system font's rows of 16 and a frame of 4, has the box's new room as soon as
 * MoveWindow returns, cut to whole rows (Q100LIST measured the same with rows
 * of 13). It reports through its exit status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define CBS_SIMPLE 0x0001UL
#define CBS_NOINTEGRALHEIGHT 0x0400UL
#define LIST_ID 1000

static void *parent;

static void *simple(unsigned long style)
{
    return CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_SIMPLE | style, 10, 10,
                           90, 124, parent, 0, GetModuleHandleA(0), 0);
}

/* Whether the list lies under the field, so wide and so high. */
static int list_is(void *box, long width, long height)
{
    RECT whole = {0, 0, 0, 0};
    RECT list = {0, 0, 0, 0};

    (void) GetWindowRect(box, &whole);
    (void) GetWindowRect(GetDlgItem(box, LIST_ID), &list);

    return list.top - whole.top == 24 && list.left == whole.left &&
           list.right - list.left == width && list.bottom - list.top == height;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *box;
    void *exact;

    parent = CreateWindowExA(0, "STATIC", "", WS_POPUP | WS_VISIBLE, 20, 20, 400, 300, 0, 0,
                             GetModuleHandleA(0), 0);
    box = simple(0);
    exact = simple(CBS_NOINTEGRALHEIGHT);

    checks |= list_is(box, 90, 100) ? APP_GUI_COMBO_SIMPLE_MADE : 0;
    (void) MoveWindow(box, 10, 10, 90, 150, 1);
    checks |= list_is(box, 90, 116) ? APP_GUI_COMBO_SIMPLE_TALLER : 0;
    (void) MoveWindow(box, 10, 10, 90, 75, 1);
    checks |= list_is(box, 90, 36) ? APP_GUI_COMBO_SIMPLE_SHORTER : 0;
    (void) MoveWindow(box, 10, 10, 130, 75, 1);
    checks |= list_is(box, 130, 36) ? APP_GUI_COMBO_SIMPLE_WIDER : 0;
    (void) MoveWindow(exact, 10, 10, 90, 151, 1);
    checks |= list_is(exact, 90, 127) ? APP_GUI_COMBO_SIMPLE_NOT_CUT : 0;
    (void) DestroyWindow(parent);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
