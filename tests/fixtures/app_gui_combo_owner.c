/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Who draws an owner-drawn combo box's field. A CBS_DROPDOWNLIST's field is
 * the owner's to draw (ODS_COMBOBOXEDIT, item -1 when nothing is chosen, as
 * Q39ODRAW measured); a CBS_DROPDOWN's field is its edit control, and the
 * owner is asked only for the list's rows (WordPad's font box, which takes
 * every item's value for a font's description). At the end, the drop-down
 * given a text chooses nothing. It reports what it found in its exit status
 * (ADR-029).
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
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemAction;
    unsigned int itemState;
    void *hwndItem;
    void *hDC;
    long left;
    long top;
    long right;
    long bottom;
    unsigned long itemData;
} DRAWITEMSTRUCT;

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
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemWidth;
    unsigned int itemHeight;
    unsigned long itemData;
} MEASUREITEMSTRUCT;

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
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);

#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define CBS_DROPDOWN 0x0002UL
#define CBS_DROPDOWNLIST 0x0003UL
#define CBS_OWNERDRAWFIXED 0x0010UL
#define CBS_HASSTRINGS 0x0200UL
#define WM_DRAWITEM 0x002B
#define WM_MEASUREITEM 0x002C
#define CB_ADDSTRING 0x0143
#define WM_SETTEXT 0x000C
#define CB_SETCURSEL 0x014E
#define CB_GETCURSEL 0x0147
#define CB_SHOWDROPDOWN 0x014F
#define ODT_COMBOBOX 3
#define ODS_COMBOBOXEDIT 0x1000
#define SW_SHOW 5
#define PM_REMOVE 1
#define DROPDOWN_ID 0x00A5
#define DROPDOWNLIST_ID 0x00A6

/* For each box: its field's draws, and its rows' draws. */
static int field_drawn[2];
static int rows_drawn[2];
/* A field draw handed the value of no item, which WordPad would read as a description. */
static int field_without_item;

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_MEASUREITEM) {
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = 14;
        return 1;
    }
    if (message == WM_DRAWITEM) {
        const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *) lparam;
        int which = item->CtlID == DROPDOWN_ID ? 0 : 1;

        if (item->CtlType == ODT_COMBOBOX && (item->itemState & ODS_COMBOBOXEDIT) != 0) {
            field_drawn[which]++;
            if (which == 0 && item->itemData == 0xFFFFFFFFUL) {
                field_without_item++;
            }
        } else if (item->CtlType == ODT_COMBOBOX && item->itemID != 0xFFFFFFFFU) {
            rows_drawn[which]++;
        }
        return 1;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* What is waiting to be painted, the dropped list's rows among it. */
static void pump(void)
{
    MSG message;
    int round;

    for (round = 0; round < 50; round++) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
    }
}

static void *combo(void *parent, unsigned long kind, unsigned long id, int x)
{
    void *box = CreateWindowExA(0, "ComboBox", "",
                                WS_CHILD | WS_VISIBLE | WS_VSCROLL | kind | CBS_OWNERDRAWFIXED |
                                    CBS_HASSTRINGS,
                                x, 10, 120, 120, parent, (void *) id, GetModuleHandleA(0), 0);

    SendMessageA(box, CB_ADDSTRING, 0, (long) "Arial");
    SendMessageA(box, CB_ADDSTRING, 0, (long) "Courier New");
    SendMessageA(box, CB_ADDSTRING, 0, (long) "Times New Roman");

    return box;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    void *window;
    void *dropdown;
    void *dropdownlist;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) parent_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_COMBO_OWNER";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_COMBO_OWNER", "combos", WS_OVERLAPPEDWINDOW, 20, 20, 320, 200,
                             0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    dropdown = combo(window, CBS_DROPDOWN, DROPDOWN_ID, 10);
    dropdownlist = combo(window, CBS_DROPDOWNLIST, DROPDOWNLIST_ID, 160);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    SendMessageA(dropdown, CB_SETCURSEL, 1, 0);
    SendMessageA(dropdownlist, CB_SETCURSEL, 1, 0);
    pump();

    /* The list's field is the owner's, drawn as soon as the box is. */
    if (field_drawn[1] != 0) {
        checks |= APP_GUI_COMBO_OWNER_LIST_FIELD;
    }
    /* The drop-down's field is its edit: no field draw at all, none with no item's value. */
    if (field_drawn[0] == 0 && field_without_item == 0) {
        checks |= APP_GUI_COMBO_OWNER_EDIT_FIELD;
    }

    SendMessageA(dropdown, CB_SHOWDROPDOWN, 1, 0);
    pump();
    SendMessageA(dropdown, CB_SHOWDROPDOWN, 0, 0);
    /* Its list's rows are the owner's to draw, as any owner-drawn list's are. */
    if (rows_drawn[0] != 0 && field_drawn[0] == 0) {
        checks |= APP_GUI_COMBO_OWNER_ROWS;
    }

    /* A text of the program's own is no item's, so none is chosen any more. */
    SendMessageA(dropdown, CB_SETCURSEL, 1, 0);
    if (SendMessageA(dropdown, CB_GETCURSEL, 0, 0) == 1) {
        SendMessageA(dropdown, WM_SETTEXT, 0, (long) "of its own");
        if (SendMessageA(dropdown, CB_GETCURSEL, 0, 0) == -1) {
            checks |= APP_GUI_COMBO_OWNER_TEXT;
        }
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
