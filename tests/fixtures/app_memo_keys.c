/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The memo keys program: a multi-line EDIT worked with keybd_event through a
 * message loop of its own, as Q22MEMO worked Windows 95's. It types, deletes
 * across lines, moves with the arrows, Ctrl and Shift, pages, uses the
 * clipboard keys, EM_REPLACESEL and EM_UNDO, and the clipboard messages.
 * The parent counts what the box tells it and how often the box asks for its
 * colours, and the loop counts the box's WM_PAINTs. Where the answer does
 * not depend on the font, it is the one Windows 95 gave. One bit per part,
 * with the app_checks signature (ADR-029).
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define ES_MULTILINE 0x0004UL
#define ES_AUTOVSCROLL 0x0040UL
#define ES_AUTOHSCROLL 0x0080UL
#define ES_NOHIDESEL 0x0100UL
#define SW_SHOW 5
#define COLOR_WINDOW 5

#define WM_SETREDRAW 0x000BU
#define WM_SETFONT 0x0030U
#define SYSTEM_FIXED_FONT 16
#define WM_GETTEXT 0x000DU
#define WM_GETTEXTLENGTH 0x000EU
#define WM_PAINT 0x000FU
#define WM_COMMAND 0x0111U
#define WM_TIMER 0x0113U
#define WM_CTLCOLOREDIT 0x0133U
#define WM_CUT 0x0300U
#define WM_COPY 0x0301U
#define WM_PASTE 0x0302U
#define WM_CLEAR 0x0303U
#define EM_GETSEL 0x00B0U
#define EM_SETSEL 0x00B1U
#define EM_GETMODIFY 0x00B8U
#define EM_GETLINECOUNT 0x00BAU
#define EM_REPLACESEL 0x00C2U
#define EM_CANUNDO 0x00C6U
#define EM_UNDO 0x00C7U
#define EM_EMPTYUNDOBUFFER 0x00CDU
#define EM_GETFIRSTVISIBLELINE 0x00CEU
#define EM_LINESCROLL 0x00B6U
#define EM_SCROLLCARET 0x00B7U
#define EN_CHANGE 0x0300U
#define EN_UPDATE 0x0400U
#define EN_HSCROLL 0x0601U
#define EN_VSCROLL 0x0602U

#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E

#define SHIFT 1
#define CONTROL 2

#define EDIT_ID 15
#define PUMP_TIMER 7U
#define PUMP_MS 50U
#define SEL(start, end) ((long) ((unsigned long) (start) | ((unsigned long) (end) << 16)))

__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetCaretPos(POINT *lpPoint);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                               int bRepaint);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

static const char t1[] =
    "First line\r\n\tTab\r\nThe third line is long enough to scroll sideways in the box\r\n\r\nend";

