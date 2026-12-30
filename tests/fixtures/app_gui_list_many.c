/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Long lists. A list box takes items as long as there is memory, 32767 at
 * most, so its memory has to grow with them: a program that fills a drop-down
 * list with the numbers up to 1024 is an ordinary one. It reports through its
 * exit status (ADR-029).
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);

#define WS_POPUP 0x80000000UL
#define LBS_EXTENDEDSEL 0x0800UL
#define CBS_DROPDOWNLIST 0x0003UL
#define CBS_SORT 0x0100UL

#define LB_ADDSTRING 0x0180
#define LB_RESETCONTENT 0x0184
#define LB_GETTEXT 0x0189
#define LB_GETCOUNT 0x018B
#define LB_GETSELCOUNT 0x0190
#define LB_GETSELITEMS 0x0191
#define LB_SELITEMRANGE 0x019B
#define CB_ADDSTRING 0x0143
#define CB_GETCOUNT 0x0146
#define CB_GETLBTEXT 0x0148

#define ITEMS 1024
#define FIRST_SELECTED 100
#define LAST_SELECTED 899
#define SELECTED (LAST_SELECTED - FIRST_SELECTED + 1)

static int chosen[SELECTED + 1];

/* Four digits, so that the order of the text is the numbers'. */
static void number(char *text, int value)
{
    int at;

    for (at = 3; at >= 0; at--) {
        text[at] = (char) ('0' + value % 10);
        value /= 10;
    }
    text[4] = 0;
}

static int same(const char *a, const char *b)
{
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static void *window(const char *class_name, unsigned long style)
{
    return CreateWindowExA(0, class_name, "", WS_POPUP | style, 20, 20, 120, 100, 0, 0,
                           GetModuleHandleA(0), 0);
}

/* Whether each item reads as its number. */
static int reads(void *hwnd, unsigned int message)
{
    char expected[8];
    char text[8];
    int index;

    for (index = 0; index < ITEMS; index++) {
        number(expected, index);
        if (SendMessageA(hwnd, message, (unsigned int) index, (long) text) != 4 ||
            !same(text, expected)) {
            return 0;
        }
    }

    return 1;
}

void mainCRTStartup(void)
{
    void *list = window("LISTBOX", LBS_EXTENDEDSEL);
    void *combo = window("COMBOBOX", CBS_DROPDOWNLIST | CBS_SORT);
    unsigned long checks = 0;
    char text[8];
    int added = 0;
    int right = 1;
    int index;

    for (index = 0; index < ITEMS; index++) {
        number(text, index);
        added += SendMessageA(list, LB_ADDSTRING, 0, (long) text) == index;
    }
    if (added == ITEMS && SendMessageA(list, LB_GETCOUNT, 0, 0) == ITEMS) {
        checks |= APP_GUI_LIST_MANY_ADDED;
    }
    if (reads(list, LB_GETTEXT)) {
        checks |= APP_GUI_LIST_MANY_TEXT;
    }

    chosen[SELECTED] = -7;
    (void) SendMessageA(list, LB_SELITEMRANGE, 1, FIRST_SELECTED | ((long) LAST_SELECTED << 16));
    right = SendMessageA(list, LB_GETSELCOUNT, 0, 0) == SELECTED &&
            SendMessageA(list, LB_GETSELITEMS, ITEMS, (long) chosen) == SELECTED;
    for (index = 0; index < SELECTED; index++) {
        right = right && chosen[index] == FIRST_SELECTED + index;
    }
    if (right && chosen[SELECTED] == -7) {
        checks |= APP_GUI_LIST_MANY_SELECTED;
    }

    /* The last first, so that each goes ahead of all the others. */
    for (index = ITEMS - 1; index >= 0; index--) {
        number(text, index);
        (void) SendMessageA(combo, CB_ADDSTRING, 0, (long) text);
    }
    if (SendMessageA(combo, CB_GETCOUNT, 0, 0) == ITEMS && reads(combo, CB_GETLBTEXT)) {
        checks |= APP_GUI_LIST_MANY_COMBO;
    }

    (void) SendMessageA(list, LB_RESETCONTENT, 0, 0);
    number(text, 7);
    if (SendMessageA(list, LB_GETCOUNT, 0, 0) == 0 &&
        SendMessageA(list, LB_ADDSTRING, 0, (long) text) == 0 &&
        SendMessageA(list, LB_GETTEXT, 0, (long) text) == 4 && same(text, "0007")) {
        checks |= APP_GUI_LIST_MANY_EMPTIED;
    }
    (void) DestroyWindow(combo);
    (void) DestroyWindow(list);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
