/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * How many rows a list box shows, by the Windows its program was made for: a
 * dialog's lists of twelve heights as they are made, once they have read the
 * WM_SIZE they post themselves, given another font, and moved; then where and
 * how large lists of the program's own are, down to rows of one pixel. The
 * program is linked twice, for 4.0 and for 3.10, and Windows 95 prints the
 * same lines for both. A dialog's lists are told by their rows alone, for a
 * dialog of 3.10 has thinner edges there.
 */

#include "app_support.h"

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
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemWidth;
    unsigned int itemHeight;
    unsigned long itemData;
} MEASUREITEMSTRUCT;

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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                  WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall ScreenToClient(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                 const void *lpTemplate,
                                                                 void *hWndParent,
                                                                 void *lpDialogFunc,
                                                                 long dwInitParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall MapDialogRect(void *hDlg, RECT *lpRect);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetStockObject(int i);

#define WM_MEASUREITEM 0x002CU
#define WM_SETFONT 0x0030U
#define WM_INITDIALOG 0x0110U
#define WS_CHILD_VISIBLE 0x50000000UL
#define WS_BORDER 0x00800000UL
#define WS_TABSTOP 0x00010000UL
#define DIALOG_STYLE 0x80C80000UL
#define DS_SETFONT 0x40UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define LBS_OWNERDRAWFIXED 0x0010UL
#define LBS_NOINTEGRALHEIGHT 0x0100UL
#define CBS_SIMPLE 0x0001UL
#define CBS_DROPDOWNLIST 0x0003UL
#define CBS_NOINTEGRALHEIGHT 0x0400UL
#define CB_GETDROPPEDCONTROLRECT 0x0152U
#define GW_CHILD 5U
#define LB_GETITEMHEIGHT 0x01A1U
#define CLASS_LISTBOX 0x0083U
#define SYSTEM_FONT 13
#define PM_REMOVE 1U
#define FIRST 100
#define LISTS 12

static const int units[LISTS] = {16, 20, 24, 27, 30, 35, 40, 41, 45, 50, 57, 60};

static unsigned short template_words[400];
static unsigned int at;
static char line[160];
static unsigned int line_length;
/* What the owner of the lists says their rows are high. */
static unsigned int row_height;

static void add(const char *text)
{
    while (*text != '\0' && line_length + 3 < sizeof(line)) {
        line[line_length++] = *text++;
    }
}

static void add_number(long value)
{
    char digits[12];
    unsigned int place = sizeof(digits) - 1;

    if (value < 0) {
        add("-");
        value = -value;
    }
    digits[place] = '\0';
    do {
        digits[--place] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && place != 0);
    add(digits + place);
}

static void put(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

static void end_line(void)
{
    line[line_length++] = '\r';
    line[line_length++] = '\n';
    line[line_length] = '\0';
    put(line);
    line_length = 0;
}

static void word(unsigned int value)
{
    template_words[at++] = (unsigned short) value;
}

static void long_word(unsigned long value)
{
    word(value & 0xFFFFUL);
    word(value >> 16);
}

static void text_words(const char *text)
{
    do {
        word((unsigned char) *text);
    } while (*text++ != '\0');
}

static int __stdcall dialog_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    (void) hwnd;
    (void) wparam;
    (void) lparam;

    return message == WM_INITDIALOG;
}

static void *make_dialog(unsigned long style, int with_font)
{
    int which;

    at = 0;
    long_word(DIALOG_STYLE | (with_font ? DS_SETFONT : 0));
    long_word(0);
    word(LISTS);
    word(0);
    word(0);
    word(300);
    word(200);
    word(0);
    word(0);
    word(0);
    if (with_font) {
        word(8);
        text_words("MS Sans Serif");
    }
    for (which = 0; which < LISTS; which++) {
        at += at & 1U;
        long_word(style | WS_CHILD_VISIBLE | WS_TABSTOP);
        long_word(0);
        word(4 + 24 * (unsigned int) which);
        word(4);
        word(22);
        word((unsigned int) units[which]);
        word(FIRST + (unsigned int) which);
        word(0xFFFFU);
        word(CLASS_LISTBOX);
        word(0);
        word(0);
    }

    return CreateDialogIndirectParamA(GetModuleHandleA(0), template_words, 0,
                                      (void *) dialog_procedure, 0);
}

/* Every list's whole rows, and what is left over under them, which is nothing. */
static void tell(const char *when, void *dialog)
{
    long over = 0;
    int which;

    add(when);
    add(":");
    for (which = 0; which < LISTS; which++) {
        void *list = GetDlgItem(dialog, FIRST + which);
        long row = SendMessageA(list, LB_GETITEMHEIGHT, 0, 0);
        RECT inside = {0, 0, 0, 0};

        GetClientRect(list, &inside);
        add(" ");
        add_number(row != 0 ? inside.bottom / row : 0);
        over += row != 0 ? inside.bottom % row : 0;
    }
    if (over != 0) {
        add(" and ");
        add_number(over);
        add(" over");
    }
    end_line();
}

static void read_messages(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void one_dialog(const char *what, unsigned long style, int with_font)
{
    void *dialog = make_dialog(style, with_font);
    RECT asked = {4, 4, 26, 26};
    RECT got = {0, 0, 0, 0};
    int which;

    put(what);
    MapDialogRect(dialog, &asked);
    GetWindowRect(GetDlgItem(dialog, FIRST), &got);
    put(got.right - got.left == asked.right - asked.left       ? ", as wide as asked\r\n"
        : got.right - got.left == asked.right - asked.left + 2 ? ", two wider than asked\r\n"
                                                               : ", another width\r\n");
    tell("made", dialog);
    read_messages();
    tell("with their messages read", dialog);
    for (which = 0; which < LISTS; which++) {
        SendMessageA(GetDlgItem(dialog, FIRST + which), WM_SETFONT,
                     (unsigned int) GetStockObject(SYSTEM_FONT), 0);
    }
    for (which = 0; which < LISTS; which++) {
        MoveWindow(GetDlgItem(dialog, FIRST + which), 0, 0, 40, 72 + which, 0);
    }
    tell("in the system font, 72 to 83 high", dialog);
    DestroyWindow(dialog);
    read_messages();
}

static long __stdcall owner_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_MEASUREITEM) {
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = row_height;
        return 1;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Where it is in its parent's client, and how large, for 80 by 50 asked at 40,30. */
static void tell_place(const char *what, void *parent, void *hwnd)
{
    POINT origin = {0, 0};
    RECT place = {0, 0, 0, 0};

    ClientToScreen(parent, &origin);
    GetWindowRect(hwnd, &place);
    add(what);
    add(": at ");
    add_number(place.left - origin.x);
    add(",");
    add_number(place.top - origin.y);
    add(", ");
    add_number(place.right - place.left);
    add(" by ");
    add_number(place.bottom - place.top);
    end_line();
}

static void *make_child(void *parent, const char *class_name, unsigned long style,
                        unsigned long ex_style, int height)
{
    return CreateWindowExA(ex_style, class_name, "", style | WS_CHILD_VISIBLE, 40, 30, 80, height,
                           parent, (void *) 7, GetModuleHandleA(0), 0);
}

/* Rows of five pixels down to one, in a box 50 high as it is made and then moved to 50 to 53. */
static void low_rows(void *parent, const char *what, unsigned long style, unsigned long ex_style)
{
    for (row_height = 5; row_height != 0; row_height--) {
        void *list = make_child(parent, "LISTBOX", style | LBS_OWNERDRAWFIXED, ex_style, 50);
        RECT place = {0, 0, 0, 0};
        int height;

        add(what);
        add(", rows of ");
        add_number((long) row_height);
        add(":");
        for (height = 49; height <= 53; height++) {
            if (height > 49) {
                MoveWindow(list, 40, 30, 80, height, 0);
            }
            read_messages();
            GetWindowRect(list, &place);
            add(" ");
            add_number(place.bottom - place.top);
        }
        end_line();
        DestroyWindow(list);
    }
}

static void own_lists(void)
{
    WNDCLASSA wc = {0};
    RECT list = {0, 0, 0, 0};
    void *parent;
    void *child;

    wc.lpfnWndProc = (void *) owner_procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "ListOwner";
    (void) RegisterClassA(&wc);
    parent = CreateWindowExA(0, "ListOwner", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 260,
                             0, 0, GetModuleHandleA(0), 0);

    child = make_child(parent, "LISTBOX", LBS_NOINTEGRALHEIGHT, 0, 50);
    tell_place("a list of any height", parent, child);
    DestroyWindow(child);
    /* As programs make a class of their own of the system's. */
    (void) GetClassInfoA(0, "LISTBOX", &wc);
    wc.lpszClassName = "OwnList";
    wc.hInstance = GetModuleHandleA(0);
    (void) RegisterClassA(&wc);
    child = make_child(parent, "OwnList", LBS_NOINTEGRALHEIGHT, 0, 50);
    tell_place("one of a class made of it", parent, child);
    DestroyWindow(child);
    child = make_child(parent, "EDIT", 0, 0, 50);
    tell_place("an edit", parent, child);
    DestroyWindow(child);
    child = make_child(parent, "COMBOBOX", CBS_SIMPLE, 0, 90);
    tell_place("the first child of a simple combo box", parent, GetWindow(child, GW_CHILD));
    DestroyWindow(child);
    child = make_child(parent, "COMBOBOX", CBS_DROPDOWNLIST | CBS_NOINTEGRALHEIGHT, 0, 90);
    SendMessageA(child, CB_GETDROPPEDCONTROLRECT, 0, (long) &list);
    ScreenToClient(parent, (POINT *) &list.left);
    ScreenToClient(parent, (POINT *) &list.right);
    add("the list of one that is closed: at ");
    add_number(list.left);
    add(",");
    add_number(list.top);
    add(", ");
    add_number(list.right - list.left);
    add(" by ");
    add_number(list.bottom - list.top);
    end_line();
    DestroyWindow(child);
    low_rows(parent, "no edge", 0, 0);
    low_rows(parent, "a border", WS_BORDER, 0);
    low_rows(parent, "a client edge", 0, WS_EX_CLIENTEDGE);
    low_rows(parent, "both", WS_BORDER, WS_EX_CLIENTEDGE);
    DestroyWindow(parent);
}

void mainCRTStartup(void)
{
    one_dialog("with a border and a font", WS_BORDER, 1);
    one_dialog("with a border, in the system font", WS_BORDER, 0);
    one_dialog("without a border", 0, 1);
    one_dialog("drawn by their owner", WS_BORDER | LBS_OWNERDRAWFIXED, 1);
    own_lists();
    ExitProcess(0);
}