static void *window;
static void *edit;
static char t2[300];
static char text[1024];
static unsigned long updates;
static unsigned long changes;
static unsigned long hscrolls;
static unsigned long vscrolls;
static unsigned long colours;
/* How many colour asks came before the first EN_VSCROLL since the counts were reset. */
static unsigned long colours_before_vscroll;
static unsigned long paints;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_COMMAND && (wparam & 0xFFFF) == EDIT_ID) {
        unsigned int code = wparam >> 16;

        updates += code == EN_UPDATE ? 1 : 0;
        changes += code == EN_CHANGE ? 1 : 0;
        hscrolls += code == EN_HSCROLL ? 1 : 0;
        if (code == EN_VSCROLL && vscrolls == 0) {
            colours_before_vscroll = colours;
        }
        vscrolls += code == EN_VSCROLL ? 1 : 0;
    }
    if (message == WM_CTLCOLOREDIT && (void *) lparam == edit) {
        colours++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long send(unsigned int message, unsigned int wparam, long lparam)
{
    return SendMessageA(edit, message, wparam, lparam);
}

static void reset_counts(void)
{
    updates = changes = hscrolls = vscrolls = colours = paints = 0;
}

/* Everything the keys caused, their characters and paints included, before the timer comes. */
static void pump(void)
{
    MSG message;

    SetTimer(window, PUMP_TIMER, PUMP_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == window) {
            break;
        }
        if (message.message == WM_PAINT && message.hwnd == edit) {
            paints++;
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    KillTimer(window, PUMP_TIMER);
}

static unsigned long extended(unsigned char vk)
{
    return (vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE
               ? KEYEVENTF_EXTENDEDKEY
               : 0;
}

/* One key pressed and let go with Shift and Ctrl as asked, then everything it caused. */
static void press(unsigned char vk, int mods)
{
    if (mods & CONTROL) {
        keybd_event(VK_CONTROL, 0x1D, 0, 0);
    }
    if (mods & SHIFT) {
        keybd_event(VK_SHIFT, 0x2A, 0, 0);
    }
    keybd_event(vk, 0, extended(vk), 0);
    keybd_event(vk, 0, extended(vk) | KEYEVENTF_KEYUP, 0);
    if (mods & SHIFT) {
        keybd_event(VK_SHIFT, 0x2A, KEYEVENTF_KEYUP, 0);
    }
    if (mods & CONTROL) {
        keybd_event(VK_CONTROL, 0x1D, KEYEVENTF_KEYUP, 0);
    }
    pump();
}

static long selection(void)
{
    return send(EM_GETSEL, 0, 0);
}

/* The text set and drawn, the caret at @p caret, and nothing counted yet. */
static void start(const char *value, unsigned long caret)
{
    SetWindowTextA(edit, value);
    send(EM_SETSEL, caret, caret);
    pump();
    reset_counts();
}

static long length(void)
{
    return send(WM_GETTEXTLENGTH, 0, 0);
}

static int text_is(unsigned long from, const char *expected)
{
    app_fill(text, 'X', sizeof(text));
    send(WM_GETTEXT, sizeof(text), (long) text);
    return app_bytes_equal(text + from, expected, app_strlen(expected) + 1);
}

static int starts_with(const char *expected)
{
    app_fill(text, 'X', sizeof(text));
    send(WM_GETTEXT, sizeof(text), (long) text);
    return app_bytes_equal(text, expected, app_strlen(expected));
}

/* Q22MEMO type_x to type_back: every key a change of its own, Backspace joining two lines. */
static int check_type(void)
{
    int typed;

    start(t1, 84);
    press('X', 0);
    press(VK_RETURN, 0);
    press(VK_TAB, 0);
    press('Y', 0);
    typed = length() == 89 && selection() == SEL(89, 89) && text_is(81, "endx\r\n\ty") &&
            send(EM_GETLINECOUNT, 0, 0) == 6 && updates == 4 && changes == 4 && colours == 4 &&
            paints == 0 && send(EM_GETMODIFY, 0, 0) != 0 && send(EM_CANUNDO, 0, 0) != 0;

    press(VK_HOME, 0);
    typed = typed && selection() == SEL(87, 87) && colours == 4;
    press(VK_BACK, 0);

    return typed && selection() == SEL(85, 85) && length() == 87 && text_is(81, "endx\ty") &&
           send(EM_GETLINECOUNT, 0, 0) == 5 && updates == 5 && changes == 5 && paints == 1;
}

/* Q22MEMO del_first, del_eol and back_bol: what takes text out leaves the box a WM_PAINT. */
static int check_delete(void)
{
    int first;
    int joined;

    start(t1, 0);
    press(VK_DELETE, 0);
    first = length() == 83 && selection() == SEL(0, 0) && starts_with("irst line\r\n") &&
            updates == 1 && changes == 1 && paints == 1;

    send(EM_SETSEL, 9, 9);
    press(VK_DELETE, 0);
    joined = length() == 81 && selection() == SEL(9, 9) && starts_with("irst line\tTab\r\n") &&
             send(EM_GETLINECOUNT, 0, 0) == 4 && paints == 2;

    start(t1, 12);
    press(VK_BACK, 0);

    return first && joined && length() == 82 && selection() == SEL(10, 10) &&
           starts_with("First line\tTab\r\n") && send(EM_GETLINECOUNT, 0, 0) == 4;
}

/* Q22MEMO col5 to right: no sticky column, Home and End on the line, nothing drawn. */
static int check_moves(void)
{
    static const struct
    {
        unsigned char vk;
        unsigned long caret;
    } steps[] = {{VK_DOWN, 13}, {VK_DOWN, 26}, {VK_UP, 13},   {VK_END, 16},
                 {VK_HOME, 12}, {VK_RIGHT, 13}, {VK_LEFT, 12}, {VK_LEFT, 10}};
    unsigned int index;
    int moved = 1;

    start(t1, 5);
    for (index = 0; index < sizeof(steps) / sizeof(steps[0]); index++) {
        press(steps[index].vk, 0);
        moved = moved && selection() == SEL(steps[index].caret, steps[index].caret);
    }

    return moved && colours == 0 && updates == 0 && hscrolls == 0 && vscrolls == 0;
}

/*
 * Q22MEMO cright1 to cleft_bol: Ctrl+Right to each word's start, a line's end
 * on the way; going past the box's right edge and back scrolls sideways,
 * which is told and the view drawn. Ctrl+Home and Ctrl+End go to the ends,
 * Ctrl+Down nowhere.
 */
static int check_words(void)
{
    int words;
    int ends;

    start(t1, 18);
    press(VK_RIGHT, CONTROL);
    words = selection() == SEL(22, 22);
    press(VK_RIGHT, CONTROL);
    words = words && selection() == SEL(28, 28);
    press(VK_RIGHT, CONTROL);
    words = words && selection() == SEL(33, 33);
    press(VK_LEFT, CONTROL);
    words = words && selection() == SEL(28, 28) && colours == 0 && hscrolls == 0;

    send(EM_SETSEL, 74, 74);
    press(VK_RIGHT, CONTROL);
    ends = selection() == SEL(77, 77) && hscrolls == 1 && colours == 2;
    press(VK_RIGHT, CONTROL);
    ends = ends && selection() == SEL(79, 79) && hscrolls == 2 && colours == 4;
    press(VK_LEFT, CONTROL);
    ends = ends && selection() == SEL(77, 77) && hscrolls == 3;

    press(VK_END, CONTROL);
    ends = ends && selection() == SEL(84, 84);
    press(VK_DOWN, CONTROL);
    ends = ends && selection() == SEL(84, 84);
    press(VK_HOME, CONTROL);

    return words && ends && selection() == SEL(0, 0) && updates == 0;
}

/*
 * Q22MEMO shift_end to left_collapse: Shift moves the caret and keeps the
 * anchor. The selection is drawn where it changed, before any scrolling;
 * Left collapses it from the caret.
 */
static int check_shift(void)
{
    int extended_ok;
    int reversed;

    start(t1, 18);
    press(VK_END, SHIFT);
    extended_ok = selection() == SEL(18, 77) && hscrolls == 1 && colours == 3;
    press(VK_DOWN, SHIFT);
    extended_ok = extended_ok && selection() == SEL(18, 79) && hscrolls == 2 && colours == 6;
    press(VK_LEFT, SHIFT | CONTROL);
    extended_ok = extended_ok && selection() == SEL(18, 77) && hscrolls == 3 && colours == 9;

    /* Away from the selection: both ranges change, so two draws; nothing scrolls. */
    reset_counts();
    send(EM_SETSEL, 5, 2);
    reversed = selection() == SEL(2, 5) && colours == 2 && hscrolls == 0;
    press(VK_RIGHT, SHIFT);
    reversed = reversed && selection() == SEL(3, 5) && colours == 5 && hscrolls == 1;
    press(VK_LEFT, 0);

    return extended_ok && reversed && selection() == SEL(2, 2) && colours == 6 && updates == 0;
}

/*
 * Q22MEMO pgdn1 to ctrl_down: a page is the box's lines less one, scrolled
 * first, then the caret. The box shows 11 lines of T2's 30, so a page is 10
 * and the first line shown goes no further than 19, where the strip left
 * below the last line asks for the colours once more (Q22MEMO ctrl_end2).
 */
static int check_pages(void)
{
    int paged;

    start(t2, 0);
    press(VK_NEXT, 0);
    paged = send(EM_GETFIRSTVISIBLELINE, 0, 0) == 10 && selection() == SEL(90, 90) &&
            vscrolls == 1 && colours == 1;
    press(VK_NEXT, 0);
    paged = paged && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 19 && selection() == SEL(180, 180);
    press(VK_PRIOR, 0);
    paged = paged && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 9 && selection() == SEL(90, 90);

    reset_counts();
    press(VK_NEXT, SHIFT);
    paged = paged && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 19 && selection() == SEL(90, 180) &&
            vscrolls == 1 && colours == 3;

    press(VK_END, CONTROL);
    paged = paged && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 19 && selection() == SEL(268, 268);
    press(VK_UP, 0);
    paged = paged && selection() == SEL(259, 259);
    press(VK_DOWN, CONTROL);

    return paged && selection() == SEL(259, 259) && updates == 0;
}

/*
 * Q22MEMO sel_first to ctrl_a: Ctrl+C, X, V and Z, Shift+Del, Shift+Ins and
 * Ctrl+Ins. Ctrl+Z after the paste takes it out and a second puts it back
 * selected; Ctrl+A selects nothing.
 */
static int check_clipboard_keys(void)
{
    int keys;
    int undone;

    start(t1, 0);
    send(EM_SETSEL, 0, 5);
    press('C', CONTROL);
    keys = length() == 84 && selection() == SEL(0, 5) && updates == 0;

    send(EM_SETSEL, 12, 16);
    press('X', CONTROL);
    keys = keys && length() == 80 && selection() == SEL(12, 12) && starts_with("First line\r\n\r\n") &&
           paints == 1;

    send(EM_SETSEL, 80, 80);
    press('V', CONTROL);
    keys = keys && length() == 84 && selection() == SEL(84, 84) && text_is(73, "\r\n\r\nend\tTab");

    /* Two draws, the selection and the change, then the WM_PAINT's two (Q22MEMO ctrl_z). */
    reset_counts();
    press('Z', CONTROL);
    undone = length() == 80 && selection() == SEL(80, 80) && colours == 4 && updates == 1 &&
             changes == 1 && paints == 1;
    reset_counts();
    press('Z', CONTROL);
    undone = undone && length() == 84 && selection() == SEL(80, 84) && colours == 2 &&
             updates == 1 && changes == 1 && paints == 0;

    send(EM_SETSEL, 0, 5);
    press(VK_DELETE, SHIFT);
    keys = keys && length() == 79 && selection() == SEL(0, 0) && starts_with(" line\r\n");
    press(VK_INSERT, SHIFT);
    keys = keys && length() == 84 && selection() == SEL(5, 5) && starts_with("First line\r\n");

    send(EM_SETSEL, 0, 3);
    reset_counts();
    press(VK_INSERT, CONTROL);
    press('A', CONTROL);
    keys = keys && selection() == SEL(0, 3) && length() == 84 && updates == 0 && colours == 0;

    /* What Ctrl+Ins copied is there to paste. */
    send(EM_SETSEL, 84, 84);
    press(VK_INSERT, SHIFT);

    return keys && undone && length() == 87 && text_is(77, "end\tTabFir");
}

/*
 * Q22MEMO replace_noundo to undo3: EM_REPLACESEL is two changes, the
 * selection taken out and the text put in. EM_UNDO selects what it undoes,
 * takes it out, puts back what it replaced and selects that.
 */
static int check_undo(void)
{
    int plain;
    int recorded;

    start(t1, 0);
    send(EM_SETSEL, 6, 10);
    reset_counts();
    send(EM_REPLACESEL, 0, (long) "row");
    plain = length() == 83 && selection() == SEL(9, 9) && starts_with("First row\r\n") &&
            updates == 2 && changes == 2 && colours == 2 && send(EM_CANUNDO, 0, 0) == 0 &&
            send(EM_UNDO, 0, 0) == 0 && length() == 83;

    start(t1, 0);
    send(EM_SETSEL, 6, 10);
    send(EM_REPLACESEL, 1, (long) "row");
    reset_counts();
    recorded = send(EM_UNDO, 0, 0) == 1 && selection() == SEL(6, 10) &&
               starts_with("First line\r\n") && length() == 84 && colours == 4 && updates == 2 &&
               changes == 2;
    reset_counts();
    recorded = recorded && send(EM_UNDO, 0, 0) == 1 && selection() == SEL(6, 9) &&
               starts_with("First row\r\n") && colours == 3 && send(EM_CANUNDO, 0, 0) != 0;
    send(EM_EMPTYUNDOBUFFER, 0, 0);

    return plain && recorded && send(EM_CANUNDO, 0, 0) == 0 && send(EM_UNDO, 0, 0) == 0;
}

/* Q22MEMO wm_copy to wm_clear: the messages Notepad posts do what the keys do. */
static int check_clipboard_messages(void)
{
    int done;

    start(t1, 0);
    send(EM_SETSEL, 0, 5);
    send(WM_COPY, 0, 0);
    done = length() == 84 && selection() == SEL(0, 5);
    send(EM_SETSEL, 12, 16);
    send(WM_CUT, 0, 0);
    done = done && length() == 80 && selection() == SEL(12, 12);
    send(EM_SETSEL, 80, 80);
    send(WM_PASTE, 0, 0);
    done = done && length() == 84 && text_is(80, "\tTab");
    send(EM_SETSEL, 0, 1);
    send(WM_CLEAR, 0, 0);
    done = done && length() == 83 && selection() == SEL(0, 0) && starts_with("irst line");

    /* WM_CLEAR left the clipboard alone. */
    send(EM_SETSEL, 83, 83);
    send(WM_PASTE, 0, 0);

    return done && length() == 87 && text_is(79, "\tTab\tTab");
}

/*
 * Q22MEMO sel and settext: EM_SETSEL draws once per range it changes the look
 * of; SetWindowText draws nothing then and leaves a WM_PAINT, which draws the
 * view and the blank below the text. With WM_SETREDRAW off it leaves nothing.
 */
static int check_draws(void)
{
    RECT rect;
    int drawn;

    start(t1, 0);
    send(EM_SETSEL, 2, 5);
    drawn = colours == 1;
    send(EM_SETSEL, 5, 2);
    drawn = drawn && colours == 1;
    send(EM_SETSEL, 0, (unsigned long) -1);
    drawn = drawn && colours == 3;
    send(EM_SETSEL, (unsigned int) -1, 0);
    drawn = drawn && colours == 4 && selection() == SEL(84, 84);

    SetWindowTextA(edit, t1);
    drawn = drawn && colours == 4 && GetUpdateRect(edit, &rect, 0) != 0;
    pump();
    drawn = drawn && paints == 1 && colours == 6;

    send(WM_SETREDRAW, 0, 0);
    SetWindowTextA(edit, t2);
    drawn = drawn && GetUpdateRect(edit, &rect, 0) == 0;
    send(WM_SETREDRAW, 1, 0);

    return drawn && GetUpdateRect(edit, &rect, 0) != 0;
}

static int caret_is(long x, long y)
{
    POINT point;

    GetCaretPos(&point);
    return point.x == x && point.y == y;
}

/*
 * Q22MEMO scrollcaret and linescroll: off an edge the caret comes a third
 * of the width in, by whole characters, no further than the widest line
 * allows; EM_LINESCROLL answers TRUE whatever it moved. Here a line of T1
 * is 472 pixels in 278, so the text goes at most 195 across. A box made
 * taller keeps as much of its first line as still fits.
 */
static int check_scrolling(void)
{
    int across;
    int lines;

    start(t1, 0);
    send(EM_SETSEL, 76, 76);
    across = send(EM_SCROLLCARET, 0, 0) == 1 && hscrolls == 1 && colours == 2 &&
             caret_is(1 + 464 - 195, 31);
    send(EM_SETSEL, 0, 0);
    across = across && send(EM_SCROLLCARET, 0, 0) == 1 && hscrolls == 2 && caret_is(1, 1);
    across = across && send(EM_LINESCROLL, 0, 2) == 1 && hscrolls == 2 && vscrolls == 0 &&
             colours == 4;
    across = across && send(EM_LINESCROLL, 5, 0) == 1 && hscrolls == 3 && colours == 6 &&
             caret_is(-20000, -20000);
    across = across && send(EM_LINESCROLL, (unsigned int) -5, 0) == 1 && caret_is(1, 1);
    send(EM_LINESCROLL, 100, 0);
    /* At the line's end the 2-pixel caret stays inside the format rect, which ends at 279. */
    across = across && send(EM_SETSEL, 77, 77) == 1 && caret_is(279 - 2, 31);

    /* Lines 19 to 29 and the blank part of one below: asked twice (Q22MEMO ctrl_end2). */
    start(t2, 0);
    lines = send(EM_LINESCROLL, 0, 25) == 1 && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 19 &&
            vscrolls == 1 && colours == 2;
    MoveWindow(edit, 0, 0, 280, 330, 1);
    lines = lines && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 9;
    MoveWindow(edit, 0, 0, 280, 170, 1);
    lines = lines && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 9;
    send(EM_LINESCROLL, 0, (long) -30);
    lines = lines && send(EM_GETFIRSTVISIBLELINE, 0, 0) == 0;

    /*
     * New text waits to be painted; a scroll paints it first, before it tells
     * the parent, then draws the scrolled view (Q22MEMO bar_pixels, hbar).
     */
    SetWindowTextA(edit, t2);
    reset_counts();
    lines = lines && send(EM_LINESCROLL, 0, 5) == 1 && vscrolls == 1 &&
            colours_before_vscroll == 1 && colours == 2;
    send(EM_LINESCROLL, 0, (long) -5);

    return across && lines;
}

static void make_t2(void)
{
    unsigned long used = 0;
    unsigned int line;

    for (line = 0; line < 30; line++) {
        if (line != 0) {
            t2[used++] = '\r';
            t2[used++] = '\n';
        }
        t2[used++] = 'L';
        t2[used++] = 'i';
        t2[used++] = 'n';
        t2[used++] = 'e';
        t2[used++] = ' ';
        t2[used++] = (char) ('0' + line / 10);
        t2[used++] = (char) ('0' + line % 10);
    }
    t2[used] = '\0';
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    make_t2();
    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = "F95_MEMO_KEYS";
    RegisterClassA(&window_class);

    /*
     * No bars, so the box keeps its 280 by 170 client: ten lines of 16 under
     * a margin of one, as Q22MEMO's box had ten of 15.
     */
    window = CreateWindowExA(0, "F95_MEMO_KEYS", "memo keys", WS_OVERLAPPEDWINDOW, 40, 40, 320,
                             240, 0, 0, GetModuleHandleA(0), 0);
    edit = CreateWindowExA(0, "EDIT", "",
                           WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
                               ES_NOHIDESEL,
                           0, 0, 280, 170, window, (void *) EDIT_ID, GetModuleHandleA(0), 0);

    if (window != 0 && edit != 0) {
        /* Q22MEMO's box's font: 8 pixels a character, 15 a line. */
        SendMessageA(edit, WM_SETFONT, (unsigned int) GetStockObject(SYSTEM_FIXED_FONT), 0);
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
        SetFocus(edit);
        pump();

        if (check_type()) {
            bits |= APP_MEMO_KEYS_TYPE;
        }
        if (check_delete()) {
            bits |= APP_MEMO_KEYS_DELETE;
        }
        if (check_moves()) {
            bits |= APP_MEMO_KEYS_MOVES;
        }
        if (check_words()) {
            bits |= APP_MEMO_KEYS_WORDS;
        }
        if (check_shift()) {
            bits |= APP_MEMO_KEYS_SHIFT;
        }
        if (check_pages()) {
            bits |= APP_MEMO_KEYS_PAGES;
        }
        if (check_clipboard_keys()) {
            bits |= APP_MEMO_KEYS_CLIPBOARD;
        }
        if (check_undo()) {
            bits |= APP_MEMO_KEYS_UNDO;
        }
        if (check_clipboard_messages()) {
            bits |= APP_MEMO_KEYS_MESSAGES;
        }
        if (check_draws()) {
            bits |= APP_MEMO_KEYS_DRAWS;
        }
        if (check_scrolling()) {
            bits |= APP_MEMO_KEYS_SCROLLING;
        }
    }
    DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(bits));
}
