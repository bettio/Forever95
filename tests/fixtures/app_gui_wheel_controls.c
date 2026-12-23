/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the system's own controls do with the mouse's wheel, which Windows NT
 * 4.0 brought (PROVISIONAL):
 *   - an edit box of several lines goes 3 lines a notch, or as many as
 *     SystemParametersInfoA says, a page less a line at most; parts of a notch
 *     add up; Shift held, the box stays and its parent hears of the wheel; an
 *     edit box of one line leaves it to its parent;
 *   - with a horizontal bar alone it goes across by characters, and with none
 *     it stays, its parent hearing nothing;
 *   - a list box moves its view, not its selection, by items, by whole columns,
 *     or across; with no bar it stays too;
 *   - a closed combo box takes the next item or the one before, telling its
 *     parent, but not with the extended interface; one whose list shows
 *     scrolls that;
 *   - the folder tree of SHBrowseForFolderA's box moves its view.
 * The program turns the wheel with mouse_event, so each turn takes the way of
 * a real one, and reports in its exit status (ADR-029).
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    void *hwndOwner;
    const void *pidlRoot;
    char *pszDisplayName;
    const char *lpszTitle;
    unsigned int ulFlags;
    void *lpfn;
    long lParam;
    int iImage;
} BROWSEINFOA;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall GetCaretPos(POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hWndParent, void *hWndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetScrollPos(void *hWnd, int nBar);
__declspec(dllimport) long __stdcall GetDialogBaseUnits(void);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall SHBrowseForFolderA(BROWSEINFOA *lpbi);

#define WM_SETTEXT 0x000CU
#define WM_GETTEXT 0x000DU
#define WM_COMMAND 0x0111U
#define WM_HSCROLL 0x0114U
#define WM_MOUSEWHEEL 0x020AU
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define ES_MULTILINE 0x0004UL
#define ES_AUTOVSCROLL 0x0040UL
#define ES_AUTOHSCROLL 0x0080UL
#define EM_GETSEL 0x00B0U
#define EM_GETRECT 0x00B2U
#define EM_SETSEL 0x00B1U
#define EM_GETFIRSTVISIBLELINE 0x00CEU
#define LBS_NOTIFY 0x0001UL
#define LBS_MULTICOLUMN 0x0200UL
#define LB_ADDSTRING 0x0180U
#define LB_SETCURSEL 0x0186U
#define LB_GETCURSEL 0x0188U
#define LB_GETCOUNT 0x018BU
#define LB_GETTOPINDEX 0x018EU
#define LB_SETTOPINDEX 0x0197U
#define LB_SETHORIZONTALEXTENT 0x0194U
#define LB_SETCOLUMNWIDTH 0x0195U
#define CBS_SIMPLE 1UL
#define CBS_DROPDOWN 2UL
#define CBS_DROPDOWNLIST 3UL
#define CB_ADDSTRING 0x0143U
#define CB_GETCURSEL 0x0147U
#define CB_SETCURSEL 0x014EU
#define CB_SHOWDROPDOWN 0x014FU
#define CB_SETEXTENDEDUI 0x0155U
#define CBN_SELCHANGE 1U
#define TVM_GETNEXTITEM 0x110AU
#define TVGN_FIRSTVISIBLE 0x0005U
#define TVGN_NEXTVISIBLE 0x0006U
#define TVGN_CARET 0x0009U
#define BFFM_INITIALIZED 1U
#define IDCANCEL 2U
#define GW_HWNDNEXT 2U
#define GW_CHILD 5U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SB_LINERIGHT 1U
#define SB_LEFT 6U
#define SB_HORZ 0
#define SPI_SETWHEELSCROLLLINES 105U
#define WHEEL_PAGESCROLL 0xFFFFFFFFU
#define PM_REMOVE 0x0001U
#define VK_SHIFT 0x10
#define SCAN_SHIFT 0x2A
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_WHEEL 0x0800UL
#define FONT_HEIGHT 16

#define ITEMS 40
#define TREE_TIMER 7U
#define TREE_MS 100U

static void *top;
/* What the parent heard since the last turn. */
static int parent_turns;
static int commands;
static unsigned int command_code;
static unsigned long tree_checks;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_MOUSEWHEEL) {
        parent_turns++;
    }
    if (message == WM_COMMAND) {
        commands++;
        command_code = wparam >> 16;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* The wheel turned once; what the parent hears is counted from here. */
static void turn(int by)
{
    pump();
    parent_turns = 0;
    commands = 0;
    command_code = 0;
    mouse_event(MOUSEEVENTF_WHEEL, 0, 0, (unsigned long) by, 0);
    pump();
}

static void set_lines(unsigned int lines)
{
    SystemParametersInfoA(SPI_SETWHEELSCROLLLINES, lines, 0, 0);
}

static void *make(const char *name, unsigned long style, int x, int y, int width, int height)
{
    return CreateWindowExA(0, name, "", WS_CHILD | WS_VISIBLE | style, x, y, width, height, top, 0,
                           GetModuleHandleA(0), 0);
}

/* A box of @p ITEMS lines, "line 00 ..." on, the first of them long. */
static void *make_memo(unsigned long bars, int x)
{
    static char text[ITEMS * 9 + 200];
    unsigned long at = 0;
    void *memo = make("EDIT", ES_MULTILINE | ES_AUTOVSCROLL | bars, x, 10, 150, 110);

    for (int line = 0; line < ITEMS; line++) {
        for (const char *c = "line "; *c != '\0'; c++) {
            text[at++] = *c;
        }
        text[at++] = (char) ('0' + line / 10);
        text[at++] = (char) ('0' + line % 10);
        for (int extra = 0; line == 0 && extra < 100; extra++) {
            text[at++] = 'x';
        }
        text[at++] = '\r';
        text[at++] = '\n';
    }
    text[at] = '\0';
    SendMessageA(memo, WM_SETTEXT, 0, (long) text);

    return memo;
}

static void fill(void *list, unsigned int add)
{
    char text[] = "item 00";

    for (int item = 0; item < ITEMS; item++) {
        text[5] = (char) ('0' + item / 10);
        text[6] = (char) ('0' + item % 10);
        SendMessageA(list, add, 0, (long) text);
    }
}

static long first_line(void *memo)
{
    return SendMessageA(memo, EM_GETFIRSTVISIBLELINE, 0, 0);
}

static long top_item(void *list)
{
    return SendMessageA(list, LB_GETTOPINDEX, 0, 0);
}

static unsigned long check_memo(void)
{
    void *memo = make_memo(WS_VSCROLL, 10);
    unsigned long checks = 0;
    RECT rect;
    long shown;

    SetFocus(memo);
    SendMessageA(memo, EM_SETSEL, 2, 5);
    SendMessageA(memo, EM_GETRECT, 0, (long) &rect);
    shown = (rect.bottom - rect.top) / FONT_HEIGHT;

    turn(-120);
    if (first_line(memo) == 3 && parent_turns == 0) {
        turn(-240);
        if (first_line(memo) == 9) {
            turn(120);
            if (first_line(memo) == 6 && SendMessageA(memo, EM_GETSEL, 0, 0) == 0x00050002L &&
                SendMessageA(memo, WM_MOUSEWHEEL, 0, 0) == 1) {
                checks |= APP_GUI_WHEEL_CONTROLS_MEMO;
            }
        }
    }

    turn(1200);
    turn(-50);
    turn(-50);
    if (first_line(memo) == 0) {
        turn(-50);
        if (first_line(memo) == 3) {
            turn(-90);
            if (first_line(memo) == 6) {
                checks |= APP_GUI_WHEEL_CONTROLS_PARTS;
            }
        }
    }

    turn(1200);
    set_lines(1);
    turn(-120);
    if (first_line(memo) == 1) {
        set_lines(0);
        turn(-120);
        set_lines(WHEEL_PAGESCROLL);
        if (first_line(memo) == 1 && parent_turns == 0) {
            turn(-120);
            if (shown > 4 && first_line(memo) == shown) {
                checks |= APP_GUI_WHEEL_CONTROLS_LINES;
            }
        }
    }
    set_lines(3);

    turn(1200);
    keybd_event(VK_SHIFT, SCAN_SHIFT, 0, 0);
    turn(-120);
    keybd_event(VK_SHIFT, SCAN_SHIFT, KEYEVENTF_KEYUP, 0);
    if (first_line(memo) == 0 && parent_turns == 1) {
        checks |= APP_GUI_WHEEL_CONTROLS_SHIFT;
    }
    DestroyWindow(memo);

    return checks;
}

static unsigned long check_other_edits(void)
{
    void *across = make_memo(WS_HSCROLL | ES_AUTOHSCROLL, 10);
    void *bare = make_memo(ES_AUTOHSCROLL, 170);
    void *single = make("EDIT", 0, 10, 130, 150, 24);
    unsigned long checks = 0;
    POINT before;
    POINT after;
    int step;

    SendMessageA(across, WM_HSCROLL, SB_LINERIGHT, 0);
    step = GetScrollPos(across, SB_HORZ);
    SendMessageA(across, WM_HSCROLL, SB_LEFT, 0);
    SetFocus(across);
    turn(-120);
    if (step > 0 && GetScrollPos(across, SB_HORZ) == 3 * step && first_line(across) == 0) {
        checks |= APP_GUI_WHEEL_CONTROLS_ACROSS;
    }

    /* The caret, before the first character, shows that it went across no more than down. */
    SetFocus(bare);
    GetCaretPos(&before);
    turn(-120);
    GetCaretPos(&after);
    if (first_line(bare) == 0 && after.x == before.x && after.y == before.y && parent_turns == 0) {
        checks |= APP_GUI_WHEEL_CONTROLS_BARE;
    }

    SetFocus(single);
    turn(-120);
    if (parent_turns == 1) {
        checks |= APP_GUI_WHEEL_CONTROLS_SINGLE;
    }
    DestroyWindow(across);
    DestroyWindow(bare);
    DestroyWindow(single);

    return checks;
}

static unsigned long check_lists(void)
{
    void *list = make("LISTBOX", LBS_NOTIFY | WS_VSCROLL, 10, 10, 120, 100);
    void *bare = make("LISTBOX", LBS_NOTIFY, 140, 10, 120, 100);
    void *columns = make("LISTBOX", LBS_NOTIFY | LBS_MULTICOLUMN | WS_HSCROLL, 270, 10, 124, 100);
    void *wide = make("LISTBOX", LBS_NOTIFY | WS_HSCROLL, 400, 10, 120, 100);
    unsigned long checks = 0;
    long rows;
    long last;

    fill(list, LB_ADDSTRING);
    fill(bare, LB_ADDSTRING);
    fill(columns, LB_ADDSTRING);
    fill(wide, LB_ADDSTRING);
    /* The last page's top says how many rows show. */
    SendMessageA(list, LB_SETTOPINDEX, ITEMS - 1, 0);
    last = top_item(list);
    SendMessageA(list, LB_SETTOPINDEX, 0, 0);

    SetFocus(list);
    SendMessageA(list, LB_SETCURSEL, 1, 0);
    turn(-120);
    if (top_item(list) == 3 && SendMessageA(list, LB_GETCURSEL, 0, 0) == 1 && parent_turns == 0 &&
        commands == 0 && SendMessageA(list, WM_MOUSEWHEEL, 0, 0) == 1) {
        turn(-2400);
        if (last > 10 && last < ITEMS - 1 && top_item(list) == last) {
            turn(2400);
            set_lines(WHEEL_PAGESCROLL);
            turn(-120);
            if (top_item(list) == ITEMS - last - 1) {
                checks |= APP_GUI_WHEEL_CONTROLS_LIST;
            }
            set_lines(3);
        }
    }

    SetFocus(bare);
    turn(-120);
    if (top_item(bare) == 0 && parent_turns == 0) {
        checks |= APP_GUI_WHEEL_CONTROLS_LIST_BARE;
    }

    /* Two whole columns of 60 show, so a notch is two and not three, from any of them. */
    SendMessageA(columns, LB_SETCOLUMNWIDTH, 60, 0);
    SendMessageA(columns, WM_HSCROLL, SB_LINERIGHT, 0);
    rows = top_item(columns);
    SendMessageA(columns, WM_HSCROLL, SB_LEFT, 0);
    SetFocus(columns);
    turn(-120);
    if (rows > 1 && top_item(columns) == 2 * rows && parent_turns == 0) {
        turn(-120);
        if (top_item(columns) == 4 * rows) {
            checks |= APP_GUI_WHEEL_CONTROLS_COLUMNS;
        }
    }

    SendMessageA(wide, LB_SETHORIZONTALEXTENT, 1000, 0);
    SetFocus(wide);
    turn(-120);
    if (GetScrollPos(wide, SB_HORZ) == 3 * (int) (GetDialogBaseUnits() & 0xFFFF) &&
        top_item(wide) == 0) {
        checks |= APP_GUI_WHEEL_CONTROLS_WIDE;
    }
    DestroyWindow(list);
    DestroyWindow(bare);
    DestroyWindow(columns);
    DestroyWindow(wide);

    return checks;
}

static long selected(void *combo)
{
    return SendMessageA(combo, CB_GETCURSEL, 0, 0);
}

/* The list inside a CBS_SIMPLE box: the child that says it holds the items. */
static void *list_in(void *combo)
{
    void *child = GetWindow(combo, GW_CHILD);

    while (child != 0 && SendMessageA(child, LB_GETCOUNT, 0, 0) != ITEMS) {
        child = GetWindow(child, GW_HWNDNEXT);
    }

    return child;
}

static unsigned long check_combos(void)
{
    void *closed = make("COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL, 10, 10, 120, 120);
    void *typed = make("COMBOBOX", CBS_DROPDOWN | WS_VSCROLL, 140, 10, 120, 120);
    void *simple = make("COMBOBOX", CBS_SIMPLE | WS_VSCROLL, 270, 10, 120, 120);
    unsigned long checks = 0;
    char text[16] = "";
    void *list;

    fill(closed, CB_ADDSTRING);
    fill(typed, CB_ADDSTRING);
    fill(simple, CB_ADDSTRING);

    SetFocus(closed);
    SendMessageA(closed, CB_SETCURSEL, 5, 0);
    turn(-120);
    if (selected(closed) == 6 && commands >= 1 && command_code == CBN_SELCHANGE &&
        parent_turns == 0) {
        turn(-240);
        if (selected(closed) == 8) {
            turn(120);
            if (selected(closed) == 7) {
                SendMessageA(closed, CB_SETEXTENDEDUI, 1, 0);
                turn(-120);
                SendMessageA(closed, CB_SETEXTENDEDUI, 0, 0);
                if (selected(closed) == 7 && commands == 0 && parent_turns == 0) {
                    checks |= APP_GUI_WHEEL_CONTROLS_COMBO;
                }
            }
        }
    }

    /* The focus is in the box's edit, which leaves the wheel to the box. */
    SetFocus(typed);
    SendMessageA(typed, CB_SETCURSEL, 5, 0);
    turn(120);
    SendMessageA(typed, WM_GETTEXT, sizeof(text), (long) text);
    if (selected(typed) == 4 && app_text_equal(text, "item 04") && parent_turns == 0) {
        checks |= APP_GUI_WHEEL_CONTROLS_COMBO_EDIT;
    }

    SetFocus(closed);
    SendMessageA(closed, CB_SETCURSEL, 0, 0);
    SendMessageA(closed, CB_SHOWDROPDOWN, 1, 0);
    list = FindWindowExA(0, 0, "ComboLBox", 0);
    turn(-120);
    if (list != 0 && top_item(list) == 3 && selected(closed) == 0 && parent_turns == 0) {
        SendMessageA(closed, CB_SHOWDROPDOWN, 0, 0);
        list = list_in(simple);
        SetFocus(simple);
        turn(-120);
        if (list != 0 && top_item(list) == 3 && selected(simple) == -1) {
            checks |= APP_GUI_WHEEL_CONTROLS_COMBO_LIST;
        }
    }
    DestroyWindow(closed);
    DestroyWindow(typed);
    DestroyWindow(simple);

    return checks;
}

static void *tree_item(void *tree, unsigned int which, void *item)
{
    return (void *) SendMessageA(tree, TVM_GETNEXTITEM, which, (long) item);
}

/* The box's tree cut to two rows, so that it has something to scroll: one item a notch. */
static void __stdcall tree_shown(void *box, unsigned int message, unsigned int id,
                                 unsigned long time)
{
    void *tree = FindWindowExA(box, 0, "SysTreeView32", 0);
    void *first;
    void *caret;

    (void) message;
    (void) time;
    KillTimer(box, id);
    SetWindowPos(tree, 0, 0, 0, 200, 36, SWP_NOMOVE | SWP_NOZORDER);
    SetFocus(tree);
    turn(2400);
    first = tree_item(tree, TVGN_FIRSTVISIBLE, 0);
    caret = tree_item(tree, TVGN_CARET, 0);
    turn(-120);
    if (first != 0 && tree_item(tree, TVGN_FIRSTVISIBLE, 0) != first &&
        tree_item(tree, TVGN_FIRSTVISIBLE, 0) == tree_item(tree, TVGN_NEXTVISIBLE, first) &&
        tree_item(tree, TVGN_CARET, 0) == caret && SendMessageA(tree, WM_MOUSEWHEEL, 0, 0) == 1) {
        tree_checks = APP_GUI_WHEEL_CONTROLS_TREE;
    }
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
}

static int __stdcall browsed(void *box, unsigned int message, long lparam, long data)
{
    (void) lparam;
    (void) data;
    if (message == BFFM_INITIALIZED) {
        SetTimer(box, TREE_TIMER, TREE_MS, (void *) tree_shown);
    }

    return 0;
}

static unsigned long check_tree(void)
{
    static char display[260];
    BROWSEINFOA info;

    app_fill(&info, 0, sizeof(info));
    info.pszDisplayName = display;
    info.lpszTitle = "The wheel";
    info.lpfn = (void *) browsed;

    return SHBrowseForFolderA(&info) == 0 ? tree_checks : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_WHEEL_CONTROLS";
    RegisterClassA(&window_class);
    top = CreateWindowExA(0, "F95_WHEEL_CONTROLS", "controls", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20,
                          20, 580, 240, 0, 0, GetModuleHandleA(0), 0);
    if (top == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_memo();
    checks |= check_other_edits();
    checks |= check_lists();
    checks |= check_combos();
    checks |= check_tree();

    DestroyWindow(top);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
